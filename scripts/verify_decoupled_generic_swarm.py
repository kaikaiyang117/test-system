#!/usr/bin/env python3
"""
门禁二自动化验收脚本 (scripts/verify_decoupled_generic_swarm.py)：
在不重新编译任何 C++ 或前端代码的前提下，仅通过在临时目录生成一套全新的
「4 节点陆空无人车/无人机原生进程集群」JSON 配置：
  - 地面指控站 (runtime.mode="process", VIS)
  - 侦察无人机A (runtime.mode="process", RPI)
  - 协同无人车B (runtime.mode="process", RPI)
  - 环境真值节点 (SIM, libsim_replay_ext.so, 自定义真值属性与独立 mock simulator)
拉起 1 个 test_center + 4 个 test_node（使用独立高位端口），编译并运行包含
周期采样、原生进程 CPU/内存读取、跨节点条件分支、后台事件触发、限时断言
与自定义二维跟踪误差评估的 .tdsl 脚本，校验：
  1. verdict == "PASS" 且 verdict_code == "PASS_ON_TIME"；
  2. 三个业务节点原生进程级 CPU% 与内存 MB 采样均有效且各节点数值独立；
  3. EventWatcher 触发记录写入 step_logs 且条件分支走通真分支；
  4. computed_metrics 准确产出自定义二维跟踪误差 RMSE / MAE / Max / 配对样本数；
  5. 测试结束干净回收全部临时进程与目录。
"""
from __future__ import annotations

import json
import os
import pathlib
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request
from typing import Any, Dict, List


REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent


def pick_free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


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
        raise RuntimeError(f"HTTP {err.code} on {path}: {body}") from err


def find_tree_node(root: Dict[str, Any], target_path: str) -> Dict[str, Any] | None:
    if not isinstance(root, dict):
        return None
    if root.get("path") == target_path:
        return root
    for ch in root.get("children", []) or []:
        hit = find_tree_node(ch, target_path)
        if hit is not None:
            return hit
    return None


def wait_run_finish(base_url: str, run_id: str, timeout_s: float = 30.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last_snap: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        time.sleep(0.25)
        last_snap = http_get(base_url, "/api/runs/active")["active_run"]
        if not last_snap.get("running", False) and last_snap.get("run_id") == run_id:
            return last_snap
    raise AssertionError(f"测试运行 {run_id} 超时未结束; last_snap={last_snap}")


def write_worker_script(path: pathlib.Path) -> None:
    path.write_text(
        """
import math
import os
import signal
import socket
import sys
import threading
import time

port = int(sys.argv[1])
mem_mb = int(sys.argv[2])
pid_file = sys.argv[3]
tag = sys.argv[4]

with open(pid_file, "w", encoding="utf-8") as f:
    f.write(str(os.getpid()))

stop_flag = False
def on_sig(_sig, _frm):
    global stop_flag
    stop_flag = True
signal.signal(signal.SIGTERM, on_sig)
signal.signal(signal.SIGINT, on_sig)

# Allocate deterministic memory footprint (~mem_mb MB) so process RSS is distinct per node
balloon = bytearray(mem_mb * 1024 * 1024)
for idx in range(0, len(balloon), 4096):
    balloon[idx] = (idx // 4096) & 0xFF

srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("127.0.0.1", port))
srv.listen(16)
srv.settimeout(0.2)

def tcp_loop():
    while not stop_flag:
        try:
            conn, _ = srv.accept()
            conn.close()
        except socket.timeout:
            continue
        except OSError:
            break

t = threading.Thread(target=tcp_loop, daemon=True)
t.start()

# Light periodic CPU activity so /proc/<pid>/stat cpu% is measurable and non-blocking
acc = 0.0
while not stop_flag:
    for i in range(1, 3500):
        acc += math.sin(i * 0.01)
    time.sleep(0.05)

srv.close()
""".lstrip(),
        encoding="utf-8",
    )


def write_mock_simulator_pkg(sim_root: pathlib.Path) -> None:
    pkg_dir = sim_root / "simulator"
    pkg_dir.mkdir(parents=True, exist_ok=True)
    (pkg_dir / "__init__.py").write_text("", encoding="utf-8")
    (pkg_dir / "__main__.py").write_text(
        """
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
    sim_s = round(time.monotonic() - t0, 2)
    env = {
        "schema_version": "0.1",
        "run_id": "generic-swarm-sim",
        "sim_time_ms": int(sim_s * 1000),
        "message_type": "sim.snapshot",
        "sequence": seq,
        "payload": {
            "sim_time_s": sim_s,
            "phase": {"phase_id": "TRACKING", "name": "协同跟踪阶段"},
            "clock": {"paused": False},
            "truth_target": {
                "target_id": "目标车辆X",
                "position_enu_m": [20.0, 25.0, 0.0],
                "speed_mps": 6.5,
                "heading_deg": 45.0,
                "status": "active",
            },
            "platforms": {
                "协同无人车B": {
                    "platform_id": "协同无人车B",
                    "role": "地面协同无人车",
                    "position_enu_m": [15.0, 22.0, 0.0],
                    "speed_mps": 4.2,
                    "heading_deg": 30.0,
                    "platform_status": "normal",
                }
            },
        },
    }
    sys.stdout.write(json.dumps(env, ensure_ascii=False) + "\\n")
    sys.stdout.flush()
    time.sleep(0.15)
""".lstrip(),
        encoding="utf-8",
    )


def main() -> int:
    build_dir = REPO_ROOT / "backend" / "build"
    center_bin = build_dir / "test_center"
    node_bin = build_dir / "test_node"
    assert center_bin.is_file() and node_bin.is_file(), f"缺少编译产物: {center_bin} / {node_bin}"

    tcp_port = pick_free_port()
    http_port = pick_free_port()
    ws_port = pick_free_port()
    ground_svc_port = pick_free_port()
    uav_svc_port = pick_free_port()
    ugv_svc_port = pick_free_port()
    base_url = f"http://127.0.0.1:{http_port}"

    tmpdir = pathlib.Path(tempfile.mkdtemp(prefix="generic_swarm_4nodes_"))
    procs: List[subprocess.Popen] = []

    try:
        worker_script = tmpdir / "mock_agent_worker.py"
        write_worker_script(worker_script)
        sim_root = tmpdir / "mock_sim_repo"
        write_mock_simulator_pkg(sim_root)

        # 1. Start 3 lightweight native background worker processes (different RSS footprints: 18MB, 28MB, 38MB)
        worker_specs = [
            ("地面指控站", "ground-station", "VIS", "地面指控", "#15803D", ground_svc_port, 18),
            ("侦察无人机A", "uav-alpha", "RPI", "空中侦察", "#2563EB", uav_svc_port, 28),
            ("协同无人车B", "ugv-bravo", "RPI", "地面协同", "#0D9488", ugv_svc_port, 38),
        ]
        for name, slug, ntype, cat_lbl, color, svc_port, mem_mb in worker_specs:
            pid_file = tmpdir / f"{slug}.pid"
            p = subprocess.Popen(
                [sys.executable, str(worker_script), str(svc_port), str(mem_mb), str(pid_file), slug],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            procs.append(p)

        # Wait for worker pid files & listening ports
        for name, slug, *_rest, svc_port, _mem in worker_specs:
            pf = tmpdir / f"{slug}.pid"
            deadline = time.monotonic() + 5.0
            while time.monotonic() < deadline:
                if pf.exists() and pf.read_text(encoding="utf-8").strip().isdigit():
                    break
                time.sleep(0.05)
            assert pf.exists(), f"原生测试进程 {name} 未写出 PID 文件"

        # 2. Generate brand-new 4-node non-Docker cluster_nodes.json & nodes/*.json in tmpdir
        cluster_cfg = {
            "version": "2.0.0",
            "description": "4节点陆空无人车/无人机原生进程异构集群 (无Docker免编译接入实测)",
            "center": {
                "host": "127.0.0.1",
                "http_port": http_port,
                "ws_port": ws_port,
                "tcp_mgmt_port": tcp_port,
            },
            "assembly_presets": [],
            "fault_clear_action": {
                "relative_command_path": "测试站组件/网络链路控制/清除全部故障"
            },
            "metric_rules": [
                {
                    "type": "spatial_error_2d",
                    "name_prefix": "陆空协同跟踪",
                    "derived_sample_path": "/root/中心评估指标/陆空协同跟踪误差m",
                    "truth_x_path": "/root/环境真值节点/测试站组件/客观真值态势/目标车辆东向真值m",
                    "truth_y_path": "/root/环境真值节点/测试站组件/客观真值态势/目标车辆北向真值m",
                    "candidate_sources": [
                        {
                            "node": "协同无人车B",
                            "x_path": "/root/协同无人车B/被测软件/宿主与进程状态/业务进程CPU占用率",
                            "y_path": "/root/协同无人车B/被测软件/宿主与进程状态/业务进程内存占用MB",
                        }
                    ],
                    "pair_window_ms": 600,
                    "min_dedup_interval_ms": 40,
                    "threshold": 40.0,
                    "unit": "m",
                    "rmse_metric_name": "陆空协同定位RMSE",
                    "mae_metric_name": "陆空协同平均误差MAE",
                    "max_metric_name": "陆空协同最大误差Max",
                    "count_metric_name": "陆空协同配对样本数",
                    "count_unit": "点",
                }
            ],
            "nodes": [],
        }

        node_configs: List[Dict[str, Any]] = []
        for name, slug, ntype, cat_lbl, color, svc_port, _mem in worker_specs:
            pid_file = str(tmpdir / f"{slug}.pid")
            ncfg = {
                "name": name,
                "slug": slug,
                "ip": "127.0.0.1",
                "host_ip": "127.0.0.1",
                "type": ntype,
                "category_label": cat_lbl,
                "lane_color": color,
                "role": f"{cat_lbl}原生进程节点",
                "runtime": {
                    "mode": "process",
                    "pid_file": pid_file,
                    "process_match": f"mock_agent_worker.py {svc_port}",
                },
                "monitored_ports": [
                    {
                        "label": "业务服务端口",
                        "attr": "服务端口可达",
                        "host": "127.0.0.1",
                        "port": svc_port,
                    }
                ],
                "center_host": "127.0.0.1",
                "center_tcp_port": tcp_port,
                "heartbeat_interval_ms": 1000,
                "plugin_so": "",
            }
            cluster_cfg["nodes"].append(ncfg)
            node_configs.append(ncfg)

        sim_node_cfg = {
            "name": "环境真值节点",
            "slug": "env-truth",
            "ip": "127.0.0.1",
            "host_ip": "127.0.0.1",
            "type": "SIM",
            "category_label": "物理环境真值源",
            "lane_color": "#D97706",
            "role": "陆空集群真值与快照仿真节点",
            "runtime": {"mode": "process"},
            "simulator_root": str(sim_root),
            "simulator_args": ["-m", "simulator", "--ipc"],
            "truth_target_default_id": "目标车辆X",
            "truth_target_attributes": [
                {"attr_name": "目标车辆东向真值m", "field": "east_m", "data_type": "Double", "default_value": 0.0},
                {"attr_name": "目标车辆北向真值m", "field": "north_m", "data_type": "Double", "default_value": 0.0},
                {"attr_name": "目标车辆速度mps", "field": "speed_mps", "data_type": "Double", "default_value": 0.0},
            ],
            "plugin_dir": str(build_dir),
            "plugin_so": "libsim_replay_ext.so",
            "center_host": "127.0.0.1",
            "center_tcp_port": tcp_port,
            "heartbeat_interval_ms": 1000,
        }
        cluster_cfg["nodes"].append(sim_node_cfg)
        node_configs.append(sim_node_cfg)

        cluster_cfg_path = tmpdir / "cluster_nodes.json"
        cluster_cfg_path.write_text(json.dumps(cluster_cfg, ensure_ascii=False, indent=2), encoding="utf-8")

        tc_dir = tmpdir / "testcases"
        tc_dir.mkdir(parents=True, exist_ok=True)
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
                    "sqlite_db_path": str(tmpdir / "generic_swarm.db"),
                    "heartbeat_timeout_ms": 10000,
                },
                ensure_ascii=False,
                indent=2,
            ),
            encoding="utf-8",
        )

        # 3. Start 1 test_center + 4 test_node
        center_log = open(tmpdir / "center.log", "w", encoding="utf-8")
        procs.append(
            subprocess.Popen(
                [str(center_bin), "--config", str(center_cfg_path)],
                stdout=center_log,
                stderr=subprocess.STDOUT,
            )
        )
        for _ in range(40):
            try:
                if http_get(base_url, "/api/health", timeout=1.5).get("ok"):
                    break
            except Exception:
                time.sleep(0.15)
        else:
            raise RuntimeError("临时 test_center 启动超时")

        for ncfg in node_configs:
            np_path = tmpdir / f"node_{ncfg['slug']}.json"
            np_path.write_text(json.dumps(ncfg, ensure_ascii=False, indent=2), encoding="utf-8")
            nlog = open(tmpdir / f"node_{ncfg['slug']}.log", "w", encoding="utf-8")
            procs.append(
                subprocess.Popen(
                    [str(node_bin), "--config", str(np_path)],
                    stdout=nlog,
                    stderr=subprocess.STDOUT,
                )
            )

        print(f"=== [1/4] 等待 4 节点陆空原生进程集群注册上线 (HTTP={http_port}, TCP={tcp_port}) ===")
        for _ in range(50):
            st = http_get(base_url, "/api/status", timeout=2.0)
            if st.get("online_count") == 4:
                break
            time.sleep(0.2)
        else:
            raise RuntimeError(f"4 节点上线超时: {http_get(base_url, '/api/status')}")

        cl = http_get(base_url, "/api/cluster")
        assert cl["config"].get("assembly_presets") == [], "新集群配置 assembly_presets 应为空数组"
        print("  [OK] 4 个异构非 Docker 节点已全部在线，/api/cluster 通用配置加载正确")

        # Verify distinct process-level CPU & memory attributes on the 3 worker nodes
        mem_by_node: Dict[str, float] = {}
        for name, *_rest in worker_specs:
            ntree = http_get(base_url, f"/api/tree?node={urllib.parse.quote(name)}&refresh=1")
            pstate = find_tree_node(ntree, f"/root/{name}/被测软件/宿主与进程状态/业务进程状态")
            pcpu = find_tree_node(ntree, f"/root/{name}/被测软件/宿主与进程状态/业务进程CPU占用率")
            pmem = find_tree_node(ntree, f"/root/{name}/被测软件/宿主与进程状态/业务进程内存占用MB")
            assert pstate is not None and pstate["data"]["value"] == "running", f"{name} 进程未处于 running: {pstate}"
            assert pcpu is not None and pmem is not None
            mval = float(pmem["data"]["value"])
            cval = float(pcpu["data"]["value"])
            mem_by_node[name] = mval
            print(f"  - {name:<8} | state=running | process_cpu={cval:.2f}% | process_mem={mval:.2f} MB")
            assert mval > 10.0, f"{name} 进程内存过低: {mval}"
        assert len({round(v, 1) for v in mem_by_node.values()}) == 3, f"三进程内存应独立区分: {mem_by_node}"

        # 4. Compile & execute comprehensive DSL on this brand-new 4-node cluster
        print("\n=== [2/4] 编译并执行涵盖周期采样、进程监控、分支、事件触发与二维误差评估的 .tdsl ===")
        dsl_text = f"""
case "陆空异构原生进程集群通用编排与二维跟踪误差验证"
param SIM_PROFILE = "generic_tracking"
param GROUND_PORT = {ground_svc_port}

setup {{
  task S_SIM on 环境真值节点 {{
    exec /测试站组件/仿真运行控制/启动仿真进程 with {{ profile: "${{SIM_PROFILE}}", autostart: true }}
  }}
  wait S_WAIT_TRUTH (/环境真值节点/测试站组件/客观真值态势/目标车辆东向真值m >= 10.0) timeout 5s
  assert S_PORT (/地面指控站/被测软件/端口与接口状态/服务端口可达 == true) within 5s
}}

phase "陆空协同进程监控与跟踪评估" {{
  subscribe from {{
    /地面指控站/被测软件/宿主与进程状态/业务进程CPU占用率,
    /侦察无人机A/被测软件/宿主与进程状态/业务进程CPU占用率,
    /协同无人车B/被测软件/宿主与进程状态/业务进程CPU占用率,
    /协同无人车B/被测软件/宿主与进程状态/业务进程内存占用MB,
    /环境真值节点/测试站组件/客观真值态势/目标车辆东向真值m,
    /环境真值节点/测试站组件/客观真值态势/目标车辆北向真值m
  }} period 400ms

  when W_UGV_MEM (/协同无人车B/被测软件/宿主与进程状态/业务进程内存占用MB > 10.0), delay 150ms {{
    task W_PING_GND on 地面指控站 {{
      exec /测试站组件/测试输入控制/检测TCP端口 with {{ host: "127.0.0.1", port: ${{GROUND_PORT}}, timeout_ms: 400 }}
    }}
  }}

  parallel P_PROC {{
    assert P_UAV (/侦察无人机A/被测软件/宿主与进程状态/业务进程状态 == "running") within 3s
    assert P_UGV (/协同无人车B/被测软件/宿主与进程状态/业务进程状态 == "running") within 3s
  }}

  if IF_ACTIVE (
    /地面指控站/被测软件/宿主与进程状态/业务进程状态 == "running" &&
    /环境真值节点/测试站组件/仿真运行控制/仿真进程状态 == "running"
  ) {{
    wait E_HOLD 2200ms
    assert E_CPU (/协同无人车B/被测软件/宿主与进程状态/业务进程CPU占用率 >= 0.0) within 3s
  }} else {{
    wait E_ALT 100ms
  }}
}}

cleanup {{
  task C_SIM on 环境真值节点 {{
    exec /测试站组件/仿真运行控制/停止仿真进程
  }}
  task C_CLR on 协同无人车B {{
    exec /测试站组件/网络链路控制/清除全部故障
  }}
}}
""".strip()

        comp = http_post(base_url, "/api/compiler/parse", {"dsl_text": dsl_text})
        assert comp.get("ok") is True, f"通用集群 DSL 编译失败: {comp}"
        rt = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": comp["flow_graph"]})
        assert rt.get("ok") is True, f"FlowGraph -> DSL 逆向转换失败: {rt}"

        start_res = http_post(base_url, "/api/runs/start", {"dsl_text": dsl_text})
        assert start_res.get("ok") is True, f"启动运行失败: {start_res}"
        run_id = start_res["run_id"]
        fin = wait_run_finish(base_url, run_id, timeout_s=30.0)
        detail = http_get(base_url, f"/api/runs/detail?run_id={urllib.parse.quote(run_id)}")

        run_row = detail["run"]
        print(
            f"  -> 运行结论: verdict={run_row['verdict']}, "
            f"category={run_row.get('verdict_category')}, code={run_row.get('verdict_code')}"
        )
        assert run_row["verdict"] == "PASS", f"预期 PASS，实测={detail}"
        assert run_row.get("verdict_code") == "PASS_ON_TIME", f"预期 PASS_ON_TIME，实测={run_row}"
        assert fin.get("branch_decisions", {}).get("IF_ACTIVE", {}).get("branch") == "then"

        step_logs = detail.get("step_logs", [])
        ev_logs = [s for s in step_logs if s.get("action_type") == "event_trigger"]
        assert len(ev_logs) == 1 and ev_logs[0].get("ok") is True, f"缺少 EventWatcher 触发记录: {step_logs}"
        print(f"  [OK] 条件分支命中 then 分支，EventWatcher 成功触发 [{ev_logs[0]['step_id']}]")

        # 5. Verify process-level CPU/memory samples & custom 2D error computed_metrics
        print("\n=== [3/4] 校验进程级 CPU/内存周期采样与自定义 metric_rules 二维跟踪 RMSE/MAE ===")
        samples = http_get(base_url, f"/api/runs/samples?run_id={urllib.parse.quote(run_id)}&limit=10000")["samples"]
        ugv_cpu_pts = [
            s for s in samples
            if s["node_name"] == "协同无人车B" and s["metric_path"].endswith("/业务进程CPU占用率")
        ]
        ugv_mem_pts = [
            s for s in samples
            if s["node_name"] == "协同无人车B" and s["metric_path"].endswith("/业务进程内存占用MB")
        ]
        derived_pts = [
            s for s in samples
            if s["node_name"] == "中心评估指标" and s["metric_path"] == "/root/中心评估指标/陆空协同跟踪误差m"
        ]
        assert len(ugv_cpu_pts) >= 4, f"进程 CPU 采样点不足: {len(ugv_cpu_pts)}"
        assert len(ugv_mem_pts) >= 4 and all(float(s["numeric_value"] or 0.0) > 10.0 for s in ugv_mem_pts)
        assert len(derived_pts) >= 4, f"自定义二维跟踪误差派生曲线采样点不足: {len(derived_pts)}"

        m_map = {m["metric_name"]: m for m in detail.get("computed_metrics", [])}
        print("  -> computed_metrics:", json.dumps(detail.get("computed_metrics", []), ensure_ascii=False))
        for k in ("陆空协同定位RMSE", "陆空协同平均误差MAE", "陆空协同最大误差Max", "陆空协同配对样本数"):
            assert k in m_map, f"缺少自定义 metric_rules 产出指标 {k}: {m_map}"
            assert float(m_map[k]["metric_value"]) > 0.0

        print("\n=== [4/4] 校验完毕，准备干净回收全部临时进程 ===")
    finally:
        for p in reversed(procs):
            if p.poll() is None:
                p.terminate()
        for p in reversed(procs):
            try:
                p.wait(timeout=4.0)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait(timeout=2.0)
        shutil.rmtree(tmpdir, ignore_errors=True)

    print("\nALL DECOUPLED GENERIC SWARM (4-NODE NON-DOCKER PROCESS CLUSTER) CHECKS PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
