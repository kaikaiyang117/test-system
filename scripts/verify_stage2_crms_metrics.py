#!/usr/bin/env python3
"""
阶段二自动化验收脚本 (scripts/verify_stage2_crms_metrics.py)：
1. 校验 8 节点在线及五张 CRMS 关键业务 DataTable（岸基态势移交汇总表、岸基融合航迹表、1号艇融合航迹表、
   多旋翼光电查证确认表、中继浮标空中航迹中继表）与仿真环境节点“重置七节点实验环境”命令已注册到全局资源树；
2. 校验 testcases/ 下 tc01 ~ tc06 六套标准用例通过正式 TestFlowDSL 语法编译、SemanticChecker 静态检查
   及 DSL <-> FlowGraph 双向无损转换；
3. 依次实机执行 tc01 ~ tc06 全流程，校验业务 DataTable 实时行数据填充、中心派生曲线
   (/root/中心评估指标/航迹融合定位误差m) 入库、容器级 cgroup 资源采样、EventWatcher 事件触发记录，
   以及 SQLite computed_metrics 中准确生成航迹融合定位RMSE/MAE/Max/配对样本数、故障检出耗时与替补接管恢复耗时。
"""
from __future__ import annotations

import argparse
import json
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from typing import Any, Dict, List, Optional, Tuple

TESTCASE_IDS = [
    "tc01_cluster_baseline_health",
    "tc02_full_coop_mission_normal",
    "tc03_usv2_disconnect_backup_takeover",
    "tc04_basic_service_unload_reload",
    "tc05_weak_network_delay_loss",
    "tc06_timeline_event_driven_guard",
]

EXPECTED_DATATABLES: List[Tuple[str, str, List[str]]] = [
    (
        "岸基指挥节点",
        "/root/岸基指挥节点/被测软件/业务功能服务/岸基任务管理/态势移交汇总表",
        [
            "sim_time_ms",
            "task_id",
            "fused_track_id",
            "target_confirmed",
            "confirmed_class",
            "fused_east_m",
            "fused_north_m",
            "north_escort_node",
            "south_escort_node",
            "binding_version",
            "handover_status",
        ],
    ),
    (
        "岸基指挥节点",
        "/root/岸基指挥节点/被测软件/业务功能服务/多源航迹融合/融合航迹表",
        [
            "sim_time_ms",
            "fused_track_id",
            "host_node",
            "source_count",
            "sources",
            "east_m",
            "north_m",
            "vel_east_mps",
            "vel_north_mps",
            "confidence",
        ],
    ),
    (
        "1号无人艇",
        "/root/1号无人艇/被测软件/业务功能服务/多源航迹融合/融合航迹表",
        [
            "sim_time_ms",
            "fused_track_id",
            "host_node",
            "source_count",
            "sources",
            "east_m",
            "north_m",
            "vel_east_mps",
            "vel_north_mps",
            "confidence",
        ],
    ),
    (
        "多旋翼无人机",
        "/root/多旋翼无人机/被测软件/业务功能服务/抵近光电查证/光电查证确认表",
        [
            "sim_time_ms",
            "fused_track_id",
            "verifier_node",
            "visual_class",
            "non_cooperative_flag",
            "range_m",
            "est_east_m",
            "est_north_m",
            "confidence",
        ],
    ),
    (
        "中继浮标节点",
        "/root/中继浮标节点/被测软件/业务功能服务/海空通信中继/空中航迹中继表",
        [
            "sim_time_ms",
            "relay_seq",
            "origin_node",
            "via_node",
            "track_id",
            "est_east_m",
            "est_north_m",
            "confidence",
        ],
    ),
    (
        "1号无人艇",
        "/root/1号无人艇/被测软件/基础支撑软件/订阅连接状态表",
        [
            "对端节点",
            "通信地址",
            "连接状态",
        ],
    ),
]


class CenterClient:
    def __init__(self, base_url: str) -> None:
        self.base_url = base_url.rstrip("/")

    def get(self, path: str, timeout: float = 20.0) -> Dict[str, Any]:
        with urllib.request.urlopen(self.base_url + path, timeout=timeout) as resp:
            return json.loads(resp.read().decode("utf-8"))

    def post(self, path: str, payload: Dict[str, Any], timeout: float = 30.0) -> Tuple[int, Dict[str, Any]]:
        raw = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        req = urllib.request.Request(
            self.base_url + path,
            data=raw,
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                return resp.status, json.loads(resp.read().decode("utf-8"))
        except urllib.error.HTTPError as err:
            return err.code, json.loads(err.read().decode("utf-8"))


def strip_locations(obj: Any) -> Any:
    if isinstance(obj, dict):
        return {k: strip_locations(v) for k, v in obj.items() if k not in ("_line", "_col")}
    if isinstance(obj, list):
        return [strip_locations(x) for x in obj]
    return obj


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


def unwrap_row(row: Dict[str, Any]) -> Dict[str, Any]:
    out: Dict[str, Any] = {}
    for k, v in row.items():
        if isinstance(v, dict) and "value" in v:
            out[k] = v["value"]
        else:
            out[k] = v
    return out


def wait_run_complete(client: CenterClient, run_id: str, timeout_s: float = 180.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last_snap: Dict[str, Any] = {}
    last_stage = ""
    last_step = ""
    while time.monotonic() < deadline:
        time.sleep(0.5)
        last_snap = client.get("/api/runs/active")["active_run"]
        stg = last_snap.get("current_stage", "")
        stp = last_snap.get("current_step_id", "")
        if (stg, stp) != (last_stage, last_step) and (stg or stp):
            print(f"    [progress] stage={stg} step={stp}")
            last_stage, last_step = stg, stp
        if not last_snap.get("running", False) and last_snap.get("run_id") == run_id:
            return last_snap
    raise AssertionError(f"测试运行 {run_id} 超时 ({timeout_s}s); 最后状态={last_snap}")


def verify_tree_contracts(client: CenterClient) -> None:
    print("=== [Stage 2 - Check 1] 核验 8 节点在线、5 张 CRMS 业务数据表及一键重置命令挂载 ===")
    st = client.get("/api/status")
    print(f"在线受控节点: {st['online_count']} / {st['total_count']}")
    assert st["online_count"] == 8, f"要求 8 个受控节点全部在线，当前在线={st['online_count']}"

    cached_trees: Dict[str, Dict[str, Any]] = {}
    for node_name, tbl_path, expected_cols in EXPECTED_DATATABLES:
        if node_name not in cached_trees:
            q = urllib.parse.quote(node_name)
            cached_trees[node_name] = client.get(f"/api/tree?node={q}&refresh=1")
        node_obj = find_tree_node(cached_trees[node_name], tbl_path)
        assert node_obj is not None, f"节点 [{node_name}] 资源树缺少业务数据表: {tbl_path}"
        assert node_obj.get("resourceType") == "DataTable", f"类型错误: {node_obj}"
        cols_dict = node_obj.get("columns", {})
        for col in expected_cols:
            assert col in cols_dict, f"数据表 {tbl_path} 缺少列 {col}, 实测列={list(cols_dict.keys())}"
        print(f"  [OK] DataTable {tbl_path} (列数={len(cols_dict)}, 当前行数={node_obj.get('rowCount', 0)})")

    sim_q = urllib.parse.quote("仿真环境节点")
    sim_tree = client.get(f"/api/tree?node={sim_q}&refresh=1")
    reset_path = "/root/仿真环境节点/测试站组件/仿真运行控制/重置七节点实验环境"
    reset_cmd = find_tree_node(sim_tree, reset_path)
    assert reset_cmd is not None and reset_cmd.get("resourceType") == "Command", (
        f"仿真环境节点缺少重置命令: {reset_path}"
    )
    print(f"  [OK] Command   {reset_path}")


def verify_testcases_compilation(client: CenterClient) -> Dict[str, str]:
    print("\n=== [Stage 2 - Check 2] 核验 tc01 ~ tc06 编译、静态语义检查与流程图双向无损转换 ===")
    dsl_by_id: Dict[str, str] = {}
    for cid in TESTCASE_IDS:
        detail = client.get(f"/api/testcases/detail?id={cid}")
        assert detail.get("ok") is True, f"读取用例 {cid} 失败: {detail}"
        comp = detail["compile"]
        errs = [d for d in comp.get("diagnostics", []) if d.get("severity") == "error"]
        assert comp.get("ok") is True and not errs, f"用例 {cid} 编译失败: {comp.get('diagnostics')}"

        code_rt, rt = client.post("/api/compiler/to-dsl", {"flow_graph": comp["flow_graph"]})
        assert code_rt == 200 and rt.get("ok") is True, f"用例 {cid} 流程图逆向生成 DSL 失败: {rt}"
        def executable_spec(result):
            spec = strip_locations(result["spec"])
            for subscriptions in spec["table_subscriptions"].values():
                for subscription in subscriptions:
                    subscription.pop("line", None)
                    subscription.pop("column", None)
            return spec

        assert executable_spec(comp) == executable_spec(rt), (
            f"用例 {cid} DSL -> FlowGraph -> DSL 可执行结构不一致!"
        )
        dsl_by_id[cid] = detail["dsl_text"]
        print(
            f"  [OK] {cid:<38} | nodes={len(comp['flow_graph']['nodes']):2d} "
            f"| edges={len(comp['flow_graph']['edges']):2d} | diagnostics={len(comp['diagnostics'])}"
        )
    return dsl_by_id


def metrics_dict(detail: Dict[str, Any]) -> Dict[str, Dict[str, Any]]:
    return {m["metric_name"]: m for m in detail.get("computed_metrics", [])}


def run_and_verify_case(client: CenterClient, cid: str, dsl_text: str) -> Dict[str, Any]:
    print(f"\n=== [Stage 2 - Run] 执行测试用例: {cid} ===")
    t0 = time.monotonic()
    code, start_res = client.post("/api/runs/start", {"dsl_text": dsl_text})
    assert code == 200 and start_res.get("ok") is True, f"启动 {cid} 失败 ({code}): {start_res}"
    run_id = start_res["run_id"]
    snap = wait_run_complete(client, run_id, timeout_s=210.0)
    wall_s = round(time.monotonic() - t0, 2)
    print(f"  -> {cid} 完成 ({wall_s}s): verdict={snap['verdict']} | {snap.get('summary', '')}")

    detail = client.get(f"/api/runs/detail?run_id={run_id}")
    if cid == "tc03_usv2_disconnect_backup_takeover":
        table_path = "/root/岸基指挥节点/被测软件/业务功能服务/岸基任务管理/态势移交汇总表"
        query = urllib.parse.urlencode({"run_id": run_id, "table_path": table_path})
        handover_rows = client.get(f"/api/runs/table-window-rows?{query}")["rows"]
        print(f"  -> run_id={run_id} 岸基移交表增量记录数={len(handover_rows)}")
        print("  -> 岸基移交表入库记录:", json.dumps(handover_rows, ensure_ascii=False))
        if snap["verdict"] == "PASS":
            assert any(
                str(entry["row"].get("binding_version")) == "2"
                and entry["row"].get("south_escort_node") == "3号无人艇"
                and entry["row"].get("handover_status") == "READY"
                for entry in handover_rows
            ), f"{run_id} 缺少版本 2 的岸基移交记录"
    if snap["verdict"] != "PASS":
        print("  [失败诊断 - step_logs]:", json.dumps(detail.get("step_logs", []), ensure_ascii=False, indent=2))
        print(
            "  [失败诊断 - assertion_results]:",
            json.dumps(detail.get("assertion_results", []), ensure_ascii=False, indent=2),
        )
    assert snap["verdict"] == "PASS", f"期望 {cid} 结论为 PASS，实测={snap['verdict']}: {snap.get('summary')}"
    assert detail["run"]["verdict"] == "PASS"

    m_map = metrics_dict(detail)
    if m_map:
        print("  -> computed_metrics:")
        for k, m in m_map.items():
            print(f"     * {k}: {m['metric_value']} {m['unit']} ({m['detail']})")

    if cid == "tc01_cluster_baseline_health":
        assert len(detail["assertion_results"]) >= 10, "tc01 断言数量应 >= 10"
        tc01_samples = client.get(f"/api/runs/samples?run_id={run_id}&limit=10000")["samples"]
        tc01_c_cpu = [s for s in tc01_samples if str(s.get("metric_path", "")).endswith("/业务容器CPU占用率")]
        tc01_c_mem = [s for s in tc01_samples if str(s.get("metric_path", "")).endswith("/业务容器内存占用MB")]
        assert len(tc01_c_cpu) >= 4 and len(tc01_c_mem) >= 2, (
            f"tc01 缺少连续容器级 cgroup 采样点: cpu={len(tc01_c_cpu)}, mem={len(tc01_c_mem)}"
        )

    elif cid == "tc02_full_coop_mission_normal":
        # Verify real rows populated in CRMS business DataTables right after mission completion
        for node_name, tbl_path in (
            ("1号无人艇", "/root/1号无人艇/被测软件/业务功能服务/多源航迹融合/融合航迹表"),
            ("多旋翼无人机", "/root/多旋翼无人机/被测软件/业务功能服务/抵近光电查证/光电查证确认表"),
            ("中继浮标节点", "/root/中继浮标节点/被测软件/业务功能服务/海空通信中继/空中航迹中继表"),
            ("岸基指挥节点", "/root/岸基指挥节点/被测软件/业务功能服务/岸基任务管理/态势移交汇总表"),
            ("1号无人艇", "/root/1号无人艇/被测软件/基础支撑软件/订阅连接状态表"),
        ):
            ntree = client.get(f"/api/tree?node={urllib.parse.quote(node_name)}&refresh=1")
            tnode = find_tree_node(ntree, tbl_path)
            assert tnode is not None
            rows = [unwrap_row(r) for r in tnode.get("rows", [])]
            print(f"  -> 实时业务表 {tbl_path}: rowCount={len(rows)}, sample={rows[-1] if rows else {}}")
            assert len(rows) >= 1, f"{tbl_path} 应包含至少 1 行实时协同业务记录"

        for key in ("航迹融合定位RMSE", "航迹融合平均误差MAE", "航迹融合最大误差Max", "航迹融合配对样本数"):
            assert key in m_map, f"tc02 缺少定量指标 {key}, 实测={list(m_map.keys())}"
        assert 0.0 <= float(m_map["航迹融合定位RMSE"]["metric_value"]) <= 35.0
        assert float(m_map["航迹融合配对样本数"]["metric_value"]) >= 5.0

        err_q = urllib.parse.quote("中心评估指标")
        derived = client.get(f"/api/runs/samples?run_id={run_id}&node_name={err_q}")["samples"]
        print(f"  -> 派生误差时间序列样本点数 (/root/中心评估指标/航迹融合定位误差m): {len(derived)}")
        assert len(derived) >= 5, "缺少派生航迹融合定位误差时间序列样本"

    elif cid == "tc03_usv2_disconnect_backup_takeover":
        for key in ("航迹融合定位RMSE", "故障检出耗时", "替补接管恢复耗时"):
            assert key in m_map, f"tc03 缺少定量指标 {key}, 实测={list(m_map.keys())}"
        dt_det = float(m_map["故障检出耗时"]["metric_value"])
        dt_rec = float(m_map["替补接管恢复耗时"]["metric_value"])
        assert 0.0 <= dt_det <= 12000.0, f"故障检出耗时异常: {dt_det} ms"
        assert dt_rec >= dt_det and dt_rec <= 25000.0, f"替补接管恢复耗时异常: {dt_rec} ms (detect={dt_det} ms)"

        shore_tree = client.get(f"/api/tree?node={urllib.parse.quote('岸基指挥节点')}&refresh=1")
        sum_tbl = find_tree_node(shore_tree, "/root/岸基指挥节点/被测软件/业务功能服务/岸基任务管理/态势移交汇总表")
        assert sum_tbl is not None
        rows = [unwrap_row(r) for r in sum_tbl.get("rows", [])]
        print(f"  -> 岸基态势移交汇总表行数={len(rows)}, 最新行={rows[-1] if rows else {}}")
        assert any(r.get("south_escort_node") == "3号无人艇" and int(r.get("binding_version", 0)) == 2 for r in rows)

    elif cid == "tc04_basic_service_unload_reload":
        for key in ("航迹融合定位RMSE", "故障检出耗时", "替补接管恢复耗时"):
            assert key in m_map, f"tc04 缺少定量指标 {key}, 实测={list(m_map.keys())}"
        usv2_tree = client.get(f"/api/tree?node={urllib.parse.quote('2号无人艇')}&refresh=1")
        svc_node = find_tree_node(usv2_tree, "/root/2号无人艇/被测软件/基础支撑软件/已加载服务列表")
        assert svc_node is not None
        loaded = svc_node.get("data", {}).get("value", "")
        print(f"  -> 2号无人艇恢复后已加载服务列表: {loaded}")
        assert "UsvManeuverEscortService" in loaded and "UsvRadarEoTrackService" in loaded

    elif cid == "tc05_weak_network_delay_loss":
        assert "航迹融合定位RMSE" in m_map, f"tc05 缺少航迹融合定位RMSE: {list(m_map.keys())}"
        hold_assertions = [a for a in detail["assertion_results"] if a.get("mode") == "hold"]
        assert hold_assertions and all(a["passed"] for a in hold_assertions), "tc05 缺少通过的 hold 保持断言"

    elif cid == "tc06_timeline_event_driven_guard":
        assert detail["run"].get("verdict_code", "PASS_ON_TIME") == "PASS_ON_TIME", (
            f"tc06 期望分层结论代码为 PASS_ON_TIME，实测={detail['run']}"
        )
        ev_triggers = [
            s for s in detail.get("step_logs", []) if s.get("action_type") == "event_trigger"
        ]
        print(
            f"  -> EventWatcher 触发记录数={len(ev_triggers)}, "
            f"watchers={[s.get('step_id') for s in ev_triggers]}"
        )
        assert len(ev_triggers) >= 1 and all(bool(s.get("ok")) for s in ev_triggers), (
            f"tc06 step_logs 缺少 action_type=='event_trigger' 的成功触发记录: {detail.get('step_logs')}"
        )

        assert "航迹融合定位RMSE" in m_map, f"tc06 缺少定量指标 航迹融合定位RMSE: {list(m_map.keys())}"
        assert 0.0 <= float(m_map["航迹融合定位RMSE"]["metric_value"]) <= 35.0
        assert float(m_map.get("航迹融合配对样本数", {}).get("metric_value", 0.0)) >= 3.0

        tc06_samples = client.get(f"/api/runs/samples?run_id={run_id}&limit=30000")["samples"]
        c_cpu_pts = [
            s for s in tc06_samples if str(s.get("metric_path", "")).endswith("/业务容器CPU占用率")
        ]
        c_mem_pts = [
            s for s in tc06_samples if str(s.get("metric_path", "")).endswith("/业务容器内存占用MB")
        ]
        valid_mem_pts = [s for s in c_mem_pts if float(s.get("numeric_value") or 0.0) > 5.0]
        mem_nodes = sorted({str(s.get("node_name", "")) for s in valid_mem_pts if s.get("node_name")})
        print(
            f"  -> 容器级 cgroup 样本点数: 业务容器CPU占用率={len(c_cpu_pts)}, "
            f"业务容器内存占用MB={len(c_mem_pts)} (有效>5MB点数={len(valid_mem_pts)}, 节点={mem_nodes})"
        )
        assert len(c_cpu_pts) >= 8, f"tc06 业务容器CPU占用率样本点不足: {len(c_cpu_pts)}"
        assert len(valid_mem_pts) >= 8 and len(mem_nodes) >= 4, (
            f"tc06 业务容器内存占用MB有效样本点不足: valid={len(valid_mem_pts)}, nodes={mem_nodes}"
        )
        hold_assertions = [a for a in detail["assertion_results"] if a.get("mode") == "hold"]
        assert hold_assertions and all(a["passed"] for a in hold_assertions), "tc06 缺少通过的 hold 保持断言"

    return detail


def main() -> int:
    parser = argparse.ArgumentParser(description="Stage 2 CRMS DataTables & MetricAnalyzer Verification")
    parser.add_argument(
        "--base",
        default=os.environ.get("THESIS_CENTER_BASE", "http://127.0.0.1:10088"),
        help="Center HTTP API base URL (default: http://127.0.0.1:10088)",
    )
    parser.add_argument(
        "--compile-only",
        action="store_true",
        help="Only verify resource tree DataTables/Command contracts and tc01~tc06 compilation",
    )
    parser.add_argument(
        "--cases",
        default=",".join(TESTCASE_IDS),
        help="Comma-separated testcase IDs to execute",
    )
    args = parser.parse_args()

    client = CenterClient(args.base)
    verify_tree_contracts(client)
    dsl_by_id = verify_testcases_compilation(client)

    if args.compile_only:
        print("\nSTAGE 2 TREE & COMPILER CHECKS PASSED (--compile-only)!")
        return 0

    selected = [c.strip() for c in args.cases.split(",") if c.strip()]
    for cid in selected:
        if cid not in dsl_by_id:
            raise AssertionError(f"未知测试用例 ID: {cid}")
        run_and_verify_case(client, cid, dsl_by_id[cid])

    print("\nALL STAGE 2 CRMS DATATABLES, QUANTITATIVE METRICS & 6 COLLABORATIVE TESTCASES PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
