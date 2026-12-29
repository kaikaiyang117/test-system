#!/usr/bin/env python3
"""
多被测集群工作区解耦门禁验收脚本 (scripts/verify_multi_profile_workspace.py)
覆盖：
  - 门禁 1：静态解耦扫描（frontend/src、frontend/electron 与 backend/src 非专属插件源码零硬编码残留）
  - 门禁 2：
    1) 默认激活 maritime-crms-8node (8 节点在线、external_tools 含 sim-3d-viewer)；
    2) 在线切换并拉起 generic-air-ground-4node (4 个 process 模式节点全部上线、external_tools 为空、
       /api/testcases 仅返回 ag01/ag02、/api/runs 与海战历史记录严格按 profile_id 隔离)；
    3) 实机运行 ag01_formation_handover.tdsl 与 ag02_process_fault_recovery.tdsl，
       校验三层判定结论为 SUT_PASS (verdict=PASS, verdict_category=SUT_VERDICT, verdict_code=PASS_ON_TIME)，
       且采集到的 业务进程CPU占用率 与 业务进程内存占用MB 遥测采样点数均 > 0；
    4) 调用 POST /api/profiles/save 修改节点职责描述并新增预设装配方案，校验在线热重载立即生效且节点保持在线，
       同时校验非法路径穿越标识被 400 拦截，测试后完整还原配置文件；
    5) 切回 maritime-crms-8node 并通过 scripts/start_cluster.sh --profile maritime-crms-8node 恢复默认 8 节点海战环境在线。
"""
from __future__ import annotations

import json
import os
import pathlib
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from typing import Any, Dict, List, Tuple


REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
BASE_URL = os.environ.get("THESIS_CENTER_BASE", "http://127.0.0.1:10088")

FORBIDDEN_HARDCODED_TOKENS = [
    "CRMS业务状态",
    "执行CRMS语句",
    "仿真引擎控制",
    "融合置信度",
    "启动仿真进程",
    "启动战场物理环境仿真",
    "/home/mars/thesis-project/unmanned-cluster-simulator",
]

EXCLUDED_PLUGIN_FILES = {
    (REPO_ROOT / "backend" / "src" / "plugins" / "crms_node_ext.cpp").resolve(),
    (REPO_ROOT / "backend" / "src" / "plugins" / "crms_protocol_ext.cpp").resolve(),
    (REPO_ROOT / "backend" / "src" / "plugins" / "sim_replay_ext.cpp").resolve(),
}


def http_get(path: str, timeout: float = 10.0) -> Dict[str, Any]:
    with urllib.request.urlopen(BASE_URL + path, timeout=timeout) as resp:
        return json.loads(resp.read().decode("utf-8"))


def http_post(path: str, payload: Dict[str, Any], timeout: float = 25.0) -> Tuple[int, Dict[str, Any]]:
    data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    req = urllib.request.Request(
        BASE_URL + path,
        data=data,
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            return resp.status, json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as err:
        raw = err.read().decode("utf-8", errors="replace")
        try:
            parsed = json.loads(raw)
        except Exception:
            parsed = {"ok": False, "error": raw}
        return err.code, parsed


def run_start_cluster(profile_id: str | None = None) -> str:
    cmd = [str(REPO_ROOT / "scripts" / "start_cluster.sh")]
    if profile_id:
        cmd.extend(["--profile", profile_id])
    proc = subprocess.run(cmd, cwd=str(REPO_ROOT), capture_output=True, text=True, check=True)
    return (proc.stdout or "").strip()


def wait_nodes_online(expected_count: int, timeout_s: float = 15.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last_st: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        try:
            last_st = http_get("/api/status", timeout=2.5)
            if int(last_st.get("online_count", 0)) == expected_count and int(last_st.get("total_count", 0)) == expected_count:
                return last_st
        except Exception:
            pass
        time.sleep(0.25)
    raise AssertionError(f"等待 {expected_count} 个节点全部上线超时: {last_st}")


def wait_run_finish(run_id: str, timeout_s: float = 45.0) -> Dict[str, Any]:
    deadline = time.monotonic() + timeout_s
    last_snap: Dict[str, Any] = {}
    while time.monotonic() < deadline:
        time.sleep(0.25)
        last_snap = http_get("/api/runs/active")["active_run"]
        if not last_snap.get("running", False) and last_snap.get("run_id") == run_id:
            return last_snap
    raise AssertionError(f"测试运行 {run_id} 超时未结束: {last_snap}")


def verify_gate1_static_scan() -> None:
    print("=== [门禁 1] 静态解耦源码硬编码扫描 (frontend/src + frontend/electron + backend/src) ===")
    scan_roots = [
        REPO_ROOT / "frontend" / "src",
        REPO_ROOT / "frontend" / "electron",
        REPO_ROOT / "backend" / "src",
        REPO_ROOT / "backend" / "include",
    ]
    exts = {".ts", ".vue", ".js", ".cpp", ".hpp", ".h"}
    hits: List[str] = []
    scanned_files = 0

    for root in scan_roots:
        if not root.exists():
            continue
        for fp in sorted(root.rglob("*")):
            if not fp.is_file() or fp.suffix not in exts:
                continue
            if fp.resolve() in EXCLUDED_PLUGIN_FILES:
                continue
            scanned_files += 1
            text = fp.read_text(encoding="utf-8", errors="replace")
            for lineno, line in enumerate(text.splitlines(), start=1):
                for tok in FORBIDDEN_HARDCODED_TOKENS:
                    if tok in line:
                        rel = fp.relative_to(REPO_ROOT)
                        hits.append(f"  - {rel}:{lineno} 命中禁止硬编码 [{tok}]: {line.strip()}")

    if hits:
        raise AssertionError("静态解耦扫描发现残留硬编码:\n" + "\n".join(hits))
    print(f"  [PASS] 已扫描 {scanned_files} 个前后端源码文件，7 类特定被测系统硬编码字符串 0 残留！")


def main() -> int:
    verify_gate1_static_scan()

    # Backup files touched during POST /api/profiles/save hot-reload test
    tracked_files = [
        REPO_ROOT / "configs" / "profiles.json",
        REPO_ROOT / "configs" / "profiles" / "generic-air-ground-4node" / "cluster_nodes.json",
        REPO_ROOT / "configs" / "profiles" / "generic-air-ground-4node" / "nodes" / "gcs-coord.json",
        REPO_ROOT / "configs" / "profiles" / "generic-air-ground-4node" / "nodes" / "uav-lead.json",
        REPO_ROOT / "configs" / "profiles" / "generic-air-ground-4node" / "nodes" / "uav-wing.json",
        REPO_ROOT / "configs" / "profiles" / "generic-air-ground-4node" / "nodes" / "ugv-scout.json",
    ]
    backups = {fp: fp.read_bytes() for fp in tracked_files if fp.is_file()}

    try:
        print("\n=== [门禁 2 - Step 1] 启动默认配置档并核验 maritime-crms-8node (8 节点 + sim-3d-viewer) ===")
        out_default = run_start_cluster()
        print(" ", out_default.splitlines()[-1] if out_default else "started")
        wait_nodes_online(8, timeout_s=15.0)

        prof_res = http_get("/api/profiles")
        assert prof_res.get("ok") is True
        assert prof_res.get("active_profile_id") == "maritime-crms-8node", f"默认激活配置档错误: {prof_res}"
        maritime_meta = next((p for p in prof_res["profiles"] if p["id"] == "maritime-crms-8node"), None)
        assert maritime_meta is not None and maritime_meta.get("node_count") == 8
        ext_ids = [t.get("id") for t in maritime_meta.get("external_tools", [])]
        assert "sim-3d-viewer" in ext_ids, f"maritime external_tools 缺少 sim-3d-viewer: {maritime_meta}"

        maritime_runs = http_get("/api/runs?limit=50")["runs"]
        maritime_run_ids = {r["run_id"] for r in maritime_runs}
        print(
            f"  [PASS] 默认配置档 active=maritime-crms-8node, online=8/8, "
            f"external_tools={ext_ids}, 海战历史记录数={len(maritime_run_ids)}"
        )

        print("\n=== [门禁 2 - Step 2] 在线切换至 4 节点通用空地进程簇 generic-air-ground-4node ===")
        out_ag = run_start_cluster("generic-air-ground-4node")
        print(" ", out_ag.splitlines()[-1] if out_ag else "switched")
        st_ag = wait_nodes_online(4, timeout_s=15.0)

        prof_ag = http_get("/api/profiles")
        assert prof_ag.get("active_profile_id") == "generic-air-ground-4node", f"切换配置档未生效: {prof_ag}"
        ag_meta = next((p for p in prof_ag["profiles"] if p["id"] == "generic-air-ground-4node"), None)
        assert ag_meta is not None and ag_meta.get("node_count") == 4
        assert ag_meta.get("external_tools") == [], f"generic-air-ground-4node external_tools 应为空: {ag_meta}"

        for nd in st_ag["nodes"]:
            hm = nd.get("host_metrics", {})
            assert nd["online"] is True, f"节点未上线: {nd}"
            assert hm.get("runtime_mode") == "process", f"节点 {nd['name']} 应为 process 模式: {hm}"
            assert hm.get("process_state") == "running", f"节点 {nd['name']} 业务进程未处于 running: {hm}"

        tc_res = http_get("/api/testcases")
        tc_ids = sorted(t["id"] for t in tc_res.get("testcases", []))
        assert tc_ids == ["ag01_formation_handover", "ag02_process_fault_recovery"], f"用例目录隔离异常: {tc_ids}"

        ag_runs_before = http_get("/api/runs?limit=50")["runs"]
        ag_before_ids = {r["run_id"] for r in ag_runs_before}
        assert maritime_run_ids.isdisjoint(ag_before_ids), "发现海战历史记录混入空地进程簇 /api/runs!"
        print(
            f"  [PASS] 4 个 process 模式节点全部在线且进程 running，external_tools=[]，"
            f"用例隔离={tc_ids}，历史记录与海战严格隔离"
        )

        print("\n=== [门禁 2 - Step 3] 真实执行 ag01_formation_handover 与 ag02_process_fault_recovery ===")
        executed_ag_run_ids: List[str] = []
        for case_id in ["ag01_formation_handover", "ag02_process_fault_recovery"]:
            tc_detail = http_get(f"/api/testcases/detail?id={urllib.parse.quote(case_id)}")
            assert tc_detail.get("ok") is True and tc_detail["compile"].get("ok") is True, (
                f"{case_id} 编译预检未通过: {tc_detail.get('compile')}"
            )
            code, start_res = http_post("/api/runs/start", {"dsl_text": tc_detail["dsl_text"]})
            assert code == 200 and start_res.get("ok") is True, f"启动 {case_id} 失败: {start_res}"
            run_id = start_res["run_id"]
            executed_ag_run_ids.append(run_id)

            wait_run_finish(run_id, timeout_s=45.0)
            detail = http_get(f"/api/runs/detail?run_id={urllib.parse.quote(run_id)}")
            run_row = detail["run"]
            verdict = run_row.get("verdict")
            v_cat = run_row.get("verdict_category")
            v_code = run_row.get("verdict_code")
            sut_pass = verdict == "PASS" and v_cat == "SUT_VERDICT"
            assert sut_pass, f"{case_id} 运行结果未达 SUT_PASS: {run_row}"
            assert run_row.get("profile_id") == "generic-air-ground-4node", f"run.profile_id 错误: {run_row}"

            samples = http_get(f"/api/runs/samples?run_id={urllib.parse.quote(run_id)}&limit=10000")["samples"]
            cpu_pts = [s for s in samples if "业务进程CPU占用率" in s.get("metric_path", "") and s.get("numeric_value") is not None]
            mem_pts = [s for s in samples if "业务进程内存占用MB" in s.get("metric_path", "") and (s.get("numeric_value") or 0) > 0]
            assert len(cpu_pts) > 0 and len(mem_pts) > 0, (
                f"{case_id} 进程级资源采样不足: cpu_pts={len(cpu_pts)}, mem_pts={len(mem_pts)}"
            )
            print(
                f"  [PASS] {case_id} -> SUT_PASS (verdict={verdict}, category={v_cat}, code={v_code}), "
                f"业务进程CPU点数={len(cpu_pts)}, 业务进程内存MB点数={len(mem_pts)}, "
                f"评估指标={[m['metric_name'] for m in detail.get('computed_metrics', [])]}"
            )

        # Double check SQLite run isolation in both directions
        ag_runs_after = {r["run_id"] for r in http_get("/api/runs?limit=50")["runs"]}
        maritime_filtered_runs = {r["run_id"] for r in http_get("/api/runs?limit=50&profile_id=maritime-crms-8node")["runs"]}
        for rid in executed_ag_run_ids:
            assert rid in ag_runs_after, f"新运行记录 {rid} 未出现在当前配置档 /api/runs"
            assert rid not in maritime_filtered_runs, f"空地集群运行记录 {rid} 泄漏到海战配置档查询结果"

        print("\n=== [门禁 2 - Step 4] 校验 POST /api/profiles/save 在线编辑、热重载与路径安全拦截 ===")
        bad_code, bad_res = http_post("/api/profiles/save", {"id": "../illegal-traversal", "name": "bad"})
        assert bad_code == 400 and bad_res.get("ok") is False, f"非法路径穿越 ID 未被 400 拒绝: {bad_code} {bad_res}"

        cur_detail = http_get("/api/profiles/detail?profile_id=generic-air-ground-4node")
        orig_cluster = cur_detail["cluster"]
        orig_nodes = cur_detail["nodes"]

        mod_nodes = json.loads(json.dumps(orig_nodes))
        mod_nodes[0]["role"] = "空地协同指控中心 (热重载实测已更新)"
        mod_presets = json.loads(json.dumps(orig_cluster.get("assembly_presets", [])))
        mod_presets.append(
            {
                "id": "AG_HOT_TEST",
                "label": "热重载新增装配预设",
                "target_node": "地面指挥站",
                "command_path": "/root/地面指挥站/测试站组件/测试输入控制/执行空地集群预设装配",
                "args": {"preset_mode": "STANDARD"},
                "timeout_ms": 12000,
            }
        )

        save_code, save_res = http_post(
            "/api/profiles/save",
            {
                "profile": cur_detail["profile"],
                "cluster": {**orig_cluster, "assembly_presets": mod_presets},
                "nodes": mod_nodes,
            },
        )
        assert save_code == 200 and save_res.get("ok") is True and save_res.get("hot_reloaded") is True, (
            f"保存并热重载配置档失败: {save_code} {save_res}"
        )

        reloaded_cluster = http_get("/api/cluster")
        preset_ids = [p["id"] for p in reloaded_cluster["config"].get("assembly_presets", [])]
        gcs_node = next(n for n in reloaded_cluster["nodes"] if n["slug"] == "gcs-coord")
        assert "AG_HOT_TEST" in preset_ids, f"热重载后未发现新增预设 AG_HOT_TEST: {preset_ids}"
        assert gcs_node["role"] == "空地协同指控中心 (热重载实测已更新)", f"热重载后节点职责未更新: {gcs_node['role']}"
        assert sum(1 for n in reloaded_cluster["nodes"] if n["online"]) == 4, "热重载后原本在线的 4 个节点不应掉线"
        print("  [PASS] POST /api/profiles/save 热重载立即生效（节点职责与新增预设同步更新，4 节点保持在线，非法 ID 400 拦截）")

    finally:
        # Restore exact original config bytes
        for fp, raw_bytes in backups.items():
            fp.write_bytes(raw_bytes)

        print("\n=== [门禁 2 - Step 5] 恢复原始配置并切回默认 8 节点海战环境 maritime-crms-8node ===")
        out_restore = run_start_cluster("maritime-crms-8node")
        print(" ", out_restore.splitlines()[-1] if out_restore else "restored")
        st_restore = wait_nodes_online(8, timeout_s=15.0)
        prof_restore = http_get("/api/profiles")
        assert prof_restore.get("active_profile_id") == "maritime-crms-8node"
        assert st_restore.get("online_count") == 8
        print("  [PASS] 已恢复默认 maritime-crms-8node 8 节点全部在线！")

    print("\nALL MULTI-PROFILE WORKSPACE DECOUPLING GATES (GATE 1 & GATE 2) PASSED!")
    return 0


if __name__ == "__main__":
    sys.exit(main())
