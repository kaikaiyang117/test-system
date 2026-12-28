#!/usr/bin/env python3
"""
阶段一自动化验收门禁脚本 (scripts/verify_temporal_iter1_stn_predispatch.py)：
在独立临时目录 (tempfile.mkdtemp) 与空闲高位端口上拉起隔离的 1+4 测试集群
（主机A..主机D，独立节点锁文件与 slug: iter1-alpha..iter1-delta，绝不干扰主集群），
对 backend/build/ 下的 test_center、test_node 与 libsim_replay_ext.so 执行四项硬门禁核验：

  [1/4] STN 静态负权环检出与溯源验证：
        覆盖 4 类典型时间约束矛盾样本（① 串联等待超两端窗口上界、② 订阅就绪提前量前后倒置、
        ③ 并行块同步偏差与分支窗口互斥、④ 阶段总预算上限被串联等待突破）+ 1 个不可控业务断言
        限时与长观测覆盖并存的合法超时边界样本（零误报冲突）+ 在线子图可选扰动对裁剪预览校验。
  [2/4] 数据表常态摘要 (summary_only) vs 观测窗口游标增量推表流量与零丢行验证：
        驱动 mock simulator 持续高频产出多平台真值态势表（19 行/帧）与事件表快照，实测对比
        full 与 summary_only 模式下 3 轮集群心跳字节数（断言 summary_only < 0.5 * full），
        校验按需单表拉取 GET /api/tree/table 返回完整行，并在 summary_only 模式下运行带
        提前量 300ms / 覆盖 1500ms 的表窗口订阅，直接核查 SQLite table_window_rows 游标严格连续无丢行。
  [3/4] 管理网 20ms~120ms 下行延迟抖动下 predispatch vs central_rpc 四节点同刻触发同步偏差对比验证：
        注入 20ms~120ms 随机下行管理抖动，验证节点列表参数展开 [${PROBE_GROUP}] 与 同步偏差 200ms，
        分别执行 4 轮 predispatch 与 4 轮 central_rpc 四节点并行触发，断言 predispatch 四机启动极差
        max spread < 20ms 且显著低于 central_rpc 平均极差，测试后恢复抖动为 0。
  [4/4] 非对称会话租约 (10s < 15s) 本地先行冻结未触发写入分片 & 已生效限时故障单调时钟准点回滚验证：
        预分发 t=+100ms 限时进程暂停故障 (duration_ms=3500) 与 t=+11800ms 远期命令分片 W_LATE，
        在 F_TIMED 生效暂停业务进程后立刻终止 test_center 切断管理连接：
        a) 在 Center 离线期间 (t≈+5.5s) 核验业务进程已由单调时钟 FaultRecoveryTimer 自主恢复运行 (S/R)；
        b) 越过 10s 本地租约与 11.8s 目标时刻后 (t≈+12.8s) 核验金丝雀端口零连接、重启 Center 重连后
           主机A /root/主机A/测试站组件/指令执行记录/预分发冻结分片数 >= 1 且历史调用无 W_LATE 执行记录。
"""
from __future__ import annotations

import json
import pathlib
import shutil
import socket
import sqlite3
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from typing import Any, Dict, Iterable, List, Optional, Sequence, Tuple


REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent


def pick_unique_free_ports(count: int) -> List[int]:
    socks: List[socket.socket] = []
    ports: List[int] = []
    try:
        for _ in range(count):
            s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            s.bind(("127.0.0.1", 0))
            socks.append(s)
            ports.append(int(s.getsockname()[1]))
    finally:
        for s in socks:
            s.close()
    assert len(set(ports)) == count, f"分配空闲端口出现重复: {ports}"
    return ports


def http_get(base_url: str, path: str, timeout: float = 10.0) -> Dict[str, Any]:
    req = urllib.request.Request(
        base_url + path,
        headers={"Connection": "close"},
        method="GET",
    )
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return json.loads(resp.read().decode("utf-8"))


def http_post(
    base_url: str,
    path: str,
    payload: Dict[str, Any],
    timeout: float = 20.0,
    allow_http_error: bool = False,
) -> Dict[str, Any]:
    data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    req = urllib.request.Request(
        base_url + path,
        data=data,
        headers={"Content-Type": "application/json", "Connection": "close"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            out = json.loads(resp.read().decode("utf-8"))
            if isinstance(out, dict):
                out.setdefault("_http_status", resp.status)
            return out
    except urllib.error.HTTPError as err:
        body = err.read().decode("utf-8", errors="replace")
        if allow_http_error:
            try:
                parsed = json.loads(body)
                if isinstance(parsed, dict):
                    parsed["_http_status"] = err.code
                    return parsed
            except Exception:
                pass
            return {"ok": False, "_http_status": err.code, "raw_error": body}
        raise RuntimeError(f"HTTP {err.code} on {path}: {body}") from err


def find_tree_node(root: Dict[str, Any], target_path: str) -> Optional[Dict[str, Any]]:
    if not isinstance(root, dict):
        return None
    if root.get("path") == target_path:
        return root
    for ch in root.get("children", []) or []:
        hit = find_tree_node(ch, target_path)
        if hit is not None:
            return hit
    return None


def wait_center_health(base_url: str, timeout_s: float = 8.0) -> None:
    deadline = time.monotonic() + timeout_s
    last_err: Optional[Exception] = None
    while time.monotonic() < deadline:
        try:
            if http_get(base_url, "/api/health", timeout=1.5).get("ok"):
                return
        except Exception as ex:
            last_err = ex
        time.sleep(0.12)
    raise RuntimeError(f"临时 test_center 启动超时 ({base_url}): {last_err}")


def wait_nodes_online(base_url: str, expected_count: int = 4, timeout_s: float = 12.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last_st: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        try:
            last_st = http_get(base_url, "/api/status", timeout=2.0)
            if last_st.get("online_count") == expected_count:
                return last_st
        except Exception:
            pass
        time.sleep(0.15)
    raise RuntimeError(f"等待 {expected_count} 个节点上线超时: {last_st}")


def wait_run_finish(base_url: str, run_id: str, timeout_s: float = 30.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last_snap: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        time.sleep(0.15)
        last_snap = http_get(base_url, "/api/runs/active")["active_run"]
        if not last_snap.get("running", False) and last_snap.get("run_id") == run_id:
            return last_snap
    raise AssertionError(f"测试运行 {run_id} 超时未结束; last_snap={last_snap}")


def read_proc_state(pid: int) -> Tuple[str, str]:
    status_file = pathlib.Path(f"/proc/{pid}/status")
    assert status_file.is_file(), f"进程 PID={pid} 不存在 (/proc/{pid}/status 缺失)"
    for line in status_file.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("State:"):
            raw = line.split(":", 1)[1].strip()
            code = raw[0] if raw else ""
            return code, raw
    raise AssertionError(f"无法从 /proc/{pid}/status 解析 State 字段")


def start_canary_listener() -> Tuple[socket.socket, int, List[int], threading.Event, threading.Thread]:
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", 0))
    srv.listen(16)
    srv.settimeout(0.15)
    port = int(srv.getsockname()[1])
    hits = [0]
    stop_ev = threading.Event()

    def _accept_loop() -> None:
        while not stop_ev.is_set():
            try:
                conn, _ = srv.accept()
                hits[0] += 1
                conn.close()
            except socket.timeout:
                continue
            except OSError:
                break

    th = threading.Thread(target=_accept_loop, daemon=True)
    th.start()
    return srv, port, hits, stop_ev, th


def write_worker_script(path: pathlib.Path) -> None:
    path.write_text(
        """
import os
import signal
import socket
import sys
import threading
import time

port = int(sys.argv[1])
pid_file = sys.argv[2]

with open(pid_file, "w", encoding="utf-8") as f:
    f.write(str(os.getpid()))

stop_flag = False
def on_sig(_sig, _frm):
    global stop_flag
    stop_flag = True

signal.signal(signal.SIGTERM, on_sig)
signal.signal(signal.SIGINT, on_sig)

srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("127.0.0.1", port))
srv.listen(32)
srv.settimeout(0.2)

def accept_loop():
    while not stop_flag:
        try:
            conn, _ = srv.accept()
            conn.close()
        except socket.timeout:
            continue
        except OSError:
            break

t = threading.Thread(target=accept_loop, daemon=True)
t.start()

while not stop_flag:
    time.sleep(0.1)

srv.close()
""".lstrip(),
        encoding="utf-8",
    )


def write_mock_simulator_pkg(sim_root: pathlib.Path, platform_count: int = 18) -> None:
    pkg_dir = sim_root / "simulator"
    pkg_dir.mkdir(parents=True, exist_ok=True)
    (pkg_dir / "__init__.py").write_text("", encoding="utf-8")
    (pkg_dir / "__main__.py").write_text(
        f"""
import json
import signal
import sys
import time

running = True
def on_sig(_s, _f):
    global running
    running = False

signal.signal(signal.SIGTERM, on_sig)
signal.signal(signal.SIGINT, on_sig)

t0 = time.monotonic()

# Pre-populate 150 rich event rows so full-tree heartbeats carry realistic multi-table payload
for ev_idx in range(1, 151):
    ev_env = {{
        "schema_version": "0.1",
        "run_id": "iter1-sim-stream",
        "sim_time_ms": ev_idx * 10,
        "source_id": f"协同节点_{{(ev_idx % {platform_count}) + 1:02d}}",
        "message_type": "sim.event",
        "sequence": ev_idx,
        "payload": {{
            "event_id": f"EV_INIT_{{ev_idx:04d}}",
            "event_type": "TELEMETRY_SYNC",
            "label": f"分布式节点历史态势基线同步记录 #{{ev_idx:04d}}（用于常态摘要与全量心跳载荷带宽对比校验）",
        }},
    }}
    sys.stdout.write(json.dumps(ev_env, ensure_ascii=False) + "\\n")
sys.stdout.flush()

seq = 0
while running:
    seq += 1
    elapsed_s = round(time.monotonic() - t0, 3)
    platforms = {{}}
    for idx in range(1, {platform_count} + 1):
        pid = f"协同节点_{{idx:02d}}"
        platforms[pid] = {{
            "platform_id": pid,
            "role": "协同探测节点" if idx % 2 == 1 else "协同执行节点",
            "position_enu_m": [
                round(100.0 + idx * 12.5 + seq * 0.6, 2),
                round(200.0 + idx * 8.0 + seq * 0.4, 2),
                0.0,
            ],
            "speed_mps": round(4.5 + (idx % 5) * 0.6, 2),
            "heading_deg": round((idx * 18.0 + seq * 2.0) % 360.0, 1),
            "platform_status": "normal",
        }}

    snap = {{
        "schema_version": "0.1",
        "run_id": "iter1-sim-stream",
        "sim_time_ms": int(elapsed_s * 1000),
        "message_type": "sim.snapshot",
        "sequence": seq,
        "payload": {{
            "sim_time_s": elapsed_s,
            "phase": {{"phase_id": "ACTIVE_TRACK", "name": "多节点协同观测阶段"}},
            "clock": {{"paused": False}},
            "truth_target": {{
                "target_id": "探测目标X",
                "position_enu_m": [round(50.0 + seq * 0.8, 2), round(80.0 + seq * 0.5, 2), 0.0],
                "speed_mps": 7.2,
                "heading_deg": 42.0,
                "status": "active",
            }},
            "platforms": platforms,
        }},
    }}
    sys.stdout.write(json.dumps(snap, ensure_ascii=False) + "\\n")
    sys.stdout.flush()
    # 180ms period (> 3x 50ms subscriber polling interval) guarantees every snapshot is captured without overwrite gap
    time.sleep(0.18)
""".lstrip(),
        encoding="utf-8",
    )


def collect_diag_tokens(diagnostics: Sequence[Dict[str, Any]]) -> Tuple[List[Dict[str, Any]], str, set[str]]:
    err_diags = [d for d in diagnostics if d.get("severity") == "error"]
    messages: List[str] = []
    id_tokens: set[str] = set()
    for d in err_diags:
        msg = str(d.get("message", ""))
        messages.append(msg)
        for cid in d.get("conflict_ids", []) or []:
            s = str(cid)
            id_tokens.add(s)
            for suf in (".start", ".end", ".ready", ".stop"):
                if s.endswith(suf):
                    id_tokens.add(s[: -len(suf)])
        for sid in d.get("steps", []) or []:
            id_tokens.add(str(sid))
    combined_msg = " | ".join(messages)
    return err_diags, combined_msg, id_tokens


def verify_stn_conflict_case(
    base_url: str,
    label: str,
    dsl_text: str,
    expected_ids: Iterable[str],
) -> None:
    parse_res = http_post(base_url, "/api/compiler/parse", {"dsl_text": dsl_text})
    preview_res = http_post(base_url, "/api/compiler/plan-preview", {"dsl_text": dsl_text})

    assert parse_res.get("ok") is False, f"[{label}] /api/compiler/parse 应检出负权环冲突失败，实测: {parse_res}"
    assert preview_res.get("ok") is False, f"[{label}] /api/compiler/plan-preview 应检出负权环冲突失败，实测: {preview_res}"

    for ep_name, res in (("parse", parse_res), ("plan-preview", preview_res)):
        err_diags, combined_msg, id_tokens = collect_diag_tokens(res.get("diagnostics", []))
        assert len(err_diags) >= 1, f"[{label}] ({ep_name}) 缺少 error 级诊断信息: {res}"
        for eid in expected_ids:
            found = (eid in id_tokens) or (eid in combined_msg)
            assert found, (
                f"[{label}] ({ep_name}) 冲突溯源未包含参与事件 ID '{eid}'; "
                f"conflict_ids={sorted(id_tokens)}, messages={combined_msg}"
            )

    start_res = http_post(
        base_url,
        "/api/runs/start",
        {"dsl_text": dsl_text, "dispatch_mode": "predispatch"},
        allow_http_error=True,
    )
    assert start_res.get("ok") is False, f"[{label}] 存在 STN 负权环的脚本严禁启动执行: {start_res}"
    err_diags, combined_msg, id_tokens = collect_diag_tokens(start_res.get("diagnostics", []))
    print(f"  [OK] {label} -> 冲突准确拦截，溯源标识={sorted(id_tokens) or '见诊断文本'} | {combined_msg}")


def measure_heartbeat_traffic(
    base_url: str,
    mode: str,
    target_frames: int = 12,
    settle_s: float = 1.25,
    timeout_s: float = 8.0,
) -> Dict[str, Any]:
    # Switch mode first and wait > 2 heartbeat intervals (2 * 500ms) so all 4 nodes receive HEARTBEAT_ACK
    sw1 = http_post(base_url, "/api/admin/heartbeat-mode", {"mode": mode, "reset_stats": False})
    assert sw1.get("ok") is True, f"切换 heartbeat-mode={mode} 失败: {sw1}"
    time.sleep(settle_s)

    # Reset counters after all 4 nodes have transitioned to target heartbeat mode
    sw2 = http_post(base_url, "/api/admin/heartbeat-mode", {"mode": mode, "reset_stats": True})
    assert sw2.get("ok") is True, f"重置 traffic-stats ({mode}) 失败: {sw2}"

    deadline = time.monotonic() + timeout_s
    last_stats: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        time.sleep(0.15)
        last_stats = http_get(base_url, "/api/admin/traffic-stats")
        assert last_stats.get("ok") is True, f"读取 traffic-stats 失败: {last_stats}"
        if int(last_stats.get("heartbeat_frames", 0)) >= target_frames:
            frames = int(last_stats["heartbeat_frames"])
            raw_bytes = int(last_stats["heartbeat_bytes"])
            avg_per_frame = raw_bytes / float(frames)
            normalized_bytes = avg_per_frame * float(target_frames)
            return {
                "mode": last_stats.get("heartbeat_tree_mode", mode),
                "frames": frames,
                "raw_bytes": raw_bytes,
                "avg_bytes_per_frame": avg_per_frame,
                "normalized_3hb_bytes": normalized_bytes,
                "raw": last_stats,
            }
    raise AssertionError(f"等待 {mode} 模式累积 {target_frames} 帧心跳超时: {last_stats}")


def extract_parallel_branch_starts(
    detail: Dict[str, Any],
    expected_nodes: Sequence[str],
    require_predispatch_fields: bool = False,
) -> Tuple[Dict[str, int], int]:
    step_logs = [
        s
        for s in detail.get("step_logs", [])
        if s.get("stage") == "测试执行" and s.get("node_name") in expected_nodes
    ]
    ts_by_node: Dict[str, int] = {}
    for s in step_logs:
        assert s.get("ok") is True, f"并行分支执行失败: {s}"
        out_raw = s.get("output_json") or "{}"
        try:
            out_obj = json.loads(out_raw) if isinstance(out_raw, str) else out_raw
        except Exception:
            out_obj = {}
        if not isinstance(out_obj, dict):
            out_obj = {}
        if require_predispatch_fields:
            assert "source_start_epoch_ms" in out_obj, f"预分发步骤缺少 source_start_epoch_ms: {s}"
        src_ts = out_obj.get("source_start_epoch_ms", s.get("start_epoch_ms"))
        assert isinstance(src_ts, (int, float)) and int(src_ts) > 0, f"无效的步骤启动时间戳: {s}"
        ts_by_node[str(s["node_name"])] = int(src_ts)

    assert set(ts_by_node.keys()) == set(expected_nodes), (
        f"并行分支覆盖节点不完整: expected={list(expected_nodes)}, got={ts_by_node}, logs={step_logs}"
    )
    vals = list(ts_by_node.values())
    return ts_by_node, max(vals) - min(vals)


def dump_logs_on_failure(tmpdir: pathlib.Path) -> None:
    print("\n--- [诊断日志摘录] ---", file=sys.stderr)
    for log_file in sorted(tmpdir.glob("*.log")):
        try:
            lines = log_file.read_text(encoding="utf-8", errors="replace").splitlines()
            tail = "\n".join(lines[-25:])
            print(f"[{log_file.name}]\n{tail}\n", file=sys.stderr)
        except Exception:
            pass


def main() -> int:
    build_dir = REPO_ROOT / "backend" / "build"
    center_bin = build_dir / "test_center"
    node_bin = build_dir / "test_node"
    sim_plugin = build_dir / "libsim_replay_ext.so"
    assert center_bin.is_file() and node_bin.is_file(), f"缺少编译产物: {center_bin} / {node_bin}"
    assert sim_plugin.is_file(), f"缺少仿真扩展动态库: {sim_plugin}"

    ports = pick_unique_free_ports(9)
    tcp_port, http_port, ws_port = ports[0], ports[1], ports[2]
    svc_ports = ports[3:7]
    http_port_restarted, ws_port_restarted = ports[7], ports[8]
    base_url = f"http://127.0.0.1:{http_port}"

    tmpdir = pathlib.Path(tempfile.mkdtemp(prefix="iter1_stn_predispatch_", dir="/tmp"))
    worker_procs: List[subprocess.Popen] = []
    node_procs: List[subprocess.Popen] = []
    center_proc: Optional[subprocess.Popen] = None
    log_handles: List[Any] = []
    canary_srv: Optional[socket.socket] = None
    canary_stop_ev: Optional[threading.Event] = None
    failed = False

    try:
        worker_script = tmpdir / "mock_agent_worker.py"
        write_worker_script(worker_script)
        sim_root = tmpdir / "mock_sim_repo"
        platform_count = 18  # 1 truth_target + 18 platforms = 19 rows in 真值态势表
        expected_truth_rows = platform_count + 1
        write_mock_simulator_pkg(sim_root, platform_count=platform_count)

        node_specs = [
            ("主机A", "iter1-alpha", "SIM", "协同主控与真值源", "#2563EB", svc_ports[0]),
            ("主机B", "iter1-bravo", "RPI", "协同执行节点B", "#0D9488", svc_ports[1]),
            ("主机C", "iter1-charlie", "RPI", "协同执行节点C", "#7C3AED", svc_ports[2]),
            ("主机D", "iter1-delta", "RPI", "协同执行节点D", "#D97706", svc_ports[3]),
        ]
        node_names = [spec[0] for spec in node_specs]
        worker_pids: Dict[str, int] = {}

        for name, slug, _ntype, _cat, _color, svc_port in node_specs:
            pid_file = tmpdir / f"{slug}.pid"
            wp = subprocess.Popen(
                [sys.executable, str(worker_script), str(svc_port), str(pid_file)],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            worker_procs.append(wp)

        for name, slug, *_rest in node_specs:
            pf = tmpdir / f"{slug}.pid"
            deadline = time.monotonic() + 5.0
            while time.monotonic() < deadline:
                if pf.exists() and pf.read_text(encoding="utf-8").strip().isdigit():
                    worker_pids[name] = int(pf.read_text(encoding="utf-8").strip())
                    break
                time.sleep(0.04)
            assert name in worker_pids, f"模拟业务进程 {name} 未生成有效 PID 文件"

        cluster_cfg: Dict[str, Any] = {
            "version": "2.1.0",
            "description": "Stage 1 STN规划、表摘要增量推表、预分发同刻触发与非对称租约隔离验收集群",
            "center": {
                "host": "127.0.0.1",
                "http_port": http_port,
                "ws_port": ws_port,
                "tcp_mgmt_port": tcp_port,
            },
            "assembly_presets": [],
            "fault_clear_action": {
                "relative_command_path": "测试站组件/网络链路控制/清除全部故障",
            },
            "metric_rules": [],
            "nodes": [],
        }

        node_cfg_paths: List[pathlib.Path] = []
        for idx, (name, slug, ntype, cat_lbl, color, svc_port) in enumerate(node_specs):
            ncfg: Dict[str, Any] = {
                "name": name,
                "slug": slug,
                "lock_file": str(tmpdir / f"thesis_test_node_{slug}.lock"),
                "ip": "127.0.0.1",
                "host_ip": "127.0.0.1",
                "type": ntype,
                "category_label": cat_lbl,
                "lane_color": color,
                "role": f"{cat_lbl} ({slug})",
                "runtime": {
                    "mode": "process",
                    "pid_file": str(tmpdir / f"{slug}.pid"),
                    "process_match": f"mock_agent_worker.py {svc_port}",
                },
                "monitored_ports": [
                    {
                        "label": "探测服务端口",
                        "attr": "服务端口可达",
                        "host": "127.0.0.1",
                        "port": svc_port,
                    }
                ],
                "center_host": "127.0.0.1",
                "center_tcp_port": tcp_port,
                "heartbeat_interval_ms": 500,
                "lease_freeze_ms": 10000,
                "plugin_so": "",
            }
            if idx == 0:
                # Mount libsim_replay_ext.so on 主机A alongside native process/port/fault drivers
                ncfg["simulator_root"] = str(sim_root)
                ncfg["simulator_args"] = ["-m", "simulator", "--ipc"]
                ncfg["truth_target_default_id"] = "探测目标X"
                ncfg["truth_target_attributes"] = [
                    {"attr_name": "目标东向真值m", "field": "east_m", "data_type": "Double", "default_value": 0.0},
                    {"attr_name": "目标北向真值m", "field": "north_m", "data_type": "Double", "default_value": 0.0},
                    {"attr_name": "目标速度mps", "field": "speed_mps", "data_type": "Double", "default_value": 0.0},
                ]
                ncfg["plugin_dir"] = str(build_dir)
                ncfg["plugin_so"] = "libsim_replay_ext.so"

            cluster_cfg["nodes"].append(ncfg)
            np_path = tmpdir / f"node_{slug}.json"
            np_path.write_text(json.dumps(ncfg, ensure_ascii=False, indent=2), encoding="utf-8")
            node_cfg_paths.append(np_path)

        cluster_cfg_path = tmpdir / "cluster_nodes.json"
        cluster_cfg_path.write_text(json.dumps(cluster_cfg, ensure_ascii=False, indent=2), encoding="utf-8")

        tc_dir = tmpdir / "testcases"
        tc_dir.mkdir(parents=True, exist_ok=True)
        sqlite_db_path = tmpdir / "iter1.db"
        center_cfg_path = tmpdir / "center.json"

        def write_center_cfg(cur_http_port: int, cur_ws_port: int) -> None:
            cluster_cfg["center"]["http_port"] = cur_http_port
            cluster_cfg["center"]["ws_port"] = cur_ws_port
            cluster_cfg_path.write_text(json.dumps(cluster_cfg, ensure_ascii=False, indent=2), encoding="utf-8")
            center_cfg_path.write_text(
                json.dumps(
                    {
                        "center_host": "127.0.0.1",
                        "http_port": cur_http_port,
                        "ws_port": cur_ws_port,
                        "tcp_mgmt_port": tcp_port,
                        "cluster_config_path": str(cluster_cfg_path),
                        "testcase_dir": str(tc_dir),
                        "sqlite_db_path": str(sqlite_db_path),
                        "heartbeat_timeout_ms": 15000,
                        "heartbeat_tree_mode": "summary_only",
                    },
                    ensure_ascii=False,
                    indent=2,
                ),
                encoding="utf-8",
            )

        write_center_cfg(http_port, ws_port)

        clog = open(tmpdir / "center.log", "w", encoding="utf-8")
        log_handles.append(clog)
        center_proc = subprocess.Popen(
            [str(center_bin), "--config", str(center_cfg_path)],
            stdout=clog,
            stderr=subprocess.STDOUT,
        )
        wait_center_health(base_url)

        for (_, slug, *_rest), np_path in zip(node_specs, node_cfg_paths):
            nlog = open(tmpdir / f"node_{slug}.log", "w", encoding="utf-8")
            log_handles.append(nlog)
            np = subprocess.Popen(
                [str(node_bin), "--config", str(np_path)],
                stdout=nlog,
                stderr=subprocess.STDOUT,
            )
            node_procs.append(np)

        wait_nodes_online(base_url, expected_count=4)
        print(
            f"[环境就绪] 临时 1+4 隔离集群已上线 (HTTP={http_port}, TCP={tcp_port}, "
            f"DB={sqlite_db_path.name}, WorkerA_PID={worker_pids['主机A']})"
        )

        # =====================================================================
        # [1/4] STN 静态负权环检出与溯源验证
        # =====================================================================
        print("\n=== [1/4] STN 静态负权环检出与溯源验证 ===")
        port_a, port_b = svc_ports[0], svc_ports[1]

        # ① 串联等待之和 (600ms + 600ms = 1200ms) 超出两端总窗口上界 ([0ms, 1000ms] 相对 S_ANCHOR)
        conflict_dsl_1 = f"""
case "STN矛盾样本1_串联等待超窗口上界"
phase "测试执行" {{
  task S_ANCHOR on 主机A {{
    exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {port_a}, timeout_ms: 200 }}
  }}
  wait W_SERIAL_1 600ms
  wait W_SERIAL_2 600ms
  task S_DEADLINE on 主机A window [0ms, 1000ms] after S_ANCHOR {{
    exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {port_a}, timeout_ms: 200 }}
  }}
}}
""".strip()
        verify_stn_conflict_case(
            base_url,
            "样本① 串联等待(1200ms)超两端窗口上界(1000ms)",
            conflict_dsl_1,
            expected_ids=("S_ANCHOR", "S_DEADLINE"),
        )

        # ② 订阅提前量前后倒置：激励 E1 <= 2000ms，提前量 800ms，但订阅 SUB1 就绪窗口下界 >= 1500ms (-300ms 负环)
        conflict_dsl_2 = f"""
case "STN矛盾样本2_订阅就绪提前量倒置"
phase "测试执行" {{
  subscribe SUB1 from /主机A/测试站组件/客观真值态势/真值态势表 window [1500ms, 2500ms], start 800ms before E1, duration 2000ms
  task E1 on 主机A window [0ms, 2000ms] {{
    exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {port_a}, timeout_ms: 200 }}
  }}
}}
""".strip()
        verify_stn_conflict_case(
            base_url,
            "样本② 订阅就绪下界(1500ms)+提前量(800ms)与激励上界(2000ms)倒置",
            conflict_dsl_2,
            expected_ids=("SUB1", "E1"),
        )

        # ③ 并行块同步偏差 200ms 与分支时间窗口 [100ms, 200ms] vs [500ms, 600ms] 互斥 (-100ms 负环)
        conflict_dsl_3 = f"""
case "STN矛盾样本3_并行分支窗口超同步偏差"
phase "测试执行" {{
  parallel P1 "双机同步触发冲突" sync <= 200ms {{
    task B1 on 主机A window [100ms, 200ms] {{
      exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {port_a}, timeout_ms: 200 }}
    }}
    task B2 on 主机B window [500ms, 600ms] {{
      exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {port_b}, timeout_ms: 200 }}
    }}
  }}
}}
""".strip()
        verify_stn_conflict_case(
            base_url,
            "样本③ 并行块同步偏差(200ms)与分支窗口([100,200] vs [500,600])互斥",
            conflict_dsl_3,
            expected_ids=("B1", "B2"),
        )

        # ④ 阶段预算 上限 1000ms 被 1500ms (800ms + 700ms) 串联等待突破 (-500ms 负环)
        conflict_dsl_4 = """
case "STN矛盾样本4_阶段总预算上限超限"
phase "测试执行" budget 1000ms {
  wait W_BUDGET_1 800ms
  wait W_BUDGET_2 700ms
}
""".strip()
        verify_stn_conflict_case(
            base_url,
            "样本④ 阶段上限(1000ms)被串联等待(1500ms)突破",
            conflict_dsl_4,
            expected_ids=("W_BUDGET_1", "W_BUDGET_2"),
        )

        # ⑤ 合法超时边界样本：断言限时 500ms（不可控被测响应时限）+ 订阅覆盖 2000ms -> 必须零误报通过 (ok == True)
        legal_boundary_dsl = f"""
case "STN合法超时边界样本_断言限时500ms与订阅覆盖2000ms"
role PROBE_GROUP = ["主机A", "主机B", "主机C", "主机D"]
phase "测试执行" budget 5000ms {{
  subscribe SUB_LEGAL from /主机A/测试站组件/客观真值态势/真值态势表 start 300ms before E_STIM, duration 2000ms
  task E_STIM on 主机A {{
    exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {port_a}, timeout_ms: 200 }}
  }}
  assert A_BOUND (/主机A/测试站组件/端口与接口状态/服务端口可达 == true) within 500ms
}}
""".strip()
        legal_parse = http_post(base_url, "/api/compiler/parse", {"dsl_text": legal_boundary_dsl})
        legal_preview = http_post(base_url, "/api/compiler/plan-preview", {"dsl_text": legal_boundary_dsl})
        assert legal_parse.get("ok") is True, f"合法超时边界样本 parse 被误判失败: {legal_parse}"
        assert legal_preview.get("ok") is True, f"合法超时边界样本 plan-preview 被误判失败: {legal_preview}"
        assert isinstance(legal_preview.get("stn_plan"), dict) and legal_preview["stn_plan"], (
            f"plan-preview 未产出 stn_plan: {legal_preview}"
        )
        roundtrip_res = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": legal_parse["flow_graph"]})
        assert roundtrip_res.get("ok") is True, f"新语法 FlowGraph -> DSL 逆向转换失败: {roundtrip_res}"
        print("  [OK] 样本⑤ 合法超时边界样本 (断言限时 500ms + 订阅覆盖 2000ms) 编译与无损互转通过 (ok=True)")

        # ⑥ 在线子图 STN 求解与可选可逆扰动配对自动裁剪校验 (POST /api/compiler/plan-preview {"subgraph": ...})
        subgraph_req = {
            "anchored_events": {"F": 300000, "N": 313000},
            "vertices": [
                {"id": "O_s", "optional": False, "pair_id": "", "test_item": "基础接替观测"},
                {"id": "O_e", "optional": False, "pair_id": "", "test_item": "基础接替观测"},
                {"id": "P_s", "optional": True, "pair_id": "NETEM_PAIR_1", "test_item": "复合弱网抗扰"},
                {"id": "P_e", "optional": True, "pair_id": "NETEM_PAIR_1", "test_item": "复合弱网抗扰"},
            ],
            "constraints": [
                {"from": "N", "to": "O_s", "min_ms": 200, "max_ms": 500, "label": "接替采集启动窗"},
                {"from": "O_s", "to": "P_s", "min_ms": 300, "max_ms": None, "label": "抗扰滞后采集下界"},
                {"from": "P_s", "to": "P_e", "min_ms": 4000, "max_ms": 4000, "label": "固定4s扰动时长"},
                {"from": "F", "to": "P_e", "min_ms": None, "max_ms": 16000, "label": "扰动清场上限"},
                {"from": "F", "to": "O_e", "min_ms": 40000, "max_ms": 40000, "label": "接替总观测时长"},
            ],
            "auto_prune_optional_pairs": True,
        }
        subg_res = http_post(base_url, "/api/compiler/plan-preview", {"subgraph": subgraph_req})
        assert subg_res.get("ok") is True and subg_res.get("feasible") is True, (
            f"在线子图可选扰动对自动裁剪求解失败: {subg_res}"
        )
        subg_plan = subg_res.get("stn_plan", {})
        pruned_groups = subg_plan.get("pruned_optional_groups", [])
        assert len(pruned_groups) == 1 and pruned_groups[0].get("pair_id") == "NETEM_PAIR_1", (
            f"预期成对裁剪 NETEM_PAIR_1，实测: {subg_plan}"
        )
        print("  [OK] 样本⑥ 在线子图负环 (-1500ms) 自动成对裁剪可选扰动 NETEM_PAIR_1 并重求解主干成功")

        # =====================================================================
        # [2/4] 数据表常态摘要 (summary_only) vs 观测窗口游标增量推表流量与零丢行验证
        # =====================================================================
        print("\n=== [2/4] 数据表常态摘要 (summary_only) vs 观测窗口游标增量推表流量与零丢行验证 ===")
        truth_table_path = "/root/主机A/测试站组件/客观真值态势/真值态势表"
        start_sim_res = http_post(
            base_url,
            "/api/manual/command",
            {
                "node_name": "主机A",
                "path": "/root/主机A/测试站组件/仿真运行控制/启动仿真进程",
                "args": {"profile": "iter1_stream", "autostart": True},
            },
        )
        assert start_sim_res.get("ok") is True, f"启动主机A mock simulator 失败: {start_sim_res}"

        # Wait until 真值态势表 has all 19 rows populated and verify on-demand GET /api/tree/table
        encoded_node_a = urllib.parse.quote("主机A")
        encoded_truth_path = urllib.parse.quote(truth_table_path)
        table_api_url = f"/api/tree/table?node={encoded_node_a}&path={encoded_truth_path}&limit=100"
        tbl_ready: Dict[str, Any] = {}
        deadline = time.monotonic() + 8.0
        while time.monotonic() < deadline:
            tbl_ready = http_get(base_url, table_api_url)
            if tbl_ready.get("ok") and int(tbl_ready.get("rowCount", 0)) >= expected_truth_rows:
                break
            time.sleep(0.15)
        assert tbl_ready.get("ok") is True and int(tbl_ready.get("rowCount", 0)) == expected_truth_rows, (
            f"真值态势表未就绪或行数不符 (预期 {expected_truth_rows}): {tbl_ready}"
        )
        assert len(tbl_ready.get("rows", [])) == expected_truth_rows, f"GET /api/tree/table 返回行不完整: {tbl_ready}"
        assert int(tbl_ready.get("latestCursor", 0)) >= expected_truth_rows, f"latestCursor 未递增: {tbl_ready}"

        # Measure 3 cluster heartbeat rounds (3 * 4 nodes = 12 heartbeat frames) in full vs summary_only
        full_hb = measure_heartbeat_traffic(base_url, mode="full", target_frames=12)
        summary_hb = measure_heartbeat_traffic(base_url, mode="summary_only", target_frames=12)
        ratio = summary_hb["normalized_3hb_bytes"] / max(1.0, full_hb["normalized_3hb_bytes"])
        print(
            f"  -> 3 轮集群心跳 (12 帧) 流量对比: full={full_hb['normalized_3hb_bytes']:.0f} B "
            f"({full_hb['avg_bytes_per_frame']:.0f} B/帧) vs summary_only={summary_hb['normalized_3hb_bytes']:.0f} B "
            f"({summary_hb['avg_bytes_per_frame']:.0f} B/帧), 比值={ratio:.3f}"
        )
        assert summary_hb["mode"] == "summary_only", f"当前心跳模式应为 summary_only: {summary_hb}"
        assert summary_hb["normalized_3hb_bytes"] < 0.5 * full_hb["normalized_3hb_bytes"], (
            f"summary_only 心跳流量未低于 full 模式的 50%: summary={summary_hb}, full={full_hb}"
        )

        # Verify GET /api/tree/table still fetches complete rows on demand while in summary_only mode
        tbl_on_demand = http_get(base_url, table_api_url)
        assert tbl_on_demand.get("ok") is True, f"summary_only 模式下按需单表查询失败: {tbl_on_demand}"
        assert int(tbl_on_demand.get("rowCount", 0)) == expected_truth_rows
        assert len(tbl_on_demand.get("rows", [])) == expected_truth_rows
        assert int(tbl_on_demand.get("latestCursor", 0)) > int(tbl_ready.get("latestCursor", 0))
        print(
            f"  [OK] summary_only 模式下按需拉表 GET /api/tree/table 返回完整 {len(tbl_on_demand['rows'])} 行 "
            f"(latestCursor={tbl_on_demand['latestCursor']})"
        )

        # Run continuous DataTable window subscription test (提前量 300ms 相对 E1 覆盖 1500ms)
        sub_dsl = f"""
case "观测窗口游标增量推表与零丢行入库验证"
phase "测试执行" {{
  subscribe SUB_TRUTH from /主机A/测试站组件/客观真值态势/真值态势表 period 25ms, start 300ms before E1, duration 1500ms
  task E1 on 主机A {{
    exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {port_a}, timeout_ms: 300 }}
  }}
  wait E_COVER_HOLD 1600ms
}}
cleanup {{
  task C_STOP_SIM on 主机A {{
    exec /测试站组件/仿真运行控制/停止仿真进程
  }}
}}
""".strip()
        sub_start = http_post(
            base_url,
            "/api/runs/start",
            {"dsl_text": sub_dsl, "dispatch_mode": "predispatch"},
        )
        assert sub_start.get("ok") is True, f"启动表窗口订阅运行失败: {sub_start}"
        sub_run_id = sub_start["run_id"]
        wait_run_finish(base_url, sub_run_id, timeout_s=25.0)
        sub_detail = http_get(base_url, f"/api/runs/detail?run_id={urllib.parse.quote(sub_run_id)}")
        assert sub_detail["run"]["verdict"] == "PASS", f"表窗口订阅运行未通过: {sub_detail}"

        tstats_after_sub = http_get(base_url, "/api/admin/traffic-stats")
        assert int(tstats_after_sub.get("table_delta_frames", 0)) >= 1, f"未统计到增量推表帧: {tstats_after_sub}"
        assert int(tstats_after_sub.get("table_delta_bytes", 0)) > 0, f"未统计到增量推表字节: {tstats_after_sub}"

        api_win_res = http_get(
            base_url,
            f"/api/runs/table-window-rows?run_id={urllib.parse.quote(sub_run_id)}&sub_id=SUB_TRUTH",
        )
        assert api_win_res.get("ok") is True, f"GET /api/runs/table-window-rows 失败: {api_win_res}"
        api_win_rows = api_win_res.get("rows", [])
        assert len(api_win_rows) >= expected_truth_rows * 3, (
            f"订阅窗口捕获增量行数过少 (预期 >= {expected_truth_rows * 3}，实测 {len(api_win_rows)})"
        )

        # Direct SQLite inspection on tmpdir / "iter1.db" table_window_rows
        with sqlite3.connect(str(sqlite_db_path)) as conn:
            col_info = conn.execute("PRAGMA table_info(table_window_rows);").fetchall()
            col_names = {str(c[1]) for c in col_info}
            required_cols = {
                "run_id",
                "snapshot_seq",
                "sub_id",
                "node_name",
                "table_path",
                "row_cursor",
                "source_timestamp_ms",
                "collect_timestamp_ms",
                "center_recv_ms",
                "row_json",
            }
            assert required_cols.issubset(col_names), f"table_window_rows 缺少必需字段: {required_cols - col_names}"

            db_rows = conn.execute(
                """
                SELECT run_id, snapshot_seq, sub_id, node_name, table_path, row_cursor,
                       source_timestamp_ms, collect_timestamp_ms, center_recv_ms, row_json
                FROM table_window_rows
                WHERE run_id = ? AND sub_id = 'SUB_TRUTH'
                ORDER BY row_cursor ASC;
                """,
                (sub_run_id,),
            ).fetchall()

        assert len(db_rows) == len(api_win_rows), (
            f"HTTP 接口与 SQLite 行数不一致: api={len(api_win_rows)}, db={len(db_rows)}"
        )
        cursors = [int(r[5]) for r in db_rows]
        expected_contiguous = list(range(cursors[0], cursors[0] + len(cursors)))
        assert cursors == expected_contiguous, (
            f"table_window_rows 出现游标跳号或重复! 首游标={cursors[0]}, 末游标={cursors[-1]}, 总行数={len(cursors)}"
        )

        prev_src_ts = 0
        for row_tuple in db_rows:
            r_run_id, r_snap_seq, r_sub_id, r_node, r_path, _r_cur, r_src_ts, r_col_ts, r_recv_ts, r_json = row_tuple
            assert r_run_id == sub_run_id and int(r_snap_seq) >= 1 and r_sub_id == "SUB_TRUTH"
            assert r_node == "主机A" and r_path == truth_table_path
            assert int(r_src_ts) > 1_700_000_000_000, f"source_timestamp_ms 非法: {row_tuple}"
            assert int(r_col_ts) >= int(r_src_ts), f"collect_timestamp_ms < source_timestamp_ms: {row_tuple}"
            assert int(r_recv_ts) > 1_700_000_000_000, f"center_recv_ms 非法: {row_tuple}"
            assert int(r_src_ts) >= prev_src_ts, f"source_timestamp_ms 出现倒退: {r_src_ts} < {prev_src_ts}"
            prev_src_ts = int(r_src_ts)
            parsed_row = json.loads(r_json)
            assert isinstance(parsed_row, dict) and "平台名称" in parsed_row and "东向真值m" in parsed_row

        print(
            f"  [OK] SUB_TRUTH 增量入库 {len(db_rows)} 行，游标 [{cursors[0]}..{cursors[-1]}] 严格连续零丢行 "
            f"(delta_frames={tstats_after_sub['table_delta_frames']}, delta_bytes={tstats_after_sub['table_delta_bytes']})"
        )

        # =====================================================================
        # [3/4] 管理网 20ms~120ms 延迟抖动下 predispatch vs central_rpc 四节点并行同刻触发同步偏差对比验证
        # =====================================================================
        print("\n=== [3/4] 管理网 20ms~120ms 延迟抖动下 predispatch vs central_rpc 四节点并行同刻触发同步偏差对比验证 ===")
        list_expand_dsl = f"""
case "节点列表参数展开四机并行探测验证"
role PROBE_GROUP = ["主机A", "主机B", "主机C", "主机D"]
param SHARED_PORT = {port_a}
phase "测试执行" {{
  task S_BATCH_PROBE on [${{PROBE_GROUP}}] {{
    exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: ${{SHARED_PORT}}, timeout_ms: 300 }}
  }}
}}
""".strip()
        exp_parse = http_post(base_url, "/api/compiler/parse", {"dsl_text": list_expand_dsl})
        assert exp_parse.get("ok") is True, f"[${{PROBE_GROUP}}] 节点列表展开编译失败: {exp_parse}"
        exec_items = exp_parse.get("spec", {}).get("stages", {}).get("测试执行", [])
        assert len(exec_items) == 1 and exec_items[0].get("type") == "parallel", (
            f"[${{PROBE_GROUP}}] 应自动展开为 parallel 块: {exec_items}"
        )
        assert [b.get("node_name") for b in exec_items[0].get("branches", [])] == node_names, (
            f"[${{PROBE_GROUP}}] 展开分支节点不匹配: {exec_items[0]}"
        )

        # Check 4-branch sync block + list-expansion check
        combined_sync_dsl = f"""
case "四机同刻触发抗管理网抖动对比验证"
role PROBE_GROUP = ["主机A", "主机B", "主机C", "主机D"]
param SHARED_PORT = {port_a}
phase "测试执行" {{
  parallel P_SYNC "四机同步触发" sync <= 200ms {{
    task P_A on 主机A {{
      exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {svc_ports[0]}, timeout_ms: 300 }}
    }}
    task P_B on 主机B {{
      exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {svc_ports[1]}, timeout_ms: 300 }}
    }}
    task P_C on 主机C {{
      exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {svc_ports[2]}, timeout_ms: 300 }}
    }}
    task P_D on 主机D {{
      exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {svc_ports[3]}, timeout_ms: 300 }}
    }}
  }}
}}
""".strip()

        jitter_set = http_post(base_url, "/api/admin/mgmt-jitter", {"min_ms": 20, "max_ms": 120})
        assert jitter_set.get("ok") is True, f"设置管理网下行抖动失败: {jitter_set}"
        try:
            # First verify [${PROBE_GROUP}] list-expanded parallel trigger under 20~120ms jitter
            grp_run = http_post(
                base_url,
                "/api/runs/start",
                {"dsl_text": list_expand_dsl, "dispatch_mode": "predispatch", "predispatch_lead_ms": 350},
            )
            assert grp_run.get("ok") is True, f"启动列表展开预分发测试失败: {grp_run}"
            wait_run_finish(base_url, grp_run["run_id"], timeout_s=20.0)
            grp_detail = http_get(base_url, f"/api/runs/detail?run_id={urllib.parse.quote(grp_run['run_id'])}")
            assert grp_detail["run"]["verdict"] == "PASS", f"列表展开预分发运行失败: {grp_detail}"
            _, grp_spread = extract_parallel_branch_starts(grp_detail, node_names, require_predispatch_fields=True)
            assert grp_spread < 20, f"[${{PROBE_GROUP}}] 预分发四机启动极差超过 20ms: {grp_spread}ms"
            print(f"  [OK] [${{PROBE_GROUP}}] 列表参数自动展开 4 分支预分发极差 = {grp_spread} ms (< 20 ms)")

            predispatch_spreads: List[int] = []
            central_rpc_spreads: List[int] = []

            for trial in range(1, 5):
                pr_start = http_post(
                    base_url,
                    "/api/runs/start",
                    {"dsl_text": combined_sync_dsl, "dispatch_mode": "predispatch", "predispatch_lead_ms": 350},
                )
                assert pr_start.get("ok") is True, f"predispatch 第 {trial} 轮启动失败: {pr_start}"
                wait_run_finish(base_url, pr_start["run_id"], timeout_s=20.0)
                pr_detail = http_get(base_url, f"/api/runs/detail?run_id={urllib.parse.quote(pr_start['run_id'])}")
                assert pr_detail["run"]["verdict"] == "PASS", f"predispatch 第 {trial} 轮未通过: {pr_detail}"
                assert pr_detail["run"].get("dispatch_mode") == "predispatch"
                _, pr_spread = extract_parallel_branch_starts(pr_detail, node_names, require_predispatch_fields=True)
                predispatch_spreads.append(pr_spread)

            for trial in range(1, 5):
                cr_start = http_post(
                    base_url,
                    "/api/runs/start",
                    {"dsl_text": combined_sync_dsl, "dispatch_mode": "central_rpc"},
                )
                assert cr_start.get("ok") is True, f"central_rpc 第 {trial} 轮启动失败: {cr_start}"
                wait_run_finish(base_url, cr_start["run_id"], timeout_s=20.0)
                cr_detail = http_get(base_url, f"/api/runs/detail?run_id={urllib.parse.quote(cr_start['run_id'])}")
                assert cr_detail["run"]["verdict"] == "PASS", f"central_rpc 第 {trial} 轮未通过: {cr_detail}"
                assert cr_detail["run"].get("dispatch_mode") == "central_rpc"
                _, cr_spread = extract_parallel_branch_starts(cr_detail, node_names, require_predispatch_fields=False)
                central_rpc_spreads.append(cr_spread)

            max_pre = max(predispatch_spreads)
            avg_pre = sum(predispatch_spreads) / float(len(predispatch_spreads))
            avg_rpc = sum(central_rpc_spreads) / float(len(central_rpc_spreads))
            print(
                f"  -> 4 轮四节点同刻启动极差对比 (20~120ms 抖动): "
                f"predispatch={predispatch_spreads} ms (max={max_pre} ms, avg={avg_pre:.2f} ms) | "
                f"central_rpc={central_rpc_spreads} ms (avg={avg_rpc:.2f} ms)"
            )
            assert max_pre < 20, f"predispatch 四节点最大同步极差应 < 20ms，实测: {predispatch_spreads}"
            assert max_pre < avg_rpc and avg_pre < avg_rpc, (
                f"predispatch 同步极差未显著优于 central_rpc: pre={predispatch_spreads}, rpc={central_rpc_spreads}"
            )
        finally:
            jitter_rst = http_post(base_url, "/api/admin/mgmt-jitter", {"min_ms": 0, "max_ms": 0})
            assert jitter_rst.get("ok") is True, f"重置管理网抖动失败: {jitter_rst}"
            print("  [OK] 管理网下行抖动已重置为 0ms~0ms")

        # =====================================================================
        # [4/4] 非对称会话租约 (10s < 15s) 本地先行冻结未触发写入分片 & 已生效限时故障单调时钟准点回滚验证
        # =====================================================================
        print("\n=== [4/4] 非对称会话租约 (10s < 15s) 本地先行冻结未触发写入分片 & 已生效限时故障单调时钟准点回滚验证 ===")
        worker_a_pid = worker_pids["主机A"]
        init_state, init_state_raw = read_proc_state(worker_a_pid)
        assert init_state in ("S", "R"), f"主机A 业务进程初始状态异常: {init_state_raw}"

        canary_srv, canary_port, canary_hits, canary_stop_ev, _canary_th = start_canary_listener()

        lease_dsl = f"""
case "非对称会话租约10s先行冻结与限时故障单调时钟自主回滚验证"
phase "测试执行" {{
  task F_TIMED on 主机A window [100ms, 300ms] {{
    exec /测试站组件/网络链路控制/暂停业务进程 with {{ duration_ms: 3500 }}
  }}
  task W_LATE on 主机A window [11800ms, 12500ms] {{
    exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {canary_port}, timeout_ms: 200 }}
  }}
}}
""".strip()

        t_run_start = time.monotonic()
        lease_start = http_post(
            base_url,
            "/api/runs/start",
            {"dsl_text": lease_dsl, "dispatch_mode": "predispatch", "predispatch_lead_ms": 250},
        )
        assert lease_start.get("ok") is True, f"启动非对称租约验证运行失败: {lease_start}"

        # Wait until F_TIMED actually pauses worker_a_pid (State == 'T')
        paused_at: Optional[float] = None
        pause_deadline = t_run_start + 3.0
        while time.monotonic() < pause_deadline:
            st_code, _ = read_proc_state(worker_a_pid)
            if st_code == "T":
                paused_at = time.monotonic()
                break
            time.sleep(0.03)
        assert paused_at is not None, (
            f"F_TIMED 未在预期时间内暂停主机A业务进程 (PID={worker_a_pid}, state={read_proc_state(worker_a_pid)})"
        )

        # Hold ~0.2s (around t ≈ +0.6s ~ +0.8s) then terminate test_center to sever TCP 10087 management channel
        target_sever = max(time.monotonic(), t_run_start + 0.75)
        if target_sever > time.monotonic():
            time.sleep(target_sever - time.monotonic())
        st_before_kill, st_before_kill_raw = read_proc_state(worker_a_pid)
        assert st_before_kill == "T", f"切断 Center 前业务进程应处于 T (stopped): {st_before_kill_raw}"

        center_proc.kill()
        center_proc.wait(timeout=4.0)
        t_severed = time.monotonic()
        print(
            f"  -> t=+{t_severed - t_run_start:.2f}s 已终止 test_center 切断管理连接 "
            f"(主机A 业务进程 PID={worker_a_pid} 当前状态={st_before_kill_raw})"
        )

        # Fact (a): At t ≈ +5.5s (while Center is STILL dead!), FaultRecoveryTimer (steady_clock) MUST have resumed PID
        wait_for_recovery = (t_run_start + 5.5) - time.monotonic()
        if wait_for_recovery > 0:
            time.sleep(wait_for_recovery)
        assert center_proc.poll() is not None, "test_center 进程此时必须处于已停止状态"
        rec_state, rec_state_raw = read_proc_state(worker_a_pid)
        assert rec_state in ("S", "R") and rec_state != "T", (
            f"Center 断联期间 FaultRecoveryTimer 未按单调时钟自动恢复进程! PID={worker_a_pid}, state={rec_state_raw}"
        )
        assert canary_hits[0] == 0, f"W_LATE 不应在 t=+5.5s 提前触发: hits={canary_hits[0]}"
        print(
            f"  [OK] t=+{time.monotonic() - t_run_start:.2f}s (Center 离线中) 主机A 业务进程已由单调时钟自主解冻恢复: "
            f"State={rec_state_raw}"
        )

        # Fact (b): Wait until past 10.0s local lease expiry AND past +11.8s target time of W_LATE (t ≈ +12.8s)
        target_post_lease = max(t_run_start + 12.8, t_severed + 11.2)
        if target_post_lease > time.monotonic():
            time.sleep(target_post_lease - time.monotonic())
        assert canary_hits[0] == 0, (
            f"严重错误: 超过 10s 本地会话租约后，远期写入分片 W_LATE (+11.8s) 仍被执行! canary_hits={canary_hits[0]}"
        )

        # Restart test_center on the SAME tcp_port (fresh http/ws ports to avoid any client TIME_WAIT) so nodes reconnect
        write_center_cfg(http_port_restarted, ws_port_restarted)
        base_url_2 = f"http://127.0.0.1:{http_port_restarted}"
        clog2 = open(tmpdir / "center_restarted.log", "w", encoding="utf-8")
        log_handles.append(clog2)
        center_proc = subprocess.Popen(
            [str(center_bin), "--config", str(center_cfg_path)],
            stdout=clog2,
            stderr=subprocess.STDOUT,
        )
        wait_center_health(base_url_2)
        wait_nodes_online(base_url_2, expected_count=4, timeout_s=12.0)

        tree_a = http_get(base_url_2, f"/api/tree?node={encoded_node_a}&refresh=1")
        frozen_attr = find_tree_node(tree_a, "/root/主机A/测试站组件/指令执行记录/预分发冻结分片数")
        assert frozen_attr is not None, f"主机A 资源树缺少 /root/主机A/测试站组件/指令执行记录/预分发冻结分片数: {tree_a}"
        frozen_cnt = int(frozen_attr.get("data", {}).get("value", 0))
        assert frozen_cnt >= 1, f"主机A 预分发冻结分片数应 >= 1，实测: {frozen_attr}"

        pending_attr = find_tree_node(tree_a, "/root/主机A/测试站组件/指令执行记录/预分发待执行分片数")
        if pending_attr is not None:
            pending_cnt = int(pending_attr.get("data", {}).get("value", -1))
            assert pending_cnt == 0, f"租约冻结后预分发待执行分片数应归零，实测: {pending_attr}"

        active_faults_attr = find_tree_node(tree_a, "/root/主机A/测试站组件/网络链路控制/当前激活故障数")
        assert active_faults_attr is not None and int(active_faults_attr["data"]["value"]) == 0, (
            f"限时故障自动回滚后当前激活故障数应归零: {active_faults_attr}"
        )

        call_hist = http_get(base_url_2, "/api/agents/callHistory?limit=100").get("history", [])
        canary_calls = [
            h for h in call_hist if int(h.get("params", {}).get("port", -1) or -1) == canary_port
        ]
        assert len(canary_calls) == 0, f"callHistory 中不应存在 W_LATE 对金丝雀端口的调用记录: {canary_calls}"
        assert canary_hits[0] == 0, f"重连后金丝雀端口仍不应被触碰: hits={canary_hits[0]}"

        node_a_log_text = (tmpdir / "node_iter1-alpha.log").read_text(encoding="utf-8", errors="replace")
        assert f"127.0.0.1:{canary_port}" not in node_a_log_text, (
            f"node_iter1-alpha.log 中不应出现 W_LATE 探测金丝雀端口执行记录:\n{node_a_log_text}"
        )

        print(
            f"  [OK] t=+{time.monotonic() - t_run_start:.2f}s 本地 10s 会话租约先行冻结验证通过: "
            f"预分发冻结分片数={frozen_cnt}, W_LATE 金丝雀连接数={canary_hits[0]}, 当前激活故障数=0"
        )

    except Exception:
        failed = True
        dump_logs_on_failure(tmpdir)
        raise
    finally:
        if canary_stop_ev is not None:
            canary_stop_ev.set()
        if canary_srv is not None:
            try:
                canary_srv.close()
            except Exception:
                pass

        all_procs: List[subprocess.Popen] = []
        if center_proc is not None:
            all_procs.append(center_proc)
        all_procs.extend(reversed(node_procs))
        all_procs.extend(reversed(worker_procs))

        for p in all_procs:
            if p.poll() is None:
                try:
                    p.terminate()
                except Exception:
                    pass
        for p in all_procs:
            if p.poll() is None:
                try:
                    p.wait(timeout=4.0)
                except subprocess.TimeoutExpired:
                    p.kill()
                    p.wait(timeout=2.0)

        for fh in log_handles:
            try:
                fh.close()
            except Exception:
                pass

        shutil.rmtree(tmpdir, ignore_errors=True)

    if not failed:
        print("\nALL STAGE 1 TEMPORAL STN & PREDISPATCH VERIFICATION GATES [1/4..4/4] PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
