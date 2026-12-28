#!/usr/bin/env python3
import json
import pathlib
import sys
import time
import urllib.request

BASE = "http://127.0.0.1:10088"


def http_get(path: str):
    with urllib.request.urlopen(BASE + path, timeout=10) as r:
        return json.loads(r.read().decode("utf-8"))


def http_post(path: str, payload: dict):
    data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    req = urllib.request.Request(
        BASE + path, data=data, headers={"Content-Type": "application/json"}, method="POST"
    )
    with urllib.request.urlopen(req, timeout=20) as r:
        return json.loads(r.read().decode("utf-8"))


def main() -> int:
    print("=== [1] Check 8-node star registration (/api/status) ===")
    st = http_get("/api/status")
    print("Online count:", st["online_count"], "/", st["total_count"])
    for n in st["nodes"]:
        print(f"  - {n['name']:<8} | online={n['online']} | type={n['type']} | endpoint={n['remote_endpoint']}")
    assert st["online_count"] == 8, f"Expected 8 online nodes, got {st['online_count']}"

    print("\n=== [2] Check 1号无人艇 live resource tree (/api/tree?node=...) ===")
    usv1_path = "/api/tree?node=" + urllib.parse.quote("1号无人艇")
    usv1_tree = http_get(usv1_path)
    root_children = usv1_tree.get("children", [])
    assert root_children, "Empty usv1 subtree"
    groups = [c["resourceName"] for c in root_children[0].get("children", [])]
    print("Mounted top-level resource directories on 1号无人艇:", groups)
    for expected_grp in ("被测软件", "测试站组件"):
        assert expected_grp in groups, f"Missing top-level directory {expected_grp}"

    print("\n=== [3] Check Manual Command Forwarding & Call History ===")
    mres = http_post("/api/manual/command", {
        "node_name": "1号无人艇",
        "path": "/root/1号无人艇/测试站组件/测试输入控制/检测TCP端口",
        "args": {"host": "127.0.0.1", "port": 19898, "timeout_ms": 500}
    })
    print("Manual command result:", mres)
    assert mres["ok"] is True
    hist = http_get("/api/agents/callHistory?limit=5")
    print("Recorded callHistory entries:", len(hist["history"]))
    assert len(hist["history"]) >= 1

    print("\n=== [4] Check ANTLR4 + Bidirectional Flowchart <-> Script Compiler ===")
    tc_detail = http_get("/api/testcases/detail?id=tc01_cluster_baseline_health")
    comp = tc_detail["compile"]
    print("Compile ok:", comp["ok"], "| diagnostics:", comp["diagnostics"],
          "| flow nodes:", len(comp["flow_graph"]["nodes"]),
          "| flow edges:", len(comp["flow_graph"]["edges"]))
    assert comp["ok"] is True

    roundtrip = http_post("/api/compiler/to-dsl", {"flow_graph": comp["flow_graph"]})
    print("FlowGraph -> DSL roundtrip ok:", roundtrip["ok"], "| lines:", len(roundtrip["dsl_text"].splitlines()))
    assert roundtrip["ok"] is True

    print("\n=== [5] Execute Full 3-Stage Test Run (tc01_cluster_baseline_health) ===")
    start_res = http_post("/api/runs/start", {"dsl_text": tc_detail["dsl_text"]})
    run_id = start_res["run_id"]
    print("Started run_id:", run_id)

    for _ in range(60):
        time.sleep(0.5)
        act = http_get("/api/runs/active")["active_run"]
        if not act.get("running", False):
            print("Run finished! Verdict:", act.get("verdict"), "| Summary:", act.get("summary"))
            break
    else:
        raise AssertionError("Test run timed out!")

    print("\n=== [6] Verify SQLite Report & Multi-Node Sample Curves ===")
    detail = http_get(f"/api/runs/detail?run_id={run_id}")
    run_row = detail["run"]
    print("SQLite Run Record:", json.dumps(run_row, ensure_ascii=False))
    print("Step logs count:", len(detail["step_logs"]))
    print("Assertion results count:", len(detail["assertion_results"]))
    for a in detail["assertion_results"]:
        print(f"  * [{a['mode']}] {a['name']} -> passed={a['passed']} ({round(a['elapsed_ms'], 1)} ms) | {a['detail']}")
    print("Sampled metric series:", json.dumps(detail["metric_series"], ensure_ascii=False))
    samples = http_get(f"/api/runs/samples?run_id={run_id}")["samples"]
    print("Total persisted metric samples in SQLite:", len(samples))

    assert run_row["verdict"] == "PASS", f"Expected PASS, got {run_row['verdict']}: {run_row['summary']}"
    assert len(detail["assertion_results"]) >= 10
    assert len(samples) >= 10
    print("\nALL BACKEND END-TO-END CHECKS PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
