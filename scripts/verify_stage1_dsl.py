#!/usr/bin/env python3
"""
阶段一实机验收脚本：
1. 校验 ANTLR4 TestFlowDSL 语法报错精确到行号(line)与列号(column)
2. 校验 SemanticChecker 静态拦截：不存在节点、只读属性误作命令调用、故障 duration_ms 越界、重复步骤 ID
3. 校验含 参数(${var})、并发、如果/否则 条件分支、复合断言(&&/||)、等待直到 的脚本执行 DSL -> FlowGraph -> DSL 双向无损转换（含 condition 菱形节点、join 汇合节点及 满足/不满足 边标签）
4. 在实机 1+8 测试集群上实际运行真分支(满足)与假分支(不满足)两条测试路径，核验 StageScheduler 跨节点快照刷新、分支选择、WebSocket/状态快照记录及 SQLite 入库结果
"""
import copy
import json
import sys
import time
import urllib.error
import urllib.parse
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
        return {k: strip_locations(v) for k, v in obj.items() if k not in ("_line", "_col")}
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
        '用例 "语法错误定位测试"\n'
        "阶段 环境准备 {\n"
        "  步骤 S1 [1号无人艇] 未知动作关键字 /root/1号无人艇/故障注入控制/清除全部故障 {}\n"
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

    print("\n=== [Stage 1 - Check 2] SemanticChecker 开测前静态语义与权限拦截验证 ===")
    # 2a: 引用不存在节点
    unknown_node_dsl = (
        '用例 "不存在节点拦截"\n'
        "阶段 测试执行 {\n"
        "  步骤 S1 [火星基地节点] 等待 500ms\n"
        "}\n"
    )
    code_2a, res_2a = http_post("/api/runs/start", {"dsl_text": unknown_node_dsl}, allow_4xx=True)
    print("2a 不存在节点开测拦截:", code_2a, json.dumps(res_2a["diagnostics"], ensure_ascii=False))
    assert code_2a == 400 and res_2a["ok"] is False
    assert any("火星基地节点" in d["message"] and d["severity"] == "error" for d in res_2a["diagnostics"])

    # 2b: 把只读观测属性当作命令调用
    ro_attr_call_dsl = (
        '用例 "只读属性当命令调用拦截"\n'
        "阶段 测试执行 {\n"
        "  步骤 S1 [1号无人艇] 调用 /root/1号无人艇/CRMS业务状态/业务服务在线 {}\n"
        "}\n"
    )
    code_2b, res_2b = http_post("/api/runs/start", {"dsl_text": ro_attr_call_dsl}, allow_4xx=True)
    print("2b 只读属性当命令调用拦截:", code_2b, json.dumps(res_2b["diagnostics"], ensure_ascii=False))
    assert code_2b == 400 and res_2b["ok"] is False
    assert any("只读" in d["message"] and d["severity"] == "error" for d in res_2b["diagnostics"])

    # 2c: 故障注入 duration_ms 超出 [500, 300000] 安全范围
    bad_fault_dur_dsl = (
        '用例 "故障时长越界拦截"\n'
        "阶段 测试执行 {\n"
        "  步骤 F1 [1号无人艇] 注入故障 /root/1号无人艇/故障注入控制/注入网卡延迟与丢包 { delay_ms: 50, duration_ms: 999999 }\n"
        "}\n"
    )
    code_2c, res_2c = http_post("/api/runs/start", {"dsl_text": bad_fault_dur_dsl}, allow_4xx=True)
    print("2c 故障时长越界拦截:", code_2c, json.dumps(res_2c["diagnostics"], ensure_ascii=False))
    assert code_2c == 400 and res_2c["ok"] is False
    assert any("300000" in d["message"] and d["severity"] == "error" for d in res_2c["diagnostics"])

    # 2d: 重复步骤 ID 拦截
    dup_id_dsl = (
        '用例 "重复步骤ID拦截"\n'
        "阶段 测试执行 {\n"
        "  步骤 DUP1 [1号无人艇] 等待 100ms\n"
        "  步骤 DUP1 [2号无人艇] 等待 100ms\n"
        "}\n"
    )
    code_2d, res_2d = http_post("/api/runs/start", {"dsl_text": dup_id_dsl}, allow_4xx=True)
    print("2d 重复步骤ID拦截:", code_2d, json.dumps(res_2d["diagnostics"], ensure_ascii=False))
    assert code_2d == 400 and res_2d["ok"] is False
    assert any("重复定义" in d["message"] for d in res_2d["diagnostics"])

    print("\n=== [Stage 1 - Check 3] 含参数、并发、如果/否则 的 DSL <-> FlowGraph 双向无损转换验证 ===")
    complex_dsl = """
用例 "阶段一正式DSL双向转换与跨节点分支验证"
参数 TARGET_USV = "1号无人艇"
参数 FAULT_DUR_MS = 1200
参数 RECOVER_LIMIT_MS = 3500

阶段 环境准备 {
  采样 [岸基指挥节点, ${TARGET_USV}] 周期 400ms {
    /root/岸基指挥节点/主机与进程监控/主机CPU占用率
    /root/${TARGET_USV}/故障注入控制/当前激活故障数
  }
  步骤 S_CLEAN [${TARGET_USV}] 调用 /root/${TARGET_USV}/故障注入控制/清除全部故障 {}
}

阶段 测试执行 {
  并发 P_CHECK "并发核查岸基与领航艇在线" {
    步骤 P_1 [岸基指挥节点] 断言 /root/岸基指挥节点/CRMS业务状态/业务服务在线 == 1
    步骤 P_2 [${TARGET_USV}] 断言 /root/${TARGET_USV}/CRMS业务状态/业务服务在线 == 1 && /root/${TARGET_USV}/故障注入控制/当前激活故障数 == 0
  }
  如果 IF_ONLINE (/root/${TARGET_USV}/CRMS业务状态/业务服务在线 == 1 && /root/岸基指挥节点/CRMS业务状态/业务服务在线 == 1) {
    步骤 T_FAULT [${TARGET_USV}] 注入故障 /root/${TARGET_USV}/故障注入控制/注入网卡延迟与丢包 { delay_ms: 40, jitter_ms: 5, loss_pct: 1.0, duration_ms: ${FAULT_DUR_MS} }
    步骤 T_WAIT [${TARGET_USV}] 等待直到 /root/${TARGET_USV}/故障注入控制/当前激活故障数 == 0 超时 ${RECOVER_LIMIT_MS}ms
    步骤 T_DRMS [${TARGET_USV}] DRMS语句 "RETRIEVE FROM /root/1号无人艇/业务服务/已加载服务列表;"
  } 否则 {
    步骤 F_FALLBACK [岸基指挥节点] 等待 200ms
  }
}

阶段 环境清理 {
  步骤 C_CLEAN [${TARGET_USV}] 调用 /root/${TARGET_USV}/故障注入控制/清除全部故障 {}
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
    # 构造当前激活故障数 == 99 的假条件，验证走入 否则 分支并跳过真分支
    false_branch_dsl = """
用例 "阶段一跨节点条件分支假路径验证"
阶段 环境准备 {
  步骤 S1 [1号无人艇] 调用 /root/1号无人艇/故障注入控制/清除全部故障 {}
}
阶段 测试执行 {
  如果 IF_CHECK_FAKE (/root/1号无人艇/故障注入控制/当前激活故障数 == 99) {
    步骤 T_SHOULD_SKIP [1号无人艇] 等待 300ms
  } 否则 {
    步骤 F_TAKEN [2号无人艇] 调用 /root/2号无人艇/端口与接口状态/检测TCP端口 { host: "127.0.0.1", port: 59898, timeout_ms: 500 }
    步骤 F_ASSERT [2号无人艇] 断言 /root/2号无人艇/CRMS业务状态/业务服务在线 == 1
  }
}
阶段 环境清理 {
  步骤 C1 [1号无人艇] 调用 /root/1号无人艇/故障注入控制/清除全部故障 {}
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

    print("\nALL STAGE 1 DSL & CROSS-NODE BRANCH CHECKS PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
