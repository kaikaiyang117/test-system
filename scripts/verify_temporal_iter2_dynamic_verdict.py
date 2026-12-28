#!/usr/bin/env python3
"""
阶段二自动化验收门禁脚本 (scripts/verify_temporal_iter2_dynamic_verdict.py)：
在独立临时目录 (tempfile.mkdtemp) 与空闲高位端口上拉起隔离的 1+4 测试集群
（主机A..主机D，独立节点锁文件与 slug: iter2-alpha..iter2-delta，绝不干扰主集群），
对 backend/build/ 下的 test_center、test_node 与 libsim_replay_ext.so 执行三项硬门禁核验：

  [1/3] 故障接替三档就绪时刻窗口重算与负权环成对抗扰裁撤验证：
        - Part 1A：全尺寸数值校验（F = 300000 ms，N ∈ {305000, 310000, 313000} ms），
          通过 POST /api/dynamic/replan 校验 Tier 1 (305200/305500/309500/340000)、
          Tier 2 (310200/310500/314500/340000) 及 Tier 3 (-1500ms 负权环自动成对裁撤
          NETEM_PAIR_1 -> CANCELLED_WINDOW_INSUFFICIENT，主干重解 O_s=313200, O_e=340000)。
        - Part 1B：实机 1+4 隔离集群角色接替、snapshot_seq=1 vs snapshot_seq=2 表窗口数据隔离
          与替补节点本地触发前门控 (gate_condition_tree -> CANCELLED_PRECOND_UNMET) 实测。
  [2/3] 三条操作副作用安全底线验证：
        - 底线① 保护窗内外分片在线取消边界（S_FAR 保护窗外安全撤回，S_NEAR 落入保护窗拒绝强撤）；
        - 底线② 失联节点未知终态 non_idempotent 动作严格标记 EXECUTION_UNKNOWN 且零重发
          (retransmit_blocked == True)；
        - 底线③ 已生效可逆扰动锁定原物理宿主单调时钟 (FaultRecoveryTimer / steady_clock) 自主回滚，
          角色重绑定至主机C后绝不误伤主机C业务进程，主机B业务进程 ~2.2s 到期自动解冻恢复。
  [3/3] 七类受控真值样本下的双端误差区间三维判定 vs 中心接收单点基线对比验证
        (POST /api/verdict/evaluate)：
        覆盖 ① 按时响应管理网晚回传、② 激励回读滞后掩盖真实超时、③ 扩展观察期超时晚恢复、
        ④ 落入 [dt_min, dt_max] 时钟误差临界带、⑤ 前置受控激励未实际生效、⑥ 扩展观察期结束
        全程功能未恢复、⑦ 关键观测窗口采样断流缺口。
"""
from __future__ import annotations

import json
import math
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
from typing import Any, Dict, List, Optional, Sequence, Tuple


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
    payload: Any,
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
            return {"ok": True, "_http_status": resp.status, "data": out}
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


def wait_node_online_state(base_url: str, node_name: str, expected_online: bool, timeout_s: float = 8.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last_st: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        try:
            last_st = http_get(base_url, "/api/status", timeout=2.0)
            for n in last_st.get("nodes", []) or []:
                if n.get("name") == node_name and bool(n.get("online", False)) is expected_online:
                    return last_st
        except Exception:
            pass
        time.sleep(0.1)
    raise AssertionError(
        f"等待节点 {node_name} online={expected_online} 超时; last_status={last_st}"
    )


def wait_run_finish(base_url: str, run_id: str, timeout_s: float = 30.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last_snap: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        time.sleep(0.15)
        last_snap = http_get(base_url, "/api/runs/active")["active_run"]
        if not last_snap.get("running", False) and last_snap.get("run_id") == run_id:
            return last_snap
    raise AssertionError(f"测试运行 {run_id} 超时未结束; last_snap={last_snap}")


def ensure_no_active_run(base_url: str, timeout_s: float = 10.0) -> None:
    snap = http_get(base_url, "/api/runs/active").get("active_run", {})
    if snap.get("running", False):
        http_post(base_url, "/api/runs/cancel", {}, allow_http_error=True)
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            time.sleep(0.12)
            snap = http_get(base_url, "/api/runs/active").get("active_run", {})
            if not snap.get("running", False):
                return
        raise AssertionError(f"取消残留活跃测试运行超时: {snap}")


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


def write_mock_simulator_pkg(
    sim_root: pathlib.Path,
    platform_count: int = 18,
    node_tag: str = "协同节点",
    residual_m: float = 25.0,
) -> None:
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
seq = 0
while running:
    seq += 1
    elapsed_s = round(time.monotonic() - t0, 3)
    platforms = {{}}
    for idx in range(1, {platform_count} + 1):
        pid = f"{node_tag}_{{idx:02d}}"
        platforms[pid] = {{
            "platform_id": pid,
            "role": "协同护航节点" if idx % 2 == 1 else "协同观测节点",
            "position_enu_m": [
                round(120.0 + idx * 10.0 + seq * 0.5, 2),
                round(220.0 + idx * 7.5 + seq * 0.35, 2),
                0.0,
            ],
            "speed_mps": round(5.0 + (idx % 4) * 0.5, 2),
            "heading_deg": round((idx * 20.0 + seq * 1.5) % 360.0, 1),
            "platform_status": "normal",
        }}

    snap = {{
        "schema_version": "0.1",
        "run_id": "iter2-sim-{node_tag}",
        "sim_time_ms": int(elapsed_s * 1000),
        "message_type": "sim.snapshot",
        "sequence": seq,
        "payload": {{
            "sim_time_s": elapsed_s,
            "phase": {{"phase_id": "ESCORT_TRACK", "name": "护航接替持续态势跟踪"}},
            "clock": {{"paused": False}},
            "truth_target": {{
                "target_id": "探测目标X",
                "position_enu_m": [round(60.0 + seq * 0.7, 2), round(90.0 + seq * 0.4, 2), 0.0],
                "speed_mps": 7.5,
                "heading_deg": 45.0,
                "residual_m": {residual_m},
                "status": "active",
            }},
            "platforms": platforms,
        }},
    }}
    sys.stdout.write(json.dumps(snap, ensure_ascii=False) + "\\n")
    sys.stdout.flush()
    time.sleep(0.14)
""".lstrip(),
        encoding="utf-8",
    )


def parse_schedule_int(val: Any) -> int:
    if isinstance(val, (int, float)):
        return int(round(float(val)))
    if isinstance(val, dict):
        for k in ("plan_ms", "t_plan_ms", "earliest_ms", "min_ms", "target_ref_ms"):
            if k in val and isinstance(val[k], (int, float)):
                return int(round(float(val[k])))
    raise AssertionError(f"无法从 schedule 条目解析整数毫秒时刻: {val}")


def extract_replan_stn_fields(
    res: Dict[str, Any],
) -> Tuple[Dict[str, Any], List[Dict[str, Any]], List[Dict[str, Any]]]:
    stn_plan: Dict[str, Any] = {}
    for k in ("stn_plan", "plan", "subgraph_plan"):
        if isinstance(res.get(k), dict):
            stn_plan = res[k]
            break
    if not stn_plan:
        stn_plan = res

    schedule = stn_plan.get("schedule") if isinstance(stn_plan.get("schedule"), dict) else res.get("schedule", {})
    if not isinstance(schedule, dict):
        schedule = {}

    if isinstance(stn_plan.get("pruned_optional_groups"), list):
        pruned_groups = stn_plan["pruned_optional_groups"]
    elif isinstance(res.get("pruned_optional_groups"), list):
        pruned_groups = res["pruned_optional_groups"]
    else:
        pruned_groups = []

    outcomes: List[Dict[str, Any]] = []
    for k in (
        "safety_outcomes",
        "pruned_outcomes",
        "item_outcomes",
        "dynamic_item_outcomes",
        "recorded_item_outcomes",
        "test_item_outcomes",
        "cancelled_items",
        "unknown_items",
    ):
        arr = res.get(k)
        if isinstance(arr, list):
            for entry in arr:
                if isinstance(entry, dict):
                    outcomes.append(entry)
    return schedule, pruned_groups, outcomes


def extract_cancel_lists(res: Dict[str, Any]) -> Tuple[List[str], List[str]]:
    cancelled: List[str] = []
    locked: List[str] = []

    def _absorb(obj: Any) -> None:
        if not isinstance(obj, dict):
            return
        for ck in ("cancelled_shards", "cancelled_shard_ids"):
            if isinstance(obj.get(ck), list):
                for item in obj[ck]:
                    s = item.get("shard_id", "") if isinstance(item, dict) else str(item)
                    if s and s not in cancelled:
                        cancelled.append(s)
        for lk in ("locked_or_executing_shards", "locked_shards", "protected_shards"):
            if isinstance(obj.get(lk), list):
                for item in obj[lk]:
                    s = item.get("shard_id", "") if isinstance(item, dict) else str(item)
                    if s and s not in locked:
                        locked.append(s)

    _absorb(res)
    for subk in ("cancel_ack", "cancel_result", "shard_cancel", "cancellation", "old_node_cancel"):
        _absorb(res.get(subk))
    if isinstance(res.get("cancel_acks"), dict):
        for sub_v in res["cancel_acks"].values():
            _absorb(sub_v)
    elif isinstance(res.get("cancel_acks"), list):
        for sub_v in res["cancel_acks"]:
            _absorb(sub_v)
    return cancelled, locked


def build_table6_replan_payload(f_ms: int, n_ms: int) -> Dict[str, Any]:
    vertices = [
        {"id": "O_s", "optional": False, "pair_id": "", "test_item": "替补接替基础采集"},
        {"id": "O_e", "optional": False, "pair_id": "", "test_item": "替补接替基础采集"},
        {"id": "P_s", "optional": True, "pair_id": "NETEM_PAIR_1", "test_item": "复合弱网抗扰"},
        {"id": "P_e", "optional": True, "pair_id": "NETEM_PAIR_1", "test_item": "复合弱网抗扰"},
    ]
    constraints = [
        {"from": "N", "to": "O_s", "min_ms": 200, "max_ms": 500, "label": "接替采集启动窗"},
        {"from": "O_s", "to": "P_s", "min_ms": 300, "max_ms": None, "label": "抗扰滞后采集下界"},
        {"from": "P_s", "to": "P_e", "min_ms": 4000, "max_ms": 4000, "label": "固定4s复合弱网扰动时长"},
        {"from": "F", "to": "P_e", "min_ms": None, "max_ms": 16000, "label": "扰动清场上限"},
        {"from": "F", "to": "O_e", "min_ms": 40000, "max_ms": 40000, "label": "接替总观测时长"},
    ]
    anchored = {"F": f_ms, "N": n_ms}
    subgraph = {
        "anchored_events": anchored,
        "vertices": vertices,
        "constraints": constraints,
        "auto_prune_optional_pairs": True,
    }
    return {
        "execute_dispatch": False,
        "fault_node": "主机B",
        "takeover_node": "主机C",
        "target_param": "ACTIVE_ESCORT_NODE",
        "F_rel_ms": f_ms,
        "N_rel_ms": n_ms,
        "anchored_events": anchored,
        "vertices": vertices,
        "constraints": constraints,
        "auto_prune_optional_pairs": True,
        "subgraph": subgraph,
    }


def extract_verdict_pair(entry: Dict[str, Any]) -> Tuple[Dict[str, Any], Dict[str, Any]]:
    layered: Optional[Dict[str, Any]] = None
    baseline: Optional[Dict[str, Any]] = None
    for lk in ("layered_3d", "verdict_3d", "interval_verdict", "layered"):
        if isinstance(entry.get(lk), dict):
            layered = entry[lk]
            break
    for bk in ("single_point_baseline", "baseline", "center_single_point", "single_point"):
        if isinstance(entry.get(bk), dict):
            baseline = entry[bk]
            break
    assert layered is not None and baseline is not None, (
        f"POST /api/verdict/evaluate 响应缺少 layered_3d 或 single_point_baseline: {entry}"
    )
    return layered, baseline


def evaluate_single_verdict_sample(base_url: str, sample: Dict[str, Any]) -> Tuple[Dict[str, Any], Dict[str, Any]]:
    payload = dict(sample)
    payload["sample"] = sample
    res = http_post(base_url, "/api/verdict/evaluate", payload, allow_http_error=True)
    if not res.get("ok", False):
        res = http_post(base_url, "/api/verdict/evaluate", {"samples": [sample]})
    assert res.get("ok") is True, f"POST /api/verdict/evaluate 调用失败: {res}"
    if any(k in res for k in ("layered_3d", "verdict_3d", "interval_verdict")):
        return extract_verdict_pair(res)
    for arr_key in ("results", "comparisons", "items", "evaluations"):
        arr = res.get(arr_key)
        if isinstance(arr, list) and len(arr) == 1 and isinstance(arr[0], dict):
            return extract_verdict_pair(arr[0])
    raise AssertionError(f"无法从 /api/verdict/evaluate 解析对比判定结果: {res}")


def dump_logs_on_failure(tmpdir: pathlib.Path) -> None:
    print("\n--- [阶段二诊断日志摘录] ---", file=sys.stderr)
    for log_file in sorted(tmpdir.glob("*.log")):
        try:
            lines = log_file.read_text(encoding="utf-8", errors="replace").splitlines()
            tail = "\n".join(lines[-35:])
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

    ports = pick_unique_free_ports(7)
    tcp_port, http_port, ws_port = ports[0], ports[1], ports[2]
    svc_ports = ports[3:7]
    base_url = f"http://127.0.0.1:{http_port}"

    tmp_base = pathlib.Path("/tmp/opencode") if pathlib.Path("/tmp/opencode").is_dir() else pathlib.Path("/tmp")
    tmpdir = pathlib.Path(tempfile.mkdtemp(prefix="iter2_dynamic_verdict_", dir=str(tmp_base)))

    worker_procs: List[subprocess.Popen] = []
    node_procs: Dict[str, subprocess.Popen] = {}
    center_proc: Optional[subprocess.Popen] = None
    log_handles: List[Any] = []
    canary_resources: List[Tuple[socket.socket, threading.Event]] = []
    failed = False

    def open_canary() -> Tuple[int, List[int]]:
        srv, port, hits, stop_ev, _th = start_canary_listener()
        canary_resources.append((srv, stop_ev))
        return port, hits

    try:
        worker_script = tmpdir / "mock_agent_worker.py"
        write_worker_script(worker_script)

        # 主机B (原护航节点) 与 主机C (替补接替节点，residual_m=2.5 表示触发前业务已收敛) 独立仿真态势源
        platform_count = 18  # 1 truth_target + 18 platforms = 19 rows/frame in 真值态势表
        expected_truth_rows = platform_count + 1
        sim_root_b = tmpdir / "mock_sim_bravo"
        sim_root_c = tmpdir / "mock_sim_charlie"
        write_mock_simulator_pkg(
            sim_root_b,
            platform_count=platform_count,
            node_tag="主护航节点B_平台",
            residual_m=36.0,
        )
        write_mock_simulator_pkg(
            sim_root_c,
            platform_count=platform_count,
            node_tag="替补接替节点C_平台",
            residual_m=2.5,
        )

        node_specs = [
            ("主机A", "iter2-alpha", "SIM", "协同主控调度源", "#2563EB", svc_ports[0], None),
            ("主机B", "iter2-bravo", "RPI", "原协同护航执行节点", "#0D9488", svc_ports[1], sim_root_b),
            ("主机C", "iter2-charlie", "RPI", "替补接替护航节点", "#7C3AED", svc_ports[2], sim_root_c),
            ("主机D", "iter2-delta", "RPI", "对等协同节点D", "#D97706", svc_ports[3], None),
        ]
        worker_pids: Dict[str, int] = {}

        for _name, slug, _ntype, _cat, _color, svc_port, _sim_dir in node_specs:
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
            "version": "2.2.0",
            "description": "Stage 2 在线角色接替重规划、操作副作用安全底线与双端误差区间三维判定隔离验收集群",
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

        node_cfg_paths: Dict[str, pathlib.Path] = {}
        node_slugs: Dict[str, str] = {}
        for name, slug, ntype, cat_lbl, color, svc_port, sim_dir in node_specs:
            node_slugs[name] = slug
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
                "heartbeat_interval_ms": 400,
                "lease_freeze_ms": 10000,
                "plugin_so": "",
            }
            if sim_dir is not None:
                ncfg["simulator_root"] = str(sim_dir)
                ncfg["simulator_args"] = ["-m", "simulator", "--ipc"]
                ncfg["truth_target_default_id"] = "探测目标X"
                ncfg["truth_target_attributes"] = [
                    {"attr_name": "目标东向真值m", "field": "east_m", "data_type": "Double", "default_value": 0.0},
                    {"attr_name": "目标北向真值m", "field": "north_m", "data_type": "Double", "default_value": 0.0},
                    {"attr_name": "目标速度mps", "field": "speed_mps", "data_type": "Double", "default_value": 0.0},
                    {"attr_name": "协同收敛残差m", "field": "residual_m", "data_type": "Double", "default_value": 50.0},
                ]
                ncfg["plugin_dir"] = str(build_dir)
                ncfg["plugin_so"] = "libsim_replay_ext.so"

            cluster_cfg["nodes"].append(ncfg)
            np_path = tmpdir / f"node_{slug}.json"
            np_path.write_text(json.dumps(ncfg, ensure_ascii=False, indent=2), encoding="utf-8")
            node_cfg_paths[name] = np_path

        cluster_cfg_path = tmpdir / "cluster_nodes.json"
        cluster_cfg_path.write_text(json.dumps(cluster_cfg, ensure_ascii=False, indent=2), encoding="utf-8")

        tc_dir = tmpdir / "testcases"
        tc_dir.mkdir(parents=True, exist_ok=True)
        sqlite_db_path = tmpdir / "iter2.db"
        center_cfg_path = tmpdir / "center.json"
        center_cfg_path.write_text(
            json.dumps(
                {
                    "center_host": "127.0.0.1",
                    "http_port": http_port,
                    "ws_port": ws_port,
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

        clog = open(tmpdir / "center.log", "w", encoding="utf-8")
        log_handles.append(clog)
        center_proc = subprocess.Popen(
            [str(center_bin), "--config", str(center_cfg_path)],
            stdout=clog,
            stderr=subprocess.STDOUT,
        )
        wait_center_health(base_url)

        def spawn_test_node(node_name: str, suffix: str = "") -> subprocess.Popen:
            slug = node_slugs[node_name]
            log_name = f"node_{slug}{suffix}.log"
            nlog = open(tmpdir / log_name, "w", encoding="utf-8")
            log_handles.append(nlog)
            proc = subprocess.Popen(
                [str(node_bin), "--config", str(node_cfg_paths[node_name])],
                stdout=nlog,
                stderr=subprocess.STDOUT,
            )
            node_procs[node_name] = proc
            return proc

        for name, *_rest in node_specs:
            spawn_test_node(name)

        wait_nodes_online(base_url, expected_count=4)
        print(
            f"[环境就绪] 临时 1+4 隔离集群已上线 (HTTP={http_port}, TCP={tcp_port}, "
            f"DB={sqlite_db_path.name}, WorkerB_PID={worker_pids['主机B']}, WorkerC_PID={worker_pids['主机C']})"
        )

        # =====================================================================
        # [1/3] 故障接替三档就绪时刻窗口重算与负权环成对抗扰裁撤验证
        # =====================================================================
        print("\n=== [1/3] 故障接替三档就绪时刻窗口重算与负权环成对抗扰裁撤验证 ===")

        # ---- Part 1A: Exact Report 7.2 Table 6 Full-Scale 3-Tier Replanning ----
        f_anchor_ms = 300000

        # Tier 1: N = 305000 ms
        tier1_res = http_post(base_url, "/api/dynamic/replan", build_table6_replan_payload(f_anchor_ms, 305000))
        assert tier1_res.get("ok") is True, f"[Part 1A Tier 1] N=305000 重规划应成功: {tier1_res}"
        t1_sched, t1_pruned, _t1_outcomes = extract_replan_stn_fields(tier1_res)
        assert t1_pruned == [], f"[Part 1A Tier 1] N=305000 不应裁剪任何可选扰动对: {tier1_res}"
        assert parse_schedule_int(t1_sched["O_s"]) == 305200, f"Tier 1 O_s 应为 305200，实测: {t1_sched}"
        assert parse_schedule_int(t1_sched["P_s"]) == 305500, f"Tier 1 P_s 应为 305500，实测: {t1_sched}"
        assert parse_schedule_int(t1_sched["P_e"]) == 309500, f"Tier 1 P_e 应为 309500，实测: {t1_sched}"
        assert parse_schedule_int(t1_sched["O_e"]) == 340000, f"Tier 1 O_e 应为 340000，实测: {t1_sched}"
        print("  [OK] Part 1A Tier 1 (F=300000, N=305000): O_s=305200, P_s=305500, P_e=309500, O_e=340000, 零裁剪")

        # Tier 2: N = 310000 ms
        tier2_res = http_post(base_url, "/api/dynamic/replan", build_table6_replan_payload(f_anchor_ms, 310000))
        assert tier2_res.get("ok") is True, f"[Part 1A Tier 2] N=310000 重规划应成功: {tier2_res}"
        t2_sched, t2_pruned, _t2_outcomes = extract_replan_stn_fields(tier2_res)
        assert t2_pruned == [], f"[Part 1A Tier 2] N=310000 不应裁剪任何可选扰动对: {tier2_res}"
        assert parse_schedule_int(t2_sched["O_s"]) == 310200, f"Tier 2 O_s 应为 310200，实测: {t2_sched}"
        assert parse_schedule_int(t2_sched["P_s"]) == 310500, f"Tier 2 P_s 应为 310500，实测: {t2_sched}"
        assert parse_schedule_int(t2_sched["P_e"]) == 314500, f"Tier 2 P_e 应为 314500，实测: {t2_sched}"
        assert parse_schedule_int(t2_sched["O_e"]) == 340000, f"Tier 2 O_e 应为 340000，实测: {t2_sched}"
        print("  [OK] Part 1A Tier 2 (F=300000, N=310000): O_s=310200, P_s=310500, P_e=314500, O_e=340000, 零裁剪")

        # Tier 3: N = 313000 ms -> -1500ms negative cycle (313000+200+300+4000=317500 > 316000)
        tier3_res = http_post(base_url, "/api/dynamic/replan", build_table6_replan_payload(f_anchor_ms, 313000))
        assert tier3_res.get("ok") is True, f"[Part 1A Tier 3] N=313000 自动成对裁剪后重规划应成功: {tier3_res}"
        t3_sched, t3_pruned, t3_outcomes = extract_replan_stn_fields(tier3_res)
        assert len(t3_pruned) == 1, f"[Part 1A Tier 3] 应检出负权环并成对裁剪 1 组可选扰动: {tier3_res}"
        pruned_grp = t3_pruned[0]
        assert pruned_grp.get("pair_id") == "NETEM_PAIR_1", f"裁剪组 pair_id 应为 NETEM_PAIR_1: {pruned_grp}"
        pruned_vids = set(pruned_grp.get("vertex_ids", []))
        assert {"P_s", "P_e"}.issubset(pruned_vids), f"NETEM_PAIR_1 必须成对裁撤 (P_s, P_e): {pruned_grp}"
        cyc_w = int(pruned_grp.get("cycle_weight_ms", 0))
        assert cyc_w == -1500, f"Tier 3 负权环权重应精确等于 -1500ms (316000 - 317500)，实测: {pruned_grp}"
        assert pruned_grp.get("test_item") == "复合弱网抗扰", f"裁剪测试子项名称不符: {pruned_grp}"
        assert pruned_grp.get("reason") == "CANCELLED_WINDOW_INSUFFICIENT", f"裁剪原因码不符: {pruned_grp}"

        if t3_outcomes:
            matched_t3_out = [
                o
                for o in t3_outcomes
                if o.get("exec_status") == "CANCELLED_WINDOW_INSUFFICIENT"
                and ("复合弱网抗扰" in str(o.get("item_name", "")) or "NETEM_PAIR_1" in str(o.get("item_id", "")))
            ]
            assert len(matched_t3_out) >= 1, (
                f"Tier 3 动态子项结果列表中缺少 复合弱网抗扰 -> CANCELLED_WINDOW_INSUFFICIENT: {t3_outcomes}"
            )

        assert "P_s" not in t3_sched and "P_e" not in t3_sched, (
            f"成对裁撤后 P_s/P_e 严禁残留在最终调度表中: {t3_sched}"
        )
        assert parse_schedule_int(t3_sched["O_s"]) == 313200, f"Tier 3 主干 O_s 应为 313200，实测: {t3_sched}"
        assert parse_schedule_int(t3_sched["O_e"]) == 340000, f"Tier 3 主干 O_e 应为 340000，实测: {t3_sched}"
        print(
            "  [OK] Part 1A Tier 3 (F=300000, N=313000): 检出 -1500ms 负权环，自动成对裁撤 NETEM_PAIR_1 (P_s, P_e) "
            "-> 复合弱网抗扰=CANCELLED_WINDOW_INSUFFICIENT，必选主干重解 O_s=313200, O_e=340000"
        )

        # ---- Part 1B: Live Isolated Cluster Snapshot Isolation + Local Precondition Gate ----
        for sim_node, prof in (("主机B", "escort_primary_b"), ("主机C", "escort_standby_c")):
            st_sim = http_post(
                base_url,
                "/api/manual/command",
                {
                    "node_name": sim_node,
                    "path": f"/root/{sim_node}/测试站组件/仿真运行控制/启动仿真进程",
                    "args": {"profile": prof, "autostart": True},
                },
            )
            assert st_sim.get("ok") is True, f"启动 {sim_node} mock simulator 失败: {st_sim}"

        for sim_node in ("主机B", "主机C"):
            enc_n = urllib.parse.quote(sim_node)
            enc_p = urllib.parse.quote(f"/root/{sim_node}/测试站组件/客观真值态势/真值态势表")
            tbl_url = f"/api/tree/table?node={enc_n}&path={enc_p}&limit=100"
            tbl_res: Dict[str, Any] = {}
            deadline = time.monotonic() + 8.0
            while time.monotonic() < deadline:
                tbl_res = http_get(base_url, tbl_url)
                if tbl_res.get("ok") and int(tbl_res.get("rowCount", 0)) >= expected_truth_rows:
                    break
                time.sleep(0.12)
            assert tbl_res.get("ok") is True and int(tbl_res.get("rowCount", 0)) == expected_truth_rows, (
                f"{sim_node} 真值态势表未就绪 (预期 {expected_truth_rows} 行): {tbl_res}"
            )

        enc_node_c = urllib.parse.quote("主机C")
        tree_c_init = http_get(base_url, f"/api/tree?node={enc_node_c}&refresh=1")
        res_attr_c = find_tree_node(tree_c_init, "/root/主机C/测试站组件/客观真值态势/协同收敛残差m")
        assert res_attr_c is not None and float(res_attr_c.get("data", {}).get("value", 99.0)) <= 5.0, (
            f"主机C 协同收敛残差m 属性未按仿真真值更新为已收敛态 (<=5.0): {res_attr_c}"
        )

        gate_canary_port, gate_canary_hits = open_canary()
        port_a = svc_ports[0]

        takeover_dsl = f"""
case "阶段二实机动态接替_快照隔离与本地门控拦截验证"
role ACTIVE_ESCORT_NODE = "主机B"
phase "测试执行" {{
  subscribe SUB_ESCORT from /主机B/测试站组件/客观真值态势/真值态势表 period 40ms, start 100ms before S_ANCHOR_A, duration 4800ms
  task S_ANCHOR_A on 主机A {{
    exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: {port_a}, timeout_ms: 200 }}
  }}
  wait S_HOLD_TAKEOVER 4500ms
}}
cleanup {{
  task C_STOP_SIM_B on 主机B {{
    exec /测试站组件/仿真运行控制/停止仿真进程
  }}
  task C_STOP_SIM_C on 主机C {{
    exec /测试站组件/仿真运行控制/停止仿真进程
  }}
}}
""".strip()

        takeover_start = http_post(
            base_url,
            "/api/runs/start",
            {"dsl_text": takeover_dsl, "dispatch_mode": "predispatch"},
        )
        assert takeover_start.get("ok") is True, f"启动 Part 1B 实机动态接替测试失败: {takeover_start}"
        takeover_run_id = takeover_start["run_id"]

        # Wait until 主机B collects >= 19 rows under snapshot_seq = 1
        enc_run_1b = urllib.parse.quote(takeover_run_id)
        enc_node_b = urllib.parse.quote("主机B")
        snap1_pre_api: List[Dict[str, Any]] = []
        deadline = time.monotonic() + 4.0
        while time.monotonic() < deadline:
            q_res = http_get(
                base_url,
                f"/api/runs/table-window-rows?run_id={enc_run_1b}&snapshot_seq=1&node_name={enc_node_b}",
            )
            snap1_pre_api = q_res.get("rows", []) or []
            if len(snap1_pre_api) >= expected_truth_rows:
                break
            time.sleep(0.1)
        assert len(snap1_pre_api) >= expected_truth_rows, (
            f"接替前主机B (snapshot_seq=1) 采集行数不足 {expected_truth_rows}: count={len(snap1_pre_api)}"
        )

        # Snapshot pre-takeover SQLite rows for 主机B (snapshot_seq=1) by primary key id
        with sqlite3.connect(str(sqlite_db_path)) as conn:
            pre_db_snap1 = conn.execute(
                """
                SELECT id, snapshot_seq, sub_id, node_name, table_path, row_cursor,
                       source_timestamp_ms, collect_timestamp_ms, row_json
                FROM table_window_rows
                WHERE run_id = ? AND snapshot_seq = 1 AND node_name = '主机B'
                ORDER BY id ASC;
                """,
                (takeover_run_id,),
            ).fetchall()
        assert len(pre_db_snap1) >= expected_truth_rows, (
            f"SQLite 中接替前 snapshot_seq=1 行数不足 {expected_truth_rows}: {len(pre_db_snap1)}"
        )
        pre_snap1_by_id = {int(r[0]): r for r in pre_db_snap1}

        # Trigger live POST /api/dynamic/replan switching ACTIVE_ESCORT_NODE: 主机B -> 主机C
        gated_shard_c = {
            "shard_id": "SHARD_C_GATED_PERTURB",
            "step_id": "SHARD_C_GATED_PERTURB",
            "item_id": "ITEM_C_GATED_PERTURB",
            "name": "替补节点C触发前收敛门控抗扰分片",
            "run_id": takeover_run_id,
            "stage": "测试执行",
            "node_name": "主机C",
            "offset_from_N_ms": 250,
            "guard_window_ms": 80,
            "optional": True,
            "side_effect": "reversible_pair",
            "test_item": "替补节点收敛后冗余抗扰",
            "action": "command",
            "category": "command",
            "path": "/root/主机C/测试站组件/测试输入控制/检测TCP端口",
            "gate_condition_tree": {
                "kind": "compare",
                "path": "/root/主机C/测试站组件/客观真值态势/协同收敛残差m",
                "op": ">",
                "expected": 10.0,
            },
            "step": {
                "type": "step",
                "step_id": "SHARD_C_GATED_PERTURB",
                "name": "替补节点C触发前收敛门控抗扰分片",
                "node_name": "主机C",
                "action": "command",
                "category": "command",
                "path": "/root/主机C/测试站组件/测试输入控制/检测TCP端口",
                "args": {
                    "host": "127.0.0.1",
                    "port": gate_canary_port,
                    "timeout_ms": 200,
                },
                "optional": True,
                "side_effect": "reversible_pair",
                "test_item": "替补节点收敛后冗余抗扰",
                "gate_condition_tree": {
                    "kind": "compare",
                    "path": "/root/主机C/测试站组件/客观真值态势/协同收敛残差m",
                    "op": ">",
                    "expected": 10.0,
                },
            },
        }

        live_replan_req = {
            "run_id": takeover_run_id,
            "stage": "测试执行",
            "execute_dispatch": True,
            "fault_node": "主机B",
            "takeover_node": "主机C",
            "target_param": "ACTIVE_ESCORT_NODE",
            "readiness_checks": [
                {
                    "name": "主机C业务进程运行就绪",
                    "layer": "process",
                    "path": "/root/主机C/被测软件/宿主与进程状态/业务进程状态",
                    "op": "==",
                    "expected": "running",
                    "condition_tree": {
                        "kind": "compare",
                        "path": "/root/主机C/被测软件/宿主与进程状态/业务进程状态",
                        "op": "==",
                        "expected": "running",
                    },
                },
                {
                    "name": "主机C探测服务端口可达",
                    "layer": "port",
                    "path": "/root/主机C/被测软件/端口与接口状态/服务端口可达",
                    "op": "==",
                    "expected": True,
                    "condition_tree": {
                        "kind": "compare",
                        "path": "/root/主机C/被测软件/端口与接口状态/服务端口可达",
                        "op": "==",
                        "expected": True,
                    },
                },
                {
                    "name": "主机C客观真值态势表持续刷新就绪",
                    "layer": "datatable",
                    "table_freshness_path": "/root/主机C/测试站组件/客观真值态势/真值态势表",
                    "table_path": "/root/主机C/测试站组件/客观真值态势/真值态势表",
                    "min_rows": 1,
                },
            ],
            "stop_old_subscriptions": [
                {
                    "sub_id": "SUB_ESCORT",
                    "node_name": "主机B",
                    "table_path": "/root/主机B/测试站组件/客观真值态势/真值态势表",
                    "snapshot_seq": 1,
                }
            ],
            "new_subscriptions": [
                {
                    "sub_id": "SUB_ESCORT",
                    "node_name": "主机C",
                    "table_path": "/root/主机C/测试站组件/客观真值态势/真值态势表",
                    "from_cursor": -1,
                    "poll_interval_ms": 40,
                    "cover_ms": 2200,
                }
            ],
            "new_shards": [gated_shard_c],
        }

        live_replan_res = http_post(base_url, "/api/dynamic/replan", live_replan_req)
        assert live_replan_res.get("ok") is True, f"[Part 1B] 实机动态接替 replan 失败: {live_replan_res}"

        new_snap_seq = live_replan_res.get("snapshot_seq", live_replan_res.get("new_snapshot_seq"))
        assert int(new_snap_seq or 0) == 2, f"[Part 1B] 接替后 snapshot_seq 应由 1 递增为 2: {live_replan_res}"
        if isinstance(live_replan_res.get("parameters"), dict) and "ACTIVE_ESCORT_NODE" in live_replan_res["parameters"]:
            assert live_replan_res["parameters"]["ACTIVE_ESCORT_NODE"] == "主机C", (
                f"ACTIVE_ESCORT_NODE 未重绑定至主机C: {live_replan_res}"
            )

        wait_run_finish(base_url, takeover_run_id, timeout_s=25.0)
        assert gate_canary_hits[0] == 0, (
            f"[Part 1B] 主机C 本地门控未拦截已提前收敛的扰动分片! gate_canary_hits={gate_canary_hits[0]}"
        )

        # Verify SQLite snapshot_seq=1 (主机B intact) vs snapshot_seq=2 (主机C new rows) & test_item_outcomes
        with sqlite3.connect(str(sqlite_db_path)) as conn:
            post_db_snap1 = conn.execute(
                """
                SELECT id, snapshot_seq, sub_id, node_name, table_path, row_cursor,
                       source_timestamp_ms, collect_timestamp_ms, row_json
                FROM table_window_rows
                WHERE run_id = ? AND snapshot_seq = 1
                ORDER BY id ASC;
                """,
                (takeover_run_id,),
            ).fetchall()

            post_db_snap2 = conn.execute(
                """
                SELECT id, snapshot_seq, sub_id, node_name, table_path, row_cursor,
                       source_timestamp_ms, collect_timestamp_ms, row_json
                FROM table_window_rows
                WHERE run_id = ? AND snapshot_seq = 2
                ORDER BY id ASC;
                """,
                (takeover_run_id,),
            ).fetchall()

            db_outcomes_1b = conn.execute(
                """
                SELECT item_id, item_name, exec_status, timing_outcome, detail
                FROM test_item_outcomes
                WHERE run_id = ?
                ORDER BY id ASC;
                """,
                (takeover_run_id,),
            ).fetchall()

        post_snap1_by_id = {int(r[0]): r for r in post_db_snap1}
        for orig_id, orig_tuple in pre_snap1_by_id.items():
            assert orig_id in post_snap1_by_id, f"snapshot_seq=1 历史行 id={orig_id} 被意外删除!"
            assert post_snap1_by_id[orig_id] == orig_tuple, (
                f"snapshot_seq=1 历史行 id={orig_id} 被篡改: before={orig_tuple}, after={post_snap1_by_id[orig_id]}"
            )
        assert all(r[3] == "主机B" for r in post_db_snap1), (
            f"snapshot_seq=1 中混入了非主机B数据行: {[r[3] for r in post_db_snap1 if r[3] != '主机B']}"
        )

        assert len(post_db_snap2) >= expected_truth_rows, (
            f"接替后主机C (snapshot_seq=2) 采集行数不足 {expected_truth_rows}: count={len(post_db_snap2)}"
        )
        assert all(r[3] == "主机C" and r[4] == "/root/主机C/测试站组件/客观真值态势/真值态势表" for r in post_db_snap2), (
            f"snapshot_seq=2 行归属异常 (应全属主机C): {post_db_snap2[:3]}"
        )
        assert any("替补接替节点C_平台" in r[8] for r in post_db_snap2), (
            f"snapshot_seq=2 行内容未包含主机C专属仿真平台记录: {post_db_snap2[:3]}"
        )

        run_detail_1b = http_get(base_url, f"/api/runs/detail?run_id={enc_run_1b}")
        gated_step_logs = [
            s
            for s in run_detail_1b.get("step_logs", [])
            if s.get("step_id") == "SHARD_C_GATED_PERTURB" and s.get("node_name") == "主机C"
        ]
        assert len(gated_step_logs) >= 1, (
            f"step_logs 中未找到主机C门控分片 SHARD_C_GATED_PERTURB 记录: {run_detail_1b.get('step_logs')}"
        )

        api_outcomes_1b = http_get(
            base_url, f"/api/runs/test-item-outcomes?run_id={enc_run_1b}"
        ).get("outcomes", [])
        precond_hits = [
            o for o in api_outcomes_1b if o.get("exec_status") == "CANCELLED_PRECOND_UNMET"
        ]
        assert len(precond_hits) >= 1 and any(r[2] == "CANCELLED_PRECOND_UNMET" for r in db_outcomes_1b), (
            f"test_item_outcomes 未记录主机C门控拦截结果 CANCELLED_PRECOND_UNMET: "
            f"api={api_outcomes_1b}, db={db_outcomes_1b}"
        )
        print(
            f"  [OK] Part 1B 实机接替验证通过: snapshot_seq 1->2，主机B snap1 保留 {len(post_db_snap1)} 行完整无篡改，"
            f"主机C snap2 独立入库 {len(post_db_snap2)} 行，门控拦截记录 CANCELLED_PRECOND_UNMET (canary_hits=0)"
        )

        # =====================================================================
        # [2/3] 三条操作副作用安全底线验证
        # =====================================================================
        print("\n=== [2/3] 三条操作副作用安全底线验证 ===")

        # ---- Rule ①: Guard-Window Online Cancellation ----
        near_canary_port, near_canary_hits = open_canary()
        far_canary_port, far_canary_hits = open_canary()

        rule1_spec = {
            "case_name": "安全底线1_保护窗内外分片在线撤回边界验证",
            "stages": {
                "环境准备": [],
                "测试执行": [
                    {
                        "type": "step",
                        "step_id": "S_NEAR",
                        "name": "已落入200ms保护窗临近分片",
                        "node_name": "主机B",
                        "action": "command",
                        "category": "command",
                        "path": "/root/主机B/测试站组件/测试输入控制/检测TCP端口",
                        "args": {"host": "127.0.0.1", "port": near_canary_port, "timeout_ms": 200},
                        "time_window": {"at_least_ms": 10, "at_most_ms": 150, "after_step_id": ""},
                        "guard_window_ms": 200,
                        "side_effect": "readonly",
                        "test_item": "保护窗内临近探测",
                    },
                    {
                        "type": "step",
                        "step_id": "S_FAR",
                        "name": "80ms保护窗外远期2500ms分片",
                        "node_name": "主机B",
                        "action": "command",
                        "category": "command",
                        "path": "/root/主机B/测试站组件/测试输入控制/检测TCP端口",
                        "args": {"host": "127.0.0.1", "port": far_canary_port, "timeout_ms": 200},
                        "time_window": {"at_least_ms": 2500, "at_most_ms": 3000, "after_step_id": ""},
                        "guard_window_ms": 80,
                        "side_effect": "reversible_pair",
                        "test_item": "保护窗外远期动作",
                    },
                ],
                "环境清理": [],
            },
        }

        # With predispatch_lead_ms=50 and S_NEAR target_ref_ms=10 => S_NEAR is at +60ms (< guard_window_ms=200ms!),
        # while S_FAR is at +2550ms (well outside guard_window_ms=80ms!)
        r1_start = http_post(
            base_url,
            "/api/runs/start",
            {"spec": rule1_spec, "dispatch_mode": "predispatch", "predispatch_lead_ms": 50},
        )
        assert r1_start.get("ok") is True, f"[底线①] 启动预加载分片运行失败: {r1_start}"
        r1_run_id = r1_start["run_id"]

        # Wait briefly until shards are loaded on 主机B (~80ms, still >2.3s before S_FAR)
        r1_load_deadline = time.monotonic() + 1.2
        while time.monotonic() < r1_load_deadline:
            act_snap = http_get(base_url, "/api/runs/active").get("active_run", {})
            st_map = act_snap.get("step_statuses", {}) or {}
            if "S_FAR" in st_map and "S_NEAR" in st_map:
                break
            time.sleep(0.02)
        time.sleep(0.04)

        r1_cancel_res = http_post(
            base_url,
            "/api/dynamic/replan",
            {
                "run_id": r1_run_id,
                "execute_dispatch": True,
                "fault_node": "主机B",
                "takeover_node": "主机C",
                "target_param": "ACTIVE_ESCORT_NODE",
                "cancel_shard_ids": ["S_FAR", "S_NEAR"],
                "old_node_shards": [
                    {
                        "shard_id": "S_FAR",
                        "step_id": "S_FAR",
                        "node_name": "主机B",
                        "guard_window_ms": 80,
                        "side_effect": "reversible_pair",
                        "test_item": "保护窗外远期动作",
                    },
                    {
                        "shard_id": "S_NEAR",
                        "step_id": "S_NEAR",
                        "node_name": "主机B",
                        "guard_window_ms": 200,
                        "side_effect": "readonly",
                        "test_item": "保护窗内临近探测",
                    },
                ],
            },
        )
        assert r1_cancel_res.get("ok") is True, f"[底线①] 在线撤回请求失败: {r1_cancel_res}"
        cancelled_list, locked_list = extract_cancel_lists(r1_cancel_res)
        assert "S_FAR" in cancelled_list and "S_NEAR" not in cancelled_list, (
            f"[底线①] S_FAR 必须被在线安全取消 (cancelled_shards): got cancelled={cancelled_list}, res={r1_cancel_res}"
        )
        assert "S_NEAR" in locked_list and "S_FAR" not in locked_list, (
            f"[底线①] S_NEAR 已落入 200ms 保护窗，严禁强行撤回 (locked_or_executing_shards): "
            f"got locked={locked_list}, res={r1_cancel_res}"
        )

        # Wait past S_FAR's +2550ms scheduled trigger time to prove S_FAR never executes
        time.sleep(2.85)
        assert far_canary_hits[0] == 0, (
            f"[底线①] 已取消的远期分片 S_FAR 竟然仍被执行! far_canary_hits={far_canary_hits[0]}"
        )
        assert near_canary_hits[0] >= 1, (
            f"[底线①] 保护窗内未撤回分片 S_NEAR 应正常完成执行: near_canary_hits={near_canary_hits[0]}"
        )
        ensure_no_active_run(base_url)
        print(
            f"  [OK] 底线① 保护窗取消边界验证通过: cancelled_shards={cancelled_list} (S_FAR 零触发), "
            f"locked_or_executing_shards={locked_list} (S_NEAR 正常执行 hits={near_canary_hits[0]})"
        )

        # ---- Rule ②: Disconnected Node Unknown Terminal State non_idempotent Zero-Retransmit ----
        retransmit_canary_port, retransmit_canary_hits = open_canary()

        node_d_proc = node_procs["主机D"]
        node_d_proc.kill()
        node_d_proc.wait(timeout=4.0)
        wait_node_online_state(base_url, "主机D", expected_online=False, timeout_s=6.0)

        r2_now_ep = int(time.time() * 1000)
        candidate_retransmit_shard = {
            "shard_id": "S_NON_IDEMP_TASK_ASSIGN",
            "step_id": "S_NON_IDEMP_TASK_ASSIGN",
            "item_id": "ITEM_NON_IDEMP_ASSIGN",
            "retransmit_of": "S_NON_IDEMP_TASK_ASSIGN",
            "name": "非幂等协同任务指派重发候选分片",
            "node_name": "主机C",
            "target_epoch_ms": r2_now_ep + 150,
            "target_ref_ms": 150,
            "side_effect": "non_idempotent",
            "test_item": "非幂等协同任务指派",
            "action": "command",
            "category": "command",
            "path": "/root/主机C/测试站组件/测试输入控制/检测TCP端口",
            "step": {
                "type": "step",
                "step_id": "S_NON_IDEMP_TASK_ASSIGN",
                "name": "非幂等协同任务指派重发候选分片",
                "node_name": "主机C",
                "action": "command",
                "category": "command",
                "path": "/root/主机C/测试站组件/测试输入控制/检测TCP端口",
                "args": {
                    "host": "127.0.0.1",
                    "port": retransmit_canary_port,
                    "timeout_ms": 200,
                },
                "side_effect": "non_idempotent",
                "test_item": "非幂等协同任务指派",
            },
        }

        r2_res = http_post(
            base_url,
            "/api/dynamic/replan",
            {
                "run_id": takeover_run_id,
                "execute_dispatch": True,
                "fault_node": "主机D",
                "takeover_node": "主机C",
                "target_param": "ACTIVE_PEER_NODE",
                "old_node_shards": [
                    {
                        "shard_id": "S_NON_IDEMP_TASK_ASSIGN",
                        "step_id": "S_NON_IDEMP_TASK_ASSIGN",
                        "item_id": "ITEM_NON_IDEMP_ASSIGN",
                        "name": "非幂等协同任务指派",
                        "node_name": "主机D",
                        "side_effect": "non_idempotent",
                        "terminal_state_known": False,
                        "test_item": "非幂等协同任务指派",
                    }
                ],
                "new_shards": [candidate_retransmit_shard],
            },
            allow_http_error=True,
        )

        assert r2_res.get("ok") is True, f"[底线②] 失联节点重规划调用失败: {r2_res}"
        _, _, r2_outcomes = extract_replan_stn_fields(r2_res)
        retransmit_blocked = bool(r2_res.get("retransmit_blocked", False))
        for act_it in r2_res.get("old_shard_actions", []) or []:
            if isinstance(act_it, dict) and act_it.get("retransmit_blocked") is True:
                retransmit_blocked = True
        for o in r2_outcomes:
            if o.get("retransmit_blocked") is True:
                retransmit_blocked = True
        filtered_out = r2_res.get("filtered_out_shards", []) or []
        assert any(
            isinstance(f, dict) and f.get("reason") == "BLOCKED_UNKNOWN_NON_IDEMPOTENT"
            for f in filtered_out
        ), f"[底线②] 候选补发分片应被 BLOCKED_UNKNOWN_NON_IDEMPOTENT 拦截: {r2_res}"

        has_exec_unknown = any(o.get("exec_status") == "EXECUTION_UNKNOWN" for o in r2_outcomes)
        assert has_exec_unknown, f"[底线②] 失联未知终态 non_idempotent 项必须标记 EXECUTION_UNKNOWN: {r2_res}"
        assert retransmit_blocked is True, f"[底线②] 必须返回 retransmit_blocked == True 阻断补发: {r2_res}"

        time.sleep(0.55)
        assert retransmit_canary_hits[0] == 0, (
            f"[底线②] 未知终态 non_idempotent 指令严禁向主机C或主机D重发! hits={retransmit_canary_hits[0]}"
        )

        # Bring 主机D back online cleanly
        spawn_test_node("主机D", suffix="_restarted")
        wait_nodes_online(base_url, expected_count=4, timeout_s=10.0)
        print(
            "  [OK] 底线② 失联未知终态 non_idempotent 零重发验证通过: "
            "exec_status=EXECUTION_UNKNOWN, retransmit_blocked=True, 金丝雀重发命中=0"
        )

        # ---- Rule ③: Active Reversible Perturbation Locked to Original Host Monotonic Timer ----
        pid_b = worker_pids["主机B"]
        pid_c = worker_pids["主机C"]
        st_b0, st_b0_raw = read_proc_state(pid_b)
        st_c0, st_c0_raw = read_proc_state(pid_c)
        assert st_b0 in ("S", "R") and st_c0 in ("S", "R"), (
            f"[底线③] 初始业务进程状态异常: 主机B={st_b0_raw}, 主机C={st_c0_raw}"
        )

        pause_fault_res = http_post(
            base_url,
            "/api/manual/command",
            {
                "node_name": "主机B",
                "path": "/root/主机B/测试站组件/网络链路控制/暂停业务进程",
                "args": {"duration_ms": 2200},
            },
        )
        assert pause_fault_res.get("ok") is True, f"[底线③] 向主机B注入 2200ms 暂停业务进程故障失败: {pause_fault_res}"
        t_pause_injected = time.monotonic()
        fault_id_b = (pause_fault_res.get("data") or {}).get("fault_id", "fault_pause_b")

        st_b_paused, st_b_paused_raw = read_proc_state(pid_b)
        assert st_b_paused == "T", f"[底线③] 主机B业务进程未进入 T (stopped) 状态: {st_b_paused_raw}"

        # Immediately rebind ACTIVE_ESCORT_NODE from 主机B to 主机C while reversible fault is active on 主机B
        r3_res = http_post(
            base_url,
            "/api/dynamic/replan",
            {
                "execute_dispatch": True,
                "fault_node": "主机B",
                "takeover_node": "主机C",
                "target_param": "ACTIVE_ESCORT_NODE",
                "already_effective_reversible_fault": True,
                "old_node_shards": [
                    {
                        "shard_id": fault_id_b,
                        "node_name": "主机B",
                        "side_effect": "reversible_pair",
                        "already_effective_reversible_fault": True,
                        "duration_ms": 2200,
                    }
                ],
            },
        )
        assert r3_res.get("ok") is True, f"[底线③] 已生效故障期间执行角色重绑定 replan 失败: {r3_res}"
        host_locked_faults = r3_res.get("host_locked_reversible_faults", []) or []
        assert len(host_locked_faults) == 1 and host_locked_faults[0].get("recovery_locked_to_host") == "主机B", (
            f"[底线③] 已生效可逆故障恢复责任未锁定原宿主主机B: {r3_res}"
        )
        assert host_locked_faults[0].get("transferred_to_takeover_node") is False, (
            f"[底线③] 已生效可逆故障严禁迁移至接替节点: {r3_res}"
        )

        # Verify 主机B is STILL paused right after replan, 主机C is NEVER touched, and 主机B auto-resumes ~2.2s
        st_b_after_replan, _ = read_proc_state(pid_b)
        st_c_after_replan, st_c_after_raw = read_proc_state(pid_c)
        assert st_b_after_replan == "T", "[底线③] 角色接替不应提前中断原宿主单调定时器尚未到期的状态"
        assert st_c_after_replan in ("S", "R"), f"[底线③] 替补主机C业务进程严禁被触碰暂停: {st_c_after_raw}"

        resumed_elapsed_s: Optional[float] = None
        poll_deadline = t_pause_injected + 4.2
        while time.monotonic() < poll_deadline:
            cur_c, cur_c_raw = read_proc_state(pid_c)
            assert cur_c in ("S", "R") and cur_c != "T", (
                f"[底线③] 观测期间替补主机C业务进程被非法暂停! PID={pid_c}, state={cur_c_raw}"
            )
            cur_b, _ = read_proc_state(pid_b)
            if cur_b in ("S", "R"):
                resumed_elapsed_s = time.monotonic() - t_pause_injected
                break
            time.sleep(0.05)

        assert resumed_elapsed_s is not None, (
            f"[底线③] 主机B业务进程未在 2.2s 到期后由本地 FaultRecoveryTimer 自动恢复! state={read_proc_state(pid_b)}"
        )
        assert 1.7 <= resumed_elapsed_s <= 3.8, (
            f"[底线③] 主机B单调时钟恢复耗时偏离 2.2s 预期区间: {resumed_elapsed_s:.2f}s"
        )

        tree_b_recovered = http_get(base_url, f"/api/tree?node={enc_node_b}&refresh=1")
        active_faults_b = find_tree_node(tree_b_recovered, "/root/主机B/测试站组件/网络链路控制/当前激活故障数")
        assert active_faults_b is not None and int(active_faults_b.get("data", {}).get("value", -1)) == 0, (
            f"[底线③] 主机B故障自动恢复后当前激活故障数应归零: {active_faults_b}"
        )
        print(
            f"  [OK] 底线③ 已生效可逆扰动锁定原物理宿主单调时钟验证通过: "
            f"主机C PID={pid_c} 全程未受影响 (S/R)，主机B PID={pid_b} 在 +{resumed_elapsed_s:.2f}s 准点自动解冻恢复"
        )

        # =====================================================================
        # [3/3] 七类受控真值样本下的双端误差区间三维判定 vs 中心接收单点基线对比验证
        # =====================================================================
        print("\n=== [3/3] 七类受控真值样本下的双端误差区间三维判定 vs 中心接收单点基线对比验证 ===")

        common_window_cfg = {
            "biz_deadline_ms": 500.0,
            "extended_observe_ms": 1500.0,
        }

        controlled_samples: List[Dict[str, Any]] = [
            # 样本① 按时响应但管理网晚回传: s=350ms, [315, 385] <= 500 vs dt_center=635ms > 500
            {
                **common_window_cfg,
                "item_id": "SAMPLE_1_ON_TIME_LATE_REPORT",
                "item_name": "样本①_按时响应但管理网晚回传",
                "stimulus_effective": True,
                "functional_pass": True,
                "t_in_src_ms": 1000,
                "t_out_src_ms": 1350,
                "eps_in_ms": 10.0,
                "eps_out_ms": 10.0,
                "delta_in_ms": 15.0,
                "delta_out_ms": 15.0,
                "t_in_center_ms": 1005,
                "t_out_center_ms": 1640,
            },
            # 样本② 激励回读滞后掩盖下的真实超时: s=530ms, dt_min=504 > 500 vs dt_center=425ms <= 500
            {
                **common_window_cfg,
                "item_id": "SAMPLE_2_MASKED_TRUE_TIMEOUT",
                "item_name": "样本②_激励回读滞后掩盖下的真实超时",
                "stimulus_effective": True,
                "functional_pass": True,
                "functional_recovered_in_ext": True,
                "t_in_src_ms": 1000,
                "t_out_src_ms": 1530,
                "eps_in_ms": 8.0,
                "eps_out_ms": 8.0,
                "delta_in_ms": 60.0,
                "delta_out_ms": 10.0,
                "t_in_center_ms": 1120,
                "t_out_center_ms": 1545,
            },
            # 样本③ 扩展观察期内超时晚恢复: s=1150ms, dt_min=1110 > 500, functional_recovered_in_ext=True
            {
                **common_window_cfg,
                "item_id": "SAMPLE_3_EXT_LATE_RECOVERY",
                "item_name": "样本③_扩展观察期内超时晚恢复",
                "stimulus_effective": True,
                "functional_pass": True,
                "functional_pass_within_deadline": False,
                "functional_recovered_in_ext": True,
                "t_in_src_ms": 1000,
                "t_out_src_ms": 2150,
                "eps_in_ms": 10.0,
                "eps_out_ms": 10.0,
                "delta_in_ms": 20.0,
                "delta_out_ms": 20.0,
                "t_in_center_ms": 1010,
                "t_out_center_ms": 2170,
            },
            # 样本④ 落入 [dt_min=445, dt_max=525] 时钟误差临界带 vs dt_center=485 <= 500
            {
                **common_window_cfg,
                "item_id": "SAMPLE_4_CRITICAL_BAND_INCONCLUSIVE",
                "item_name": "样本④_落入时钟误差临界带",
                "stimulus_effective": True,
                "functional_pass": True,
                "t_in_src_ms": 1000,
                "t_out_src_ms": 1485,
                "eps_in_ms": 15.0,
                "eps_out_ms": 15.0,
                "delta_in_ms": 10.0,
                "delta_out_ms": 10.0,
                "t_in_center_ms": 1000,
                "t_out_center_ms": 1485,
            },
            # 样本⑤ 前置受控激励未实际生效: stimulus_effective=False
            {
                **common_window_cfg,
                "item_id": "SAMPLE_5_STIMULUS_NOT_EFFECTIVE",
                "item_name": "样本⑤_前置受控激励未实际生效",
                "stimulus_effective": False,
                "functional_pass": False,
                "t_in_src_ms": 1000,
                "t_out_src_ms": 0,
                "eps_in_ms": 10.0,
                "eps_out_ms": 10.0,
                "delta_in_ms": 10.0,
                "delta_out_ms": 10.0,
                "t_in_center_ms": 1000,
                "t_out_center_ms": 2500,
            },
            # 样本⑥ 扩展观察期结束全程功能未恢复: stimulus_effective=True, functional_pass=False
            {
                **common_window_cfg,
                "item_id": "SAMPLE_6_TOTAL_FUNCTIONAL_FAIL",
                "item_name": "样本⑥_扩展观察期结束全程功能未恢复",
                "stimulus_effective": True,
                "functional_pass": False,
                "functional_pass_within_deadline": False,
                "functional_recovered_in_ext": False,
                "t_in_src_ms": 1000,
                "t_out_src_ms": 0,
                "eps_in_ms": 10.0,
                "eps_out_ms": 10.0,
                "delta_in_ms": 10.0,
                "delta_out_ms": 10.0,
                "t_in_center_ms": 1000,
                "t_out_center_ms": 2600,
            },
            # 样本⑦ 关键观测窗口采样断流缺口: [1050, 1250, 2420] -> 1170ms gap > 400ms!
            {
                **common_window_cfg,
                "item_id": "SAMPLE_7_OBS_STREAM_DROPOUT",
                "item_name": "样本⑦_关键观测窗口采样断流缺口",
                "stimulus_effective": True,
                "functional_pass": True,
                "t_in_src_ms": 1000,
                "t_out_src_ms": 1320,
                "eps_in_ms": 8.0,
                "eps_out_ms": 8.0,
                "delta_in_ms": 10.0,
                "delta_out_ms": 10.0,
                "obs_window_start_ms": 1000,
                "obs_window_end_ms": 2500,
                "max_allowed_gap_ms": 400.0,
                "observation_timestamps_ms": [1050, 1250, 2420],
                "t_in_center_ms": 1000,
                "t_out_center_ms": 1330,
            },
        ]

        for smp in controlled_samples:
            for canonical_k, short_k in (
                ("t_in_src_ms", "t_in_src"),
                ("t_out_src_ms", "t_out_src"),
                ("eps_in_ms", "eps_in"),
                ("eps_out_ms", "eps_out"),
                ("delta_in_ms", "delta_in"),
                ("delta_out_ms", "delta_out"),
                ("t_in_center_ms", "t_in_center"),
                ("t_out_center_ms", "t_out_center"),
            ):
                if canonical_k in smp:
                    smp.setdefault(short_k, smp[canonical_k])

        # First verify batch comparison endpoint support: POST /api/verdict/evaluate {"samples": [...]}
        batch_eval_res = http_post(
            base_url,
            "/api/verdict/evaluate",
            {"samples": controlled_samples},
            allow_http_error=True,
        )
        pairs_by_idx: List[Tuple[Dict[str, Any], Dict[str, Any]]] = []
        if batch_eval_res.get("ok") is True:
            batch_items: Optional[List[Any]] = None
            for k in ("results", "comparisons", "items", "evaluations"):
                if isinstance(batch_eval_res.get(k), list) and len(batch_eval_res[k]) == 7:
                    batch_items = batch_eval_res[k]
                    break
            if batch_items is not None:
                for entry in batch_items:
                    pairs_by_idx.append(extract_verdict_pair(entry))
            elif (
                isinstance(batch_eval_res.get("layered_3d"), list)
                and isinstance(batch_eval_res.get("single_point_baseline"), list)
                and len(batch_eval_res["layered_3d"]) == 7
            ):
                for l_it, b_it in zip(batch_eval_res["layered_3d"], batch_eval_res["single_point_baseline"]):
                    pairs_by_idx.append((l_it, b_it))

        if len(pairs_by_idx) != 7:
            pairs_by_idx = [evaluate_single_verdict_sample(base_url, s) for s in controlled_samples]
        else:
            # Also verify single-sample evaluation mode on Sample ①
            s1_l, s1_b = evaluate_single_verdict_sample(base_url, controlled_samples[0])
            assert s1_l.get("timing_outcome") == "PASS_ON_TIME" and s1_b.get("timing_outcome") != "PASS_ON_TIME"

        # 样本① 校验
        l1, b1 = pairs_by_idx[0]
        assert l1.get("timing_outcome") == "PASS_ON_TIME", f"样本① layered_3d 应判 PASS_ON_TIME: {l1}"
        assert math.isclose(float(l1.get("dt_min_ms", -1)), 315.0, abs_tol=1e-3), f"样本① dt_min 应为 315: {l1}"
        assert math.isclose(float(l1.get("dt_max_ms", -1)), 385.0, abs_tol=1e-3), f"样本① dt_max 应为 385: {l1}"
        assert b1.get("timing_outcome") != "PASS_ON_TIME", (
            f"样本① 单点基线 (dt_center=635ms>500ms) 应复现误判超时，实测: {b1}"
        )
        print(
            f"  [OK] 样本① 按时响应晚回传: layered_3d=[{l1.get('dt_min_ms')}, {l1.get('dt_max_ms')}]ms -> "
            f"{l1.get('timing_outcome')} vs 单点基线误判={b1.get('timing_outcome')}"
        )

        # 样本② 校验
        l2, b2 = pairs_by_idx[1]
        assert l2.get("timing_outcome") == "FAIL_TIMEOUT_LATE", f"样本② layered_3d 应判 FAIL_TIMEOUT_LATE: {l2}"
        assert bool(l2.get("late_recovered")) is True, f"样本② layered_3d.late_recovered 应为 True: {l2}"
        assert math.isclose(float(l2.get("dt_min_ms", -1)), 504.0, abs_tol=1e-3), f"样本② dt_min 应为 504: {l2}"
        assert b2.get("timing_outcome") == "PASS_ON_TIME", (
            f"样本② 单点基线 (dt_center=425ms<=500ms) 应复现漏判超时(PASS_ON_TIME)，实测: {b2}"
        )
        print(
            f"  [OK] 样本② 激励回读滞后掩盖真实超时: layered_3d dt_min={l2.get('dt_min_ms')}ms -> "
            f"{l2.get('timing_outcome')} (late_recovered=True) vs 单点基线漏判={b2.get('timing_outcome')}"
        )

        # 样本③ 校验
        l3, _b3 = pairs_by_idx[2]
        assert bool(l3.get("functional_pass")) is True, f"样本③ functional_pass 应为 True: {l3}"
        assert bool(l3.get("late_recovered")) is True, f"样本③ late_recovered 应为 True: {l3}"
        assert l3.get("timing_outcome") == "FAIL_TIMEOUT_LATE", f"样本③ timing_outcome 应为 FAIL_TIMEOUT_LATE: {l3}"
        assert math.isclose(float(l3.get("dt_min_ms", -1)), 1110.0, abs_tol=1e-3), f"样本③ dt_min 应为 1110: {l3}"
        print(
            f"  [OK] 样本③ 扩展观察期超时晚恢复: functional_pass=True, late_recovered=True, "
            f"dt_min={l3.get('dt_min_ms')}ms -> {l3.get('timing_outcome')}"
        )

        # 样本④ 校验
        l4, b4 = pairs_by_idx[3]
        assert math.isclose(float(l4.get("dt_min_ms", -1)), 445.0, abs_tol=1e-3), f"样本④ dt_min 应为 445: {l4}"
        assert math.isclose(float(l4.get("dt_max_ms", -1)), 525.0, abs_tol=1e-3), f"样本④ dt_max 应为 525: {l4}"
        assert l4.get("timing_outcome") == "INCONCLUSIVE_TIMING", f"样本④ 跨界临界带应判 INCONCLUSIVE_TIMING: {l4}"
        assert b4.get("timing_outcome") == "PASS_ON_TIME", (
            f"样本④ 单点基线 (dt_center=485ms<=500ms) 应复现盲目自信误判 PASS_ON_TIME，实测: {b4}"
        )
        print(
            f"  [OK] 样本④ 时钟误差临界带跨界: layered_3d=[{l4.get('dt_min_ms')}, {l4.get('dt_max_ms')}]ms -> "
            f"{l4.get('timing_outcome')} vs 单点基线盲目判定={b4.get('timing_outcome')}"
        )

        # 样本⑤ 校验
        l5, b5 = pairs_by_idx[4]
        assert l5.get("exec_status") == "STIMULUS_FAILED", f"样本⑤ exec_status 应为 STIMULUS_FAILED: {l5}"
        assert bool(l5.get("stimulus_valid", True)) is False, f"样本⑤ stimulus_valid 应为 False: {l5}"
        assert l5.get("timing_outcome") == "STIMULUS_NOT_EFFECTIVE", (
            f"样本⑤ timing_outcome 应为 STIMULUS_NOT_EFFECTIVE: {l5}"
        )
        assert b5.get("timing_outcome") == "FAIL_FUNCTIONAL", (
            f"样本⑤ 单点基线应复现将激励未生效错误归咎于被测系统 FAIL_FUNCTIONAL，实测: {b5}"
        )
        print(
            f"  [OK] 样本⑤ 前置受控激励未生效: exec_status={l5.get('exec_status')}, stimulus_valid=False, "
            f"outcome={l5.get('timing_outcome')} vs 单点基线错误归因={b5.get('timing_outcome')}"
        )

        # 样本⑥ 校验
        l6, _b6 = pairs_by_idx[5]
        assert bool(l6.get("functional_pass", True)) is False, f"样本⑥ functional_pass 应为 False: {l6}"
        assert l6.get("timing_outcome") == "FAIL_FUNCTIONAL", f"样本⑥ timing_outcome 应为 FAIL_FUNCTIONAL: {l6}"
        print(
            f"  [OK] 样本⑥ 扩展观察期结束全程未恢复: functional_pass=False -> {l6.get('timing_outcome')}"
        )

        # 样本⑦ 校验
        l7, b7 = pairs_by_idx[6]
        assert l7.get("timing_outcome") == "INSUFFICIENT_OBSERVATION", (
            f"样本⑦ 1170ms>400ms 采样断流缺口应判 INSUFFICIENT_OBSERVATION: {l7}"
        )
        assert b7.get("timing_outcome") == "PASS_ON_TIME", (
            f"样本⑦ 单点基线忽略采样断流缺口应复现虚假 PASS_ON_TIME，实测: {b7}"
        )
        print(
            f"  [OK] 样本⑦ 关键观测窗口采样断流缺口 (1170ms>400ms): layered_3d={l7.get('timing_outcome')} "
            f"vs 单点基线忽略断流误判={b7.get('timing_outcome')}"
        )

    except Exception:
        failed = True
        dump_logs_on_failure(tmpdir)
        raise
    finally:
        for srv, stop_ev in canary_resources:
            stop_ev.set()
            try:
                srv.close()
            except Exception:
                pass

        all_procs: List[subprocess.Popen] = []
        if center_proc is not None:
            all_procs.append(center_proc)
        all_procs.extend(reversed(list(node_procs.values())))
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
        print("\nALL STAGE 2 DYNAMIC TAKEOVER, SAFETY BOTTOM-LINES & 3D LAYERED VERDICT GATES [1/3..3/3] PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
