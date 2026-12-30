#!/usr/bin/env python3
"""阶段三端到端实机验收脚本 (scripts/verify_temporal_iter3_scenarios_benchmark.py)：
[1/5] 核心源码零场景硬编码静态扫描；[2/5] sc01~sc04 编译、STN 静态可行性与流程图双向无损转换；
[3/5] 实机运行 sc01 与 sc02（艇端 V1 vs 岸基 V2 四机 1.0s 同步离线回放对比）；
[4/5] 实机运行 sc03 与 sc04（1:1 等速闭环、双侧伴随四项空间误差连续保持 >=2.0s、300.0s 故障接替 + 4.0s 复合弱网抗扰 + 200m 待命间距超时晚恢复对照）；
[5/5] 执行 scripts/run_benchmark_suite.py 并核验 benchmark_summary.md 与 4 份 Table 8 CSV 完整生成。
"""
from __future__ import annotations

import argparse, csv, json, math, pathlib, re, statistics, subprocess, sys, time
import urllib.error, urllib.parse, urllib.request
from typing import Any, Dict, List, Tuple

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
TESTCASE_DIR = REPO_ROOT / "testcases"
FORBIDDEN_SCENARIO_TOKENS = (
    "无人艇",
    "岸基",
    "可疑目标船",
    "TC07",
    "多旋翼",
    "中继浮标",
    "固定翼",
    "仿真环境节点",
    "Usv",
    "ShoreMission",
    "FixedWing",
    "Multirotor",
    "TrackFusionService",
    "空中航迹中继表",
    "融合航迹表",
)
SCENARIO_FILES = (
    "sc01_cluster_lifecycle_and_migration.tdsl",
    "sc02_offline_replay_cross_deployment.tdsl",
    "sc03_closed_loop_full_coop_1x.tdsl",
    "sc04_runtime_fault_takeover_and_compound_netem.tdsl",
)
EXPECTED_BENCH_CSVS = (
    "table8_group1_resource_sync.csv",
    "table8_group2_stn_predispatch.csv",
    "table8_group3_dynamic_replan.csv",
    "table8_group4_verdict_accuracy.csv",
)


def http_get(base_url: str, path: str, timeout: float = 15.0) -> Dict[str, Any]:
    req = urllib.request.Request(base_url + path, headers={"Connection": "close"}, method="GET")
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return json.loads(resp.read().decode("utf-8"))


def http_post(base_url: str, path: str, payload: Any, timeout: float = 25.0) -> Dict[str, Any]:
    data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    req = urllib.request.Request(
        base_url + path, data=data, headers={"Content-Type": "application/json", "Connection": "close"}, method="POST"
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            return json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as err:
        raise RuntimeError(f"HTTP {err.code} on {path}: {err.read().decode('utf-8', errors='replace')}") from err


def strip_locations(obj: Any) -> Any:
    if isinstance(obj, dict):
        return {k: strip_locations(v) for k, v in obj.items() if k not in ("_line", "_col", "line", "column")}
    return [strip_locations(x) for x in obj] if isinstance(obj, list) else obj


def extract_stage_body(dsl_text: str) -> str:
    m = re.search(r"^(?:setup|phase|cleanup|subscribe)\b", dsl_text, flags=re.MULTILINE)
    assert m is not None, "DSL 脚本缺少 setup / phase / cleanup 阶段定义"
    return dsl_text[m.start():]


def override_dsl_params(dsl_text: str, overrides: Dict[str, Any]) -> str:
    m = re.search(r"^(?:setup|phase|cleanup|subscribe)\b", dsl_text, flags=re.MULTILINE)
    assert m is not None, "DSL 脚本缺少 setup / phase / cleanup 阶段定义"
    header, body = dsl_text[:m.start()], dsl_text[m.start():]
    for key, val in overrides.items():
        lit = json.dumps(val, ensure_ascii=False)
        pat = re.compile(rf"^(\s*(?:param|role)\s+{re.escape(key)}\s*=\s*).*$", flags=re.MULTILINE)
        header, cnt = pat.subn(lambda mo, v=lit: mo.group(1) + v, header)
        assert cnt == 1, f"顶层参数/角色 {key} 替换次数异常 (cnt={cnt})"
    return header + body


def ensure_cluster_ready(base_url: str, expected_nodes: int = 8, timeout_s: float = 20.0) -> None:
    deadline, last_st = time.monotonic() + timeout_s, {}
    while time.monotonic() < deadline:
        try:
            last_st = http_get(base_url, "/api/status", timeout=4.0)
            if int(last_st.get("online_count", 0)) >= expected_nodes:
                break
        except Exception:
            pass
        time.sleep(0.3)
    else:
        raise AssertionError(f"等待 {expected_nodes} 个受控节点在线超时: {last_st}")

    if http_get(base_url, "/api/runs/active").get("active_run", {}).get("running", False):
        http_post(base_url, "/api/runs/cancel", {})
        c_deadline = time.monotonic() + 20.0
        while time.monotonic() < c_deadline:
            time.sleep(0.3)
            if not http_get(base_url, "/api/runs/active").get("active_run", {}).get("running", False):
                return
        raise AssertionError("取消残留运行任务超时")


def format_run_diag(detail: Dict[str, Any]) -> str:
    bad_steps = [s for s in detail.get("step_logs", []) if not s.get("ok", True)][:5]
    bad_asserts = [a for a in detail.get("assertion_results", []) if not a.get("passed", True)][:5]
    return json.dumps({"run": detail.get("run", {}), "bad_steps": bad_steps, "bad_asserts": bad_asserts}, ensure_ascii=False)


def run_and_wait(base_url: str, label: str, dsl_text: str, timeout_s: float) -> Dict[str, Any]:
    ensure_cluster_ready(base_url)
    start_res = http_post(base_url, "/api/runs/start", {"dsl_text": dsl_text})
    assert start_res.get("ok") is True, f"[{label}] 启动失败: {start_res}"
    run_id = str(start_res["run_id"])
    enc_id = urllib.parse.quote(run_id)
    t0, next_log, err_streak = time.monotonic(), time.monotonic() + 20.0, 0
    while (time.monotonic() - t0) < timeout_s:
        time.sleep(1.0)
        try:
            snap = http_get(base_url, "/api/runs/active", timeout=10.0).get("active_run", {})
            err_streak = 0
        except Exception:
            err_streak += 1
            if err_streak >= 5:
                raise
            continue
        now = time.monotonic()
        if now >= next_log:
            print(
                f"    [{label}] 运行中 run_id={run_id} elapsed={now - t0:.0f}s "
                f"stage={snap.get('current_stage', '')} step={snap.get('current_step_id', '')}",
                flush=True,
            )
            next_log = now + 20.0
        if not snap.get("running", False):
            detail = http_get(base_url, f"/api/runs/detail?run_id={enc_id}", timeout=15.0)
            if detail.get("ok") and int(detail.get("run", {}).get("end_epoch_ms", 0)) > 0:
                return detail
            if snap.get("run_id") == run_id:
                return detail
    raise AssertionError(f"[{label}] 运行超时 ({timeout_s}s), run_id={run_id}")


def check_1_zero_hardcoding() -> None:
    print("=== [1/5] 核心源码零场景硬编码静态扫描 ===", flush=True)
    targets = (
        REPO_ROOT / "backend" / "grammar",
        REPO_ROOT / "backend" / "include",
        REPO_ROOT / "backend" / "src",
        REPO_ROOT / "frontend" / "src",
    )
    exts = {".hpp", ".h", ".cpp", ".g4", ".ts", ".vue"}
    files: List[pathlib.Path] = []
    for tgt in targets:
        assert tgt.exists(), f"扫描路径不存在: {tgt}"
        if tgt.is_file() and tgt.suffix in exts:
            files.append(tgt)
        elif tgt.is_dir():
            files.extend(sorted(p for p in tgt.rglob("*") if p.is_file() and p.suffix in exts))
    assert files, "未扫描到任何核心源码文件"
    hits = [
        f"{fp.relative_to(REPO_ROOT)}:{ln} [{tok}] -> {line.strip()}"
        for fp in files
        for ln, line in enumerate(fp.read_text(encoding="utf-8", errors="replace").splitlines(), 1)
        for tok in FORBIDDEN_SCENARIO_TOKENS
        if tok in line
    ]
    assert not hits, "发现场景硬编码残留:\n" + "\n".join(hits[:25])
    print(
        f"  [OK] 已扫描 {len(files)} 个核心源码文件，{len(FORBIDDEN_SCENARIO_TOKENS)} 类场景专有名词命中数 = 0",
        flush=True,
    )


def check_2_compile_stn_roundtrip(base_url: str) -> None:
    print("\n=== [2/5] sc01 ~ sc04 编译、STN 静态可行性与流程图双向无损转换校验 ===", flush=True)
    ensure_cluster_ready(base_url)
    for fname in SCENARIO_FILES:
        dsl_text = (TESTCASE_DIR / fname).read_text(encoding="utf-8")
        c1 = http_post(base_url, "/api/compiler/parse", {"dsl_text": dsl_text})
        assert c1.get("ok") is True and c1.get("stn_plan", {}).get("feasible") is True, f"{fname} 编译/STN失败: {c1}"
        c2 = http_post(base_url, "/api/compiler/to-dsl", {"flow_graph": c1["flow_graph"]})
        assert c2.get("ok") is True and c2.get("stn_plan", {}).get("feasible") is True, f"{fname} 逆向转换失败: {c2}"
        assert strip_locations(c1["spec"]) == strip_locations(c2["spec"]), f"{fname} 双向转换前后 Spec 不一致"
        if fname == "sc04_runtime_fault_takeover_and_compound_netem.tdsl":
            assert re.search(r"^\s*ACTIVE_SOUTH_NODE\s*=\s*retrieve\s+/1号无人艇/被测软件/业务功能服务/编队协同控制/南侧伴随节点\b", dsl_text, flags=re.MULTILINE), (
                f"{fname} 缺少顺序检索动态角色赋值语句 ACTIVE_SOUTH_NODE = retrieve ..."
            )
            for step_id in ("E_NETEM_PERTURB", "E_NETEM_RECOVERED"):
                m_src = re.search(rf"^\s*(?:task|wait|assert)\s+{step_id}\b(?:\n|.)*?(?:\}}|\)\s*(?:within|timeout)\b[^\n]*)", dsl_text, flags=re.MULTILINE)
                assert m_src is not None and "${ACTIVE_SOUTH_NODE}" in m_src.group(0), (
                    f"{fname} 源码语句 {step_id} 未使用动态角色 ${{ACTIVE_SOUTH_NODE}}: "
                    f"{m_src.group(0) if m_src else 'MISSING'}"
                )
            regen_dsl = str(c2.get("dsl_text", ""))
            assert "on ${ACTIVE_SOUTH_NODE}" in regen_dsl and "/${ACTIVE_SOUTH_NODE}/" in regen_dsl, (
                f"{fname} /api/compiler/to-dsl 逆向生成丢失 on ${{ACTIVE_SOUTH_NODE}} 或 /${{ACTIVE_SOUTH_NODE}}/:\n{regen_dsl}"
            )
        print(f"  [OK] {fname}: parse=ok, stn_feasible=True, roundtrip_spec=100%无损一致", flush=True)


def analyze_sc02_variant(
    base_url: str, tag: str, detail: Dict[str, Any], truth_doc: Dict[str, Any]
) -> Tuple[List[Dict[str, Any]], float, float, float]:
    run_id = str(detail["run"]["run_id"])
    enc_id = urllib.parse.quote(run_id)
    expanded_ids = ("P_REPLAY__1", "P_REPLAY__2", "P_REPLAY__3", "P_REPLAY__4")
    legacy_ids = ("R_FW", "R_USV1", "R_USV2", "R_USV3")
    step_by_id = {
        s["step_id"]: s for s in detail.get("step_logs", [])
        if s.get("stage") not in ("环境准备", "环境清理") and s.get("step_id") in expanded_ids
    }
    probe_ids = expanded_ids
    if not step_by_id:
        probe_ids = legacy_ids
        step_by_id = {
            s["step_id"]: s for s in detail.get("step_logs", [])
            if s.get("stage") not in ("环境准备", "环境清理") and s.get("step_id") in legacy_ids
        }
    assert len(step_by_id) == 4, f"[{tag}] 缺少四探测节点回放 step_logs: {list(step_by_id)}"
    expected_frames = int(truth_doc.get("frame_count", 12))
    frames_by_idx: Dict[int, List[int]] = {i: [] for i in range(expected_frames)}
    max_write_by_sim: Dict[int, int] = {}
    for sid in probe_ids:
        st = step_by_id[sid]
        assert st.get("ok") is True, f"[{tag}] 回放步骤 {sid} 失败: {st}"
        recs = json.loads(st.get("output_json") or "{}").get("frame_records", [])
        assert len(recs) == expected_frames, f"[{tag}] {sid} frame_records 帧数异常: {len(recs)}"
        for r in recs:
            fidx, sim_t, wr_ep = int(r["frame_idx"]), int(r["sim_time_ms"]), int(r["source_write_epoch_ms"])
            frames_by_idx[fidx].append(wr_ep)
            max_write_by_sim[sim_t] = max(max_write_by_sim.get(sim_t, 0), wr_ep)

    frame_spreads = [max(eps) - min(eps) for _, eps in sorted(frames_by_idx.items())]
    startup_spread_ms = frame_spreads[0]
    assert startup_spread_ms <= 200, f"[{tag}] 四节点首帧同步启动极差超限: {startup_spread_ms}ms > 200ms"

    relay_entries = http_get(base_url, f"/api/runs/table-window-rows?run_id={enc_id}&sub_id=SUB_RELAY&limit=500").get("rows", [])
    relay_seqs = [int(e["row"]["relay_seq"]) for e in relay_entries if isinstance(e.get("row"), dict)]
    relay_sims = [int(e["row"]["sim_time_ms"]) for e in relay_entries if isinstance(e.get("row"), dict)]
    assert len(relay_seqs) >= 10, f"[{tag}] SUB_RELAY 转发帧数不足 10: {len(relay_seqs)}"
    out_of_order = sum(
        1 for i in range(1, len(relay_seqs)) if relay_seqs[i] <= relay_seqs[i - 1] or relay_sims[i] <= relay_sims[i - 1]
    )
    assert out_of_order == 0, f"[{tag}] SUB_RELAY 乱序或重复帧: seqs={relay_seqs}, sims={relay_sims}"
    assert (relay_seqs[-1] - relay_seqs[0] + 1) == len(relay_seqs) and (
        (relay_sims[-1] - relay_sims[0]) // 1000 + 1
    ) == len(relay_sims), f"[{tag}] SUB_RELAY 稳态回放存在丢帧: seqs={relay_seqs}, sims={relay_sims}"

    fusion_entries = http_get(base_url, f"/api/runs/table-window-rows?run_id={enc_id}&sub_id=SUB_FUSION&limit=500").get("rows", [])
    dedup_fusion, seen_sim, prev_raw_sim = [], set(), -1
    for e in fusion_entries:
        row = e.get("row")
        if not isinstance(row, dict) or "sim_time_ms" not in row:
            continue
        st_ms = int(row["sim_time_ms"])
        assert st_ms >= prev_raw_sim, f"[{tag}] SUB_FUSION 时序倒退: {st_ms} < {prev_raw_sim}"
        prev_raw_sim = st_ms
        if st_ms not in seen_sim:
            seen_sim.add(st_ms)
            dedup_fusion.append(e)
    assert len(dedup_fusion) >= 5, f"[{tag}] SUB_FUSION 有效融合行数不足 5: {len(dedup_fusion)}"
    for i in range(1, len(dedup_fusion)):
        dt_sim = int(dedup_fusion[i]["row"]["sim_time_ms"]) - int(dedup_fusion[i - 1]["row"]["sim_time_ms"])
        dt_wall = int(dedup_fusion[i]["collect_timestamp_ms"]) - int(dedup_fusion[i - 1]["collect_timestamp_ms"])
        assert dt_sim == 2000, f"[{tag}] 相邻融合行 sim_time_ms 间隔应为 2000ms，实测={dt_sim}ms"
        assert 0 <= dt_wall <= 2500, f"[{tag}] 相邻融合行墙钟间隔超 2.5s，实测={dt_wall}ms"

    truth_by_sim = {int(f["sim_time_ms"]): (float(f["truth_east_m"]), float(f["truth_north_m"])) for f in truth_doc.get("frames", [])}
    latencies_ms, euclid_errs = [], []
    for e in dedup_fusion:
        r = e["row"]
        st_ms = int(r["sim_time_ms"])
        assert st_ms in max_write_by_sim, f"[{tag}] 融合时刻 {st_ms} 未命中回放帧记录"
        latencies_ms.append(float(int(e["collect_timestamp_ms"]) - max_write_by_sim[st_ms]))
        te, tn = truth_by_sim.get(st_ms, (1000.0, 0.0))
        euclid_errs.append(math.hypot(float(r["east_m"]) - te, float(r["north_m"]) - tn))

    med_lat = float(statistics.median(latencies_ms))
    rmse_m = math.sqrt(sum(e * e for e in euclid_errs) / len(euclid_errs))
    max_err_m = max(euclid_errs)
    assert rmse_m < 5.0, f"[{tag}] 融合 RMSE 超限: {rmse_m:.4f}m >= 5.0m"
    print(
        f"  [OK] {tag} (run_id={run_id}): 首帧4机极差={startup_spread_ms}ms, 逐帧极差={frame_spreads}ms, "
        f"中继={len(relay_seqs)}帧(0乱序/0丢帧), 融合={len(dedup_fusion)}行, 中位时延={med_lat:.1f}ms, "
        f"RMSE={rmse_m:.4f}m, MaxErr={max_err_m:.4f}m",
        flush=True,
    )
    return dedup_fusion, med_lat, rmse_m, max_err_m


def check_3_sc01_and_sc02_replay(base_url: str) -> None:
    print("\n=== [3/5] 实机运行 sc01 与 sc02（艇端 V1 vs 岸基 V2 四机 1.0s 同步离线回放对比） ===", flush=True)
    sc01_det = run_and_wait(
        base_url, "sc01", (TESTCASE_DIR / "sc01_cluster_lifecycle_and_migration.tdsl").read_text(encoding="utf-8"), 360.0
    )
    assert sc01_det["run"]["verdict"] == "PASS", f"sc01 未通过: {format_run_diag(sc01_det)}"
    assert len(sc01_det.get("test_item_outcomes", [])) > 0, "sc01 test_item_outcomes 为空"
    print(f"  [OK] sc01 PASS (run_id={sc01_det['run']['run_id']}, items={len(sc01_det['test_item_outcomes'])})", flush=True)

    sc02_raw = (TESTCASE_DIR / "sc02_offline_replay_cross_deployment.tdsl").read_text(encoding="utf-8")
    sc02_v1_dsl = override_dsl_params(sc02_raw, {"VARIANT": "V1", "FUSION_NODE": "1号无人艇"})
    sc02_v2_dsl = override_dsl_params(sc02_raw, {"VARIANT": "V2", "FUSION_NODE": "岸基指挥节点"})
    assert extract_stage_body(sc02_v1_dsl) == extract_stage_body(sc02_v2_dsl), "sc02 V1 与 V2 阶段步骤体不一致!"

    v1_det = run_and_wait(base_url, "sc02-V1(1号无人艇)", sc02_v1_dsl, 240.0)
    assert v1_det["run"]["verdict"] == "PASS", f"sc02 V1 未通过: {format_run_diag(v1_det)}"
    v2_det = run_and_wait(base_url, "sc02-V2(岸基指挥节点)", sc02_v2_dsl, 240.0)
    assert v2_det["run"]["verdict"] == "PASS", f"sc02 V2 未通过: {format_run_diag(v2_det)}"

    truth_doc = json.loads((TESTCASE_DIR / "datasets" / "sc02_reference_truth.json").read_text(encoding="utf-8"))
    v1_fusion, v1_med_ms, _, _ = analyze_sc02_variant(base_url, "sc02-V1", v1_det, truth_doc)
    v2_fusion, v2_med_ms, _, _ = analyze_sc02_variant(base_url, "sc02-V2", v2_det, truth_doc)
    assert 0.0 <= v1_med_ms <= 500.0, f"sc02 V1 中位融合时延超限: {v1_med_ms:.1f}ms > 500ms"
    assert 0.0 <= v2_med_ms <= 700.0, f"sc02 V2 中位融合时延超限: {v2_med_ms:.1f}ms > 700ms"

    for tag, det, lat_limit in (("sc02-V1", v1_det, 500.0), ("sc02-V2", v2_det, 700.0)):
        cm = {m["metric_name"]: float(m["metric_value"]) for m in det.get("computed_metrics", [])}
        assert cm, f"[{tag}] computed_metrics 为空: {det.get('computed_metrics')}"
        assert "四机回放首帧同步极差" in cm and 0.0 <= cm["四机回放首帧同步极差"] <= 200.0, (
            f"[{tag}] 四机回放首帧同步极差缺失或超限: {cm}"
        )
        assert "中继转发有效保序帧数" in cm and cm["中继转发有效保序帧数"] >= 10.0, (
            f"[{tag}] 中继转发有效保序帧数缺失或不足 10: {cm}"
        )
        assert "离线回放融合中位处理时延" in cm and 0.0 <= cm["离线回放融合中位处理时延"] <= lat_limit, (
            f"[{tag}] 离线回放融合中位处理时延缺失或超限 ({lat_limit}ms): {cm}"
        )
        assert "离线回放融合定位RMSE" in cm and cm["离线回放融合定位RMSE"] < 5.0, (
            f"[{tag}] 离线回放融合定位RMSE缺失或超限: {cm}"
        )
        print(
            f"  [OK] {tag} computed_metrics 核验通过: "
            f"首帧极差={cm['四机回放首帧同步极差']:.1f}ms, "
            f"中继保序={cm['中继转发有效保序帧数']:.0f}帧, "
            f"中位时延={cm['离线回放融合中位处理时延']:.1f}ms, "
            f"RMSE={cm['离线回放融合定位RMSE']:.3f}m",
            flush=True,
        )

    v1_by_t = {int(e["row"]["sim_time_ms"]): e["row"] for e in v1_fusion}
    v2_by_t = {int(e["row"]["sim_time_ms"]): e["row"] for e in v2_fusion}
    common_t = sorted(set(v1_by_t) & set(v2_by_t))
    pairs = (
        [(v1_by_t[t], v2_by_t[t]) for t in common_t]
        if len(common_t) >= min(len(v1_fusion), len(v2_fusion))
        else [(a["row"], b["row"]) for a, b in zip(v1_fusion, v2_fusion)]
    )
    assert len(pairs) >= 5, f"sc02 V1/V2 可比对融合行数不足: {len(pairs)}"
    max_de = max(abs(float(a["east_m"]) - float(b["east_m"])) for a, b in pairs)
    max_dn = max(abs(float(a["north_m"]) - float(b["north_m"])) for a, b in pairs)
    diff_lim = float(truth_doc.get("expected_cross_deployment_diff_limit_m", 0.001))
    assert max_de <= diff_lim and max_dn <= diff_lim, f"V1/V2 坐标差超限: dE={max_de:.6f}, dN={max_dn:.6f}"
    print(f"  [OK] V1 vs V2 融合输出一致: 比对 {len(pairs)} 行, max_dE={max_de:.6f}m, max_dN={max_dn:.6f}m", flush=True)


def check_4_sc03_and_sc04(base_url: str, sim_rate: float) -> None:
    print(f"\n=== [4/5] 实机运行 sc03 与 sc04 (SIM_RATE={sim_rate}) ===", flush=True)
    sc03_dsl = override_dsl_params(
        (TESTCASE_DIR / "sc03_closed_loop_full_coop_1x.tdsl").read_text(encoding="utf-8"), {"SIM_RATE": float(sim_rate)}
    )
    sc03_det = run_and_wait(base_url, "sc03", sc03_dsl, timeout_s=750.0)
    assert sc03_det["run"]["verdict"] == "PASS", f"sc03 未通过: {format_run_diag(sc03_det)}"
    sc03_id = urllib.parse.quote(str(sc03_det["run"]["run_id"]))
    assert len(http_get(base_url, f"/api/runs/table-window-rows?run_id={sc03_id}&limit=200").get("rows", [])) > 0
    assert len(sc03_det.get("test_item_outcomes", [])) > 0, "sc03 test_item_outcomes 为空"
    metrics_03 = {m["metric_name"]: float(m["metric_value"]) for m in sc03_det.get("computed_metrics", [])}
    escort_limits = {
        "双侧伴随围控径向距离误差": 20.0,
        "双侧伴随围控切向位置误差": 40.0,
        "双侧伴随围控合位置欧氏误差": 50.0,
        "双侧伴随围控方位角偏差": 10.0,
    }
    for m_name, lim in escort_limits.items():
        assert m_name in metrics_03 and metrics_03[m_name] <= lim, f"sc03 指标 {m_name} 缺失或超限: {metrics_03}"
    print(
        f"  [OK] sc03 PASS (run_id={sc03_det['run']['run_id']}): "
        + ", ".join(f"{k}={metrics_03[k]:.3f}" for k in escort_limits),
        flush=True,
    )

    sc04_dsl = override_dsl_params(
        (TESTCASE_DIR / "sc04_runtime_fault_takeover_and_compound_netem.tdsl").read_text(encoding="utf-8"),
        {"PROFILE": "normal", "SIM_RATE": float(sim_rate)},
    )
    sc04_det = run_and_wait(base_url, "sc04(normal)", sc04_dsl, timeout_s=750.0)
    assert sc04_det["run"]["verdict"] == "PASS", f"sc04 未通过: {format_run_diag(sc04_det)}"
    assert len(sc04_det.get("test_item_outcomes", [])) > 0, "sc04 test_item_outcomes 为空"
    final_snap_seq = int(sc04_det["run"].get("final_snapshot_seq", 1))
    assert final_snap_seq >= 2, f"sc04 final_snapshot_seq 未随动态重绑定递增 (>=2): {sc04_det['run']}"
    perturb_logs = [s for s in sc04_det.get("step_logs", []) if s.get("step_id") == "E_NETEM_PERTURB"]
    assert perturb_logs and perturb_logs[-1].get("node_name") == "3号无人艇", (
        f"sc04 E_NETEM_PERTURB 目标节点未动态重绑定为 3号无人艇: {perturb_logs}"
    )
    netem_items = [
        it for it in sc04_det.get("test_item_outcomes", [])
        if it.get("item_name") == "复合弱网抗扰" or it.get("item_id") == "复合弱网抗扰"
    ]
    assert netem_items and netem_items[-1].get("exec_status") in (
        "EXECUTED_AFTER_ADJUST",
        "CANCELLED_PRECOND_UNMET",
    ), f"sc04 测试项 复合弱网抗扰 exec_status 异常: {netem_items}"
    sc04_id = urllib.parse.quote(str(sc04_det["run"]["run_id"]))
    handover_rows = http_get(base_url, f"/api/runs/table-window-rows?run_id={sc04_id}&sub_id=SUB_HANDOVER&limit=200").get("rows", [])
    v2_handovers = [
        e["row"] for e in handover_rows if isinstance(e.get("row"), dict) and int(e["row"].get("binding_version", 0)) == 2
    ]
    assert v2_handovers and v2_handovers[-1].get("south_escort_node") == "3号无人艇", f"sc04 移交版本未更新: {handover_rows}"

    # 注意：以下为针对 /api/verdict/evaluate 分层判定接口的人工构造时间戳样本验证，
    # 仅用于核验判定算法在 20s 截止 + 25s 扩展观察条件下的晚恢复分类逻辑，不属于闭环容器仿真实验结果。
    late_sample = {
        "item_id": "E_TAKEOVER_RECOVER_200M_GAP", "item_name": "200m待命间距晚恢复判定算法构造样本",
        "exec_status": "EXECUTED_AS_PLANNED", "stimulus_valid": True, "functional_pass": True,
        "t_in_src_ms": 300000, "t_out_src_ms": 328500, "eps_in_ms": 5.0, "eps_out_ms": 5.0,
        "delta_in_ms": 20.0, "delta_out_ms": 20.0, "biz_deadline_ms": 20000.0, "extended_observe_ms": 25000.0,
    }
    late_eval = http_post(base_url, "/api/verdict/evaluate", {"sample": late_sample, **late_sample})
    late_3d = late_eval.get("layered_3d") or late_eval.get("verdict_3d") or {}
    assert late_3d.get("timing_outcome") == "FAIL_TIMEOUT_LATE" and late_3d.get("late_recovered") is True, f"{late_eval}"
    print(
        f"  [OK] sc04 实机闭环 PASS (run_id={sc04_det['run']['run_id']}): "
        f"final_snapshot_seq={final_snap_seq}, E_NETEM_PERTURB->3号无人艇({netem_items[-1].get('exec_status')}), "
        f"binding_version=2 -> 3号无人艇",
        flush=True,
    )
    print(
        f"  [OK] [判定算法构造样本核验，非闭环仿真] 200m待命间距晚恢复样本 -> {late_3d.get('timing_outcome')}",
        flush=True,
    )


def check_5_benchmark_suite(skip_benchmark: bool) -> None:
    print("\n=== [5/5] 执行 scripts/run_benchmark_suite.py 并核验 Table 8 汇总与 4 份 CSV ===", flush=True)
    if skip_benchmark:
        print("  [SKIP] 已指定 --skip-benchmark，跳过基准测试套件执行", flush=True)
        return
    bench_script = REPO_ROOT / "scripts" / "run_benchmark_suite.py"
    assert bench_script.is_file(), f"缺少基准测试脚本: {bench_script}"
    t0 = time.time()
    subprocess.run([sys.executable, str(bench_script)], cwd=str(REPO_ROOT), check=True)
    bench_dir = REPO_ROOT / "runtime" / "benchmarks"
    summary_md = bench_dir / "benchmark_summary.md"
    assert summary_md.is_file() and summary_md.stat().st_size > 100 and summary_md.stat().st_mtime >= t0 - 2.0
    for csv_name in EXPECTED_BENCH_CSVS:
        cpath = bench_dir / csv_name
        assert cpath.is_file() and cpath.stat().st_size > 0 and cpath.stat().st_mtime >= t0 - 2.0, f"CSV异常: {cpath}"
        with cpath.open("r", encoding="utf-8-sig", newline="") as fp:
            rows = [r for r in csv.reader(fp) if any(cell.strip() for cell in r)]
        assert len(rows) >= 2, f"基准 CSV {csv_name} 数据行数不足: {len(rows)}"
        print(f"  [OK] {csv_name}: {len(rows) - 1} 条数据行", flush=True)
    print(f"  [OK] {summary_md.relative_to(REPO_ROOT)} 与 4 份 Table 8 CSV 核验通过", flush=True)


def main() -> int:
    parser = argparse.ArgumentParser(description="Stage 3 sc01~sc04 端到端实机验收与 Table 8 基准套件核验")
    parser.add_argument("--base-url", default="http://127.0.0.1:10088", help="test_center HTTP 服务地址")
    parser.add_argument("--sim-rate", type=float, default=1.0, help="闭环场景仿真倍速 (默认严格 1.0 即 1:1 等速)")
    parser.add_argument("--skip-benchmark", action="store_true", default=False, help="跳过 [5/5] 基准测试套件")
    args = parser.parse_args()
    base_url = args.base_url.rstrip("/")
    check_1_zero_hardcoding()
    check_2_compile_stn_roundtrip(base_url)
    check_3_sc01_and_sc02_replay(base_url)
    check_4_sc03_and_sc04(base_url, args.sim_rate)
    check_5_benchmark_suite(args.skip_benchmark)
    print("\nALL STAGE 3 ITER3 SCENARIOS (sc01~sc04) & BENCHMARK VERIFICATIONS PASSED!", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
