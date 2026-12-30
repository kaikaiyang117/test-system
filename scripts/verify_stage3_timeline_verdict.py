#!/usr/bin/env python3
"""
阶段三自动化验收脚本 (verify_stage3_timeline_verdict.py)

覆盖验证 docs/DEVELOPMENT_SPEC.md 第 4.3 节全部核心能力：
1. 相对时间轴与步骤间时序约束 (TimelineController)：
   - 相对前置步骤未达 at_least_ms 时准时等待放行 (PASS_ON_TIME)；
   - 前置步骤耗时超出 time_window 上界 at_most_ms 时写入 timeline_violation 日志，
     停止下发当前阶段后续必选写操作，判定 TEST_SYSTEM_EXCEPTION / TIMELINE_CONFLICT，
     并安全转入执行 环境清理 阶段。
2. 断言扩展观察期 (extended_observe_ms) 与分层结果判定：
   - 限时 within_ms 超时后在 extended_observe_ms 内恢复：标记 late_recovered=true、
     outcome=TIMEOUT_LATE_RECOVERY，运行结论归类 SUT_VERDICT / FAIL_TIMEOUT_LATE；
   - 限时 within_ms + extended_observe_ms 结束仍未恢复：标记 late_recovered=false、
     outcome=FAIL_UNRECOVERED，运行结论归类 SUT_VERDICT / FAIL_FUNCTIONAL；
   - 测试系统侧异常分层：ENV_SETUP_FAILED、USER_CANCELLED（及本地集群模式下 NODE_OFFLINE）。
3. 后台状态事件触发器 (EventWatcher)：
   - 阶段内后台轮询检测到资源树状态变化成立后，按 delay_ms 延迟触发，
     向 step_logs 写入 action_type="event_trigger" 精确事件日志并异步派发绑定动作。
4. 跨物理主机心跳四时间戳 RTT 与时钟偏移估算：
   - 校验在线节点状态包含 clock_offset_ms 与 rtt_ms；
   - 在 --spawn-local 自测模式下额外接入模拟 +750ms 时钟偏差节点，验证中心滑动平均估算
     clock_offset_ms ≈ +750ms 且 SampleAggregator 换算 elapsed_run_ms 时准确扣除该偏差。
"""
import argparse
import base64
import json
import os
import pathlib
import socket
import sqlite3
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from typing import Any, Dict, List, Optional, Tuple


class HttpClient:
    def __init__(self, base_url: str):
        self.base_url = base_url.rstrip("/")

    def get(self, path: str, timeout: float = 12.0) -> Dict[str, Any]:
        with urllib.request.urlopen(self.base_url + path, timeout=timeout) as r:
            return json.loads(r.read().decode("utf-8"))

    def post(
        self, path: str, payload: Dict[str, Any], allow_4xx: bool = False, timeout: float = 20.0
    ) -> Tuple[int, Dict[str, Any]]:
        data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        req = urllib.request.Request(
            self.base_url + path,
            data=data,
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        try:
            with urllib.request.urlopen(req, timeout=timeout) as r:
                return r.status, json.loads(r.read().decode("utf-8"))
        except urllib.error.HTTPError as e:
            if allow_4xx:
                return e.code, json.loads(e.read().decode("utf-8"))
            raise


def wait_run_finish(cli: HttpClient, run_id: str, timeout_sec: float = 30.0) -> Dict[str, Any]:
    deadline = time.time() + timeout_sec
    last_snap: Dict[str, Any] = {}
    while time.time() < deadline:
        time.sleep(0.2)
        last_snap = cli.get("/api/runs/active")["active_run"]
        if not last_snap.get("running", False) and last_snap.get("run_id") == run_id:
            return last_snap
    raise AssertionError(f"测试运行 {run_id} 超时未结束; last_snap={last_snap}")


def find_tree_node(tree_node: Dict[str, Any], target_path: str) -> Optional[Dict[str, Any]]:
    if not isinstance(tree_node, dict):
        return None
    if tree_node.get("path") == target_path:
        return tree_node
    for ch in tree_node.get("children", []):
        found = find_tree_node(ch, target_path)
        if found is not None:
            return found
    return None


def strip_locations(obj: Any) -> Any:
    if isinstance(obj, dict):
        return {k: strip_locations(v) for k, v in obj.items() if k not in ("_line", "_col", "line", "column")}
    if isinstance(obj, list):
        return [strip_locations(x) for x in obj]
    return obj


def pick_free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


class DelayedTcpResponder:
    """在非 Docker 沙箱或独立本地模式下，按预设延迟打开指定本地 TCP 端口以驱动 HttpPortDriver 状态跳变。"""

    def __init__(self, port: int, open_after_sec: float, hold_open_sec: float):
        self.port = port
        self.open_after_sec = open_after_sec
        self.hold_open_sec = hold_open_sec
        self._stop_evt = threading.Event()
        self._thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> None:
        self._thread.start()

    def stop(self) -> None:
        self._stop_evt.set()
        self._thread.join(timeout=3.0)

    def _run(self) -> None:
        if self._stop_evt.wait(self.open_after_sec):
            return
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            srv.bind(("127.0.0.1", self.port))
            srv.listen(16)
            srv.settimeout(0.1)
            end_at = time.time() + self.hold_open_sec
            while time.time() < end_at and not self._stop_evt.is_set():
                try:
                    conn, _ = srv.accept()
                    conn.close()
                except socket.timeout:
                    continue
        finally:
            srv.close()


class LocalIsolatedCluster:
    """在独立临时端口 (如 21087/21088/21089) 启动 test_center 与 test_node 子进程并在退出时精确回收。"""

    def __init__(self, repo_root: pathlib.Path, tcp_port: int, http_port: int, ws_port: int):
        self.repo_root = repo_root
        self.build_dir = repo_root / "backend" / "build"
        self.tcp_port = tcp_port
        self.http_port = http_port
        self.ws_port = ws_port
        self.usv1_probe_port = pick_free_port()
        self._tmpdir = tempfile.TemporaryDirectory(prefix="stage3_verify_")
        self.tmp_path = pathlib.Path(self._tmpdir.name)
        self.procs: List[subprocess.Popen] = []

    def start(self) -> None:
        center_bin = self.build_dir / "test_center"
        node_bin = self.build_dir / "test_node"
        if not center_bin.exists() or not node_bin.exists():
            raise FileNotFoundError(f"未找到编译产物: {center_bin} 或 {node_bin}")

        orig_cluster = json.loads((self.repo_root / "configs" / "cluster_nodes.json").read_text("utf-8"))
        orig_cluster["center"]["tcp_mgmt_port"] = self.tcp_port
        orig_cluster["center"]["http_port"] = self.http_port
        orig_cluster["center"]["ws_port"] = self.ws_port
        for n in orig_cluster["nodes"]:
            if n["name"] == "1号无人艇":
                n["cli_port"] = self.usv1_probe_port

        cluster_cfg_path = self.tmp_path / "cluster_nodes.json"
        cluster_cfg_path.write_text(json.dumps(orig_cluster, ensure_ascii=False, indent=2), "utf-8")

        center_cfg = {
            "center_host": "127.0.0.1",
            "http_port": self.http_port,
            "ws_port": self.ws_port,
            "tcp_mgmt_port": self.tcp_port,
            "cluster_config_path": str(cluster_cfg_path),
            "testcase_dir": str(self.tmp_path / "testcases"),
            "sqlite_db_path": str(self.tmp_path / "test_records.db"),
            "heartbeat_timeout_ms": 15000,
        }
        (self.tmp_path / "testcases").mkdir(parents=True, exist_ok=True)
        center_cfg_path = self.tmp_path / "center.json"
        center_cfg_path.write_text(json.dumps(center_cfg, ensure_ascii=False, indent=2), "utf-8")

        # Pre-create legacy (pre-Stage-3) SQLite schema without verdict_category / verdict_code / late_recovered / outcome
        # to verify idempotent ALTER TABLE migration in SqliteStore::open!
        db_file = self.tmp_path / "test_records.db"
        with sqlite3.connect(str(db_file)) as conn:
            conn.executescript(
                """
                CREATE TABLE test_runs (
                    run_id TEXT PRIMARY KEY,
                    case_name TEXT NOT NULL,
                    script_source TEXT NOT NULL,
                    verdict TEXT NOT NULL,
                    summary TEXT NOT NULL,
                    start_epoch_ms INTEGER NOT NULL,
                    end_epoch_ms INTEGER DEFAULT 0,
                    duration_ms REAL DEFAULT 0.0,
                    total_steps INTEGER DEFAULT 0,
                    passed_steps INTEGER DEFAULT 0,
                    total_assertions INTEGER DEFAULT 0,
                    passed_assertions INTEGER DEFAULT 0
                );
                INSERT INTO test_runs (run_id, case_name, script_source, verdict, summary, start_epoch_ms)
                VALUES ('legacy_run_0', '旧版历史记录迁移兼容校验', '', 'PASS', 'legacy summary', 1700000000000);
                CREATE TABLE assertion_results (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    run_id TEXT NOT NULL,
                    stage TEXT NOT NULL,
                    assertion_id TEXT NOT NULL,
                    name TEXT NOT NULL,
                    mode TEXT NOT NULL,
                    expression TEXT NOT NULL,
                    passed INTEGER NOT NULL,
                    actual_value TEXT NOT NULL,
                    expected_value TEXT NOT NULL,
                    elapsed_ms REAL NOT NULL,
                    detail TEXT NOT NULL,
                    timestamp_ms INTEGER NOT NULL
                );
                """
            )

        center_log = open(self.tmp_path / "center.log", "w", encoding="utf-8")
        p_center = subprocess.Popen(
            [str(center_bin), "--config", str(center_cfg_path)],
            stdout=center_log,
            stderr=subprocess.STDOUT,
        )
        self.procs.append(p_center)

        # Wait for center HTTP health
        cli = HttpClient(f"http://127.0.0.1:{self.http_port}")
        for _ in range(40):
            time.sleep(0.15)
            try:
                if cli.get("/api/health", timeout=2.0).get("ok"):
                    break
            except Exception:
                continue
        else:
            raise RuntimeError("本地临时 test_center 启动超时")

        # Spawn 3 real test_node processes (岸基指挥节点, 1号无人艇, 2号无人艇); keep 中继浮标节点 offline for NODE_OFFLINE check
        for slug, node_file in [("shore", "shore.json"), ("usv-1", "usv-1.json"), ("usv-2", "usv-2.json")]:
            ncfg = json.loads((self.repo_root / "configs" / "nodes" / node_file).read_text("utf-8"))
            ncfg["center_host"] = "127.0.0.1"
            ncfg["center_tcp_port"] = self.tcp_port
            ncfg["heartbeat_interval_ms"] = 1000
            ncfg["plugin_dir"] = str(self.build_dir)
            # Clear container names in isolated mode so local self-test never touches host Docker containers
            ncfg["crms_container"] = ""
            ncfg["redis_container"] = ""
            ncfg["plugin_so"] = ""
            if slug == "usv-1":
                ncfg["cli_port"] = self.usv1_probe_port
            ncfg_path = self.tmp_path / f"node_{slug}.json"
            ncfg_path.write_text(json.dumps(ncfg, ensure_ascii=False, indent=2), "utf-8")
            nlog = open(self.tmp_path / f"node_{slug}.log", "w", encoding="utf-8")
            p_node = subprocess.Popen(
                [str(node_bin), "--config", str(ncfg_path)],
                stdout=nlog,
                stderr=subprocess.STDOUT,
            )
            self.procs.append(p_node)

        for _ in range(40):
            time.sleep(0.15)
            st = cli.get("/api/status")
            if st.get("online_count", 0) >= 3:
                break
        else:
            raise RuntimeError("本地临时 test_node 注册上线超时")

    def stop(self) -> None:
        for p in reversed(self.procs):
            if p.poll() is None:
                p.terminate()
        for p in reversed(self.procs):
            try:
                p.wait(timeout=5.0)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait(timeout=2.0)
        self.procs.clear()
        self._tmpdir.cleanup()


class SimpleWsCollector:
    """使用标准库 socket 实现最小 RFC 6455 WebSocket 客户端，采集中心广播的 event_triggered 等事件。"""

    def __init__(self, host: str, port: int):
        self.host = host
        self.port = port
        self.events: List[Dict[str, Any]] = []
        self._stop_evt = threading.Event()
        self._ready_evt = threading.Event()
        self._sock: Optional[socket.socket] = None
        self._thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> bool:
        self._thread.start()
        return self._ready_evt.wait(timeout=2.0)

    def stop(self) -> None:
        self._stop_evt.set()
        if self._sock is not None:
            try:
                self._sock.shutdown(socket.SHUT_RDWR)
            except Exception:
                pass
        self._thread.join(timeout=2.0)

    def _recv_exact(self, sock: socket.socket, n: int) -> bytes:
        buf = b""
        while len(buf) < n:
            chunk = sock.recv(n - len(buf))
            if not chunk:
                raise ConnectionError("ws closed")
            buf += chunk
        return buf

    def _run(self) -> None:
        try:
            sock = socket.create_connection((self.host, self.port), timeout=2.0)
            self._sock = sock
            key = base64.b64encode(os.urandom(16)).decode("ascii")
            req = (
                f"GET / HTTP/1.1\r\n"
                f"Host: {self.host}:{self.port}\r\n"
                f"Upgrade: websocket\r\n"
                f"Connection: Upgrade\r\n"
                f"Sec-WebSocket-Key: {key}\r\n"
                f"Sec-WebSocket-Version: 13\r\n\r\n"
            )
            sock.sendall(req.encode("ascii"))
            resp = b""
            while b"\r\n\r\n" not in resp:
                chunk = sock.recv(1024)
                if not chunk:
                    return
                resp += chunk
            if b"101" not in resp.splitlines()[0]:
                return
            self._ready_evt.set()
            sock.settimeout(0.25)
            while not self._stop_evt.is_set():
                try:
                    b1, b2 = self._recv_exact(sock, 2)
                except socket.timeout:
                    continue
                opcode = b1 & 0x0F
                masked = (b2 & 0x80) != 0
                length = b2 & 0x7F
                if length == 126:
                    (length,) = struct.unpack("!H", self._recv_exact(sock, 2))
                elif length == 127:
                    (length,) = struct.unpack("!Q", self._recv_exact(sock, 8))
                mask_key = self._recv_exact(sock, 4) if masked else b""
                payload = self._recv_exact(sock, length)
                if masked:
                    payload = bytes(b ^ mask_key[i % 4] for i, b in enumerate(payload))
                if opcode == 0x8:
                    break
                if opcode == 0x1:
                    try:
                        self.events.append(json.loads(payload.decode("utf-8")))
                    except Exception:
                        pass
        except Exception:
            return
        finally:
            if self._sock is not None:
                try:
                    self._sock.close()
                except Exception:
                    pass


def send_mgmt_frame(sock: socket.socket, msg: Dict[str, Any]) -> None:
    raw = json.dumps(msg, ensure_ascii=False).encode("utf-8")
    sock.sendall(struct.pack("!I", len(raw)) + raw)


def recv_mgmt_frame(sock: socket.socket) -> Dict[str, Any]:
    hdr = b""
    while len(hdr) < 4:
        chunk = sock.recv(4 - len(hdr))
        if not chunk:
            raise ConnectionError("socket closed reading frame header")
        hdr += chunk
    (length,) = struct.unpack("!I", hdr)
    body = b""
    while len(body) < length:
        chunk = sock.recv(length - len(body))
        if not chunk:
            raise ConnectionError("socket closed reading frame body")
        body += chunk
    return json.loads(body.decode("utf-8"))


def verify_skewed_node_clock_compensation(cli: HttpClient, tcp_port: int) -> None:
    """在独立本地集群上模拟 +750ms 跨主机系统时钟偏差，验证四时间戳滑动平均与 SampleAggregator 偏差扣除。"""
    print("\n=== [Check 4B] 模拟跨物理主机 +750ms 时钟偏移四时间戳估算与采样时间戳扣除验证 ===")
    skew_ms = 750
    node_name = "3号无人艇"
    now_ms = lambda: int(time.time() * 1000)

    with socket.create_connection(("127.0.0.1", tcp_port), timeout=5.0) as sock:
        sock.settimeout(5.0)
        t1_reg = now_ms() + skew_ms
        send_mgmt_frame(sock, {
            "type": "REGISTER_NODE",
            "node_name": node_name,
            "req_id": "reg_skew_1",
            "timestamp_ms": t1_reg,
            "payload": {
                "type": "RPI",
                "role": "时钟偏差测试节点",
                "ip": "127.0.0.1",
                "t1_ms": t1_reg,
                "host_metrics": {},
                "tree": {
                    "resourceName": "root",
                    "name": "root",
                    "path": "/root",
                    "resourceType": "ResourceObject",
                    "children": [{
                        "resourceName": node_name,
                        "name": node_name,
                        "path": f"/root/{node_name}",
                        "resourceType": "ResourceObject",
                        "children": []
                    }]
                }
            }
        })
        reg_ack = recv_mgmt_frame(sock)
        t4_reg = now_ms() + skew_ms
        assert reg_ack["type"] == "REGISTER_ACK"
        ack_pl = reg_ack["payload"]

        last_sync = {
            "t1_ms": ack_pl["t1_ms"],
            "t2_ms": ack_pl["t2_ms"],
            "t3_ms": ack_pl["t3_ms"],
            "t4_ms": t4_reg,
        }
        # Exchange 3 heartbeat rounds to exercise the 5-sample sliding average
        for i in range(3):
            t1_hb = now_ms() + skew_ms
            send_mgmt_frame(sock, {
                "type": "HEARTBEAT",
                "node_name": node_name,
                "req_id": f"hb_skew_{i}",
                "timestamp_ms": t1_hb,
                "payload": {"t1_ms": t1_hb, "last_sync": last_sync, "host_metrics": {}}
            })
            hb_ack = recv_mgmt_frame(sock)
            t4_hb = now_ms() + skew_ms
            assert hb_ack["type"] == "HEARTBEAT_ACK", f"期望收到 HEARTBEAT_ACK，实测={hb_ack}"
            hpl = hb_ack["payload"]
            last_sync = {
                "t1_ms": hpl["t1_ms"],
                "t2_ms": hpl["t2_ms"],
                "t3_ms": hpl["t3_ms"],
                "t4_ms": t4_hb,
            }

        st = cli.get("/api/status")
        usv3_st = next(n for n in st["nodes"] if n["name"] == node_name)
        est_offset = usv3_st["clock_offset_ms"]
        est_rtt = usv3_st["rtt_ms"]
        print(f"  -> 模拟偏差 +{skew_ms}ms | 中心估算 clock_offset_ms={est_offset}ms, rtt_ms={est_rtt}ms")
        assert abs(est_offset - skew_ms) <= 40.0, f"期望 clock_offset_ms ≈ {skew_ms}ms，实测={est_offset}ms"
        assert 0.0 <= est_rtt <= 50.0, f"期望 rtt_ms 在 [0, 50]ms，实测={est_rtt}ms"

        # Start a short run and inject a SAMPLE_BATCH stamped with the skewed node clock (+750ms)
        sample_dsl = """
case "跨主机时钟偏差采样换算验证"
phase "测试执行" {
  wait E_HOLD 600ms
}
""".strip()
        _, sres = cli.post("/api/runs/start", {"dsl_text": sample_dsl})
        assert sres["ok"] is True
        rid = sres["run_id"]
        time.sleep(0.22)
        true_center_now = now_ms()
        skewed_sample_ts = true_center_now + skew_ms
        send_mgmt_frame(sock, {
            "type": "SAMPLE_BATCH",
            "node_name": node_name,
            "req_id": "sb_skew_1",
            "timestamp_ms": skewed_sample_ts,
            "payload": {
                "run_id": rid,
                "stage": "测试执行",
                "node_name": node_name,
                "samples": [{
                    "run_id": rid,
                    "stage": "测试执行",
                    "node_name": node_name,
                    "metric_path": f"/root/{node_name}/被测软件/宿主与进程状态/主机CPU占用率",
                    "timestamp_ms": skewed_sample_ts,
                    "value_text": "12.5",
                    "numeric_value": 12.5
                }]
            }
        })
        wait_run_finish(cli, rid, timeout_sec=10.0)

    samples = cli.get(f"/api/runs/samples?run_id={rid}&node_name={urllib.parse.quote(node_name)}")["samples"]
    assert len(samples) == 1, f"期望写入 1 条采样记录，实测={samples}"
    s0 = samples[0]
    run_start_ms = cli.get(f"/api/runs/detail?run_id={rid}")["run"]["start_epoch_ms"]
    expected_elapsed = max(0, true_center_now - run_start_ms)
    print(
        f"  -> 原始节点时间戳={skewed_sample_ts}, 补偿后中心时间戳={s0['timestamp_ms']}, "
        f"elapsed_run_ms={s0['elapsed_run_ms']}ms (真实经过≈{expected_elapsed}ms)"
    )
    assert abs(s0["timestamp_ms"] - true_center_now) <= 50, (
        f"采样中心时间戳未正确扣除节点时钟偏移! s0={s0}, expected≈{true_center_now}"
    )
    assert abs(s0["elapsed_run_ms"] - expected_elapsed) <= 60, (
        f"elapsed_run_ms 未正确扣除节点时钟偏移! elapsed={s0['elapsed_run_ms']}, expected≈{expected_elapsed}"
    )


def run_all_verifications(cli: HttpClient, local_cluster: Optional[LocalIsolatedCluster]) -> None:
    print("=== [Check 0 & Check 4A] 检查在线受控节点心跳 RTT 与时钟偏移字段 (clock_offset_ms / rtt_ms) ===")
    deadline = time.time() + 8.0
    st: Dict[str, Any] = {}
    while time.time() < deadline:
        st = cli.get("/api/status")
        online_nodes = [n for n in st.get("nodes", []) if n.get("online")]
        if len(online_nodes) >= 2 and all(n.get("clock_sync_count", 0) >= 1 for n in online_nodes):
            break
        time.sleep(0.25)

    online_nodes = [n for n in st.get("nodes", []) if n.get("online")]
    print(f"当前在线节点数: {len(online_nodes)} / {st.get('total_count', 0)}")
    assert len(online_nodes) >= 2, f"至少需要 2 个受控节点在线 (1号无人艇、2号无人艇)，当前={online_nodes}"

    online_by_name = {n["name"]: n for n in online_nodes}
    assert "1号无人艇" in online_by_name and "2号无人艇" in online_by_name, "需要 1号无人艇 与 2号无人艇 在线"

    for n in online_nodes:
        assert "clock_offset_ms" in n, f"节点状态缺少 clock_offset_ms: {n}"
        assert "rtt_ms" in n, f"节点状态缺少 rtt_ms: {n}"
        assert isinstance(n["clock_offset_ms"], (int, float)), f"clock_offset_ms 类型错误: {n}"
        assert isinstance(n["rtt_ms"], (int, float)) and n["rtt_ms"] >= 0.0, f"rtt_ms 数值异常: {n}"
        print(
            f"  - {n['name']:<8} | online={n['online']} | clock_offset_ms={n['clock_offset_ms']}ms "
            f"| rtt_ms={n['rtt_ms']}ms | sync_count={n.get('clock_sync_count', 0)}"
        )

    # Detect whether 1号无人艇 has a live Docker CRMS container or should use HttpPortDriver TCP port transitions
    usv1_tree = cli.get("/api/tree?node=" + urllib.parse.quote("1号无人艇") + "&refresh=1")
    crms_state_node = find_tree_node(usv1_tree, "/root/1号无人艇/被测软件/宿主与进程状态/业务容器运行状态")
    fault_cmd_node = find_tree_node(usv1_tree, "/root/1号无人艇/测试站组件/网络链路控制/注入网卡延迟与丢包")
    crms_state_val = (
        (crms_state_node.get("data", {}).get("value") if isinstance(crms_state_node.get("data"), dict) else None)
        or crms_state_node.get("value")
    ) if crms_state_node is not None else None
    use_docker_fault = (
        crms_state_val == "running"
        and fault_cmd_node is not None
    )
    usv1_cli_port = int(online_by_name["1号无人艇"].get("config", {}).get("cli_port", 19898))
    if local_cluster is not None:
        usv1_cli_port = local_cluster.usv1_probe_port
    print(f"状态跳变驱动模式: {'Docker容器故障定时自动恢复模式' if use_docker_fault else f'本地TCP端口探测模式 (port={usv1_cli_port})'}")

    print("\n=== [Check 1] 阶段三语法特性 (window / when EventWatcher / observe) 双向编译无损转换验证 ===")
    roundtrip_dsl = """
case "阶段三双向转换校验"
setup {
  task S1 on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
phase "测试执行" {
  when W_RT (/1号无人艇/测试站组件/网络链路控制/当前激活故障数 >= 1), delay 150ms {
    task W_RT_ACT on 2号无人艇 {
      exec /测试站组件/网络链路控制/清除全部故障
    }
  }
  wait E1 100ms
  task E2 on 1号无人艇 window [200ms, 1200ms] after E1 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
  assert E3 (/1号无人艇/测试站组件/网络链路控制/当前激活故障数 == 0) within 500ms, observe 1500ms
}
cleanup {
  task C1 on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
    _, c1 = cli.post("/api/compiler/parse", {"dsl_text": roundtrip_dsl})
    assert c1["ok"] is True, f"阶段三 DSL 编译失败: {c1['diagnostics']}"
    _, c2 = cli.post("/api/compiler/to-dsl", {"flow_graph": c1["flow_graph"]})
    assert c2["ok"] is True, f"阶段三 FlowGraph -> DSL 逆向转换失败: {c2['diagnostics']}"
    assert strip_locations(c1["spec"]) == strip_locations(c2["spec"]), "阶段三 DSL <-> FlowGraph 双向转换前后 Spec 不一致"
    print("  -> 时间窗口、事件触发器、扩展观察期双向编译转换 100% 无损一致")

    print("\n=== [Check 2A] TimelineController 正常时间窗口等待与准时放行 (PASS_ON_TIME) ===")
    tw_ok_dsl = """
case "时间窗口准时等待放行验证"
setup {
  task S_INIT on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
phase "测试执行" {
  wait E_BASE 80ms
  task E_ONTIME on 1号无人艇 window [380ms, 1600ms] after E_BASE {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
cleanup {
  task C_END on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
    _, start_2a = cli.post("/api/runs/start", {"dsl_text": tw_ok_dsl})
    assert start_2a["ok"] is True
    snap_2a = wait_run_finish(cli, start_2a["run_id"])
    det_2a = cli.get(f"/api/runs/detail?run_id={start_2a['run_id']}")
    assert det_2a["run"]["verdict"] == "PASS"
    assert det_2a["run"]["verdict_category"] == "SUT_VERDICT"
    assert det_2a["run"]["verdict_code"] == "PASS_ON_TIME"
    assert snap_2a["verdict_category"] == "SUT_VERDICT" and snap_2a["verdict_code"] == "PASS_ON_TIME"
    logs_2a = {s["step_id"]: s for s in det_2a["step_logs"]}
    gap_ms = logs_2a["E_ONTIME"]["start_epoch_ms"] - logs_2a["E_BASE"]["end_epoch_ms"]
    print(f"  -> E_BASE 完成后等待 {gap_ms}ms 放行 E_ONTIME (窗口 [380ms, 1600ms]) -> PASS_ON_TIME")
    assert gap_ms >= 350, f"TimelineController 未等待至 at_least_ms (380ms)，实测间隔={gap_ms}ms"

    print("\n=== [Check 2B] TimelineController 前置耗时超出 time_window 判定 TIMELINE_CONFLICT 并安全清理 ===")
    static_conflict_dsl = """
case "静态等待超界由StnPlanner开测前拦截验证"
phase "测试执行" {
  wait E_REF 50ms
  wait E_STATIC_WAIT 850ms
  task E_VIOLATE on 1号无人艇 window [100ms, 350ms] after E_REF {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
    sc_code, sc_res = cli.post("/api/runs/start", {"dsl_text": static_conflict_dsl}, allow_4xx=True)
    assert sc_code == 400 and sc_res.get("ok") is False, f"静态 STN 负权环应在开测前被 400 阻断: {sc_code} {sc_res}"

    slow_srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    slow_srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    slow_srv.bind(("127.0.0.1", 0))
    slow_srv.listen(4)
    slow_port = int(slow_srv.getsockname()[1])
    slow_stop = threading.Event()

    def _slow_http_once() -> None:
        slow_srv.settimeout(0.2)
        while not slow_stop.is_set():
            try:
                conn, _ = slow_srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            try:
                _ = conn.recv(1024)
                time.sleep(0.85)
                body = b'{"ok":true}'
                resp = (
                    b"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                    + str(len(body)).encode("ascii")
                    + b"\r\nConnection: close\r\n\r\n"
                    + body
                )
                conn.sendall(resp)
            except OSError:
                pass
            finally:
                conn.close()

    slow_th = threading.Thread(target=_slow_http_once, daemon=True)
    slow_th.start()

    tw_fail_dsl = f"""
case "前置步骤运行期超界触发TIMELINE_CONFLICT验证"
setup {{
  task S_PREP on 1号无人艇 {{
    exec /测试站组件/网络链路控制/清除全部故障
  }}
}}
phase "测试执行" {{
  wait E_REF 50ms
  task E_DELAY on 1号无人艇 {{
    exec /测试站组件/测试输入控制/请求HTTP状态接口 with {{ host: "127.0.0.1", port: {slow_port}, path: "/slow" }}
  }}
  task E_VIOLATE on 1号无人艇 window [100ms, 350ms] after E_REF {{
    exec /测试站组件/网络链路控制/清除全部故障
  }}
  task E_SHOULD_ABORT on 2号无人艇 {{
    exec /测试站组件/网络链路控制/清除全部故障
  }}
}}
cleanup {{
  task C_MUST_CLEAN on 1号无人艇 {{
    exec /测试站组件/网络链路控制/清除全部故障
  }}
}}
""".strip()
    try:
        _, start_2b = cli.post("/api/runs/start", {"dsl_text": tw_fail_dsl})
        assert start_2b["ok"] is True
        snap_2b = wait_run_finish(cli, start_2b["run_id"])
    finally:
        slow_stop.set()
        slow_srv.close()
        slow_th.join(timeout=2.0)
    det_2b = cli.get(f"/api/runs/detail?run_id={start_2b['run_id']}")
    run_2b = det_2b["run"]
    print(
        f"  -> 运行结论: verdict={run_2b['verdict']} | category={run_2b['verdict_category']} "
        f"| code={run_2b['verdict_code']} | summary={run_2b['summary']}"
    )
    assert run_2b["verdict"] == "FAIL"
    assert run_2b["verdict_category"] == "TEST_SYSTEM_EXCEPTION"
    assert run_2b["verdict_code"] == "TIMELINE_CONFLICT"
    assert snap_2b["verdict_category"] == "TEST_SYSTEM_EXCEPTION"
    assert snap_2b["verdict_code"] == "TIMELINE_CONFLICT"

    step_ids_2b = [s["step_id"] for s in det_2b["step_logs"]]
    viol_logs = [s for s in det_2b["step_logs"] if s["step_id"] == "E_VIOLATE"]
    assert len(viol_logs) == 1, f"缺少 E_VIOLATE 时序违约日志: {det_2b['step_logs']}"
    assert viol_logs[0]["action_type"] == "timeline_violation" and viol_logs[0]["ok"] is False
    assert "E_SHOULD_ABORT" not in step_ids_2b, f"时序冲突后未停止下发后续必选写操作! logs={step_ids_2b}"
    assert any(s["step_id"] == "C_MUST_CLEAN" and s["ok"] is True for s in det_2b["step_logs"]), (
        f"时序冲突后未安全执行环境清理阶段! logs={det_2b['step_logs']}"
    )
    print("  -> 已确认记录 timeline_violation、阻断后续写步骤 E_SHOULD_ABORT 并完整执行环境清理 C_MUST_CLEAN")

    print("\n=== [Check 3A] 扩展观察期内晚恢复判定 FAIL_TIMEOUT_LATE (TIMEOUT_LATE_RECOVERY) ===")
    responder_late: Optional[DelayedTcpResponder] = None
    if use_docker_fault:
        late_dsl = """
case "扩展观察期晚恢复判定FAIL_TIMEOUT_LATE验证"
setup {
  task S_CLR on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
    exec /测试站组件/网络链路控制/注入网卡延迟与丢包 with { delay_ms: 5, jitter_ms: 0, loss_pct: 0.0, peer_ip: "172.28.10.254", duration_ms: 1400 }
  }
}
phase "测试执行" {
  assert A_LATE (/1号无人艇/测试站组件/网络链路控制/当前激活故障数 == 0) within 450ms, observe 2400ms
}
cleanup {
  task C_CLR on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
    else:
        late_dsl = """
case "扩展观察期晚恢复判定FAIL_TIMEOUT_LATE验证"
setup {
  task S_CLR on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
phase "测试执行" {
  assert A_LATE (/1号无人艇/被测软件/端口与接口状态/CLI端口可达 == true) within 450ms, observe 2400ms
}
cleanup {
  task C_CLR on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
        responder_late = DelayedTcpResponder(usv1_cli_port, open_after_sec=1.05, hold_open_sec=2.5)
        responder_late.start()

    try:
        _, start_3a = cli.post("/api/runs/start", {"dsl_text": late_dsl})
        assert start_3a["ok"] is True
        wait_run_finish(cli, start_3a["run_id"], timeout_sec=15.0)
    finally:
        if responder_late is not None:
            responder_late.stop()

    det_3a = cli.get(f"/api/runs/detail?run_id={start_3a['run_id']}")
    run_3a = det_3a["run"]
    ares_3a = det_3a["assertion_results"][0]
    print(f"  -> 断言详情: passed={ares_3a['passed']}, late_recovered={ares_3a['late_recovered']}, outcome={ares_3a['outcome']}")
    print(f"     detail={ares_3a['detail']}")
    print(f"  -> 运行结论: verdict={run_3a['verdict']}, category={run_3a['verdict_category']}, code={run_3a['verdict_code']}")
    assert ares_3a["passed"] is False
    assert ares_3a["late_recovered"] is True
    assert ares_3a["outcome"] == "FAIL_TIMEOUT_LATE"
    assert "业务超时后晚恢复" in ares_3a["detail"]
    assert run_3a["verdict"] == "FAIL"
    assert run_3a["verdict_category"] == "SUT_VERDICT"
    assert run_3a["verdict_code"] == "FAIL_TIMEOUT_LATE"

    print("\n=== [Check 3B] 扩展观察期结束仍未恢复判定 FAIL_FUNCTIONAL (FAIL_UNRECOVERED) ===")
    if use_docker_fault:
        unrec_dsl = """
case "扩展观察期彻底未恢复判定FAIL_FUNCTIONAL验证"
setup {
  task S_CLR on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
    exec /测试站组件/网络链路控制/注入网卡延迟与丢包 with { delay_ms: 5, jitter_ms: 0, loss_pct: 0.0, peer_ip: "172.28.10.254", duration_ms: 5000 }
  }
}
phase "测试执行" {
  assert A_UNREC (/1号无人艇/测试站组件/网络链路控制/当前激活故障数 == 0) within 400ms, observe 650ms
}
cleanup {
  task C_CLR on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
    else:
        time.sleep(0.45)  # Ensure previous temporary listener is closed and port refreshes to false
        unrec_dsl = """
case "扩展观察期彻底未恢复判定FAIL_FUNCTIONAL验证"
setup {
  task S_CLR on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
phase "测试执行" {
  assert A_UNREC (/1号无人艇/被测软件/端口与接口状态/CLI端口可达 == true) within 400ms, observe 650ms
}
cleanup {
  task C_CLR on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()

    _, start_3b = cli.post("/api/runs/start", {"dsl_text": unrec_dsl})
    assert start_3b["ok"] is True
    wait_run_finish(cli, start_3b["run_id"], timeout_sec=15.0)
    det_3b = cli.get(f"/api/runs/detail?run_id={start_3b['run_id']}")
    run_3b = det_3b["run"]
    ares_3b = det_3b["assertion_results"][0]
    print(f"  -> 断言详情: passed={ares_3b['passed']}, late_recovered={ares_3b['late_recovered']}, outcome={ares_3b['outcome']}")
    print(f"     detail={ares_3b['detail']}")
    print(f"  -> 运行结论: verdict={run_3b['verdict']}, category={run_3b['verdict_category']}, code={run_3b['verdict_code']}")
    assert ares_3b["passed"] is False
    assert ares_3b["late_recovered"] is False
    assert ares_3b["outcome"] == "FAIL_FUNCTIONAL"
    assert "彻底未恢复" in ares_3b["detail"]
    assert run_3b["verdict"] == "FAIL"
    assert run_3b["verdict_category"] == "SUT_VERDICT"
    assert run_3b["verdict_code"] == "FAIL_FUNCTIONAL"

    print("\n=== [Check 4] EventWatcher 后台状态监听自动触发动作并写入 event_trigger 步骤日志 ===")
    cluster_info = cli.get("/api/cluster")
    parsed_base = urllib.parse.urlparse(cli.base_url)
    ws_host = parsed_base.hostname or "127.0.0.1"
    ws_port = int(cluster_info.get("config", {}).get("center", {}).get("ws_port", 10089))
    if local_cluster is not None:
        ws_port = local_cluster.ws_port
    ws_collector = SimpleWsCollector(ws_host, ws_port)
    ws_connected = ws_collector.start()

    responder_watch: Optional[DelayedTcpResponder] = None
    if use_docker_fault:
        watcher_dsl = """
case "后台事件触发器自动响应验证"
setup {
  task S_PREP on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
phase "测试执行" {
  when W_STATE_CHANGE (/1号无人艇/测试站组件/网络链路控制/当前激活故障数 >= 1), delay 180ms {
    task W_DISPATCH_CMD on 2号无人艇 {
      exec /测试站组件/网络链路控制/清除全部故障
    }
    assert W_CHECK_ASSERT (/1号无人艇/测试站组件/网络链路控制/当前激活故障数 >= 1)
  }
  wait E_IDLE 300ms
  task E_MAKE_EVENT on 1号无人艇 {
    exec /测试站组件/网络链路控制/注入网卡延迟与丢包 with { delay_ms: 5, jitter_ms: 0, loss_pct: 0.0, peer_ip: "172.28.10.254", duration_ms: 2500 }
  }
  wait E_HOLD_STAGE 900ms
}
cleanup {
  task C_CLEAN on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
    else:
        watcher_dsl = """
case "后台事件触发器自动响应验证"
setup {
  task S_PREP on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
phase "测试执行" {
  when W_STATE_CHANGE (/1号无人艇/被测软件/端口与接口状态/CLI端口可达 == true), delay 180ms {
    task W_DISPATCH_CMD on 2号无人艇 {
      exec /测试站组件/网络链路控制/清除全部故障
    }
    assert W_CHECK_ASSERT (/1号无人艇/被测软件/端口与接口状态/CLI端口可达 == true)
  }
  wait E_HOLD_STAGE 1700ms
}
cleanup {
  task C_CLEAN on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
        responder_watch = DelayedTcpResponder(usv1_cli_port, open_after_sec=0.35, hold_open_sec=2.0)
        responder_watch.start()

    try:
        _, start_4 = cli.post("/api/runs/start", {"dsl_text": watcher_dsl})
        assert start_4["ok"] is True
        wait_run_finish(cli, start_4["run_id"], timeout_sec=15.0)
        time.sleep(0.1)
    finally:
        ws_collector.stop()
        if responder_watch is not None:
            responder_watch.stop()

    if ws_connected:
        ws_trig_evts = [
            e for e in ws_collector.events
            if e.get("event") == "event_triggered"
            and e.get("data", {}).get("run_id") == start_4["run_id"]
            and e.get("data", {}).get("watcher_id") == "W_STATE_CHANGE"
        ]
        print(f"  -> WebSocket 捕获 event_triggered 推送数: {len(ws_trig_evts)}")
        assert len(ws_trig_evts) == 1, f"期望收到 1 条 WebSocket event_triggered 广播，实测={ws_collector.events}"

    det_4 = cli.get(f"/api/runs/detail?run_id={start_4['run_id']}")
    run_4 = det_4["run"]
    assert run_4["verdict"] == "PASS"
    assert run_4["verdict_category"] == "SUT_VERDICT"
    assert run_4["verdict_code"] == "PASS_ON_TIME"

    trig_logs = [s for s in det_4["step_logs"] if s["step_id"] == "W_STATE_CHANGE"]
    act_logs = [s for s in det_4["step_logs"] if s["step_id"] == "W_DISPATCH_CMD"]
    print(f"  -> 事件触发记录: {json.dumps(trig_logs, ensure_ascii=False)}")
    print(f"  -> 触发派发动作记录: {json.dumps(act_logs, ensure_ascii=False)}")
    assert len(trig_logs) == 1, f"期望 W_STATE_CHANGE 精确触发 1 次 (max_triggers=1)，实测={trig_logs}"
    assert trig_logs[0]["action_type"] == "event_trigger"
    assert trig_logs[0]["ok"] is True
    assert trig_logs[0]["message"].startswith("事件触发:")
    assert trig_logs[0]["duration_ms"] >= 150.0, f"期望体现 delay_ms=180ms 延迟，实测={trig_logs[0]['duration_ms']}ms"
    assert len(act_logs) == 1 and act_logs[0]["ok"] is True, "EventWatcher 绑定命令未成功执行"
    assert any(a["assertion_id"] == "W_CHECK_ASSERT" and a["passed"] is True for a in det_4["assertion_results"]), (
        "EventWatcher 绑定断言未成功执行"
    )

    print("\n=== [Check 5] 测试系统侧异常分层结论 (ENV_SETUP_FAILED / USER_CANCELLED / NODE_OFFLINE) 验证 ===")
    # 5A: ENV_SETUP_FAILED
    env_err_dsl = """
case "环境准备失败分层判定验证"
setup {
  assert S_BAD_ENV (/1号无人艇/测试站组件/网络链路控制/当前激活故障数 == 999)
}
phase "测试执行" {
  wait E_SKIP 100ms
}
cleanup {
  task C_CLEAN on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
    _, start_5a = cli.post("/api/runs/start", {"dsl_text": env_err_dsl})
    wait_run_finish(cli, start_5a["run_id"], timeout_sec=10.0)
    run_5a = cli.get(f"/api/runs/detail?run_id={start_5a['run_id']}")["run"]
    print(f"  -> 5A 环境准备失败: verdict={run_5a['verdict']}, category={run_5a['verdict_category']}, code={run_5a['verdict_code']}")
    assert run_5a["verdict"] == "ENV_ERROR"
    assert run_5a["verdict_category"] == "TEST_SYSTEM_EXCEPTION"
    assert run_5a["verdict_code"] == "ENV_SETUP_FAILED"

    # 5B: USER_CANCELLED
    cancel_dsl = """
case "用户手动取消分层判定验证"
phase "测试执行" {
  wait E_LONG_WAIT 5000ms
}
cleanup {
  task C_CLEAN on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
    _, start_5b = cli.post("/api/runs/start", {"dsl_text": cancel_dsl})
    time.sleep(0.3)
    cli.post("/api/runs/cancel", {})
    wait_run_finish(cli, start_5b["run_id"], timeout_sec=10.0)
    run_5b = cli.get(f"/api/runs/detail?run_id={start_5b['run_id']}")["run"]
    print(f"  -> 5B 人工取消运行: verdict={run_5b['verdict']}, category={run_5b['verdict_category']}, code={run_5b['verdict_code']}")
    assert run_5b["verdict"] == "CANCELLED"
    assert run_5b["verdict_category"] == "TEST_SYSTEM_EXCEPTION"
    assert run_5b["verdict_code"] == "USER_CANCELLED"

    # 5C: Pretest offline gate + Mid-run NODE_OFFLINE exception classification
    offline_nodes = [n["name"] for n in st.get("nodes", []) if not n.get("online")]
    if offline_nodes:
        off_target = offline_nodes[0]
        offline_dsl = f"""
case "受控节点离线分层判定验证"
setup {{
  task S_OK on 1号无人艇 {{
    exec /测试站组件/网络链路控制/清除全部故障
  }}
}}
phase "测试执行" {{
  task E_OFF on {off_target} {{
    wait 100ms
  }}
}}
cleanup {{
  task C_CLEAN on 1号无人艇 {{
    exec /测试站组件/网络链路控制/清除全部故障
  }}
}}
""".strip()
        code_pre, start_pre = cli.post("/api/runs/start", {"dsl_text": offline_dsl})
        print(f"  -> 5C-1 开测前必选节点离线准入拦截 ({off_target}): http={code_pre}, ok={start_pre.get('ok')}")
        assert code_pre == 400 and not start_pre.get("ok"), f"开测前离线节点未被拦截: {start_pre}"

    if local_cluster is not None and len(local_cluster.procs) >= 4:
        # Start run while 2号无人艇 is online, then terminate 2号无人艇 during setup wait to trigger mid-run NODE_OFFLINE
        mid_off_dsl = """
case "运行期受控节点掉线分层判定验证"
setup {
  wait S_HOLD 500ms
}
phase "测试执行" {
  task E_OFF on 2号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
cleanup {
  task C_CLEAN on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()
        code_5c, start_5c = cli.post("/api/runs/start", {"dsl_text": mid_off_dsl, "dispatch_mode": "central_rpc"})
        assert code_5c == 200 and start_5c.get("ok"), f"5C-2 启动失败: {start_5c}"
        time.sleep(0.12)
        usv2_proc = local_cluster.procs[-1]
        if usv2_proc.poll() is None:
            usv2_proc.terminate()
            usv2_proc.wait(timeout=3.0)
        wait_run_finish(cli, start_5c["run_id"], timeout_sec=10.0)
        run_5c = cli.get(f"/api/runs/detail?run_id={start_5c['run_id']}")["run"]
        print(f"  -> 5C-2 运行期节点掉线 (2号无人艇): verdict={run_5c['verdict']}, category={run_5c['verdict_category']}, code={run_5c['verdict_code']}")
        assert run_5c["verdict"] == "FAIL"
        assert run_5c["verdict_category"] == "TEST_SYSTEM_EXCEPTION"
        assert run_5c["verdict_code"] == "NODE_OFFLINE"

    if local_cluster is not None:
        verify_skewed_node_clock_compensation(cli, local_cluster.tcp_port)

    # Verify /api/runs list endpoint also returns verdict_category & verdict_code
    runs_list = cli.get("/api/runs?limit=10")["runs"]
    assert len(runs_list) >= 5
    for r in runs_list[:5]:
        assert "verdict_category" in r and "verdict_code" in r, f"/api/runs 列表项缺少分层结论字段: {r}"

    print("\nALL STAGE 3 TIMELINE, EVENT WATCHER, LAYERED VERDICT & CLOCK OFFSET CHECKS PASSED!")


def main() -> int:
    parser = argparse.ArgumentParser(description="阶段三时间约束、后台事件触发器与分层结果判定自动化验收脚本")
    parser.add_argument("--base-url", default="http://127.0.0.1:10088", help="test_center HTTP 服务地址")
    parser.add_argument(
        "--spawn-local",
        action="store_true",
        help="在独立临时端口 (默认 21087/21088/21089) 自动拉起本地隔离集群执行自测并退出清理",
    )
    parser.add_argument("--local-tcp-port", type=int, default=21087, help="--spawn-local 模式下的 TCP 管理端口")
    parser.add_argument("--local-http-port", type=int, default=21088, help="--spawn-local 模式下的 HTTP 端口")
    parser.add_argument("--local-ws-port", type=int, default=21089, help="--spawn-local 模式下的 WebSocket 端口")
    args = parser.parse_args()

    repo_root = pathlib.Path(__file__).resolve().parent.parent
    if args.spawn_local:
        cluster = LocalIsolatedCluster(
            repo_root=repo_root,
            tcp_port=args.local_tcp_port,
            http_port=args.local_http_port,
            ws_port=args.local_ws_port,
        )
        cluster.start()
        try:
            cli = HttpClient(f"http://127.0.0.1:{args.local_http_port}")
            run_all_verifications(cli, local_cluster=cluster)
        finally:
            cluster.stop()
        return 0

    cli = HttpClient(args.base_url)
    run_all_verifications(cli, local_cluster=None)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
