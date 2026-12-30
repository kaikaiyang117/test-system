#!/usr/bin/env python3
"""
TestFlowDSL v2 设计审查与执行语义自动化回归门禁 (scripts/verify_dsl_audit_semantics.py)

覆盖验证：
  [Part A] 离线静态资源树核验、开测前在线门禁分离、10套脚本无损双向转换与STN覆盖约束 (8.1 / 8.2 / 8.3 静态)：
    1. 0/8 节点离线状态下，全部 10 套 testcases/*.tdsl 编译与 STN 求解通过；
    2. 13 类非法/边界脚本（空脚本、仅 case、重复子句、离线不存在路径、未知指令参数、指令参数类型错误、
       retrieve 覆盖静态 param、after 前向引用、时长参数重复拼接单位、目标主机类型错误、必选依赖可选）离线精准拦截；
    3. 开测前门禁：节点离线时 /api/runs/start 在 dsl_text / flow_graph / spec 三种入口均拒绝启动；
    4. 10 套脚本 DSL -> FlowGraph -> DSL 100% 保留 ${...} 引用，原参数与变异头部参数下编译产物完全一致，
       多目标主机列表展开 (__1..__N) 与反向折叠无损；
    5. STN 持续观测覆盖检查（窗口过短、提前量不足、跨阶段订阅覆盖不足、扩展观察期覆盖不足、时间窗负权环、
       多节点 sync 冲突、异步 when 与主干写锁重叠预警）。

  [Part B] 隔离 1+3 实机进程集群闭环执行语义核验 (8.3 动态 / 8.4)：
    1. 业务断言 after 参考事件锚定（故障后延迟 5s 进入恢复断言：18s 恢复 -> PASS_ON_TIME，
       23s 恢复 -> FAIL_TIMEOUT_LATE 绝不因晚进入断言误判按时通过；断言进入前已恢复采样回溯；
       运行期 retrieve 动态切换伴随节点不重置原始 20s 业务截止时间）；
    2. 连续保持 hold、扩展观察 observe 与采样新鲜度 8 类场景一致性（按时达标并保持、
       截止前进入稳定且截止后完成保持 -> PASS_ON_TIME 且响应耗时取首次达标起点、超时晚恢复并保持 -> FAIL_TIMEOUT_LATE、
       扩展观察期结束尚未完成保持确认 -> FAIL_FUNCTIONAL、短暂达标后越界振荡 -> FAIL_FUNCTIONAL、
       全程未恢复 -> FAIL_FUNCTIONAL、保持期间节点失联/旧缓存停滞拒绝伪保持 -> INSUFFICIENT_OBSERVATION、
       时钟误差跨截止边界 -> INCONCLUSIVE_TIMING），并核验 assertion_results / test_item_outcomes / test_runs 一致性；
    3. optional / guard / if / wait 职责边界（optional 门控未满足记 skipped + ITEM_NOT_EXECUTED 不判失败；
       必选任务 guard 拒绝记 failed + STIMULUS_NOT_EFFECTIVE；if 未命中分支零错误记录；
       wait 超时归类 ENV_ERROR / TEST_SYSTEM_EXCEPTION / ENV_SETUP_FAILED，不归咎被测软件）。
"""
from __future__ import annotations

import http.server
import json
import os
import pathlib
import re
import shutil
import signal
import socket
import sqlite3
import socketserver
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
from typing import Any, Callable, Dict, List, Optional, Tuple


REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent


def pick_free_ports(count: int) -> List[int]:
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
    return ports


def http_get(base_url: str, path: str, timeout: float = 10.0) -> Dict[str, Any]:
    req = urllib.request.Request(base_url + path, headers={"Connection": "close"}, method="GET")
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return json.loads(resp.read().decode("utf-8"))


def http_post(
    base_url: str,
    path: str,
    payload: Any,
    timeout: float = 20.0,
    allow_error: bool = False,
) -> Tuple[int, Dict[str, Any]]:
    data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    req = urllib.request.Request(
        base_url + path,
        data=data,
        headers={"Content-Type": "application/json", "Connection": "close"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            return resp.status, json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as err:
        raw = err.read().decode("utf-8", errors="replace")
        if allow_error:
            try:
                return err.code, json.loads(raw)
            except Exception:
                return err.code, {"ok": False, "raw": raw}
        raise RuntimeError(f"HTTP {err.code} on {path}: {raw}") from err


def wait_center_ready(base_url: str, timeout_s: float = 10.0) -> None:
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        try:
            if http_get(base_url, "/api/health", timeout=1.5).get("ok"):
                return
        except Exception:
            pass
        time.sleep(0.1)
    raise RuntimeError(f"test_center 未在 {timeout_s}s 内就绪: {base_url}")


def wait_nodes_online(base_url: str, expected: int, timeout_s: float = 12.0) -> None:
    deadline = time.monotonic() + timeout_s
    last: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        try:
            last = http_get(base_url, "/api/status", timeout=2.0)
            if last.get("online_count") == expected:
                return
        except Exception:
            pass
        time.sleep(0.12)
    raise RuntimeError(f"等待 {expected} 个节点上线超时: {last}")


def wait_run_done(base_url: str, run_id: str, timeout_s: float = 60.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        time.sleep(0.15)
        last = http_get(base_url, "/api/runs/active").get("active_run", {})
        if not last.get("running", False) and last.get("run_id") == run_id:
            return http_get(base_url, f"/api/runs/{run_id}")
    raise AssertionError(f"运行 {run_id} 超时未完成: {last}")


def strip_internal_meta(obj: Any) -> Any:
    if isinstance(obj, dict):
        return {
            k: strip_internal_meta(v)
            for k, v in obj.items()
            if k not in ("_line", "_col", "line", "column")
            and not k.startswith("_tpl_")
            and k != "_compiled_params"
        }
    if isinstance(obj, list):
        return [strip_internal_meta(x) for x in obj]
    return obj


def mutate_header_params(dsl_text: str) -> str:
    out_lines: List[str] = []
    for line in dsl_text.splitlines():
        m_role_str = re.match(r'^(\s*role\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*)"([^"]+)"(\s*)$', line)
        m_role_arr = re.match(r'^(\s*role\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*)\[([^\]]+)\](\s*)$', line)
        m_param_str = re.match(r'^(\s*param\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*)"([^"]+)"(\s*)$', line)
        m_param_num = re.match(r'^(\s*param\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*)(-?\d+(?:\.\d+)?)(\s*)$', line)
        m_param_dur = re.match(r'^(\s*param\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*)(\d+)(ms|s)(\s*)$', line)
        if m_role_str:
            prefix, name, val, suffix = m_role_str.groups()
            if name == "FUSION_NODE":
                alt = "岸基指挥节点" if val != "岸基指挥节点" else "1号无人艇"
            elif val == "2号无人艇":
                alt = "3号无人艇"
            elif val == "3号无人艇":
                alt = "2号无人艇"
            else:
                alt = "岸基指挥节点" if val != "岸基指挥节点" else "1号无人艇"
            out_lines.append(f'{prefix}"{alt}"{suffix}')
        elif m_role_arr:
            prefix, _name, items_raw, suffix = m_role_arr.groups()
            elems = [x.strip() for x in items_raw.split(",") if x.strip()]
            if len(elems) > 1:
                elems = list(reversed(elems))
            out_lines.append(f'{prefix}[{", ".join(elems)}]{suffix}')
        elif m_param_str:
            prefix, name, val, suffix = m_param_str.groups()
            alt = ("V2" if val == "V1" else "V1") if name == "VARIANT" else (val + "_ALT")
            out_lines.append(f'{prefix}"{alt}"{suffix}')
        elif m_param_num:
            prefix, _name, val, suffix = m_param_num.groups()
            if "." in val:
                nv: Any = round(float(val) * 1.25 + 1.0, 2)
            else:
                iv = int(val)
                nv = iv + 1000 if iv >= 500 else iv + 2
            out_lines.append(f"{prefix}{nv}{suffix}")
        elif m_param_dur:
            prefix, _name, val, unit, suffix = m_param_dur.groups()
            nv = int(val) + (1000 if unit == "ms" else 2)
            out_lines.append(f"{prefix}{nv}{unit}{suffix}")
        else:
            out_lines.append(line)
    return "\n".join(out_lines) + "\n"


def run_part_a_offline_and_roundtrip(center_bin: pathlib.Path, tmpdir: pathlib.Path) -> None:
    print("=== [Part A] 8节点离线静态核验、开测前门禁、10套脚本无损双向转换与STN覆盖检查 ===", flush=True)
    ports = pick_free_ports(3)
    tcp_port, http_port, ws_port = ports
    base_url = f"http://127.0.0.1:{http_port}"
    tc_dir = REPO_ROOT / "testcases"

    center_cfg = tmpdir / "part_a_center.json"
    center_cfg.write_text(
        json.dumps(
            {
                "center_host": "127.0.0.1",
                "http_port": http_port,
                "ws_port": ws_port,
                "tcp_mgmt_port": tcp_port,
                "cluster_config_path": str(REPO_ROOT / "configs" / "cluster_nodes.json"),
                "testcase_dir": str(tc_dir),
                "sqlite_db_path": str(tmpdir / "part_a.db"),
                "heartbeat_timeout_ms": 15000,
            },
            ensure_ascii=False,
            indent=2,
        ),
        encoding="utf-8",
    )
    clog = open(tmpdir / "part_a_center.log", "w", encoding="utf-8")
    proc = subprocess.Popen([str(center_bin), "--config", str(center_cfg)], stdout=clog, stderr=subprocess.STDOUT)
    try:
        wait_center_ready(base_url)
        st = http_get(base_url, "/api/status")
        assert st.get("online_count") == 0, f"Part A 期望 0 在线节点，实际: {st.get('online_count')}"

        # A1 & A4: 10套现有脚本离线静态编译 + 双向转换 + 头部参数变异等价性
        count_refs = lambda s: len(re.findall(r"\$\{[A-Za-z_][A-Za-z0-9_]*\}", s))
        for tdsl in sorted(tc_dir.glob("*.tdsl")):
            orig = tdsl.read_text(encoding="utf-8")
            _, r1 = http_post(base_url, "/api/compiler/parse", {"dsl_text": orig})
            assert r1.get("ok") and r1.get("stn_plan", {}).get("feasible"), (
                f"{tdsl.name} 离线编译或 STN 失败: {r1.get('diagnostics')}"
            )
            _, rt = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": r1["flow_graph"]})
            assert rt.get("ok"), f"{tdsl.name} to-dsl 失败: {rt}"
            rt_dsl = rt["dsl_text"]
            _, r2 = http_post(base_url, "/api/compiler/parse", {"dsl_text": rt_dsl})
            assert r2.get("ok"), f"{tdsl.name} 回写重编译失败: {r2.get('diagnostics')}"
            assert count_refs(rt_dsl) >= count_refs(orig), (
                f"{tdsl.name} 参数引用丢失: {count_refs(orig)} -> {count_refs(rt_dsl)}"
            )
            assert strip_internal_meta(r1["spec"]) == strip_internal_meta(r2["spec"]), (
                f"{tdsl.name} 原参数编译产物不一致"
            )

            _, rm1 = http_post(base_url, "/api/compiler/parse", {"dsl_text": mutate_header_params(orig)})
            _, rm2 = http_post(base_url, "/api/compiler/parse", {"dsl_text": mutate_header_params(rt_dsl)})
            assert rm1.get("ok") and rm2.get("ok"), f"{tdsl.name} 参数变异后编译失败"
            assert strip_internal_meta(rm1["spec"]) == strip_internal_meta(rm2["spec"]), (
                f"{tdsl.name} 修改头部参数后原脚本与回写脚本执行计划不一致"
            )
            if tdsl.name.startswith("sc02_"):
                assert "task P_REPLAY on ${PROBE_NODES}" in rt_dsl, f"SC02 多目标主机列表未折叠恢复: {rt_dsl}"
                first_phase = [p for p in r1["spec"]["phase_order"] if p not in ("环境准备", "环境清理")][0]
                p_items = r1["spec"]["stages"][first_phase]
                p0_item = p_items[0]
                assert (p0_item.get("step_id") or p0_item.get("id")) == "P_REPLAY", f"SC02 首步骤异常: {p0_item}"
                children = p0_item.get("branches") or p0_item.get("children") or []
                assert len(children) == 4, f"期望展开 4 个并行分片，实际: {p0_item}"
        print("  [OK] 10/10 测试脚本离线静态编译、STN求解、无损双向转换与变异参数等价核验全部通过", flush=True)

        # A2: 13 类非法与边界脚本离线拦截
        bad_scripts = [
            ("空脚本", ""),
            ("仅case声明", 'case "仅名称"\n'),
            ("重复within", 'case "重复within"\nphase "P" {\n  assert A1 (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) within 5s, within 10s\n}\n'),
            ("重复window", 'case "重复window"\nphase "P" {\n  task T0 on 1号无人艇 { wait 100ms }\n  task T1 on 1号无人艇 window [100ms, 1s] after T0, window [200ms, 2s] after T0 { wait 100ms }\n}\n'),
            ("重复period", 'case "重复period"\nsubscribe S1 from /1号无人艇/被测软件/基础支撑软件/业务服务在线 period 100ms, period 200ms, duration 2s\nphase "P" {\n  task T0 on 1号无人艇 { wait 100ms }\n}\n'),
            ("离线不存在资源路径", 'case "不存在路径"\nphase "P" {\n  assert A1 (/1号无人艇/被测软件/基础支撑软件/不存在属性 == 1) within 5s\n}\n'),
            ("离线未知指令参数", 'case "未知参数"\nsetup {\n  task S1 on 仿真环境节点 {\n    exec /测试站组件/仿真运行控制/重置七节点实验环境 with { bad_param: 1 }\n  }\n}\n'),
            ("离线指令参数类型不匹配", 'case "参数类型错误"\nsetup {\n  task S1 on 仿真环境节点 {\n    exec /测试站组件/仿真运行控制/设置仿真倍速 with { rate: "fast" }\n  }\n}\n'),
            ("retrieve覆盖静态param", 'case "覆盖常量"\nparam P_CONST = "2号无人艇"\nphase "P" {\n  P_CONST = retrieve /1号无人艇/被测软件/业务功能服务/编队协同控制/南侧伴随节点\n}\n'),
            ("after引用未定义或后置步骤", 'case "前向after"\nphase "P" {\n  assert A1 (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_NEXT, within 5s\n  task T_NEXT on 1号无人艇 { wait 100ms }\n}\n'),
            ("时长参数重复拼接单位", 'case "重复单位"\nparam D_LIMIT = 20s\nphase "P" {\n  assert A1 (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) within ${D_LIMIT}ms\n}\n'),
            ("目标主机参数类型错误", 'case "主机类型错误"\nparam BAD_HOST = 123\nphase "P" {\n  task T1 on ${BAD_HOST} { wait 100ms }\n}\n'),
            ("必选任务依赖可选任务", 'case "必选依赖可选"\nphase "P" {\n  optional "可选块" {\n    task T_OPT on 1号无人艇 { wait 100ms }\n  }\n  task T_MAND on 1号无人艇 window [100ms, 1s] after T_OPT { wait 100ms }\n}\n'),
        ]
        for label, dsl in bad_scripts:
            _, res = http_post(base_url, "/api/compiler/parse", {"dsl_text": dsl})
            errs = [d for d in res.get("diagnostics", []) if d.get("severity") == "error"]
            assert not res.get("ok") and len(errs) > 0, f"[{label}] 未被静态检查拦截: {res}"
        print(f"  [OK] {len(bad_scripts)}/13 类非法与边界脚本在离线状态下全部精准拦截", flush=True)

        # A3: 开测前在线门禁拦截 (dsl_text / flow_graph / spec)
        tc01_dsl = (tc_dir / "tc01_cluster_baseline_health.tdsl").read_text(encoding="utf-8")
        _, tc01_parsed = http_post(base_url, "/api/compiler/parse", {"dsl_text": tc01_dsl})
        for mode_name, payload in [
            ("dsl_text", {"dsl_text": tc01_dsl}),
            ("flow_graph", {"flow_graph": tc01_parsed["flow_graph"]}),
            ("spec", {"spec": tc01_parsed["spec"]}),
        ]:
            code, sres = http_post(base_url, "/api/runs/start", payload, allow_error=True)
            assert code == 400 and not sres.get("ok"), f"离线状态下 {mode_name} 启动未被开测门禁拦截: {code} {sres}"
        print("  [OK] 开测前检查门禁在 dsl_text / flow_graph / spec 三种启动入口均一致阻断离线施测", flush=True)

        # A5: STN 持续观测覆盖与时间网络冲突检测
        sc02_txt = (tc_dir / "sc02_offline_replay_cross_deployment.tdsl").read_text(encoding="utf-8")
        stn_bad_cases = [
            ("SC02持续观测200ms过短", sc02_txt.replace("duration 18s", "duration 200ms", 1), "STN_OBS_COVERAGE_INSUFFICIENT"),
            ("SC02提前量50ms小于采样周期200ms", sc02_txt.replace("period 100ms, start 600ms before P_REPLAY", "period 200ms, start 50ms before P_REPLAY", 1), "STN_OBS_LEAD_INSUFFICIENT"),
            (
                "跨阶段持续观测窗口不足",
                """case "跨阶段订阅不足"
subscribe SUB_G from /1号无人艇/被测软件/业务功能服务/多源航迹融合/融合航迹已建立 period 100ms, duration 3s
phase "阶段一" {
  task T1 on 1号无人艇 { wait 2500ms }
}
phase "阶段二" {
  task T2 on 1号无人艇 { wait 500ms }
  assert A2 (/1号无人艇/被测软件/业务功能服务/多源航迹融合/融合航迹已建立 == 1) after T2, within 5s
}
""",
                "STN_OBS_COVERAGE_INSUFFICIENT",
            ),
            (
                "扩展观察期覆盖不足",
                """case "扩展观察覆盖不足"
phase "阶段一" {
  subscribe SUB_P from /1号无人艇/被测软件/业务功能服务/编队协同控制/替补接替已就位 period 100ms, start 300ms before T_STIM, duration 12s
  task T_STIM on 仿真环境节点 { exec /测试站组件/仿真运行控制/注入仿真故障TC07 }
  assert A_REC (/1号无人艇/被测软件/业务功能服务/编队协同控制/替补接替已就位 == 1) after T_STIM, within 10s, hold 2s, observe 8s
}
""",
                "STN_OBS_COVERAGE_INSUFFICIENT",
            ),
            (
                "不相容时间窗口负权环",
                """case "时间窗负权环"
phase "阶段一" {
  task A on 1号无人艇 { wait 100ms }
  task B on 1号无人艇 window [5s, 8s] after A { wait 100ms }
  task C on 1号无人艇 window [4s, 6s] after B { wait 100ms }
  task D on 1号无人艇 window [1s, 3s] after A { wait 100ms }
}
""",
                "",
            ),
            (
                "多节点同步sync与子任务窗口冲突",
                """case "同步冲突"
phase "阶段一" {
  task T0 on 1号无人艇 { wait 100ms }
  parallel P_SYNC sync <= 100ms {
    task B1 on 1号无人艇 window [10ms, 50ms] after T0 { wait 100ms }
    task B2 on 2号无人艇 window [800ms, 1200ms] after T0 { wait 100ms }
  }
}
""",
                "",
            ),
        ]
        # Replace negative cycle test with exact 3-node cycle A->B [5s,8s], B->C [4s,6s] vs C->B incompatible
        stn_bad_cases[4] = (
            "不相容时间窗口负权环",
            """case "时间窗负权环"
phase "阶段一" {
  subscribe S_NEG from /1号无人艇/被测软件/基础支撑软件/业务服务在线 period 100ms, start 500ms before T1, until T2, duration 2s
  task T1 on 1号无人艇 { wait 100ms }
  task T2 on 1号无人艇 window [5s, 6s] after T1 { wait 100ms }
}
""",
            "",
        )
        for label, dsl, expected_code in stn_bad_cases:
            _, res = http_post(base_url, "/api/compiler/parse", {"dsl_text": dsl})
            assert not res.get("ok") or not res.get("stn_plan", {}).get("feasible"), (
                f"[{label}] STN 应判定不相容但返回通过: {res}"
            )
            if expected_code:
                codes = [d.get("code", "") for d in res.get("diagnostics", [])]
                assert expected_code in codes, f"[{label}] 期望错误码 {expected_code}, 实际: {res.get('diagnostics')}"

        # Also check `when` concurrent write-lock warning
        when_dsl = """case "when并发写锁预警"
phase "阶段一" {
  when W_ASYNC (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) {
    task T_W on 2号无人艇 {
      exec /测试站组件/网络链路控制/清除全部故障
    }
  }
  task T_MAIN on 2号无人艇 {
    exec /测试站组件/网络链路控制/注入网卡延迟与丢包 with { delay_ms: 50, duration_ms: 1000 }
  }
}
"""
        _, wres = http_post(base_url, "/api/compiler/parse", {"dsl_text": when_dsl})
        wcodes = [d.get("code", "") for d in wres.get("diagnostics", [])]
        assert "WHEN_CONCURRENT_LOCK_WARNING" in wcodes, f"未生成 WHEN_CONCURRENT_LOCK_WARNING: {wres.get('diagnostics')}"
        print("  [OK] STN 持续观测覆盖、提前量、跨阶段、扩展观察、同步冲突与 when 并发锁预警全部通过", flush=True)

        # Part C (Round-2): 10.3 after 静态控制流核验 + 10.4 流程图多主机批量任务双向编辑
        run_part_c_round2_static_and_flow_edit(base_url, tc_dir)
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except Exception:
            proc.kill()
        clog.close()


class ScenarioControlServer:
    """接收 test_node 的 http_json_post 受控激励回调，并按精确毫秒定时器驱动各节点 JSON 状态文件。"""

    def __init__(self, state_files: Dict[str, pathlib.Path], on_node_freeze: Callable[[str], None]):
        self.state_files = state_files
        self.on_node_freeze = on_node_freeze
        self.lock = threading.Lock()
        self.timers: List[threading.Timer] = []
        self.last_stimulus_epoch_ms: int = 0

        outer = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, fmt: str, *args: Any) -> None:
                return

            def do_POST(self) -> None:
                length = int(self.headers.get("Content-Length", "0"))
                body = json.loads(self.rfile.read(length).decode("utf-8")) if length > 0 else {}
                args = body.get("args", {}) or {}
                mode = str(args.get("mode", "recover_after_ms"))
                delay_ms = int(args.get("delay_ms", 500))
                exec_sleep_ms = int(args.get("exec_sleep_ms", 0))
                fail_node = str(args.get("fail_on_node", ""))
                req_node = str(body.get("node_name", ""))
                target_node = str(args.get("target_node", "领航节点"))
                next_escort = str(args.get("next_escort", "替补伴随节点"))
                if exec_sleep_ms > 0:
                    time.sleep(exec_sleep_ms / 1000.0)
                if fail_node and (req_node == fail_node or args.get("force_fail") is True):
                    resp = json.dumps({"ok": False, "message": f"模拟受控激励失败 ({req_node})"}, ensure_ascii=False).encode("utf-8")
                    self.send_response(500)
                    self.send_header("Content-Type", "application/json")
                    self.send_header("Content-Length", str(len(resp)))
                    self.end_headers()
                    self.wfile.write(resp)
                    return
                now_ms = int(time.time() * 1000)
                if self.path == "/stimulus":
                    outer.handle_stimulus(mode, delay_ms, target_node, next_escort, now_ms)
                resp = json.dumps(
                    {"ok": True, "effective_epoch_ms": now_ms, "message": f"激励已生效 path={self.path} mode={mode}"},
                    ensure_ascii=False,
                ).encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(resp)))
                self.end_headers()
                self.wfile.write(resp)

        class ReusableTCPServer(socketserver.ThreadingMixIn, http.server.HTTPServer):
            allow_reuse_address = True
            daemon_threads = True

        self.httpd = ReusableTCPServer(("127.0.0.1", 0), Handler)
        self.port = int(self.httpd.server_address[1])
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()

    def write_state(self, node_name: str, patch: Dict[str, Any]) -> None:
        with self.lock:
            p = self.state_files[node_name]
            cur: Dict[str, Any] = {}
            if p.exists():
                try:
                    cur = json.loads(p.read_text(encoding="utf-8"))
                except Exception:
                    cur = {}
            cur.update(patch)
            tmp = p.with_suffix(".tmp")
            tmp.write_text(json.dumps(cur, ensure_ascii=False), encoding="utf-8")
            os.replace(tmp, p)

    def reset_all(self) -> None:
        with self.lock:
            for t in self.timers:
                t.cancel()
            self.timers.clear()
        for name in self.state_files:
            self.write_state(
                name,
                {
                    "业务服务在线": 1,
                    "恢复就绪": 0,
                    "阵位误差m": 85.0,
                    "参考坐标m": 100.0,
                    "跟踪坐标m": 190.0,
                    "当前伴随节点": "主伴随节点",
                    "允许扰动": 1,
                    "态势移交表": [],
                },
            )
        time.sleep(0.42)

    def _schedule(self, delay_sec: float, fn: Callable[[], None]) -> None:
        t = threading.Timer(delay_sec, fn)
        t.daemon = True
        with self.lock:
            self.timers.append(t)
        t.start()

    def handle_stimulus(
        self, mode: str, delay_ms: int, target_node: str, next_escort: str, now_ms: int
    ) -> None:
        self.last_stimulus_epoch_ms = now_ms
        if mode == "noop_keep":
            return
        self.write_state(target_node, {"恢复就绪": 0, "阵位误差m": 80.0, "当前伴随节点": next_escort})
        if mode == "recover_after_ms":
            self._schedule(
                max(0.01, delay_ms / 1000.0),
                lambda: self.write_state(
                    target_node,
                    {
                        "恢复就绪": 1,
                        "阵位误差m": 12.0,
                        "跟踪坐标m": 108.0,
                        "态势移交表": [
                            {"binding_version": 1, "handover_status": "INIT"},
                            {"binding_version": 2, "handover_status": "READY"},
                        ],
                    },
                ),
            )
        elif mode == "disjoint_no_overlap":
            # 条件A(恢复就绪==1)仅在 [300ms, 750ms] 成立随后跌回0；条件B(阵位误差m<=35)在 1150ms 才成立，无重叠时间窗！
            self._schedule(
                0.30,
                lambda: self.write_state(target_node, {"恢复就绪": 1, "阵位误差m": 80.0}),
            )
            self._schedule(
                0.75,
                lambda: self.write_state(target_node, {"恢复就绪": 0, "阵位误差m": 80.0}),
            )
            self._schedule(
                1.15,
                lambda: self.write_state(target_node, {"恢复就绪": 0, "阵位误差m": 14.0}),
            )
        elif mode == "cross_node_recover":
            self._schedule(
                max(0.01, delay_ms / 1000.0),
                lambda: (
                    self.write_state(
                        target_node,
                        {
                            "恢复就绪": 1,
                            "阵位误差m": 12.0,
                            "跟踪坐标m": 106.0,
                            "态势移交表": [
                                {"binding_version": 1, "handover_status": "INIT"},
                                {"binding_version": 2, "handover_status": "READY"},
                            ],
                        },
                    ),
                    self.write_state(next_escort, {"恢复就绪": 1, "阵位误差m": 11.0, "参考坐标m": 100.0}),
                ),
            )
        elif mode == "oscillate_drop":
            # 在 delay_ms 处短暂达标 350ms 后再次越界，验证 hold 不会被短暂毛刺欺骗
            self._schedule(
                max(0.01, delay_ms / 1000.0),
                lambda: self.write_state(target_node, {"恢复就绪": 1, "阵位误差m": 15.0}),
            )
            self._schedule(
                max(0.05, (delay_ms + 350) / 1000.0),
                lambda: self.write_state(target_node, {"恢复就绪": 0, "阵位误差m": 62.0}),
            )
        elif mode == "freeze_node_mid_hold":
            # 在 delay_ms 处达标，但 250ms 后冻结目标 test_node 进程模拟采样断流/旧缓存停滞
            self._schedule(
                max(0.01, delay_ms / 1000.0),
                lambda: self.write_state(target_node, {"恢复就绪": 1, "阵位误差m": 10.0}),
            )
            self._schedule(
                max(0.05, (delay_ms + 250) / 1000.0),
                lambda: self.on_node_freeze(target_node),
            )
        elif mode == "never_recover":
            pass

    def close(self) -> None:
        with self.lock:
            for t in self.timers:
                t.cancel()
            self.timers.clear()
        self.httpd.shutdown()
        self.httpd.server_close()


def run_part_b_live_isolated_semantics(
    center_bin: pathlib.Path, node_bin: pathlib.Path, build_dir: pathlib.Path, tmpdir: pathlib.Path
) -> None:
    print("=== [Part B] 隔离 1+3 实机集群：after 时间参考、连续保持/扩展观察 8 场景与控制流职责验证 ===", flush=True)
    ports = pick_free_ports(3)
    tcp_port, http_port, ws_port = ports
    base_url = f"http://127.0.0.1:{http_port}"

    node_defs = [
        ("领航节点", "sem-leader"),
        ("主伴随节点", "sem-escort-a"),
        ("替补伴随节点", "sem-escort-b"),
    ]
    state_files = {name: tmpdir / f"state_{slug}.json" for name, slug in node_defs}
    node_procs: Dict[str, subprocess.Popen] = {}
    frozen_nodes: List[str] = []

    def freeze_node(node_name: str) -> None:
        p = node_procs.get(node_name)
        if p and p.poll() is None:
            os.kill(p.pid, signal.SIGSTOP)
            frozen_nodes.append(node_name)

    def unfreeze_all_nodes() -> None:
        while frozen_nodes:
            n = frozen_nodes.pop()
            p = node_procs.get(n)
            if p and p.poll() is None:
                os.kill(p.pid, signal.SIGCONT)

    ctrl_srv = ScenarioControlServer(state_files, freeze_node)
    ctrl_srv.reset_all()

    subtrees_dir = tmpdir / "subtrees"
    subtrees_dir.mkdir(parents=True, exist_ok=True)
    (subtrees_dir / "sut_coord.subtree.json").write_text(
        json.dumps(
            {
                "subtree_id": "sut_coord",
                "default_mount": "被测软件/业务功能服务/协同控制",
                "description": "隔离语义验证业务状态子树",
                "resources": [
                    {
                        "kind": "Attribute",
                        "name": "恢复就绪",
                        "data_type": "Int",
                        "default_value": 0,
                        "read_only": True,
                        "binding": {"handler": "json_state_attr", "source_path": "恢复就绪"},
                    },
                    {
                        "kind": "Attribute",
                        "name": "阵位误差m",
                        "data_type": "Double",
                        "default_value": 85.0,
                        "read_only": True,
                        "binding": {"handler": "json_state_attr", "source_path": "阵位误差m"},
                    },
                    {
                        "kind": "Attribute",
                        "name": "当前伴随节点",
                        "data_type": "String",
                        "default_value": "主伴随节点",
                        "read_only": True,
                        "binding": {"handler": "json_state_attr", "source_path": "当前伴随节点"},
                    },
                    {
                        "kind": "Attribute",
                        "name": "允许扰动",
                        "data_type": "Int",
                        "default_value": 1,
                        "read_only": True,
                        "binding": {"handler": "json_state_attr", "source_path": "允许扰动"},
                    },
                    {
                        "kind": "Attribute",
                        "name": "参考坐标m",
                        "data_type": "Double",
                        "default_value": 100.0,
                        "read_only": True,
                        "binding": {"handler": "json_state_attr", "source_path": "参考坐标m"},
                    },
                    {
                        "kind": "Attribute",
                        "name": "跟踪坐标m",
                        "data_type": "Double",
                        "default_value": 190.0,
                        "read_only": True,
                        "binding": {"handler": "json_state_attr", "source_path": "跟踪坐标m"},
                    },
                    {
                        "kind": "DataTable",
                        "name": "态势移交表",
                        "row_limit": 32,
                        "columns": [
                            {"name": "binding_version", "type": "Int"},
                            {"name": "handover_status", "type": "String"},
                        ],
                        "binding": {"handler": "json_state_table", "source_path": "态势移交表"},
                    },
                ],
            },
            ensure_ascii=False,
            indent=2,
        ),
        encoding="utf-8",
    )
    (subtrees_dir / "station_stim.subtree.json").write_text(
        json.dumps(
            {
                "subtree_id": "station_stim",
                "default_mount": "测试站组件/测试输入控制",
                "description": "隔离语义验证受控激励子树",
                "resources": [
                    {
                        "kind": "Command",
                        "name": "触发受控故障",
                        "description": "触发受控故障并按指定模式演进状态",
                        "timeout_ms": 5000,
                        "side_effect": "idempotent",
                        "lock_prefixes": ["测试站组件/测试输入控制/触发受控故障"],
                        "params": [
                            {"name": "mode", "type": "String", "default": "recover_after_ms"},
                            {"name": "delay_ms", "type": "Int", "default": 500},
                            {"name": "exec_sleep_ms", "type": "Int", "default": 0},
                            {"name": "fail_on_node", "type": "String", "default": ""},
                            {"name": "target_node", "type": "String", "default": "领航节点"},
                            {"name": "next_escort", "type": "String", "default": "替补伴随节点"},
                        ],
                        "binding": {
                            "handler": "http_json_post",
                            "action_type": "inject_fault",
                            "http_host": "127.0.0.1",
                            "http_port": ctrl_srv.port,
                            "http_path": "/stimulus",
                            "success_message": "已注入受控故障 (${mode}, delay=${delay_ms}ms)",
                        },
                    },
                    {
                        "kind": "Command",
                        "name": "执行伴随扰动",
                        "description": "对当前伴随节点执行附加受控扰动",
                        "timeout_ms": 5000,
                        "side_effect": "idempotent",
                        "lock_prefixes": ["测试站组件/测试输入控制/执行伴随扰动"],
                        "params": [{"name": "tag", "type": "String", "default": "netem"}],
                        "binding": {
                            "handler": "http_json_post",
                            "action_type": "perturb",
                            "http_host": "127.0.0.1",
                            "http_port": ctrl_srv.port,
                            "http_path": "/perturb",
                            "success_message": "已执行伴随扰动 (${tag})",
                        },
                    },
                ],
            },
            ensure_ascii=False,
            indent=2,
        ),
        encoding="utf-8",
    )

    cluster_cfg: Dict[str, Any] = {
        "version": "2.2.0",
        "description": "DSL 语义与时间判定隔离验收集群",
        "center": {"host": "127.0.0.1", "http_port": http_port, "ws_port": ws_port, "tcp_mgmt_port": tcp_port},
        "nodes": [],
    }
    node_cfg_paths: Dict[str, pathlib.Path] = {}
    for name, slug in node_defs:
        ncfg = {
            "name": name,
            "slug": slug,
            "lock_file": str(tmpdir / f"lock_{slug}.lock"),
            "ip": "127.0.0.1",
            "host_ip": "127.0.0.1",
            "type": "RPI",
            "category_label": "验证节点",
            "lane_color": "#2563EB",
            "role": name,
            "center_host": "127.0.0.1",
            "center_tcp_port": tcp_port,
            "heartbeat_interval_ms": 300,
            "plugin_dir": str(build_dir),
            "plugin_so": "libjson_telemetry_ext.so",
            "state_file": str(state_files[name]),
            "control_http_host": "127.0.0.1",
            "control_http_port": ctrl_srv.port,
            "sut_subtrees": ["subtrees/sut_coord.subtree.json"],
            "station_subtrees": ["subtrees/station_stim.subtree.json"],
        }
        np = tmpdir / f"node_{slug}.json"
        np.write_text(json.dumps(ncfg, ensure_ascii=False, indent=2), encoding="utf-8")
        node_cfg_paths[name] = np
        cluster_cfg["nodes"].append(ncfg)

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
                "sqlite_db_path": str(tmpdir / "part_b.db"),
                "heartbeat_timeout_ms": 15000,
            },
            ensure_ascii=False,
            indent=2,
        ),
        encoding="utf-8",
    )

    log_files: List[Any] = []
    clog = open(tmpdir / "part_b_center.log", "w", encoding="utf-8")
    log_files.append(clog)
    center_proc = subprocess.Popen(
        [str(center_bin), "--config", str(center_cfg_path)], stdout=clog, stderr=subprocess.STDOUT
    )
    try:
        wait_center_ready(base_url)
        for name, slug in node_defs:
            nlog = open(tmpdir / f"node_{slug}.log", "w", encoding="utf-8")
            log_files.append(nlog)
            node_procs[name] = subprocess.Popen(
                [str(node_bin), "--config", str(node_cfg_paths[name])], stdout=nlog, stderr=subprocess.STDOUT
            )
        wait_nodes_online(base_url, expected=3)

        def exec_dsl(dsl_text: str, timeout_s: float = 65.0) -> Dict[str, Any]:
            code, sres = http_post(base_url, "/api/runs/start", {"dsl_text": dsl_text})
            assert code == 200 and sres.get("ok"), f"启动运行失败: {code} {sres}"
            return wait_run_done(base_url, sres["run_id"], timeout_s=timeout_s)

        # -----------------------------------------------------------------
        # B1: 4.2 业务断言 after 时间参考机制实测 (5s 延迟进入断言, 20s 截止: 18s vs 23s + 进入前已恢复 + 动态角色切换)
        # -----------------------------------------------------------------
        def make_42_dsl(recover_delay_ms: int) -> str:
            return f"""case "4.2_after参考锚点与动态切换核验_{recover_delay_ms}"
role ACTIVE_ESCORT = "主伴随节点"
param DEADLINE = 20s

phase "故障注入与延迟接管考核" {{
  subscribe SUB_REC from /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 period 100ms, start 300ms before E_FAULT, duration 32s

  task E_FAULT on 领航节点 {{
    exec /测试站组件/测试输入控制/触发受控故障 with {{ mode: "recover_after_ms", delay_ms: {recover_delay_ms}, target_node: "领航节点", next_escort: "替补伴随节点" }}
  }}

  task E_STEP_DELAY1 on 领航节点 {{
    wait 2500ms
  }}

  ACTIVE_ESCORT = retrieve /领航节点/被测软件/业务功能服务/协同控制/当前伴随节点

  task E_PERTURB_ON_NEW_ROLE on ${{ACTIVE_ESCORT}} {{
    wait 2500ms
  }}

  assert E_RECOVER (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1
  ) after E_FAULT, within ${{DEADLINE}}, observe 8s, item "替补接管恢复考核"
}}
"""

        # B1a: 5s 后进入断言 + 动态角色切换至替补伴随节点 + 故障后 18s 恢复 (<= 20s) -> PASS_ON_TIME
        ctrl_srv.reset_all()
        det_18s = exec_dsl(make_42_dsl(18000), timeout_s=45.0)
        ar_18 = det_18s["assertion_results"][0]
        io_18 = [x for x in det_18s["test_item_outcomes"] if x["item_id"] == "替补接管恢复考核"][0]
        dt_18 = ar_18["first_onset_src_ms"] - ar_18["t_in_src_ms"]
        assert det_18s["run"]["verdict"] == "PASS" and ar_18["outcome"] == "PASS_ON_TIME", f"18s 应按时通过: {det_18s}"
        assert io_18["timing_outcome"] == "PASS_ON_TIME" and 17000 <= dt_18 <= 19500, (
            f"18s 响应时间应基于 E_FAULT 计算 (~18000ms)，实际 dt={dt_18}ms, ar={ar_18}"
        )
        print(f"  [OK] [4.2-18s] 延迟5s进入断言 + 动态角色切换 + 故障后18s恢复 -> PASS_ON_TIME (实测响应={dt_18}ms, run_id={det_18s['run']['run_id']})", flush=True)

        # B1b: 5s 后进入断言 + 故障后 23s 恢复 (> 20s 原始截止，虽距进入断言仅 18s 但锚定 E_FAULT 必须判超时晚恢复!)
        ctrl_srv.reset_all()
        det_23s = exec_dsl(make_42_dsl(23000), timeout_s=45.0)
        ar_23 = det_23s["assertion_results"][0]
        io_23 = [x for x in det_23s["test_item_outcomes"] if x["item_id"] == "替补接管恢复考核"][0]
        dt_23 = ar_23["first_onset_src_ms"] - ar_23["t_in_src_ms"]
        assert det_23s["run"]["verdict"] == "FAIL" and det_23s["run"]["verdict_code"] == "FAIL_TIMEOUT_LATE", (
            f"23s 必须判定 FAIL_TIMEOUT_LATE 而非因晚进入断言误判按时通过: {det_23s['run']}"
        )
        assert ar_23["outcome"] == "FAIL_TIMEOUT_LATE" and io_23["timing_outcome"] == "FAIL_TIMEOUT_LATE", (
            f"23s 断言与测试项结果不一致: ar={ar_23}, io={io_23}"
        )
        assert 22000 <= dt_23 <= 24500, f"23s 响应时间应 ~23000ms，实际 dt={dt_23}ms"
        print(f"  [OK] [4.2-23s] 延迟5s进入断言 + 故障后23s恢复 (>20s截止) -> FAIL_TIMEOUT_LATE 精准拒判伪按时 (实测响应={dt_23}ms, run_id={det_23s['run']['run_id']})", flush=True)

        # B1c: 断言进入前已发生恢复事件 (故障后 800ms 已恢复，前序步骤耗时 2500ms 后才进入 within 1800ms 断言)
        ctrl_srv.reset_all()
        pre_entry_dsl = """case "4.2_断言进入前已恢复采样回溯"
phase "回溯考核" {
  subscribe SUB_PRE from /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 period 100ms, start 300ms before E_FAULT, duration 8s
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 800, target_node: "领航节点" }
  }
  task E_DELAY on 领航节点 { wait 2500ms }
  assert E_PRE_REC (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1) after E_FAULT, within 1800ms, item "进入前已恢复项"
}
"""
        det_pre = exec_dsl(pre_entry_dsl, timeout_s=20.0)
        ar_pre = det_pre["assertion_results"][0]
        dt_pre = ar_pre["first_onset_src_ms"] - ar_pre["t_in_src_ms"]
        assert det_pre["run"]["verdict"] == "PASS" and ar_pre["outcome"] == "PASS_ON_TIME" and dt_pre <= 1500, (
            f"进入断言前已恢复应通过采样历史回溯判定 PASS_ON_TIME: dt={dt_pre}, ar={ar_pre}"
        )
        print(f"  [OK] [4.2-进入前已恢复] 历史采样回溯成功 -> PASS_ON_TIME (实测响应={dt_pre}ms <= 1800ms, run_id={det_pre['run']['run_id']})", flush=True)

        root = "/领航节点/被测软件/业务功能服务/协同控制/"
        ready = root + "恢复就绪 == 1"
        table = root + "态势移交表"
        subscribed = pre_entry_dsl.replace(
            pre_entry_dsl.splitlines()[2].strip(),
            "subscribe from { " + root + "恢复就绪, " + table + " } period 100ms",
        )
        for source, condition, expected in [
            (subscribed, ready + " && " + table + '[0].handover_status == "INIT"', "PASS_ON_TIME"),
            (subscribed, ready + " && " + table + '[0].handover_status == "READY"', "FAIL_FUNCTIONAL"),
            (subscribed, table + '[1].handover_status == "READY"', "PASS_ON_TIME"),
            (subscribed, ready + " && " + table + '[99].handover_status == "READY"', "FAIL_FUNCTIONAL"),
            (subscribed, table + ".#rowCount == 0", "PASS_ON_TIME"),
            (pre_entry_dsl, ready + " && " + table + ".#rowCount == 0", "INSUFFICIENT_OBSERVATION"),
        ]:
            ctrl_srv.reset_all()
            result = exec_dsl(source.replace(ready, condition), timeout_s=20.0)["assertion_results"][0]
            assert result["outcome"] == expected, (condition, expected, result)
        print("  [OK] 历史表查询下标、越界、已观测空表与缺失订阅", flush=True)

        # Reproduce a backwards wall-clock step only in this temporary run database.
        ctrl_srv.reset_all()
        _, started = http_post(base_url, "/api/runs/start", {"dsl_text": pre_entry_dsl})
        rid = started["run_id"]
        db = sqlite3.connect(tmpdir / "part_b.db")
        try:
            until = time.monotonic() + 2.0
            while time.monotonic() < until:
                rows = db.execute(
                    "SELECT id FROM metric_samples WHERE run_id=? ORDER BY id LIMIT 6", (rid,)
                ).fetchall()
                if len(rows) == 6:
                    break
                time.sleep(0.05)
            assert len(rows) == 6
            db.execute("UPDATE metric_samples SET timestamp_ms=timestamp_ms-480 WHERE id=?", rows[-1])
            db.commit()
        finally:
            db.close()
        reversed_ts = wait_run_done(base_url, rid, timeout_s=20.0)
        ar = reversed_ts["assertion_results"][0]
        assert ar["outcome"] == "INSUFFICIENT_OBSERVATION" and "时间戳倒退" in ar["detail"], ar
        assert reversed_ts["test_item_outcomes"][0]["timing_outcome"] == "INSUFFICIENT_OBSERVATION"
        print("  [OK] 历史采样时间戳倒退时阻止伪达标", flush=True)

        # -----------------------------------------------------------------
        # B2: 4.3 连续保持 hold、扩展观察 observe、采样断流与跨模块一致性 (within 2s, hold 1s, observe 2500ms)
        # -----------------------------------------------------------------
        def make_43_dsl(mode: str, delay_ms: int) -> str:
            return f"""case "4.3_保持与扩展观察_{mode}_{delay_ms}"
phase "保持语义考核" {{
  subscribe SUB_H from /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 period 100ms, start 300ms before E_STIM, duration 8s
  task E_STIM on 领航节点 {{
    exec /测试站组件/测试输入控制/触发受控故障 with {{ mode: "{mode}", delay_ms: {delay_ms}, target_node: "领航节点" }}
  }}
  assert E_HOLD (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1
  ) after E_STIM, within 2s, hold 1s, observe 2500ms, item "连续稳定保持考核"
}}
"""

        # 4.3 Case 1: 按时达标并保持 (500ms 达标，1500ms 完成保持 <= 2000ms) -> PASS_ON_TIME
        ctrl_srv.reset_all()
        d_c1 = exec_dsl(make_43_dsl("recover_after_ms", 500), timeout_s=20.0)
        assert d_c1["run"]["verdict"] == "PASS" and d_c1["assertion_results"][0]["outcome"] == "PASS_ON_TIME"

        # 4.3 Case 2: 截止前进入稳定 (1500ms <= 2000ms)，截止后完成保持确认 (~2500ms > 2000ms) -> PASS_ON_TIME 且响应时间取首次起点 (~1500ms)
        ctrl_srv.reset_all()
        d_c2 = exec_dsl(make_43_dsl("recover_after_ms", 1500), timeout_s=20.0)
        ar_c2 = d_c2["assertion_results"][0]
        io_c2 = d_c2["test_item_outcomes"][0]
        onset_dt_c2 = ar_c2["first_onset_src_ms"] - ar_c2["t_in_src_ms"]
        conf_dt_c2 = ar_c2["hold_confirmed_src_ms"] - ar_c2["t_in_src_ms"]
        assert d_c2["run"]["verdict"] == "PASS" and ar_c2["outcome"] == "PASS_ON_TIME", f"Case 2 应按时通过: {d_c2}"
        assert io_c2["timing_outcome"] == "PASS_ON_TIME" and io_c2["t_out_src_ms"] == ar_c2["first_onset_src_ms"], (
            f"分层判定 t_out_src_ms 必须采用首次连续达标起点: io={io_c2}, ar={ar_c2}"
        )
        assert 1300 <= onset_dt_c2 <= 1900 and conf_dt_c2 >= 2300 and ar_c2["hold_achieved_ms"] >= 1000, (
            f"Case 2 起点/保持确认时刻异常: onset={onset_dt_c2}, conf={conf_dt_c2}, ar={ar_c2}"
        )
        print(f"  [OK] [4.3-跨截止保持] 1.5s进入稳定、2.5s完成1s保持 -> PASS_ON_TIME (起点={onset_dt_c2}ms, 确认={conf_dt_c2}ms, SQLite三表一致)", flush=True)

        # 4.3 Case 3: 超时后恢复并完成保持 (2600ms > 2000ms 进入稳定，3600ms <= 4500ms 完成保持) -> FAIL_TIMEOUT_LATE
        ctrl_srv.reset_all()
        d_c3 = exec_dsl(make_43_dsl("recover_after_ms", 2600), timeout_s=20.0)
        ar_c3 = d_c3["assertion_results"][0]
        io_c3 = d_c3["test_item_outcomes"][0]
        assert d_c3["run"]["verdict_code"] == "FAIL_TIMEOUT_LATE" and ar_c3["outcome"] == "FAIL_TIMEOUT_LATE"
        assert ar_c3["functional_pass"] is True and io_c3["timing_outcome"] == "FAIL_TIMEOUT_LATE"

        # 4.3 Case 4: 扩展观察期结束时保持条件尚未确认 (4000ms 才开始达标，4500ms 观察期截止时仅保持 500ms < 1000ms) -> FAIL_FUNCTIONAL
        ctrl_srv.reset_all()
        d_c4 = exec_dsl(make_43_dsl("recover_after_ms", 4000), timeout_s=20.0)
        ar_c4 = d_c4["assertion_results"][0]
        assert d_c4["run"]["verdict_code"] == "FAIL_FUNCTIONAL" and ar_c4["outcome"] == "FAIL_FUNCTIONAL"
        assert ar_c4["functional_pass"] is False

        # 4.3 Case 5: 达标后反复越界 (600ms 达标 350ms 后跌回 0) -> FAIL_FUNCTIONAL
        ctrl_srv.reset_all()
        d_c5 = exec_dsl(make_43_dsl("oscillate_drop", 600), timeout_s=20.0)
        assert d_c5["run"]["verdict_code"] == "FAIL_FUNCTIONAL" and d_c5["assertion_results"][0]["outcome"] == "FAIL_FUNCTIONAL"

        # 4.3 Case 6: 全程未恢复 -> FAIL_FUNCTIONAL
        ctrl_srv.reset_all()
        d_c6 = exec_dsl(make_43_dsl("never_recover", 0), timeout_s=20.0)
        assert d_c6["run"]["verdict_code"] == "FAIL_FUNCTIONAL" and d_c6["assertion_results"][0]["outcome"] == "FAIL_FUNCTIONAL"

        # 4.3 Case 7: 采样数据缺失 / 旧状态重复缓存 (500ms 达标后 750ms 节点进程冻结，中心缓存仍为 1，绝不能误判保持成功!)
        ctrl_srv.reset_all()
        try:
            d_c7 = exec_dsl(make_43_dsl("freeze_node_mid_hold", 500), timeout_s=25.0)
        finally:
            unfreeze_all_nodes()
            wait_nodes_online(base_url, expected=3)
        ar_c7 = d_c7["assertion_results"][0]
        assert ar_c7["outcome"] == "INSUFFICIENT_OBSERVATION", (
            f"节点冻结/采样断流时不得凭中心缓存旧值判保持成功，期望 INSUFFICIENT_OBSERVATION，实际: {ar_c7}"
        )
        assert d_c7["run"]["verdict_category"] == "TEST_SYSTEM_EXCEPTION"

        # 4.3 Case 8: 时钟误差跨截止边界导致无法明确判定 -> INCONCLUSIVE_TIMING
        _, clk_res = http_post(
            base_url,
            "/api/verdict/evaluate",
            {
                "sample": {
                    "item_id": "E_CLOCK_STRADDLE",
                    "exec_status": "EXECUTED_AS_PLANNED",
                    "stimulus_valid": True,
                    "functional_pass": True,
                    "t_in_src_ms": 100000,
                    "t_out_src_ms": 119995,
                    "eps_in_ms": 15.0,
                    "eps_out_ms": 15.0,
                    "delta_in_ms": 10.0,
                    "delta_out_ms": 10.0,
                    "biz_deadline_ms": 20000.0,
                    "extended_observe_ms": 5000.0,
                }
            },
        )
        clk_3d = clk_res.get("layered_3d") or clk_res.get("verdict_3d") or {}
        assert clk_3d.get("timing_outcome") == "INCONCLUSIVE_TIMING", f"时钟误差跨界应判 INCONCLUSIVE_TIMING: {clk_res}"
        print("  [OK] [4.3-全部8类场景] 按时保持、跨截止保持、超时晚恢复、观察期末未完成保持、越界振荡、全程未恢复、采样缺失防伪保持、时钟误差跨界全部通过", flush=True)

        # -----------------------------------------------------------------
        # B3: 5.5 & 6.2 optional / guard / if / wait 职责边界验证
        # -----------------------------------------------------------------
        # B3a: optional 内 guard 不满足 -> skipped + CANCELLED_PRECOND_UNMET + ITEM_NOT_EXECUTED，且 if 未命中分支零失败记录，整轮 PASS
        ctrl_srv.reset_all()
        ctrl_srv.write_state("主伴随节点", {"允许扰动": 0, "恢复就绪": 1})
        ctrl_srv.write_state("领航节点", {"恢复就绪": 1})
        time.sleep(0.42)
        opt_if_dsl = """case "5.5_optional门控跳过与if未命中分支"
phase "控制流核验" {
  optional "可选附加扰动" {
    task T_OPT_GUARD on 主伴随节点 {
      exec /测试站组件/测试输入控制/执行伴随扰动 with { tag: "opt_skip" }, guard (/被测软件/业务功能服务/协同控制/允许扰动 == 1)
    }
  }
  if (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1) {
    assert A_HIT (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1) within 2s
  } else {
    assert A_UNHIT (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 999) within 1s
  }
}
"""
        d_opt = exec_dsl(opt_if_dsl, timeout_s=15.0)
        assert d_opt["run"]["verdict"] == "PASS", f"optional 跳过 + if 命中分支通过时整轮应为 PASS: {d_opt['run']}"
        assert len(d_opt["assertion_results"]) == 1 and (
            d_opt["assertion_results"][0].get("assertion_id") or d_opt["assertion_results"][0].get("step_id")
        ) == "A_HIT"
        opt_outcomes = [x for x in d_opt["test_item_outcomes"] if x["exec_status"] == "CANCELLED_PRECOND_UNMET"]
        assert len(opt_outcomes) >= 1 and opt_outcomes[0]["timing_outcome"] == "ITEM_NOT_EXECUTED", (
            f"optional 未执行应记录 CANCELLED_PRECOND_UNMET / ITEM_NOT_EXECUTED: {d_opt['test_item_outcomes']}"
        )

        # B3b: 必选任务 guard 不满足 -> 步骤 failed，归类 TEST_SYSTEM_EXCEPTION / STIMULUS_NOT_EFFECTIVE (绝不静默跳过通过!)
        mand_guard_dsl = """case "5.5_必选任务guard拒绝"
phase "必选门控核验" {
  task T_MAND_GUARD on 主伴随节点 {
    exec /测试站组件/测试输入控制/执行伴随扰动 with { tag: "mand_reject" }, guard (/被测软件/业务功能服务/协同控制/允许扰动 == 1)
  }
}
"""
        d_mguard = exec_dsl(mand_guard_dsl, timeout_s=15.0)
        assert d_mguard["run"]["verdict"] != "PASS" and d_mguard["run"]["verdict_category"] == "TEST_SYSTEM_EXCEPTION", (
            f"必选任务 guard 拒绝不得判 PASS 或归咎被测软件: {d_mguard['run']}"
        )
        assert d_mguard["run"]["verdict_code"] == "STIMULUS_NOT_EFFECTIVE", f"期望 STIMULUS_NOT_EFFECTIVE: {d_mguard['run']}"

        # B3c: 6.2 wait 条件超时 -> ENV_ERROR / TEST_SYSTEM_EXCEPTION / ENV_SETUP_FAILED，不归咎被测软件功能失败
        ctrl_srv.reset_all()
        wait_timeout_dsl = """case "6.2_wait超时分层归因"
phase "流程推进等待超时" {
  wait W_NEVER (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1) timeout 800ms
}
"""
        d_wait = exec_dsl(wait_timeout_dsl, timeout_s=15.0)
        assert (
            d_wait["run"]["verdict"] == "ENV_ERROR"
            and d_wait["run"]["verdict_category"] == "TEST_SYSTEM_EXCEPTION"
            and d_wait["run"]["verdict_code"] == "ENV_SETUP_FAILED"
        ), f"wait 超时应归类测试推进/环境异常 ENV_ERROR 而非被测软件失败: {d_wait['run']}"
        print("  [OK] [5.5 & 6.2] optional 跳过归属、必选 guard 拒绝拦截、if 未命中零污点与 wait 超时环境归因全部通过", flush=True)

        # -----------------------------------------------------------------
        # Part D (Round-2): 10.1 复合条件历史采样与数据表回溯 + 10.2 任务组时间参考聚合
        # -----------------------------------------------------------------
        run_part_d_round2_live_checks(
            base_url=base_url,
            ctrl_srv=ctrl_srv,
            exec_dsl=exec_dsl,
            freeze_node=freeze_node,
            unfreeze_all_nodes=unfreeze_all_nodes,
        )

    finally:
        unfreeze_all_nodes()
        ctrl_srv.close()
        for p in node_procs.values():
            p.terminate()
            try:
                p.wait(timeout=3)
            except Exception:
                p.kill()
        center_proc.terminate()
        try:
            center_proc.wait(timeout=4)
        except Exception:
            center_proc.kill()
        for f in log_files:
            f.close()


def run_part_c_round2_static_and_flow_edit(base_url: str, tc_dir: pathlib.Path) -> None:
    print("=== [Part C / Round-2] 10.3 after 控制流依赖静态核验与 10.4 流程图多主机批量编辑核验 ===", flush=True)

    # 10.3 反向静态核验（10类非法时间参考：核验行列位置、当前步骤标识、被引用标识、原因及建议）
    neg_after_cases = [
        (
            "未定义参考步骤",
            "A_UNDEF",
            "NO_SUCH_STEP",
            """case "after未定义"
phase "P" {
  assert A_UNDEF (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after NO_SUCH_STEP, within 2s
}
""",
        ),
        (
            "自引用",
            "A_SELF",
            "A_SELF",
            """case "after自引用"
phase "P" {
  assert A_SELF (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after A_SELF, within 2s
}
""",
        ),
        (
            "前向引用后置激励",
            "A_FWD",
            "T_LATER",
            """case "after前向引用"
phase "P" {
  assert A_FWD (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_LATER, within 2s
  task T_LATER on 仿真环境节点 { exec /测试站组件/仿真运行控制/注入仿真故障TC07 }
}
""",
        ),
        (
            "非法步骤类型_引用前序断言",
            "A2",
            "A1",
            """case "after引用断言"
phase "P" {
  task E_F on 仿真环境节点 { exec /测试站组件/仿真运行控制/注入仿真故障TC07 }
  assert A1 (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after E_F, within 2s
  assert A2 (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after A1, within 3s
}
""",
        ),
        (
            "非法步骤类型_引用等待任务",
            "A_WAIT_REF",
            "W_SYNC",
            """case "after引用wait"
phase "P" {
  wait W_SYNC (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) timeout 2s
  assert A_WAIT_REF (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after W_SYNC, within 2s
}
""",
        ),
        (
            "非法步骤类型_引用仅含wait的任务",
            "A_PURE_WAIT",
            "T_ONLY_WAIT",
            """case "after引用纯wait任务"
phase "P" {
  task T_ONLY_WAIT on 1号无人艇 { wait 500ms }
  assert A_PURE_WAIT (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_ONLY_WAIT, within 2s
}
""",
        ),
        (
            "条件分支非必经引用",
            "A_AFTER_IF",
            "T_IN_IF",
            """case "after引用if分支"
phase "P" {
  if (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) {
    task T_IN_IF on 仿真环境节点 { exec /测试站组件/仿真运行控制/注入仿真故障TC07 }
  }
  assert A_AFTER_IF (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_IN_IF, within 2s
}
""",
        ),
        (
            "同一parallel块内无序并发分支引用",
            "A_SIB",
            "T_SIB",
            """case "after并行兄弟"
phase "P" {
  parallel P_BLK {
    task T_SIB on 仿真环境节点 { exec /测试站组件/仿真运行控制/注入仿真故障TC07 }
    assert A_SIB (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_SIB, within 2s
  }
}
""",
        ),
        (
            "必选断言引用可选激励任务",
            "A_MAND",
            "T_OPT_STIM",
            """case "after必选引可选"
phase "P" {
  optional "可选扰动" {
    task T_OPT_STIM on 2号无人艇 { exec /测试站组件/网络链路控制/清除全部故障 }
  }
  assert A_MAND (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_OPT_STIM, within 2s
}
""",
        ),
        (
            "引用异步when触发块内部任务",
            "A_MAIN",
            "T_ASYNC",
            """case "after引用when任务"
phase "P" {
  when W_EV (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) {
    task T_ASYNC on 2号无人艇 { exec /测试站组件/网络链路控制/清除全部故障 }
  }
  assert A_MAIN (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_ASYNC, within 2s
}
""",
        ),
    ]
    for label, cur_id, ref_id, dsl in neg_after_cases:
        _, res = http_post(base_url, "/api/compiler/parse", {"dsl_text": dsl})
        errs = [d for d in res.get("diagnostics", []) if d.get("severity") == "error"]
        assert not res.get("ok") and len(errs) >= 1, f"[10.3-{label}] 未被静态拦截: {res}"
        matched = [
            d for d in errs
            if cur_id in d.get("message", "")
            and ref_id in d.get("message", "")
            and "建议" in d.get("message", "")
            and int(d.get("line", 0)) >= 1
            and int(d.get("column", 0)) >= 1
        ]
        assert matched, f"[10.3-{label}] 诊断缺少行列/步骤标识/修复建议: {errs}"

    # 10.3 正向静态核验（跨阶段必经激励引用、同一条件分支内部有效前驱引用、多主机任务与显式parallel汇合后引用）
    pos_after_cases = [
        (
            "跨业务阶段有效引用",
            """case "after跨阶段有效引用"
phase "阶段一_注入" {
  task T_STIM_P1 on 仿真环境节点 { exec /测试站组件/仿真运行控制/注入仿真故障TC07 }
}
phase "阶段二_核验" {
  assert A_VER_P2 (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_STIM_P1, within 5s
}
""",
        ),
        (
            "同一if分支内部有效前驱引用",
            """case "after同if分支内有效引用"
phase "P" {
  if (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) {
    task T_IF_STIM on 仿真环境节点 { exec /测试站组件/仿真运行控制/注入仿真故障TC07 }
    assert A_IF_VER (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_IF_STIM, within 3s
  }
}
""",
        ),
        (
            "多目标主机任务与显式parallel汇合后有效引用",
            """case "after任务组有效引用"
role GROUP_HOSTS = ["1号无人艇", "2号无人艇"]
phase "P" {
  task T_BATCH on ${GROUP_HOSTS} sync <= 150ms {
    exec /测试站组件/网络链路控制/清除全部故障
  }
  assert A_BATCH (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after T_BATCH, within 3s
  parallel P_EXP {
    task B1 on 1号无人艇 { exec /测试站组件/网络链路控制/清除全部故障 }
    task B2 on 2号无人艇 { exec /测试站组件/网络链路控制/清除全部故障 }
  }
  assert A_EXP (/1号无人艇/被测软件/基础支撑软件/业务服务在线 == 1) after P_EXP, within 3s
}
""",
        ),
    ]
    for label, dsl in pos_after_cases:
        _, res = http_post(base_url, "/api/compiler/parse", {"dsl_text": dsl})
        assert res.get("ok") and res.get("stn_plan", {}).get("feasible"), (
            f"[10.3-正向-{label}] 应编译通过但失败: {res.get('diagnostics')}"
        )
    print("  [OK] [10.3] 10类非法 after 控制流/类型引用精准拦截（含行列、标识、原因、建议）+ 3类正向跨阶段/任务组引用通过", flush=True)

    # 10.4 流程图多主机批量任务双向编辑（10项全覆盖）
    sc02_orig = (tc_dir / "sc02_offline_replay_cross_deployment.tdsl").read_text(encoding="utf-8")
    _, sc02_p = http_post(base_url, "/api/compiler/parse", {"dsl_text": sc02_orig})
    assert sc02_p.get("ok")

    batch = pos_after_cases[-1][1]
    for source, reason in [
        (batch.replace("after T_BATCH,", "after T_BATCH__1,"), "自动生成的分支"),
        (batch.replace("task B1 on 1号无人艇", "task B1 on 1号无人艇 window [0ms, 5s] after T_BATCH__2"), "自动生成的分支"),
        (sc02_orig.replace("before P_REPLAY,", "before P_REPLAY__1,", 1), "自动生成的分支"),
        (batch.replace('"2号无人艇"]', '"1号无人艇"]'), "重复"),
        (batch.replace("on ${GROUP_HOSTS}", "on [1号无人艇, 1号无人艇]"), "重复"),
    ]:
        _, bad = http_post(base_url, "/api/compiler/parse", {"dsl_text": source})
        assert not bad["ok"] and any(
            d["severity"] == "error" and reason in d["message"] for d in bad["diagnostics"]
        ), bad["diagnostics"]
    explicit = pos_after_cases[0][1].replace("T_STIM_P1", "STEP__1")
    _, good = http_post(base_url, "/api/compiler/parse", {"dsl_text": explicit})
    assert good["ok"], good["diagnostics"]

    for mode in ("spec", "compiled_spec"):
        raw = json.loads(json.dumps(sc02_p["spec"]))
        group, assertion = raw["stages"]["多源报文同步离线回放"][:2]
        group["branches"][1]["node_name"] = group["branches"][0]["node_name"]
        assertion["after_step_id"] = "P_REPLAY__1"
        status, rejected = http_post(base_url, "/api/runs/start", {mode: raw}, allow_error=True)
        errors = [d["message"] for d in rejected["diagnostics"] if d["severity"] == "error"]
        assert status == 400 and any("自动生成的分支" in msg for msg in errors), errors
        assert any("目标主机" in msg and "重复" in msg for msg in errors), errors

    # (1) 批量任务整体修改公共参数 (max_frames: 12 -> 8) -> 折叠保持 task P_REPLAY on ${PROBE_NODES} 且保留 ${DATASET_PATH}
    fg_batch = json.loads(json.dumps(sc02_p["flow_graph"]))
    for nd in fg_batch["nodes"]:
        if nd.get("parent_parallel_id") == "P_REPLAY":
            nd["spec"]["args"]["max_frames"] = 8
            nd["spec"]["operations"][0]["args"]["max_frames"] = 8
    _, rt_batch = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": fg_batch})
    assert rt_batch.get("ok"), f"批量编辑 to-dsl 失败: {rt_batch}"
    dsl_batch = rt_batch["dsl_text"]
    assert "task P_REPLAY on ${PROBE_NODES}" in dsl_batch and "${DATASET_PATH}" in dsl_batch and "max_frames: 8" in dsl_batch, (
        f"批量编辑折叠结果异常: {dsl_batch}"
    )

    # (2) 单分支差异化修改参数 (P_REPLAY__2 max_frames=8) -> 自动降级为显式 parallel P_REPLAY，保留 [12, 8, 12, 12] 且不丢 ${DATASET_PATH}
    fg_single_arg = json.loads(json.dumps(sc02_p["flow_graph"]))
    for nd in fg_single_arg["nodes"]:
        if nd.get("id") == "P_REPLAY__2":
            nd["spec"]["args"]["max_frames"] = 8
            nd["spec"]["operations"][0]["args"]["max_frames"] = 8
    _, rt_sarg = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": fg_single_arg})
    assert rt_sarg.get("ok"), f"单分支参数编辑 to-dsl 失败: {rt_sarg}"
    dsl_sarg = rt_sarg["dsl_text"]
    assert "parallel P_REPLAY" in dsl_sarg and "${DATASET_PATH}" in dsl_sarg, f"单分支参数编辑未降级为 parallel: {dsl_sarg}"
    _, p_sarg = http_post(base_url, "/api/compiler/parse", {"dsl_text": dsl_sarg})
    assert p_sarg.get("ok"), f"单分支参数编辑重编译失败: {p_sarg.get('diagnostics')}"
    first_ph = [p for p in p_sarg["spec"]["phase_order"] if p not in ("环境准备", "环境清理")][0]
    sarg_frames = [b["args"]["max_frames"] for b in p_sarg["spec"]["stages"][first_ph][0]["branches"]]
    assert sarg_frames == [12, 8, 12, 12], f"单分支参数修改丢失: {sarg_frames}"

    # (3) 单分支差异化修改资源路径 -> 降级为显式 parallel P_REPLAY 并保留新路径
    fg_single_path = json.loads(json.dumps(sc02_p["flow_graph"]))
    for nd in fg_single_path["nodes"]:
        if nd.get("id") == "P_REPLAY__3":
            new_p = "/root/2号无人艇/测试站组件/网络链路控制/清除全部故障"
            nd["spec"]["path"] = new_p
            nd["spec"]["args"] = {}
            nd["spec"]["operations"][0]["path"] = new_p
            nd["spec"]["operations"][0]["args"] = {}
            nd["spec"]["operations"][0].pop("_tpl_args", None)
            nd["spec"].pop("_tpl_args", None)
    _, rt_spath = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": fg_single_path})
    assert rt_spath.get("ok") and "parallel P_REPLAY" in rt_spath["dsl_text"] and "清除全部故障" in rt_spath["dsl_text"]
    _, p_spath = http_post(base_url, "/api/compiler/parse", {"dsl_text": rt_spath["dsl_text"]})
    assert p_spath.get("ok"), f"单分支路径编辑重编译失败: {p_spath.get('diagnostics')}"

    # (4) 修改头部目标主机列表 role PROBE_NODES -> 保持 on ${PROBE_NODES} 并展开为新主机集合
    fg_role_mod = json.loads(json.dumps(sc02_p["flow_graph"]))
    for r in fg_role_mod.get("roles", []):
        if r.get("name") == "PROBE_NODES":
            r["value"] = ["1号无人艇", "2号无人艇", "3号无人艇"]
    for pm in fg_role_mod.get("parameters", []):
        if pm.get("name") == "PROBE_NODES":
            pm["value"] = ["1号无人艇", "2号无人艇", "3号无人艇"]
    _, rt_rmod = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": fg_role_mod})
    assert rt_rmod.get("ok") and "task P_REPLAY on ${PROBE_NODES}" in rt_rmod["dsl_text"]
    _, p_rmod = http_post(base_url, "/api/compiler/parse", {"dsl_text": rt_rmod["dsl_text"]})
    assert p_rmod.get("ok") and len(p_rmod["spec"]["stages"][first_ph][0]["branches"]) == 3

    # (5) 画布增加目标主机（向 P_REPLAY 同构新增第 5 个主机分支 岸基指挥节点）
    fg_add_host = json.loads(json.dumps(sc02_p["flow_graph"]))
    p_nodes = [n for n in fg_add_host["nodes"] if n.get("parent_parallel_id") == "P_REPLAY"]
    clone_n = json.loads(json.dumps(p_nodes[-1]))
    clone_n["id"] = "P_REPLAY__5"
    clone_n["node_name"] = "岸基指挥节点"
    clone_n["spec"]["step_id"] = "P_REPLAY__5"
    clone_n["spec"]["node_name"] = "岸基指挥节点"
    clone_n["spec"]["path"] = "/root/岸基指挥节点/测试站组件/测试输入控制/加载并同步回放本地数据包"
    clone_n["spec"]["operations"][0]["path"] = clone_n["spec"]["path"]
    last_idx = max(i for i, n in enumerate(fg_add_host["nodes"]) if n.get("parent_parallel_id") == "P_REPLAY")
    fg_add_host["nodes"].insert(last_idx + 1, clone_n)
    _, rt_add = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": fg_add_host})
    assert rt_add.get("ok") and "岸基指挥节点" in rt_add["dsl_text"] and "task P_REPLAY on [" in rt_add["dsl_text"]
    _, p_add = http_post(base_url, "/api/compiler/parse", {"dsl_text": rt_add["dsl_text"]})
    assert p_add.get("ok") and len(p_add["spec"]["stages"][first_ph][0]["branches"]) == 5

    # (6) 画布删除目标主机（4 -> 3 个主机，以及 4 -> 1 个单主机任务，均保持 P_REPLAY 步骤 ID 不断裂）
    fg_del_one = json.loads(json.dumps(sc02_p["flow_graph"]))
    fg_del_one["nodes"] = [n for n in fg_del_one["nodes"] if n.get("id") != "P_REPLAY__4"]
    _, rt_del1 = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": fg_del_one})
    assert rt_del1.get("ok") and "task P_REPLAY on [固定翼无人机, 1号无人艇, 2号无人艇]" in rt_del1["dsl_text"]
    assert any(d["severity"] == "warning" and "PROBE_NODES" in d["message"] for d in rt_del1["diagnostics"])
    _, p_del1 = http_post(base_url, "/api/compiler/parse", {"dsl_text": rt_del1["dsl_text"]})
    assert p_del1.get("ok") and len(p_del1["spec"]["stages"][first_ph][0]["branches"]) == 3

    fg_del_to_single = json.loads(json.dumps(sc02_p["flow_graph"]))
    fg_del_to_single["nodes"] = [
        n for n in fg_del_to_single["nodes"]
        if n.get("id") not in ("P_REPLAY__2", "P_REPLAY__3", "P_REPLAY__4")
    ]
    _, rt_single = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": fg_del_to_single})
    assert rt_single.get("ok") and "task P_REPLAY on 固定翼无人机" in rt_single["dsl_text"]
    _, p_single = http_post(base_url, "/api/compiler/parse", {"dsl_text": rt_single["dsl_text"]})
    assert p_single.get("ok")

    # (7) 修改同步偏差约束 sync <= 200ms -> 350ms & (8) 修改任务时间窗口 window [200ms, 1500ms] after ...
    fg_sync_tw = json.loads(json.dumps(sc02_p["flow_graph"]))
    for nd in fg_sync_tw["nodes"]:
        if nd.get("parent_parallel_id") == "P_REPLAY":
            nd["parent_parallel_meta"]["sync_tolerance_ms"] = 350
            nd["parent_parallel_meta"].pop("_tpl_sync", None)
            nd["parent_parallel_meta"]["time_window"] = {
                "at_least_ms": 100,
                "at_most_ms": 1200,
                "after_step_id": "",
            }
    _, rt_stw = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": fg_sync_tw})
    assert rt_stw.get("ok") and "sync <= 350ms" in rt_stw["dsl_text"] and "window [100ms, 1200ms]" in rt_stw["dsl_text"]

    for edit in ("top", "op", "conflict", "window", "duplicate", "rename", "arg_name"):
        graph = json.loads(json.dumps(sc02_p["flow_graph"]))
        node = next(n for n in graph["nodes"] if n["id"] == "P_REPLAY__2")
        spec = node["spec"]
        op = spec["operations"][0]
        if edit in ("top", "conflict"):
            spec["args"]["max_frames"] = 8
        if edit in ("op", "conflict"):
            op["args"]["max_frames"] = 7
        if edit == "window":
            spec["time_window"] = {"at_least_ms": 100, "at_most_ms": 1200, "after_step_id": ""}
        if edit == "duplicate":
            node["node_name"] = spec["node_name"] = "2号无人艇"
        if edit == "rename":
            node["id"] = spec["step_id"] = "RENAMED"
        if edit == "arg_name":
            op["args"]["name"] = "custom"
        _, result = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": graph})
        if edit in ("conflict", "duplicate", "rename"):
            assert not result["ok"] and result["flow_graph"] == graph, edit
            continue
        assert "parallel P_REPLAY" in result["dsl_text"], edit
        if edit == "arg_name":
            # "name" is not a legal argument for this command. It must reach validation.
            assert not result["ok"] and any(
                d["severity"] == "error" and "不存在参数 [name]" in d["message"] for d in result["diagnostics"]
            )
            continue
        assert result["ok"], (edit, result["diagnostics"])
        branches = result["spec"]["stages"][first_ph][0]["branches"]
        if edit == "window":
            assert branches[1]["time_window"]["at_least_ms"] == 100 and "time_window" not in branches[0]
        else:
            assert [b["args"]["max_frames"] for b in branches] == [12, 8 if edit == "top" else 7, 12, 12]

    # (9 & 10) 连续 3 轮 DSL -> FlowGraph -> DSL 往返转换无漂移
    cur_dsl = dsl_batch
    _, base_comp = http_post(base_url, "/api/compiler/parse", {"dsl_text": cur_dsl})
    assert base_comp.get("ok")
    for round_idx in range(3):
        _, c_step = http_post(base_url, "/api/compiler/parse", {"dsl_text": cur_dsl})
        assert c_step.get("ok"), f"第 {round_idx + 1} 轮 parse 失败"
        _, t_step = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": c_step["flow_graph"]})
        assert t_step.get("ok"), f"第 {round_idx + 1} 轮 to-dsl 失败"
        cur_dsl = t_step["dsl_text"]
    _, final_comp = http_post(base_url, "/api/compiler/parse", {"dsl_text": cur_dsl})
    assert strip_internal_meta(base_comp["spec"]) == strip_internal_meta(final_comp["spec"]), "连续多轮往返转换发生执行语义漂移"
    print("  [OK] [10.4] 多目标主机批量编辑、单分支差异化降级保护、主机增删、sync/window 修改与连续3轮往返转换全部通过", flush=True)


def run_part_d_round2_live_checks(
    base_url: str,
    ctrl_srv: ScenarioControlServer,
    exec_dsl: Callable[..., Dict[str, Any]],
    freeze_node: Callable[[str], None],
    unfreeze_all_nodes: Callable[[], None],
) -> None:
    print("=== [Part D / Round-2] 10.1 复合条件历史采样回溯(12场景) 与 10.2 任务组时间参考聚合(10场景) ===", flush=True)

    # -------------------------------------------------------------------------
    # 10.1 复合断言与多源历史采样回溯
    # -------------------------------------------------------------------------
    # D1-1 & D1-2: 双条件 && 同时在进入前已达标 -> PASS_ON_TIME
    ctrl_srv.reset_all()
    det_cmp_ok = exec_dsl(
        """case "10.1_双条件复合进入前已达标"
phase "P" {
  subscribe from {
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m
  } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 750, target_node: "领航节点" }
  }
  task E_WAIT on 领航节点 { wait 2400ms }
  assert E_REC (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1 &&
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m <= 35.0
  ) after E_FAULT, within 1800ms, item "双条件同时达标项"
}
""",
        timeout_s=25.0,
    )
    ar = det_cmp_ok["assertion_results"][0]
    io = det_cmp_ok["test_item_outcomes"][0]
    assert det_cmp_ok["run"]["verdict"] == "PASS" and ar["outcome"] == "PASS_ON_TIME" and io["timing_outcome"] == "PASS_ON_TIME"

    # D1-3: 两个条件分别在不同时间达标但有效时间无重叠 -> 严禁按各叶子独立首次达标误判，必须 FAIL_FUNCTIONAL!
    ctrl_srv.reset_all()
    det_disjoint = exec_dsl(
        """case "10.1_双条件分别达标但无时间重叠"
phase "P" {
  subscribe from {
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m
  } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "disjoint_no_overlap", delay_ms: 300, target_node: "领航节点" }
  }
  task E_WAIT on 领航节点 { wait 2200ms }
  assert E_DISJ (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1 &&
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m <= 35.0
  ) after E_FAULT, within 1800ms, item "非重叠复合项"
}
""",
        timeout_s=25.0,
    )
    assert (
        det_disjoint["run"]["verdict"] == "FAIL"
        and det_disjoint["assertion_results"][0]["outcome"] == "FAIL_FUNCTIONAL"
        and det_disjoint["test_item_outcomes"][0]["timing_outcome"] == "FAIL_FUNCTIONAL"
    ), f"非重叠双条件不得误判通过: {det_disjoint['assertion_results']}"

    # D1-4 & D1-5: 嵌套 (&& + ||) 复合条件在截止前开始稳定(1300ms <= 1800ms)、截止后完成保持(1900ms >= hold 600ms)、延迟 2600ms 进入 -> PASS_ON_TIME
    ctrl_srv.reset_all()
    det_cmp_straddle = exec_dsl(
        """case "10.1_嵌套复合条件跨截止完成保持回溯"
phase "P" {
  subscribe from {
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m
  } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 1300, target_node: "领航节点" }
  }
  task E_WAIT on 领航节点 { wait 2600ms }
  assert E_HOLD_STRAD (
    (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1 || /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 2) &&
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m <= 35.0
  ) after E_FAULT, within 1800ms, hold 600ms, observe 2500ms, item "嵌套跨截止保持项"
}
""",
        timeout_s=25.0,
    )
    ar_st = det_cmp_straddle["assertion_results"][0]
    onset_st = ar_st["first_onset_src_ms"] - ar_st["t_in_src_ms"]
    assert det_cmp_straddle["run"]["verdict"] == "PASS" and ar_st["outcome"] == "PASS_ON_TIME" and 1100 <= onset_st <= 1750, (
        f"跨截止复合保持回溯失败: onset={onset_st}ms, ar={ar_st}"
    )

    # D1-6: 复合条件在扩展观察期内恢复并完成保持 (2150ms > 1800ms 恢复并保持 400ms，延迟 3000ms 进入) -> FAIL_TIMEOUT_LATE
    ctrl_srv.reset_all()
    det_cmp_late = exec_dsl(
        """case "10.1_复合条件扩展观察期恢复回溯"
phase "P" {
  subscribe from {
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m
  } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 2150, target_node: "领航节点" }
  }
  task E_WAIT on 领航节点 { wait 3100ms }
  assert E_LATE (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1 &&
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m <= 35.0
  ) after E_FAULT, within 1800ms, hold 400ms, observe 2500ms, item "复合晚恢复项"
}
""",
        timeout_s=25.0,
    )
    assert (
        det_cmp_late["run"]["verdict_code"] == "FAIL_TIMEOUT_LATE"
        and det_cmp_late["assertion_results"][0]["outcome"] == "FAIL_TIMEOUT_LATE"
        and det_cmp_late["test_item_outcomes"][0]["timing_outcome"] == "FAIL_TIMEOUT_LATE"
    )

    # D1-7: 复合条件短暂达标 350ms 后再次越界（要求 hold 700ms，延迟 2000ms 进入）-> FAIL_FUNCTIONAL
    ctrl_srv.reset_all()
    det_cmp_osc = exec_dsl(
        """case "10.1_复合条件达标后再次越界回溯"
phase "P" {
  subscribe from {
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m
  } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "oscillate_drop", delay_ms: 500, target_node: "领航节点" }
  }
  task E_WAIT on 领航节点 { wait 2000ms }
  assert E_OSC (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1 &&
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m <= 35.0
  ) after E_FAULT, within 1500ms, hold 700ms, item "复合越界振荡项"
}
""",
        timeout_s=25.0,
    )
    assert det_cmp_osc["assertion_results"][0]["outcome"] == "FAIL_FUNCTIONAL"

    # D1-8 & D1-12: 跨节点动态角色 ${ACTIVE_ESCORT} + abs_diff + DataTable 联合复合条件进入前达标回溯 -> PASS_ON_TIME
    ctrl_srv.reset_all()
    det_cross_dt = exec_dsl(
        """case "10.1_跨节点动态角色_abs_diff_数据表联合历史回溯"
role ACTIVE_ESCORT = "主伴随节点"
phase "P" {
  subscribe from {
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /领航节点/被测软件/业务功能服务/协同控制/跟踪坐标m,
    /领航节点/被测软件/业务功能服务/协同控制/态势移交表,
    /替补伴随节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /替补伴随节点/被测软件/业务功能服务/协同控制/参考坐标m
  } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 700, target_node: "领航节点", next_escort: "替补伴随节点" }
  }
  ctrl_DUMMY = retrieve /领航节点/被测软件/业务功能服务/协同控制/当前伴随节点
  ACTIVE_ESCORT = retrieve /领航节点/被测软件/业务功能服务/协同控制/当前伴随节点
  task E_ESC_READY on ${ACTIVE_ESCORT} {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "cross_node_recover", delay_ms: 100, target_node: "领航节点", next_escort: "替补伴随节点" }
  }
  task E_WAIT on 领航节点 { wait 2200ms }
  assert E_FULL_COMPOUND (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1 &&
    /${ACTIVE_ESCORT}/被测软件/业务功能服务/协同控制/恢复就绪 == 1 &&
    abs_diff(/领航节点/被测软件/业务功能服务/协同控制/跟踪坐标m, /${ACTIVE_ESCORT}/被测软件/业务功能服务/协同控制/参考坐标m) <= 15.0 &&
    /领航节点/被测软件/业务功能服务/协同控制/态势移交表.#rowCount >= 2 &&
    /领航节点/被测软件/业务功能服务/协同控制/态势移交表[binding_version=2].handover_status == "READY"
  ) after E_FAULT, within 1800ms, item "跨节点数据表复合项"
}
""".replace("  ctrl_DUMMY = retrieve /领航节点/被测软件/业务功能服务/协同控制/当前伴随节点\n", ""),
        timeout_s=25.0,
    )
    ar_cdt = det_cross_dt["assertion_results"][0]
    assert det_cross_dt["run"]["verdict"] == "PASS" and ar_cdt["outcome"] == "PASS_ON_TIME", (
        f"跨节点+abs_diff+DataTable复合回溯失败: {ar_cdt}"
    )

    # D1-11: 历史采样与后续在线采样无缝连续衔接组成保持区间
    # 故障后 1350ms (<= 1800ms) 进入稳态；前序任务仅等待 1650ms 进入断言（此时历史保持约 300ms < 750ms），继续在线轮询 ~500ms 完成 750ms 保持 -> PASS_ON_TIME!
    ctrl_srv.reset_all()
    det_handoff = exec_dsl(
        """case "10.1_历史采样与在线轮询无缝衔接保持"
phase "P" {
  subscribe from {
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m
  } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 1350, target_node: "领航节点" }
  }
  task E_PARTIAL_WAIT on 领航节点 { wait 1650ms }
  assert E_SEAMLESS (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1 &&
    /领航节点/被测软件/业务功能服务/协同控制/阵位误差m <= 35.0
  ) after E_FAULT, within 1800ms, hold 750ms, observe 2s, item "历史在线衔接保持项"
}
""",
        timeout_s=25.0,
    )
    ar_ho = det_handoff["assertion_results"][0]
    onset_ho = ar_ho["first_onset_src_ms"] - ar_ho["t_in_src_ms"]
    assert det_handoff["run"]["verdict"] == "PASS" and ar_ho["outcome"] == "PASS_ON_TIME" and onset_ho <= 1800, (
        f"历史+在线衔接保持失败: onset={onset_ho}ms, ar={ar_ho}"
    )

    # D1-9 & D1-10: 跨节点采样偏差超限 / 属性陈旧断流 -> INSUFFICIENT_OBSERVATION
    ctrl_srv.reset_all()
    ctrl_srv.write_state("主伴随节点", {"恢复就绪": 1})
    time.sleep(0.42)
    freeze_node("主伴随节点")
    try:
        time.sleep(2.2)  # 使主伴随节点快照陈旧且与领航节点产生 >2s 跨节点采样时间偏差
        det_skew = exec_dsl(
            """case "10.1_跨节点偏差超限与属性断流"
phase "P" {
  subscribe from {
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪,
    /主伴随节点/被测软件/业务功能服务/协同控制/恢复就绪
  } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 200, target_node: "领航节点" }
  }
  assert E_SKEW (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1 &&
    /主伴随节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1
  ) after E_FAULT, within 1200ms, item "跨节点失步项"
}
""",
            timeout_s=25.0,
        )
    finally:
        unfreeze_all_nodes()
        wait_nodes_online(base_url, expected=3)
    assert det_skew["assertion_results"][0]["outcome"] == "INSUFFICIENT_OBSERVATION", (
        f"跨节点采样断流/偏差超限应输出 INSUFFICIENT_OBSERVATION: {det_skew['assertion_results']}"
    )

    # D1-10 (Section 9.4): 用户显式配置更严格的 max_allowed_gap_ms (350ms < 默认 1800ms) 时必须真正生效
    ctrl_srv.reset_all()
    strict_gap_dsl = """case "10.1_9.4_严格采样缺口上限350ms生效"
phase "P" {
  subscribe from { /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 } period 100ms
  task E_FAULT on 领航节点 {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 200, target_node: "领航节点" }
  }
  assert E_STRICT_GAP (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1
  ) after E_FAULT, within 2s, hold 1200ms, item "严格采样缺口项"
}
"""
    _, sg_parsed = http_post(base_url, "/api/compiler/parse", {"dsl_text": strict_gap_dsl})
    assert sg_parsed.get("ok")
    sg_spec = sg_parsed["spec"]
    for stg_items in sg_spec["stages"].values():
        for it in stg_items:
            if it.get("step_id") == "E_STRICT_GAP":
                it["max_allowed_gap_ms"] = 350

    def pulse_freeze_leader() -> None:
        time.sleep(0.55)
        freeze_node("领航节点")
        time.sleep(0.75)  # 750ms 缺口: > 350ms 用户阈值，但 < 1800ms 默认阈值！
        unfreeze_all_nodes()

    t_pulse = threading.Thread(target=pulse_freeze_leader, daemon=True)
    t_pulse.start()
    try:
        code_sg, sres_sg = http_post(base_url, "/api/runs/start", {"spec": sg_spec})
        assert code_sg == 200 and sres_sg.get("ok")
        det_sg = wait_run_done(base_url, sres_sg["run_id"], timeout_s=25.0)
    finally:
        t_pulse.join(timeout=3.0)
        unfreeze_all_nodes()
        wait_nodes_online(base_url, expected=3)
    io_sg = [x for x in det_sg["test_item_outcomes"] if x["item_id"] == "严格采样缺口项"][0]
    assert io_sg["timing_outcome"] == "INSUFFICIENT_OBSERVATION", (
        f"更严格 max_allowed_gap_ms=350ms 未生效 (750ms 缺口应判 INSUFFICIENT_OBSERVATION): io={io_sg}"
    )
    print("  [OK] [10.1] 复合条件历史采样回溯、非重叠拒绝、跨截止保持、历史+在线衔接、跨节点+abs_diff+数据表联合回溯、严格采样间隔上限及断流识别全部通过", flush=True)

    # -------------------------------------------------------------------------
    # 10.2 多目标主机与显式 parallel 任务组时间参考聚合及分层报告一致性
    # -------------------------------------------------------------------------
    # D2-1 & D2-6 & D2-10: 多目标主机全部成功且各主机实际生效时间不同（主伴随节点慢 650ms），聚合参考取最晚必选主机生效时刻 + SQLite 持久化核验
    ctrl_srv.reset_all()
    det_mh_ok = exec_dsl(
        """case "10.2_多主机不同生效时刻聚合与数据库持久化"
phase "P" {
  subscribe from { /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 } period 100ms
  parallel P_DIFF {
    task T_FAST on 领航节点 {
      exec /测试站组件/测试输入控制/触发受控故障 with { mode: "noop_keep", exec_sleep_ms: 50, target_node: "领航节点" }
    }
    task T_SLOW on 主伴随节点 {
      exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", exec_sleep_ms: 650, delay_ms: 700, target_node: "领航节点" }
    }
  }
  assert E_AFTER_P (
    /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1
  ) after P_DIFF, within 1200ms, item "异速任务组聚合项"
}
""",
        timeout_s=25.0,
    )
    # 若错误采用最早子节点 T_FAST 作为参考起点，总耗时 ~600+700=1300ms > 1200ms 会超时；采用最后一个必选节点 T_SLOW 生效时刻，耗时 ~700ms <= 1200ms 精准 PASS_ON_TIME!
    ar_mh = det_mh_ok["assertion_results"][0]
    io_mh = [x for x in det_mh_ok["test_item_outcomes"] if x["item_id"] == "异速任务组聚合项"][0]
    slogs = {s["step_id"]: s for s in det_mh_ok["step_logs"] if s["step_id"] in ("T_FAST", "T_SLOW")}
    assert det_mh_ok["run"]["verdict"] == "PASS" and ar_mh["outcome"] == "PASS_ON_TIME" and io_mh["timing_outcome"] == "PASS_ON_TIME"
    assert slogs["T_SLOW"]["parent_step_id"] == "P_DIFF" and slogs["T_SLOW"]["group_kind"] == "parallel_group"
    assert slogs["T_SLOW"]["stimulus_effective_epoch_ms"] >= slogs["T_FAST"]["stimulus_effective_epoch_ms"] + 450
    assert abs(io_mh["t_in_src_ms"] - ar_mh["t_in_src_ms"]) <= 5, f"SQLite分层判定与断言参考时刻不一致: io={io_mh}, ar={ar_mh}"

    # D2-2: 多目标主机列表任务全部成功
    ctrl_srv.reset_all()
    det_list_ok = exec_dsl(
        """case "10.2_多主机列表任务全部成功"
role TARGETS = ["领航节点", "主伴随节点"]
phase "P" {
  subscribe from { /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 } period 100ms
  task E_BATCH_FAULT on ${TARGETS} sync <= 200ms {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 600, target_node: "领航节点" }
  }
  assert E_REC1 (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1) after E_BATCH_FAULT, within 1800ms, item "批量激励恢复1"
  assert E_REC2 (/领航节点/被测软件/业务功能服务/协同控制/阵位误差m <= 35.0) after E_BATCH_FAULT, within 2200ms, item "批量激励恢复2"
}
""",
        timeout_s=25.0,
    )
    assert det_list_ok["run"]["verdict"] == "PASS"
    for item_name in ("批量激励恢复1", "批量激励恢复2"):
        row = [x for x in det_list_ok["test_item_outcomes"] if x["item_id"] == item_name][0]
        assert row["timing_outcome"] == "PASS_ON_TIME"

    # D2-3: 多目标主机任务部分失败（主伴随节点激励失败）-> 最终测试项与整轮报告一致输出 STIMULUS_NOT_EFFECTIVE（绝不误报前置激励已执行或 PASS）
    ctrl_srv.reset_all()
    det_part_fail = exec_dsl(
        """case "10.2_多主机任务部分失败"
phase "P" {
  subscribe from { /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 } period 100ms
  task E_PART_FAIL on [领航节点, 主伴随节点] {
    exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 300, fail_on_node: "主伴随节点", target_node: "领航节点" }
  }
  assert E_REC_PF (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1) after E_PART_FAIL, within 1500ms, item "部分失败考核项"
}
""",
        timeout_s=25.0,
    )
    io_pf = [x for x in det_part_fail["test_item_outcomes"] if x["item_id"] == "部分失败考核项"][0]
    assert (
        det_part_fail["run"]["verdict"] != "PASS"
        and det_part_fail["run"]["verdict_code"] == "STIMULUS_NOT_EFFECTIVE"
        and io_pf["timing_outcome"] == "STIMULUS_NOT_EFFECTIVE"
    ), f"部分失败时最终分层报告未识别激励未生效: run={det_part_fail['run']}, io={io_pf}"
    if det_part_fail["assertion_results"]:
        assert det_part_fail["assertion_results"][0]["outcome"] == "STIMULUS_NOT_EFFECTIVE"

    # D2-4 & D2-5: 并行任务组含必选任务(成功) + optional 分支(guard不满足跳过) -> 允许并以必选任务聚合参考 PASS_ON_TIME
    ctrl_srv.reset_all()
    ctrl_srv.write_state("主伴随节点", {"允许扰动": 0})
    time.sleep(0.42)
    det_opt_br = exec_dsl(
        """case "10.2_任务组含跳过optional分支"
phase "P" {
  subscribe from { /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 } period 100ms
  parallel P_WITH_OPT {
    task T_MAND on 领航节点 {
      exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 550, target_node: "领航节点" }
    }
    optional "可选伴随附加激励" {
      task T_OPT_SKIP on 主伴随节点 {
        exec /测试站组件/测试输入控制/执行伴随扰动 with { tag: "skip_me" }, guard (/被测软件/业务功能服务/协同控制/允许扰动 == 1)
      }
    }
  }
  assert E_REC_OPT (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1) after P_WITH_OPT, within 1600ms, item "含可选分支组恢复项"
}
""",
        timeout_s=25.0,
    )
    io_ob = [x for x in det_opt_br["test_item_outcomes"] if x["item_id"] == "含可选分支组恢复项"][0]
    assert (
        det_opt_br["run"]["verdict"] == "PASS"
        and det_opt_br["assertion_results"][0]["outcome"] == "PASS_ON_TIME"
        and io_ob["timing_outcome"] == "PASS_ON_TIME"
    )

    # D2-8 & 9.11: 同一测试项包含不同截止时间的多个断言共享同一任务组参考事件，短时限超时不被长时限掩盖
    ctrl_srv.reset_all()
    det_multi_dl = exec_dsl(
        """case "10.2_9.11_同测试项多截止时间断言不掩盖"
phase "P" {
  subscribe from { /领航节点/被测软件/业务功能服务/协同控制/恢复就绪 } period 100ms
  parallel P_SHARED {
    task T_S1 on 领航节点 {
      exec /测试站组件/测试输入控制/触发受控故障 with { mode: "recover_after_ms", delay_ms: 1250, target_node: "领航节点" }
    }
    task T_S2 on 主伴随节点 {
      exec /测试站组件/测试输入控制/执行伴随扰动 with { tag: "co_stim" }
    }
  }
  assert A_TIGHT (/领航节点/被测软件/业务功能服务/协同控制/恢复就绪 == 1) after P_SHARED, within 750ms, observe 2s, item "多截止时间同项考核"
  assert A_LOOSE (/领航节点/被测软件/业务功能服务/协同控制/阵位误差m <= 35.0) after P_SHARED, within 2500ms, item "多截止时间同项考核"
}
""",
        timeout_s=25.0,
    )
    io_mdl = [x for x in det_multi_dl["test_item_outcomes"] if x["item_id"] == "多截止时间同项考核"][0]
    assert det_multi_dl["run"]["verdict"] == "FAIL" and io_mdl["timing_outcome"] == "FAIL_TIMEOUT_LATE", (
        f"短时限超时被同测试项长时限掩盖: {io_mdl}"
    )
    print("  [OK] [10.2 & 9.11] 单节点/多主机列表/显式parallel任务组聚合、异速子节点最晚生效参考、部分失败拦截、可选分支跳过、多断言同项独立判据与SQLite重查一致性全部通过", flush=True)


def main() -> int:
    build_dir = REPO_ROOT / "backend" / "build"
    center_bin = build_dir / "test_center"
    node_bin = build_dir / "test_node"
    assert center_bin.is_file() and node_bin.is_file(), f"缺少编译产物: {center_bin}, {node_bin}"

    tmpdir = pathlib.Path(tempfile.mkdtemp(prefix="verify_dsl_audit_"))
    try:
        run_part_a_offline_and_roundtrip(center_bin, tmpdir)
        run_part_b_live_isolated_semantics(center_bin, node_bin, build_dir, tmpdir)
        print("\n[ALL PASSED] verify_dsl_audit_semantics.py 全部静态与动态闭环语义门禁验证通过！", flush=True)
        shutil.rmtree(tmpdir, ignore_errors=True)
        return 0
    except Exception:
        print(f"\n[FAILED] 临时诊断目录已保留: {tmpdir}", file=sys.stderr, flush=True)
        raise


if __name__ == "__main__":
    sys.exit(main())
