#!/usr/bin/env bash
set -uo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

export NVM_DIR="${NVM_DIR:-$HOME/.nvm}"
if [ -s "${NVM_DIR}/nvm.sh" ]; then
    # shellcheck disable=SC1090
    . "${NVM_DIR}/nvm.sh"
fi

unset ELECTRON_RUN_AS_NODE
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY ALL_PROXY all_proxy
export NO_PROXY="127.0.0.1,localhost"
export no_proxy="127.0.0.1,localhost"

CENTER_URL="${THESIS_CENTER_BASE:-http://127.0.0.1:10088}"

echo "========================================================================"
echo "  面向无人群分布式软件簇测试系统 — 全阶段端到端一键回归验收"
echo "  工作目录: ${ROOT_DIR}"
echo "========================================================================"

# 1. 检查 14 个被测容器 (7 个 crms-* 与 7 个 redis-*) 是否全部在线
EXPECTED_CONTAINERS=(
    "crms-shore"
    "crms-fixedwing"
    "crms-multirotor"
    "crms-usv-1"
    "crms-usv-2"
    "crms-usv-3"
    "crms-relay"
    "redis-shore"
    "redis-fixedwing"
    "redis-multirotor"
    "redis-usv-1"
    "redis-usv-2"
    "redis-usv-3"
    "redis-relay"
)

echo "[预检 1/2] 检查被测七节点 14 个 Docker 容器 (crms-* / redis-*) 运行状态..."
if ! RUNNING_NAMES="$(docker ps --format '{{.Names}}' 2>/dev/null)"; then
    echo "[错误] 无法访问 Docker 守护进程 (docker ps 失败)，请确认 Docker 服务已启动且当前用户具备访问权限。" >&2
    exit 1
fi

MISSING_CONTAINERS=()
for cname in "${EXPECTED_CONTAINERS[@]}"; do
    if ! grep -Fxq "${cname}" <<< "${RUNNING_NAMES}"; then
        MISSING_CONTAINERS+=("${cname}")
    fi
done

if [ "${#MISSING_CONTAINERS[@]}" -gt 0 ]; then
    echo "[错误] 被测 14 个 Docker 容器未全部在线！当前缺失 (${#MISSING_CONTAINERS[@]}/14):" >&2
    for mc in "${MISSING_CONTAINERS[@]}"; do
        echo "  - ${mc}" >&2
    done
    echo "请先在外部被测集群目录 (/home/mars/thesis-project/unmanned-cluster-simulator) 启动全部容器后再运行本脚本。" >&2
    exit 1
fi
echo "  [OK] 14 个被测容器 (7 个 crms-* + 7 个 redis-*) 全部处于运行状态。"

# 2. 检查 1+8 测试服务集群在线状态，未就绪时自动启动并轮询等待 8 节点上线
check_cluster_8_online() {
    python3 - "${CENTER_URL}" <<'PY' >/dev/null 2>&1
import json
import sys
import urllib.request

base = sys.argv[1].rstrip("/")
with urllib.request.urlopen(base + "/api/status", timeout=2.5) as resp:
    data = json.loads(resp.read().decode("utf-8"))
if int(data.get("online_count", 0)) != 8:
    raise SystemExit(1)
PY
}

echo "[预检 2/2] 检查 1+8 测试服务集群 (${CENTER_URL}/api/status)..."
if check_cluster_8_online; then
    echo "  [OK] 1+8 测试服务集群已在线 (online_count == 8)。"
else
    echo "  -> 测试集群尚未在线或在线节点不足 8 个，自动调用 ./scripts/start_cluster.sh 启动..."
    if ! ./scripts/start_cluster.sh; then
        echo "[错误] 调用 ./scripts/start_cluster.sh 启动测试集群失败！" >&2
        exit 1
    fi
    CLUSTER_READY=0
    for _ in $(seq 1 40); do
        if check_cluster_8_online; then
            CLUSTER_READY=1
            break
        fi
        sleep 0.5
    done
    if [ "${CLUSTER_READY}" -ne 1 ]; then
        echo "[错误] 等待 1+8 测试集群 8 个受控节点上线超时，请检查 runtime/test_center.log 与 runtime/test_node_*.log。" >&2
        exit 1
    fi
    echo "  [OK] 1+8 测试服务集群已全部上线就绪 (online_count == 8)。"
fi

# 3. 依次运行 6 项验收脚本并记录退出码与耗时
SUITE_LABELS=(
    "基线冒烟回归 (Smoke Test)"
    "阶段一: 正式测试 DSL 与跨节点分支"
    "阶段二: CRMS 数据表、定量指标与 tc01~tc06"
    "阶段三: 时间窗口、事件触发与分层判定"
    "阶段四: 路径并发锁、修订号与容器 cgroup"
    "阶段五: Electron 桌面客户端 UI 与报告导出"
)

SUITE_CMDS=(
    "python3 scripts/run_smoke_test.py"
    "python3 scripts/verify_stage1_dsl.py"
    "python3 scripts/verify_stage2_crms_metrics.py"
    "python3 scripts/verify_stage3_timeline_verdict.py"
    "python3 scripts/verify_stage4_locks_cgroup.py"
    "bash scripts/verify_stage5_ui.sh"
)

SUITE_RCS=()
SUITE_DURS=()
FAILED_COUNT=0
TOTAL_START_MS="$(python3 -c 'import time; print(int(time.monotonic() * 1000))')"

for idx in "${!SUITE_CMDS[@]}"; do
    num=$((idx + 1))
    label="${SUITE_LABELS[$idx]}"
    cmd="${SUITE_CMDS[$idx]}"
    echo ""
    echo "------------------------------------------------------------------------"
    echo "[${num}/${#SUITE_CMDS[@]}] 开始执行: ${label}"
    echo "命令: ${cmd}"
    echo "------------------------------------------------------------------------"

    t0_ms="$(python3 -c 'import time; print(int(time.monotonic() * 1000))')"
    eval "${cmd}"
    rc=$?
    t1_ms="$(python3 -c 'import time; print(int(time.monotonic() * 1000))')"
    dur_s="$(python3 -c "print(f'{(${t1_ms} - ${t0_ms}) / 1000.0:.2f}')")"

    SUITE_RCS+=("${rc}")
    SUITE_DURS+=("${dur_s}")
    if [ "${rc}" -ne 0 ]; then
        FAILED_COUNT=$((FAILED_COUNT + 1))
        echo "[FAIL] [${num}/${#SUITE_CMDS[@]}] ${label} 失败 (exit_code=${rc}, 耗时=${dur_s}s)"
    else
        echo "[PASS] [${num}/${#SUITE_CMDS[@]}] ${label} 通过 (耗时=${dur_s}s)"
    fi
done

TOTAL_END_MS="$(python3 -c 'import time; print(int(time.monotonic() * 1000))')"
TOTAL_DUR_S="$(python3 -c "print(f'{(${TOTAL_END_MS} - ${TOTAL_START_MS}) / 1000.0:.2f}')")"

# 4. 打印对齐的各项通过状态与耗时汇总表
echo ""
echo "=========================================================================================="
echo "                        全阶段自动化回归验收结果与耗时汇总表"
echo "=========================================================================================="
python3 - "${TOTAL_DUR_S}" "${FAILED_COUNT}" \
    "${SUITE_CMDS[0]}" "${SUITE_RCS[0]}" "${SUITE_DURS[0]}" \
    "${SUITE_CMDS[1]}" "${SUITE_RCS[1]}" "${SUITE_DURS[1]}" \
    "${SUITE_CMDS[2]}" "${SUITE_RCS[2]}" "${SUITE_DURS[2]}" \
    "${SUITE_CMDS[3]}" "${SUITE_RCS[3]}" "${SUITE_DURS[3]}" \
    "${SUITE_CMDS[4]}" "${SUITE_RCS[4]}" "${SUITE_DURS[4]}" \
    "${SUITE_CMDS[5]}" "${SUITE_RCS[5]}" "${SUITE_DURS[5]}" <<'PY'
import sys

total_dur = sys.argv[1]
failed_cnt = int(sys.argv[2])
triples = sys.argv[3:]

print(f"{'序号':<4} | {'验收脚本命令':<44} | {'状态':<8} | {'退出码':<6} | {'耗时(s)':>9}")
print("-" * 90)
for i in range(0, len(triples), 3):
    idx = i // 3 + 1
    cmd, rc_s, dur_s = triples[i], triples[i + 1], triples[i + 2]
    rc = int(rc_s)
    status = "PASS" if rc == 0 else "FAIL"
    print(f"{idx:<6} | {cmd:<46} | {status:<10} | {rc:<8} | {dur_s:>9}")
print("-" * 90)
overall = "ALL PASSED" if failed_cnt == 0 else f"FAILED ({failed_cnt} item(s))"
print(f"总体结论: {overall:<50} 总耗时: {total_dur}s")
PY
echo "=========================================================================================="

if [ "${FAILED_COUNT}" -gt 0 ]; then
    exit 1
fi
exit 0
