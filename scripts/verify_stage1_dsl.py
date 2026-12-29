#!/usr/bin/env python3
"""
阶段一实机验收脚本 (TestFlowDSL v2)：
1. 校验 ANTLR4 TestFlowDSL v2 语法报错精确到行号(line)与列号(column)
2. 校验 SemanticChecker 静态拦截：不存在节点、只读 /被测软件 目录误作 exec 调用、跨节点 guard 越界引用、故障 duration_ms 越界、重复步骤 ID
3. 校验含 role/param(${var})、subscribe from、parallel、if/else 条件分支、复合断言(&&/||)、wait (...) timeout 的脚本执行 DSL -> FlowGraph -> DSL 双向无损转换
4. 在实机 1+8 测试集群上实际运行真分支(满足)与假分支(不满足)两条测试路径，核验 StageScheduler 跨节点快照刷新、分支选择及 SQLite 入库结果
"""
import json
import time
import urllib.error
import urllib.request

BASE = "http://127.0.0.1:10088"


def http_get(path: str):
    with urllib.request.urlopen(BASE + path, timeout=12) as r:
        return json.loads(r.read().decode("utf-8"))


def http_post(path: str, payload: dict, allow_4xx: bool = False):
    data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    req = urllib.request.Request(
        BASE + path, data=data, headers={"Content-Type": "application/json"}, method="POST"
    )
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return r.status, json.loads(r.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        if allow_4xx:
            return e.code, json.loads(e.read().decode("utf-8"))
        raise


def strip_locations(obj):
    if isinstance(obj, dict):
        return {k: strip_locations(v) for k, v in obj.items() if k not in ("_line", "_col", "line", "column")}
    if isinstance(obj, list):
        return [strip_locations(x) for x in obj]
    return obj


def wait_run_finish(run_id: str, timeout_sec: float = 30.0) -> dict:
    deadline = time.time() + timeout_sec
    last_snap = {}
    while time.time() < deadline:
        time.sleep(0.35)
        last_snap = http_get("/api/runs/active")["active_run"]
        if not last_snap.get("running", False) and last_snap.get("run_id") == run_id:
            return last_snap
    raise AssertionError(f"Run {run_id} timed out; last={last_snap}")


def main() -> int:
    print("=== [Stage 1 - Check 0] 确认 8 节点集群全部在线 ===")
    st = http_get("/api/status")
    print(f"在线受控节点: {st['online_count']} / {st['total_count']}")
    assert st["online_count"] == 8, f"需要 8 个受控节点全部在线，当前={st['online_count']}"

    print("\n=== [Stage 1 - Check 1] ANTLR4 语法错误精确行列定位验证 ===")
    bad_syntax_dsl = (
        'case "语法错误定位测试"\n'
        "setup {\n"
        "  task S1 on 1号无人艇 { unknown_op /测试站组件/网络链路控制/清除全部故障 }\n"
        "}\n"
    )
    _, parse_bad = http_post("/api/compiler/parse", {"dsl_text": bad_syntax_dsl})
    print("语法错误返回:", json.dumps(parse_bad["diagnostics"], ensure_ascii=False))
    assert parse_bad["ok"] is False
    assert len(parse_bad["diagnostics"]) >= 1
    d0 = parse_bad["diagnostics"][0]
    assert d0["line"] == 3, f"期望报错定位在第 3 行，实测={d0}"
    assert "column" in d0 and d0["column"] > 1, f"期望包含精确列号 > 1，实测={d0}"
    print(f"  -> 语法错误准确定位到第 {d0['line']} 行第 {d0['column']} 列")

    print("\n=== [Stage 1 - Check 2] SemanticChecker 开测前静态语义与权限边界拦截验证 ===")
    # 2a: 引用不存在节点
    unknown_node_dsl = (
        'case "不存在节点拦截"\n'
        'phase "执行" {\n'
        "  task S1 on 火星基地节点 { exec /测试站组件/网络链路控制/清除全部故障 }\n"
        "}\n"
    )
    code_2a, res_2a = http_post("/api/runs/start", {"dsl_text": unknown_node_dsl}, allow_4xx=True)
    print("2a 不存在节点开测拦截:", code_2a, json.dumps(res_2a["diagnostics"], ensure_ascii=False))
    assert code_2a == 400 and res_2a["ok"] is False
    assert any("火星基地节点" in d["message"] and d["severity"] == "error" for d in res_2a["diagnostics"])

    # 2b: 把只读 /被测软件 目录资源当作 exec 命令调用
    ro_attr_call_dsl = (
        'case "只读被测软件目录当命令调用拦截"\n'
        'phase "执行" {\n'
        "  task S1 on 1号无人艇 { exec /被测软件/基础支撑软件/业务服务在线 }\n"
        "}\n"
    )
    code_2b, res_2b = http_post("/api/runs/start", {"dsl_text": ro_attr_call_dsl}, allow_4xx=True)
    print("2b 只读被测软件目录当命令调用拦截:", code_2b, json.dumps(res_2b["diagnostics"], ensure_ascii=False))
    assert code_2b == 400 and res_2b["ok"] is False
    assert any(("只读" in d["message"] or "被测软件" in d["message"]) and d["severity"] == "error" for d in res_2b["diagnostics"])

    # 2b2: 节点级 task 内 guard 越界引用其他节点资源路径
    cross_node_guard_dsl = (
        'case "跨节点guard静态拦截"\n'
        'phase "执行" {\n'
        "  task S1 on 1号无人艇 {\n"
        "    exec /测试站组件/网络链路控制/清除全部故障, guard (/2号无人艇/被测软件/基础支撑软件/业务服务在线 == 1)\n"
        "  }\n"
        "}\n"
    )
    code_2g, res_2g = http_post("/api/runs/start", {"dsl_text": cross_node_guard_dsl}, allow_4xx=True)
    print("2b2 跨节点 guard 越界拦截:", code_2g, json.dumps(res_2g["diagnostics"], ensure_ascii=False))
    assert code_2g == 400 and res_2g["ok"] is False
    assert any(d["severity"] == "error" for d in res_2g["diagnostics"])

    # 2c: 故障注入 duration_ms 超出 [500, 300000] 安全范围
    bad_fault_dur_dsl = (
        'case "故障时长越界拦截"\n'
        'phase "执行" {\n'
        "  task F1 on 1号无人艇 {\n"
        "    exec /测试站组件/网络链路控制/注入网卡延迟与丢包 with { delay_ms: 50, duration_ms: 999999 }\n"
        "  }\n"
        "}\n"
    )
    code_2c, res_2c = http_post("/api/runs/start", {"dsl_text": bad_fault_dur_dsl}, allow_4xx=True)
    print("2c 故障时长越界拦截:", code_2c, json.dumps(res_2c["diagnostics"], ensure_ascii=False))
    assert code_2c == 400 and res_2c["ok"] is False
    assert any("300000" in d["message"] and d["severity"] == "error" for d in res_2c["diagnostics"])

    # 2d: 重复步骤 ID 拦截
    dup_id_dsl = (
        'case "重复步骤ID拦截"\n'
        'phase "执行" {\n'
        "  wait DUP1 100ms\n"
        "  wait DUP1 100ms\n"
        "}\n"
    )
    code_2d, res_2d = http_post("/api/runs/start", {"dsl_text": dup_id_dsl}, allow_4xx=True)
    print("2d 重复步骤ID拦截:", code_2d, json.dumps(res_2d["diagnostics"], ensure_ascii=False))
    assert code_2d == 400 and res_2d["ok"] is False
    assert any("重复定义" in d["message"] for d in res_2d["diagnostics"])

    print("\n=== [Stage 1 - Check 3] 含 role/param、parallel、if/else 的 DSL <-> FlowGraph 双向无损转换验证 ===")
    complex_dsl = """
case "阶段一TestFlowDSL_v2双向转换与跨节点分支验证"
role  TARGET_USV       = "1号无人艇"
param FAULT_DUR_MS     = 1200
param RECOVER_LIMIT_MS = 3500

setup {
  subscribe from {
    /岸基指挥节点/被测软件/宿主与进程状态/主机CPU占用率,
    /${TARGET_USV}/测试站组件/网络链路控制/当前激活故障数
  } period 400ms

  task S_CLEAN on ${TARGET_USV} {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}

phase "跨节点条件分支核验" {
  parallel P_CHECK {
    assert P_1 (/岸基指挥节点/被测软件/基础支撑软件/业务服务在线 == 1)
    assert P_2 (
      /${TARGET_USV}/被测软件/基础支撑软件/业务服务在线 == 1 &&
      /${TARGET_USV}/测试站组件/网络链路控制/当前激活故障数 == 0
    )
  }

  if IF_ONLINE (/${TARGET_USV}/被测软件/基础支撑软件/业务服务在线 == 1 && /岸基指挥节点/被测软件/基础支撑软件/业务服务在线 == 1) {
    task T_FAULT on ${TARGET_USV} {
      exec /测试站组件/网络链路控制/注入网卡延迟与丢包 with { delay_ms: 40, jitter_ms: 5, loss_pct: 1.0, peer_node: "2号无人艇", duration_ms: ${FAULT_DUR_MS} }
    }
    wait T_WAIT (/${TARGET_USV}/测试站组件/网络链路控制/当前激活故障数 == 0) timeout ${RECOVER_LIMIT_MS}ms
    task T_DRMS on ${TARGET_USV} {
      exec /测试站组件/软件运行控制/执行CRMS语句 with { sql_cmd: "RETRIEVE FROM /root/1号无人艇/业务服务/已加载服务列表;" }
    }
  } else {
    wait F_FALLBACK 200ms
  }
}

cleanup {
  task C_CLEAN on ${TARGET_USV} {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()

    _, c1 = http_post("/api/compiler/parse", {"dsl_text": complex_dsl})
    assert c1["ok"] is True, f"正式 DSL 编译失败: {c1['diagnostics']}"
    fg = c1["flow_graph"]
    kinds = {n["kind"] for n in fg["nodes"]}
    edge_labels = {e.get("label", "") for e in fg["edges"]}
    print("FlowGraph 节点类型集合:", kinds)
    print("FlowGraph 边标签集合:", edge_labels)
    assert "condition" in kinds, "缺少菱形 condition 判断节点"
    assert "join" in kinds, "缺少分支 join 汇合节点"
    assert "满足" in edge_labels and "不满足" in edge_labels, "缺少 满足/不满足 边标签"

    _, c2 = http_post("/api/compiler/to-dsl", {"flow_graph": fg})
    assert c2["ok"] is True, f"FlowGraph -> DSL 逆向转换失败: {c2['diagnostics']}"
    spec1_clean = strip_locations(c1["spec"])
    spec2_clean = strip_locations(c2["spec"])
    assert spec1_clean == spec2_clean, (
        f"DSL -> FlowGraph -> DSL 语义不一致!\nspec1={json.dumps(spec1_clean, ensure_ascii=False)}\n"
        f"spec2={json.dumps(spec2_clean, ensure_ascii=False)}"
    )
    print("  -> DSL -> FlowGraph -> DSL 转换前后可执行 Spec 100% 一致！")

    print("\n=== [Stage 1 - Check 4A] 实机执行条件分支用例 — 走通【真分支 (满足)】 ===")
    _, start_true = http_post("/api/runs/start", {"dsl_text": complex_dsl})
    assert start_true["ok"] is True
    snap_true = wait_run_finish(start_true["run_id"], timeout_sec=30.0)
    print("真分支运行结论:", snap_true["verdict"], "|", snap_true["summary"])
    print("branch_decisions:", json.dumps(snap_true.get("branch_decisions", {}), ensure_ascii=False))
    assert snap_true["verdict"] == "PASS"
    assert snap_true["branch_decisions"]["IF_ONLINE"]["branch"] == "then"
    assert snap_true["branch_decisions"]["IF_ONLINE"]["edge_label"] == "满足"

    detail_true = http_get(f"/api/runs/detail?run_id={start_true['run_id']}")
    executed_ids_true = [s["step_id"] for s in detail_true["step_logs"]]
    print("真分支实际执行步骤序列:", executed_ids_true)
    assert "T_FAULT" in executed_ids_true and "T_WAIT" in executed_ids_true and "T_DRMS" in executed_ids_true
    assert "F_FALLBACK" not in executed_ids_true

    print("\n=== [Stage 1 - Check 4B] 实机执行条件分支用例 — 走通【假分支 (不满足)】 ===")
    false_branch_dsl = """
case "阶段一跨节点条件分支假路径验证"
setup {
  task S1 on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
phase "假分支核验" {
  if IF_CHECK_FAKE (/1号无人艇/测试站组件/网络链路控制/当前激活故障数 == 99) {
    wait T_SHOULD_SKIP 300ms
  } else {
    task F_TAKEN on 2号无人艇 {
      exec /测试站组件/测试输入控制/检测TCP端口 with { host: "127.0.0.1", port: 59898, timeout_ms: 500 }
    }
    assert F_ASSERT (/2号无人艇/被测软件/基础支撑软件/业务服务在线 == 1)
  }
}
cleanup {
  task C1 on 1号无人艇 {
    exec /测试站组件/网络链路控制/清除全部故障
  }
}
""".strip()

    _, start_false = http_post("/api/runs/start", {"dsl_text": false_branch_dsl})
    assert start_false["ok"] is True
    snap_false = wait_run_finish(start_false["run_id"], timeout_sec=20.0)
    print("假分支运行结论:", snap_false["verdict"], "|", snap_false["summary"])
    print("branch_decisions:", json.dumps(snap_false.get("branch_decisions", {}), ensure_ascii=False))
    assert snap_false["verdict"] == "PASS"
    assert snap_false["branch_decisions"]["IF_CHECK_FAKE"]["branch"] == "else"
    assert snap_false["branch_decisions"]["IF_CHECK_FAKE"]["edge_label"] == "不满足"

    detail_false = http_get(f"/api/runs/detail?run_id={start_false['run_id']}")
    executed_ids_false = [s["step_id"] for s in detail_false["step_logs"]]
    print("假分支实际执行步骤序列:", executed_ids_false)
    assert "F_TAKEN" in executed_ids_false
    assert "T_SHOULD_SKIP" not in executed_ids_false

    print("\n=== [Stage 1 - Check 5] 两级资源描述文件合规拦截与服务级子树结构核验 ===")
    import pathlib
    import subprocess
    import tempfile

    repo_root = pathlib.Path(__file__).resolve().parent.parent
    test_node_bin = repo_root / "backend" / "build" / "test_node"
    assert test_node_bin.is_file(), f"缺少 test_node 可执行文件: {test_node_bin}"

    invalid_cases = [
        (
            "只读/被测软件内声明Command拦截",
            {
                "name": "合规校验节点",
                "slug": "compliance-test",
                "sut_subtrees": [
                    {
                        "subtree_id": "bad_cmd",
                        "default_mount": "被测软件/业务功能服务/违规服务",
                        "resources": [
                            {
                                "kind": "Command",
                                "name": "越权控制指令",
                                "binding": {"handler": "crms_cli_template", "statement_template": "NOOP;"},
                            }
                        ],
                    }
                ],
            },
            "禁止在只读 /被测软件 目录下声明 Command",
        ),
        (
            "资源路径重复定义冲突拦截",
            {
                "name": "合规校验节点",
                "slug": "compliance-test",
                "sut_subtrees": [
                    {
                        "subtree_id": "dup_a",
                        "default_mount": "被测软件/业务功能服务/服务A",
                        "resources": [{"kind": "Attribute", "name": "重复属性", "data_type": "Int"}],
                    },
                    {
                        "subtree_id": "dup_b",
                        "default_mount": "被测软件/业务功能服务/服务A",
                        "resources": [{"kind": "Attribute", "name": "重复属性", "data_type": "Int"}],
                    },
                ],
            },
            "重复定义",
        ),
        (
            "受控指令缺少binding.handler拦截",
            {
                "name": "合规校验节点",
                "slug": "compliance-test",
                "station_subtrees": [
                    {
                        "subtree_id": "missing_handler",
                        "default_mount": "测试站组件/测试输入控制",
                        "resources": [{"kind": "Command", "name": "无绑定指令"}],
                    }
                ],
            },
            "binding.handler",
        ),
    ]

    for label, bad_cfg, expected_msg in invalid_cases:
        with tempfile.NamedTemporaryFile("w", suffix=".json", encoding="utf-8", delete=False) as tf:
            json.dump(bad_cfg, tf, ensure_ascii=False)
            tf_path = tf.name
        try:
            proc = subprocess.run(
                [str(test_node_bin), "--config", tf_path],
                capture_output=True,
                text=True,
                timeout=5,
            )
            combined_out = (proc.stdout or "") + (proc.stderr or "")
            assert proc.returncode == 4 and expected_msg in combined_out, (
                f"{label} 未按预期拦截 (rc={proc.returncode}): {combined_out}"
            )
            print(f"  [OK] {label} -> rc=4, 命中诊断: {expected_msg}")
        finally:
            pathlib.Path(tf_path).unlink(missing_ok=True)

    usv1_tree = http_get("/api/tree?node=" + urllib.parse.quote("1号无人艇") + "&refresh=1")

    def find_node(n, target):
        if not isinstance(n, dict):
            return None
        if n.get("path") == target:
            return n
        for ch in n.get("children", []) or []:
            hit = find_node(ch, target)
            if hit is not None:
                return hit
        return None

    def count_commands(n):
        if not isinstance(n, dict):
            return 0
        c = 1 if n.get("resourceType") == "Command" else 0
        for ch in n.get("children", []) or []:
            c += count_commands(ch)
        return c

    sut_root = find_node(usv1_tree, "/root/1号无人艇/被测软件")
    biz_root = find_node(usv1_tree, "/root/1号无人艇/被测软件/业务功能服务")
    nbr_tbl = find_node(usv1_tree, "/root/1号无人艇/被测软件/基础支撑软件/订阅连接状态表")
    bridge_st = find_node(usv1_tree, "/root/1号无人艇/测试站组件/端口与接口状态/协议桥接状态")
    assert sut_root is not None and count_commands(sut_root) == 0, "/被测软件 目录下必须严格 0 个 Command!"
    assert biz_root is not None
    svc_subtrees = {ch.get("resourceName") for ch in (biz_root.get("children") or []) if ch.get("resourceType") == "ResourceObject"}
    for expected_svc in ("编队协同控制", "多源航迹融合", "机动伴随控制", "水面探测跟踪"):
        assert expected_svc in svc_subtrees, f"1号无人艇 缺少服务级子树 {expected_svc}, 实测={svc_subtrees}"
    assert nbr_tbl is not None and int(nbr_tbl.get("rowCount", 0)) >= 6, f"订阅连接状态表未正常填充: {nbr_tbl}"
    assert bridge_st is not None and bridge_st.get("data", {}).get("value") == "在线已连接", f"协议桥接状态异常: {bridge_st}"
    print(f"  [OK] 1号无人艇 服务级子树={sorted(svc_subtrees)}, /被测软件 Command数=0, 订阅连接状态表行数={nbr_tbl.get('rowCount')}")

    print("\nALL STAGE 1 DSL & CROSS-NODE BRANCH CHECKS PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
