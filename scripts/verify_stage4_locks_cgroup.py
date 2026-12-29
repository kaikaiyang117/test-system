#!/usr/bin/env python3
"""
阶段四专项自动化验收脚本：
1. 跨目录路径级并发写锁冲突拦截（非阻塞立即返回 lock_conflict）与并发只读查询零阻塞验证；
2. 任务修订序号 plan_revision 单调递增与过期 EXEC_STEPS 数据包 expired: true 拦截验证；
3. 七个 CRMS 容器实例级独立 CPU 占用率（%）与内存占用（MB）读取及 400ms 周期采样独立曲线验证；
4. 容器双网卡物理级双网隔离验证：整张业务网卡 100% 断连期间跨机业务链路彻底阻断、管理网状态观测与超时自动恢复正常。
"""

import argparse
import concurrent.futures
import http.server
import json
import os
import pathlib
import shutil
import socket
import socketserver
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import urllib.request
from typing import Any, Dict, List, Optional, Tuple

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
CRMS_NODES = [
    "岸基指挥节点",
    "固定翼无人机",
    "多旋翼无人机",
    "1号无人艇",
    "2号无人艇",
    "3号无人艇",
    "中继浮标节点",
]


def http_get(base_url: str, path: str, timeout: float = 10.0) -> Dict[str, Any]:
    with urllib.request.urlopen(base_url + path, timeout=timeout) as resp:
        return json.loads(resp.read().decode("utf-8"))


def http_post(base_url: str, path: str, payload: Dict[str, Any], timeout: float = 20.0) -> Dict[str, Any]:
    data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    req = urllib.request.Request(
        base_url + path,
        data=data,
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            return json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as err:
        body = err.read().decode("utf-8", errors="replace")
        try:
            return json.loads(body)
        except Exception:
            raise RuntimeError(f"HTTP {err.code} on {path}: {body}") from err


def find_tree_node(node: Dict[str, Any], target_path: str) -> Optional[Dict[str, Any]]:
    if not isinstance(node, dict):
        return None
    if node.get("path") == target_path:
        return node
    for ch in node.get("children", []) or []:
        found = find_tree_node(ch, target_path)
        if found is not None:
            return found
    return None


def wait_run_finished(base_url: str, run_id: str, timeout_sec: float = 25.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_sec
    while time.monotonic() < deadline:
        act = http_get(base_url, "/api/runs/active").get("active_run", {})
        if act.get("run_id") == run_id and not act.get("running", False):
            return act
        if act.get("run_id") != run_id and not act.get("running", False):
            detail = http_get(base_url, f"/api/runs/detail?run_id={urllib.parse.quote(run_id)}")
            if detail.get("ok"):
                return detail.get("run", {})
        time.sleep(0.2)
    raise AssertionError(f"等待测试运行完成超时: run_id={run_id}")


class _SlowHttpHandler(http.server.BaseHTTPRequestHandler):
    def do_GET(self) -> None:
        if self.path.startswith("/slow"):
            time.sleep(1.25)
        body = b'{"ok": true, "endpoint": "stage4_slow_probe"}'
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, fmt: str, *args: Any) -> None:
        return


class _ThreadingHTTPServer(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    allow_reuse_address = True


def verify_path_locks_and_nonblocking_reads(base_url: str) -> None:
    print("\n=== [1/3] 验证节点跨目录路径级并发写锁冲突与并发只读零阻塞 ===")
    srv = _ThreadingHTTPServer(("127.0.0.1", 0), _SlowHttpHandler)
    probe_port = srv.server_address[1]
    srv_thread = threading.Thread(target=srv.serve_forever, daemon=True)
    srv_thread.start()

    target_node = "1号无人艇"
    slow_cmd_path = f"/root/{target_node}/测试站组件/测试输入控制/请求HTTP状态接口"
    conflict_cmd_path = f"/root/{target_node}/测试站组件/测试输入控制/检测TCP端口"
    non_conflict_cmd_path = f"/root/{target_node}/测试站组件/网络链路控制/清除全部故障"

    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
            t_start = time.monotonic()
            fut_slow = pool.submit(
                http_post,
                base_url,
                "/api/manual/command",
                {
                    "node_name": target_node,
                    "path": slow_cmd_path,
                    "args": {"host": "127.0.0.1", "port": probe_port, "path": "/slow"},
                },
            )

            # Give Writer A 180ms to enter handler and hold write lock on /root/1号无人艇/端口与接口状态
            time.sleep(0.18)

            def timed_conflict_cmd() -> Tuple[float, Dict[str, Any]]:
                t0 = time.monotonic()
                res = http_post(
                    base_url,
                    "/api/manual/command",
                    {
                        "node_name": target_node,
                        "path": conflict_cmd_path,
                        "args": {"host": "127.0.0.1", "port": probe_port, "timeout_ms": 400},
                    },
                )
                return time.monotonic() - t0, res

            def timed_non_conflict_cmd() -> Tuple[float, Dict[str, Any]]:
                t0 = time.monotonic()
                res = http_post(
                    base_url,
                    "/api/manual/command",
                    {
                        "node_name": target_node,
                        "path": non_conflict_cmd_path,
                        "args": {},
                    },
                )
                return time.monotonic() - t0, res

            def timed_concurrent_reads() -> List[float]:
                latencies: List[float] = []
                q_node = urllib.parse.quote(target_node)
                for _ in range(5):
                    r0 = time.monotonic()
                    tree = http_get(base_url, f"/api/tree?node={q_node}")
                    lat = time.monotonic() - r0
                    assert tree.get("children"), "并发读取节点资源树返回为空"
                    latencies.append(lat)
                    time.sleep(0.05)
                return latencies

            fut_conflict = pool.submit(timed_conflict_cmd)
            fut_reads = pool.submit(timed_concurrent_reads)
            fut_other_subtree = pool.submit(timed_non_conflict_cmd)

            conflict_elapsed, conflict_res = fut_conflict.result(timeout=5)
            read_latencies = fut_reads.result(timeout=5)
            other_elapsed, other_res = fut_other_subtree.result(timeout=5)
            slow_res = fut_slow.result(timeout=8)
            slow_total = time.monotonic() - t_start

        print(f"  - 持锁长命令 [{slow_cmd_path}] 完成: ok={slow_res.get('ok')}, elapsed={slow_total:.3f}s")
        print(
            f"  - 同子树并发冲突命令 [{conflict_cmd_path}] 返回: "
            f"ok={conflict_res.get('ok')}, elapsed={conflict_elapsed * 1000:.1f}ms, "
            f"msg={conflict_res.get('message')}"
        )
        print(
            f"  - 写锁持有期间 5 次并发只读查询耗时(ms): "
            f"{[round(x * 1000, 2) for x in read_latencies]}"
        )
        print(
            f"  - 不同子树并发写命令 [{non_conflict_cmd_path}] 返回: "
            f"ok={other_res.get('ok')}, elapsed={other_elapsed * 1000:.1f}ms"
        )

        assert slow_res.get("ok") is True, f"首条持锁命令应成功: {slow_res}"
        assert conflict_res.get("ok") is False, f"并发同子树冲突命令必须被拦截: {conflict_res}"
        conflict_msg = conflict_res.get("message", "")
        assert ("路径并发写锁占用冲突" in conflict_msg) or ("路径受控读锁被并发写锁阻断" in conflict_msg), (
            f"未返回预期冲突提示: {conflict_res}"
        )
        assert conflict_res.get("data", {}).get("lock_conflict") is True, (
            f"缺少 lock_conflict=true 标记: {conflict_res}"
        )
        assert conflict_elapsed < 0.6, (
            f"写锁冲突判定应立即非阻塞返回，实际耗时 {conflict_elapsed:.3f}s"
        )
        assert max(read_latencies) < 0.5, (
            f"写命令执行期间只读查询出现异常阻塞: {read_latencies}"
        )
        assert other_res.get("ok") is True and other_elapsed < 0.9, (
            f"不同子树独立命令不应被误锁阻塞: {other_res}, elapsed={other_elapsed:.3f}s"
        )

        # Verify RAII WriteLockGuard released lock once Writer A completed
        after_res = http_post(
            base_url,
            "/api/manual/command",
            {
                "node_name": target_node,
                "path": conflict_cmd_path,
                "args": {"host": "127.0.0.1", "port": probe_port, "timeout_ms": 400},
            },
        )
        print(f"  - 首条命令结束后再次调用同子树命令: ok={after_res.get('ok')}, msg={after_res.get('message')}")
        assert after_res.get("ok") is True, f"RAII 写锁释放后命令应正常执行: {after_res}"
    finally:
        srv.shutdown()
        srv.server_close()


def _send_tcp_frame(conn: socket.socket, msg: Dict[str, Any]) -> None:
    raw = json.dumps(msg, ensure_ascii=False).encode("utf-8")
    conn.sendall(struct.pack("!I", len(raw)) + raw)


def _recv_tcp_frame(conn: socket.socket, timeout: float = 5.0) -> Dict[str, Any]:
    conn.settimeout(timeout)
    hdr = b""
    while len(hdr) < 4:
        chunk = conn.recv(4 - len(hdr))
        if not chunk:
            raise EOFError("TCP 连接已关闭")
        hdr += chunk
    (length,) = struct.unpack("!I", hdr)
    body = b""
    while len(body) < length:
        chunk = conn.recv(length - len(body))
        if not chunk:
            raise EOFError("TCP 帧读取不完整")
        body += chunk
    return json.loads(body.decode("utf-8"))


def _verify_wire_level_plan_revision(test_node_bin: pathlib.Path) -> None:
    """使用独立临时端口直接校验 test_node 对 MSG_EXEC_STEPS / MSG_CANCEL_TASK 修订序号协议帧的精确响应。"""
    listen_sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    listen_sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listen_sock.bind(("127.0.0.1", 0))
    listen_sock.listen(1)
    ephemeral_port = listen_sock.getsockname()[1]

    with tempfile.TemporaryDirectory(prefix="stage4_rev_wire_") as tmpdir:
        cfg_path = pathlib.Path(tmpdir) / "ephemeral_node.json"
        cfg_path.write_text(
            json.dumps(
                {
                    "name": "修订号协议验证节点",
                    "slug": "rev-probe",
                    "ip": "127.0.0.1",
                    "host_ip": "127.0.0.1",
                    "type": "SIM",
                    "role": "修订序号协议帧验证",
                    "center_host": "127.0.0.1",
                    "center_tcp_port": ephemeral_port,
                    "heartbeat_interval_ms": 10000,
                    "plugin_so": "",
                },
                ensure_ascii=False,
            ),
            encoding="utf-8",
        )

        proc = subprocess.Popen(
            [str(test_node_bin), "--config", str(cfg_path)],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        try:
            listen_sock.settimeout(6.0)
            conn, _ = listen_sock.accept()
            with conn:
                reg = _recv_tcp_frame(conn)
                assert reg.get("type") == "REGISTER_NODE", f"预期 REGISTER_NODE, 实际: {reg}"
                _send_tcp_frame(
                    conn,
                    {
                        "type": "REGISTER_ACK",
                        "node_name": "center",
                        "req_id": reg.get("req_id", ""),
                        "timestamp_ms": int(time.time() * 1000),
                        "payload": {"ok": True},
                    },
                )

                def rpc(msg_type: str, req_id: str, payload: Dict[str, Any]) -> Dict[str, Any]:
                    _send_tcp_frame(
                        conn,
                        {
                            "type": msg_type,
                            "node_name": "center",
                            "req_id": req_id,
                            "timestamp_ms": int(time.time() * 1000),
                            "payload": payload,
                        },
                    )
                    while True:
                        frame = _recv_tcp_frame(conn)
                        if frame.get("req_id") == req_id:
                            return frame

                # 1) Normal batch rev=10
                r10 = rpc(
                    "EXEC_STEPS",
                    "req_rev_10",
                    {
                        "run_id": "run_wire_1",
                        "stage": "测试执行",
                        "plan_revision": 10,
                        "step": {"step_id": "W1", "name": "正常批次10", "action": "wait", "duration_ms": 10},
                    },
                )["payload"]
                assert r10.get("ok") is True and r10.get("min_accepted_revision") == 10, f"rev=10 应放行: {r10}"

                # 2) Cancel carrying rev=15 elevates min_accepted_revision to 15
                rcancel = rpc(
                    "CANCEL_TASK",
                    "req_cancel_15",
                    {"recover_faults": True, "plan_revision": 15},
                )["payload"]
                assert rcancel.get("ok") is True and rcancel.get("min_accepted_revision") == 15, (
                    f"CANCEL_TASK rev=15 应提升阈值: {rcancel}"
                )

                # 3) Delayed stale packet carrying rev=12 (< 15) -> immediately rejected with expired=True!
                rstale = rpc(
                    "EXEC_STEPS",
                    "req_stale_12",
                    {
                        "run_id": "run_wire_1",
                        "stage": "测试执行",
                        "plan_revision": 12,
                        "step": {"step_id": "W_OLD", "name": "迟到旧包12", "action": "wait", "duration_ms": 2000},
                    },
                )["payload"]
                print(f"  - [TCP 帧级校验] 过期数据包(rev=12 < min=15)回执: {json.dumps(rstale, ensure_ascii=False)}")
                assert rstale.get("ok") is False, f"过期包 ok 必须为 false: {rstale}"
                assert rstale.get("expired") is True, f"过期包必须包含 expired=true: {rstale}"
                assert rstale.get("plan_revision") == 12, f"plan_revision 字段不匹配: {rstale}"
                assert rstale.get("min_accepted_revision") == 15, f"min_accepted_revision 应为 15: {rstale}"
                assert "过期任务指令已被节点修订序号拦截" in rstale.get("message", ""), f"message 不匹配: {rstale}"

                # 4) Unversioned sync (plan_revision=0) must still pass through
                rsync = rpc(
                    "EXEC_STEPS",
                    "req_sync_0",
                    {
                        "run_id": "",
                        "stage": "sync",
                        "plan_revision": 0,
                        "step": {"step_id": "sync", "name": "状态刷新", "action": "wait", "duration_ms": 0},
                    },
                )["payload"]
                assert rsync.get("ok") is True and not rsync.get("expired", False), (
                    f"plan_revision=0 内部同步请求应放行: {rsync}"
                )
        finally:
            listen_sock.close()
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()


def verify_plan_revision_interception(base_url: str) -> None:
    print("\n=== [2/3] 验证任务修订序号 plan_revision 推进与过期 EXEC_STEPS 拦截 ===")

    # 1) Wire-level check of exact expired:true JSON contract if test_node binary exists
    test_node_bin = REPO_ROOT / "backend" / "build" / "test_node"
    if test_node_bin.is_file() and os.access(test_node_bin, os.X_OK):
        _verify_wire_level_plan_revision(test_node_bin)

    # 2) End-to-end Center -> Node check via --base-url HTTP API
    dsl_normal = """
case "阶段四修订号推进与取消验证"
setup {
  wait P1 30ms
}
phase "测试执行" {
  wait E_WAIT 4000ms
}
cleanup {
  wait C1 20ms
}
""".strip()

    start_res = http_post(base_url, "/api/runs/start", {"dsl_text": dsl_normal})
    assert start_res.get("ok") is True, f"启动运行失败: {start_res}"
    run1_id = start_res["run_id"]
    rev_on_start = start_res.get("plan_revision", 0)
    assert rev_on_start >= 2, f"启动新运行时 plan_revision 应已递增 (>=2), 实际: {start_res}"

    time.sleep(0.35)
    cancel_res = http_post(base_url, "/api/runs/cancel", {})
    assert cancel_res.get("ok") is True, f"取消运行失败: {cancel_res}"
    fin1 = wait_run_finished(base_url, run1_id, timeout_sec=10.0)
    act_snap = http_get(base_url, "/api/runs/active").get("active_run", {})
    rev_after_cancel = act_snap.get("plan_revision", 0)
    print(
        f"  - [HTTP 端到端] 启动修订号={rev_on_start} -> 取消后修订号={rev_after_cancel}, "
        f"取消结论={fin1.get('verdict')}"
    )
    assert rev_after_cancel > rev_on_start, (
        f"取消任务应再次递增 plan_revision: start={rev_on_start}, after_cancel={rev_after_cancel}"
    )

    # Send a run with an injected stale plan_revision=1 (< rev_after_cancel) to live test_node
    dsl_stale = """
case "阶段四过期指令端到端拦截验证"
setup {
  wait P_OK 20ms
}
phase "测试执行" {
  task E_STALE on 1号无人艇 {
    exec /测试站组件/测试输入控制/检测TCP端口 with { host: "127.0.0.1", port: 19898, timeout_ms: 300, _plan_revision_override: 1 }
  }
}
cleanup {
  wait C_OK 20ms
}
""".strip()

    start2 = http_post(base_url, "/api/runs/start", {"dsl_text": dsl_stale})
    assert start2.get("ok") is True, f"启动过期拦截验证用例失败: {start2}"
    run2_id = start2["run_id"]
    wait_run_finished(base_url, run2_id, timeout_sec=10.0)

    detail2 = http_get(base_url, f"/api/runs/detail?run_id={urllib.parse.quote(run2_id)}")
    step_logs = {row["step_id"]: row for row in detail2.get("step_logs", [])}
    assert "E_STALE" in step_logs, f"未找到 E_STALE 步骤记录: {step_logs}"
    stale_log = step_logs["E_STALE"]
    print(
        f"  - [HTTP 端到端] 节点拦截过期步骤日志: step_id=E_STALE, ok={stale_log.get('ok')}, "
        f"message={stale_log.get('message')}"
    )
    assert not stale_log.get("ok"), f"过期步骤 E_STALE 必须被拒绝执行: {stale_log}"
    assert "过期任务指令已被节点修订序号拦截" in stale_log.get("message", ""), (
        f"未命中过期拦截提示: {stale_log}"
    )
    assert step_logs.get("C_OK", {}).get("ok") in (1, True), (
        f"环境清理阶段正常新修订号步骤不应受影响: {step_logs.get('C_OK')}"
    )
    run2_meta = detail2.get("run", {})
    assert run2_meta.get("verdict") == "FAIL", f"过期拦截顶层 verdict 应保持 FAIL: {run2_meta}"
    assert run2_meta.get("verdict_category") == "TEST_SYSTEM_EXCEPTION", (
        f"门禁拦截应归类为 TEST_SYSTEM_EXCEPTION: {run2_meta}"
    )
    assert run2_meta.get("verdict_code") == "STIMULUS_NOT_EFFECTIVE", (
        f"门禁拦截 verdict_code 应为 STIMULUS_NOT_EFFECTIVE: {run2_meta}"
    )
    stale_outcomes = [o for o in detail2.get("test_item_outcomes", []) if o.get("item_id") == "E_STALE"]
    assert stale_outcomes and stale_outcomes[0].get("exec_status") == "STIMULUS_FAILED" and (
        stale_outcomes[0].get("timing_outcome") == "STIMULUS_NOT_EFFECTIVE"
    ), f"LayeredVerdictEngine 门禁拦截子项状态异常: {detail2.get('test_item_outcomes')}"


def verify_container_cgroup_metrics_and_sampling(base_url: str) -> None:
    print("\n=== [3/3] 验证七个 CRMS 容器实例级独立 CPU 与内存采集 (cgroup) 及 400ms 周期采样 ===")
    st = http_get(base_url, "/api/status")
    nodes_by_name = {n["name"]: n for n in st.get("nodes", [])}

    mem_values: Dict[str, float] = {}
    cpu_values: Dict[str, float] = {}

    for node_name in CRMS_NODES:
        assert node_name in nodes_by_name and nodes_by_name[node_name].get("online"), (
            f"受控节点未在线: {node_name}"
        )
        q_name = urllib.parse.quote(node_name)
        subtree = http_get(base_url, f"/api/tree?node={q_name}&refresh=1")

        cpu_path = f"/root/{node_name}/被测软件/宿主与进程状态/业务容器CPU占用率"
        mem_path = f"/root/{node_name}/被测软件/宿主与进程状态/业务容器内存占用MB"
        cpu_node = find_tree_node(subtree, cpu_path)
        mem_node = find_tree_node(subtree, mem_path)

        assert cpu_node is not None, f"节点 {node_name} 缺少属性: {cpu_path}"
        assert mem_node is not None, f"节点 {node_name} 缺少属性: {mem_path}"

        cpu_val = float(cpu_node["data"]["value"])
        mem_val = float(mem_node["data"]["value"])
        cpu_values[node_name] = cpu_val
        mem_values[node_name] = mem_val
        print(f"  - {node_name:<8} | 业务容器CPU占用率 = {cpu_val:6.2f} % | 业务容器内存占用MB = {mem_val:7.2f} MB")

        assert mem_val > 5.0, f"节点 {node_name} 业务容器内存占用MB异常偏低或为0: {mem_val}"
        assert cpu_val >= 0.0, f"节点 {node_name} 业务容器CPU占用率为负: {cpu_val}"

    distinct_mems = {round(v, 2) for v in mem_values.values()}
    print(f"  - 七节点不同容器内存读数集合数量: {len(distinct_mems)} / {len(CRMS_NODES)}")
    assert len(distinct_mems) >= 4, (
        f"七个容器应呈现各自独立的真实内存数值，但当前数值过于雷同: {mem_values}"
    )

    # Run a 400ms periodic sampling test across all 7 CRMS nodes
    sample_paths = ",\n".join(
        f"    /{n}/被测软件/宿主与进程状态/业务容器CPU占用率,\n"
        f"    /{n}/被测软件/宿主与进程状态/业务容器内存占用MB"
        for n in CRMS_NODES
    )
    dsl_sample = f"""
case "阶段四七容器独立资源400ms周期采样验证"
setup {{
  wait SP1 20ms
}}
phase "测试执行" {{
  subscribe from {{
{sample_paths}
  }} period 400ms
  wait SE_HOLD 1850ms
}}
cleanup {{
  wait SC1 20ms
}}
""".strip()

    start_res = http_post(base_url, "/api/runs/start", {"dsl_text": dsl_sample})
    assert start_res.get("ok") is True, f"启动七节点容器采样用例失败: {start_res}"
    run_id = start_res["run_id"]
    fin = wait_run_finished(base_url, run_id, timeout_sec=15.0)
    assert fin.get("verdict") == "PASS", f"采样用例未通过: {fin}"

    samples = http_get(base_url, f"/api/runs/samples?run_id={urllib.parse.quote(run_id)}&limit=5000").get(
        "samples", []
    )
    print(f"  - 400ms 周期采样入库总点数: {len(samples)}")

    for node_name in CRMS_NODES:
        cpu_path = f"/root/{node_name}/被测软件/宿主与进程状态/业务容器CPU占用率"
        mem_path = f"/root/{node_name}/被测软件/宿主与进程状态/业务容器内存占用MB"
        cpu_pts = [s for s in samples if s["node_name"] == node_name and s["metric_path"] == cpu_path]
        mem_pts = [s for s in samples if s["node_name"] == node_name and s["metric_path"] == mem_path]
        assert len(cpu_pts) >= 3, f"{node_name} 业务容器CPU占用率采样点不足: {len(cpu_pts)}"
        assert len(mem_pts) >= 3, f"{node_name} 业务容器内存占用MB采样点不足: {len(mem_pts)}"
        assert all((s["numeric_value"] or 0.0) > 5.0 for s in mem_pts), (
            f"{node_name} 采样到的容器内存存在非正异常值: {mem_pts}"
        )


class _IsolatedLocalCluster:
    """使用独立端口启动本工作区编译产物进行隔离自测，不触碰全局 10087/10088/10089 进程。"""

    def __init__(self, tcp_port: int = 24087, http_port: int = 24088, ws_port: int = 24089) -> None:
        self.tcp_port = tcp_port
        self.http_port = http_port
        self.ws_port = ws_port
        self.base_url = f"http://127.0.0.1:{http_port}"
        self.tmpdir = pathlib.Path(tempfile.mkdtemp(prefix="stage4_cluster_"))
        self.procs: List[subprocess.Popen] = []

    def __enter__(self) -> "_IsolatedLocalCluster":
        build_dir = REPO_ROOT / "backend" / "build"
        center_bin = build_dir / "test_center"
        node_bin = build_dir / "test_node"
        if not center_bin.is_file() or not node_bin.is_file():
            raise RuntimeError(f"未找到编译产物: {center_bin} / {node_bin}")

        cluster_src = json.loads((REPO_ROOT / "configs" / "cluster_nodes.json").read_text(encoding="utf-8"))
        cluster_src["center"]["tcp_mgmt_port"] = self.tcp_port
        cluster_src["center"]["http_port"] = self.http_port
        cluster_src["center"]["ws_port"] = self.ws_port
        cluster_cfg_path = self.tmpdir / "cluster_nodes.json"
        cluster_cfg_path.write_text(json.dumps(cluster_src, ensure_ascii=False, indent=2), encoding="utf-8")

        center_cfg_path = self.tmpdir / "center.json"
        center_cfg_path.write_text(
            json.dumps(
                {
                    "center_host": "127.0.0.1",
                    "http_port": self.http_port,
                    "ws_port": self.ws_port,
                    "tcp_mgmt_port": self.tcp_port,
                    "cluster_config_path": str(cluster_cfg_path),
                    "testcase_dir": str(REPO_ROOT / "testcases"),
                    "sqlite_db_path": str(self.tmpdir / "stage4_test.db"),
                    "heartbeat_timeout_ms": 15000,
                },
                ensure_ascii=False,
                indent=2,
            ),
            encoding="utf-8",
        )

        self.procs.append(
            subprocess.Popen(
                [str(center_bin), "--config", str(center_cfg_path)],
                stdout=open(self.tmpdir / "center.log", "w", encoding="utf-8"),
                stderr=subprocess.STDOUT,
            )
        )
        time.sleep(0.4)

        for node_item in cluster_src["nodes"]:
            node_cfg = dict(node_item)
            node_cfg["center_host"] = "127.0.0.1"
            node_cfg["center_tcp_port"] = self.tcp_port
            node_cfg["heartbeat_interval_ms"] = 2000
            node_cfg["plugin_dir"] = str(build_dir)
            # Keep isolated test lightweight and non-intrusive to live CRMS bridge sessions
            node_cfg["plugin_so"] = ""
            ncfg_file = self.tmpdir / f"node_{node_cfg['slug']}.json"
            ncfg_file.write_text(json.dumps(node_cfg, ensure_ascii=False, indent=2), encoding="utf-8")
            self.procs.append(
                subprocess.Popen(
                    [str(node_bin), "--config", str(ncfg_file)],
                    stdout=open(self.tmpdir / f"node_{node_cfg['slug']}.log", "w", encoding="utf-8"),
                    stderr=subprocess.STDOUT,
                )
            )

        deadline = time.monotonic() + 12.0
        while time.monotonic() < deadline:
            try:
                st = http_get(self.base_url, "/api/status", timeout=2.0)
                if st.get("online_count") == 8:
                    return self
            except Exception:
                pass
            time.sleep(0.25)
        raise RuntimeError(f"独立端口测试集群 8 节点上线超时 (日志目录: {self.tmpdir})")

    def __exit__(self, exc_type: Any, exc_val: Any, exc_tb: Any) -> None:
        for p in reversed(self.procs):
            if p.poll() is None:
                p.terminate()
        for p in reversed(self.procs):
            try:
                p.wait(timeout=3)
            except subprocess.TimeoutExpired:
                p.kill()
        shutil.rmtree(self.tmpdir, ignore_errors=True)


def _probe_container_tcp(container: str, target_ip: str, target_port: int, timeout_s: float = 0.7) -> bool:
    code = (
        "import socket, sys\n"
        f"try:\n"
        f"    with socket.create_connection(('{target_ip}', {target_port}), timeout={timeout_s}):\n"
        f"        sys.exit(0)\n"
        f"except Exception:\n"
        f"    sys.exit(1)\n"
    )
    res = subprocess.run(
        ["docker", "exec", container, "python3", "-c", code],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    return res.returncode == 0


def _tree_attr_value(node: Optional[Dict[str, Any]]) -> Any:
    if not isinstance(node, dict):
        return None
    if "data" in node and isinstance(node["data"], dict) and "value" in node["data"]:
        return node["data"]["value"]
    return node.get("value")


def verify_dual_nic_full_blackout_isolation(base_url: str, check_crms_plugin: bool) -> None:
    print("\n=== [4/4] 验证容器双网卡隔离：整张业务网卡 100% 断连期间管理网观测不受扰与超时自愈 ===")
    target_node = "2号无人艇"
    container = "crms-usv-2"
    peer_biz_ip = "172.28.10.24"  # 1号无人艇 crms_biz_net IP
    peer_biz_port = 2211
    host_webview_url = "http://127.0.0.1:58080/discovery"

    addr_out = subprocess.check_output(
        ["docker", "exec", container, "ip", "-o", "-4", "addr", "show"],
        text=True,
    )
    assert "172.28.10.25/" in addr_out and "172.29.10.25/" in addr_out, (
        f"{container} 未同时挂载 172.28.10.0/24 业务网卡与 172.29.10.0/24 管理网卡:\n{addr_out}"
    )

    # Clear any residual faults first
    clear_path = f"/root/{target_node}/测试站组件/网络链路控制/清除全部故障"
    http_post(base_url, "/api/manual/command", {"node_name": target_node, "path": clear_path, "args": {}})
    assert _probe_container_tcp(container, peer_biz_ip, peer_biz_port, 1.0), (
        f"注入前 {container} -> {peer_biz_ip}:{peer_biz_port} 跨容器业务链路应连通"
    )

    # Inject whole-NIC 100% disconnect WITHOUT peer_node or peer_ip
    disc_path = f"/root/{target_node}/测试站组件/网络链路控制/注入网卡完全断连"
    inj_res = http_post(
        base_url,
        "/api/manual/command",
        {"node_name": target_node, "path": disc_path, "args": {"duration_ms": 2400}},
    )
    print(f"  - 注入整张业务网卡 100% 断连: ok={inj_res.get('ok')}, msg={inj_res.get('message')}")
    assert inj_res.get("ok") is True, f"整张业务网卡断连注入失败: {inj_res}"

    # 1) Business network (172.28.10.0/24) must be 100% severed
    biz_reachable_during_fault = _probe_container_tcp(container, peer_biz_ip, peer_biz_port, 0.65)
    print(f"  - 断连期间跨容器业务网 ({peer_biz_ip}:{peer_biz_port}) 可达性: {biz_reachable_during_fault}")
    assert not biz_reachable_during_fault, "整张业务网卡 100% 断连期间跨容器业务网通信必须完全阻断"

    # 2) Management network (172.29.10.0/24) host webview HTTP & test_node observation must remain fast and online
    t_obs = time.monotonic()
    with urllib.request.urlopen(host_webview_url, timeout=1.5) as resp:
        wv_status = resp.status
        wv_body = resp.read().decode("utf-8")
    wv_ms = (time.monotonic() - t_obs) * 1000.0
    assert wv_status == 200 and f"/root/{target_node}" in wv_body, "断连期间管理网 58080/discovery 采集异常"

    q_node = urllib.parse.quote(target_node)
    t_tree = time.monotonic()
    tree = http_get(base_url, f"/api/tree?node={q_node}&refresh=1", timeout=2.5)
    tree_ms = (time.monotonic() - t_tree) * 1000.0
    fault_cnt_node = find_tree_node(tree, f"/root/{target_node}/测试站组件/网络链路控制/当前激活故障数")
    assert _tree_attr_value(fault_cnt_node) == 1, (
        f"断连期间当前激活故障数应为 1: {fault_cnt_node}"
    )
    print(f"  - 断连期间管理网状态采集保持畅通: webview_http={wv_ms:.1f}ms, tree_refresh={tree_ms:.1f}ms")
    assert wv_ms < 500.0 and tree_ms < 1000.0, (
        f"管理网采集延迟异常升高: webview={wv_ms:.1f}ms, tree={tree_ms:.1f}ms"
    )

    if check_crms_plugin:
        bridge_node = find_tree_node(tree, f"/root/{target_node}/测试站组件/端口与接口状态/协议桥接状态")
        svc_online_node = find_tree_node(tree, f"/root/{target_node}/被测软件/基础支撑软件/业务服务在线")
        bridge_val = _tree_attr_value(bridge_node)
        svc_online_val = _tree_attr_value(svc_online_node)
        print(
            f"  - 断连期间被测软件状态实时观测: 协议桥接状态={bridge_val}, "
            f"业务服务在线={svc_online_val}"
        )
        assert bridge_val == "在线已连接", (
            f"断连期间协议桥接状态不应失联: {bridge_node}"
        )
        assert int(svc_online_val or 0) == 1, (
            f"断连期间业务服务在线观测应保持为 1: {svc_online_node}"
        )

    # 3) Wait for monotonic FaultRecoveryTimer auto-recovery and verify business network is restored
    deadline = time.monotonic() + 4.0
    recovered = False
    while time.monotonic() < deadline:
        t_cur = http_get(base_url, f"/api/tree?node={q_node}&refresh=1", timeout=2.0)
        fc = find_tree_node(t_cur, f"/root/{target_node}/测试站组件/网络链路控制/当前激活故障数")
        if _tree_attr_value(fc) == 0:
            recovered = True
            break
        time.sleep(0.2)
    assert recovered, "整张业务网卡断连到期后未自动清除故障计数"
    biz_restored = _probe_container_tcp(container, peer_biz_ip, peer_biz_port, 1.0)
    print(f"  - 单调定时器到期自愈后跨容器业务网连通性: {biz_restored}")
    assert biz_restored, "故障自动恢复后跨容器业务网未恢复连通"


def main() -> int:
    parser = argparse.ArgumentParser(description="阶段四：节点路径并发锁、修订号拦截、容器独立监控与双网卡隔离验收脚本")
    parser.add_argument("--base-url", default="http://127.0.0.1:10088", help="test_center HTTP 地址")
    parser.add_argument(
        "--spawn-local",
        action="store_true",
        help="在独立临时端口 (默认 24087/24088/24089) 自启隔离 1+8 实例完成验收并自动清理",
    )
    parser.add_argument("--local-port-base", type=int, default=24087, help="--spawn-local 起始端口号")
    args = parser.parse_args()

    if args.spawn_local:
        p0 = args.local_port_base
        print(f"启动独立端口隔离 1+8 验证集群: TCP={p0}, HTTP={p0 + 1}, WS={p0 + 2}")
        with _IsolatedLocalCluster(tcp_port=p0, http_port=p0 + 1, ws_port=p0 + 2) as cluster:
            verify_path_locks_and_nonblocking_reads(cluster.base_url)
            verify_plan_revision_interception(cluster.base_url)
            verify_container_cgroup_metrics_and_sampling(cluster.base_url)
            verify_dual_nic_full_blackout_isolation(cluster.base_url, check_crms_plugin=False)
    else:
        print(f"连接目标集群开展阶段四验收: {args.base_url}")
        verify_path_locks_and_nonblocking_reads(args.base_url)
        verify_plan_revision_interception(args.base_url)
        verify_container_cgroup_metrics_and_sampling(args.base_url)
        verify_dual_nic_full_blackout_isolation(args.base_url, check_crms_plugin=True)

    print("\nALL STAGE 4 VERIFICATION CHECKS PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
