#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/backend/build"
RUNTIME_DIR="${ROOT_DIR}/runtime"
mkdir -p "${RUNTIME_DIR}"

"${ROOT_DIR}/scripts/stop_cluster.sh" >/dev/null 2>&1 || true

echo "[start_cluster] 启动中心控制节点 test_center..."
nohup "${BUILD_DIR}/test_center" --config "${ROOT_DIR}/configs/center.json"     > "${RUNTIME_DIR}/test_center.log" 2>&1 &
echo $! > "${RUNTIME_DIR}/test_center.pid"

sleep 0.8

SLUGS=("shore" "fixedwing" "multirotor" "usv-1" "usv-2" "usv-3" "relay" "simulator")
for slug in "${SLUGS[@]}"; do
    echo "[start_cluster] 启动节点测试执行服务 test_node (${slug})..."
    nohup "${BUILD_DIR}/test_node" --config "${ROOT_DIR}/configs/nodes/${slug}.json"         > "${RUNTIME_DIR}/test_node_${slug}.log" 2>&1 &
    echo $! > "${RUNTIME_DIR}/test_node_${slug}.pid"
done

echo "[start_cluster] 全部进程已启动 (1 个中心节点 + 8 个受控节点)。"
