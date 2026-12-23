#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RUNTIME_DIR="${ROOT_DIR}/runtime"

pkill -TERM -f "${ROOT_DIR}/backend/build/test_node" 2>/dev/null || true
pkill -TERM -f "${ROOT_DIR}/backend/build/test_center" 2>/dev/null || true

for _ in $(seq 1 40); do
    if ! pgrep -f "${ROOT_DIR}/backend/build/test_" >/dev/null 2>&1; then
        break
    fi
    sleep 0.15
done

if pgrep -f "${ROOT_DIR}/backend/build/test_" >/dev/null 2>&1; then
    pkill -KILL -f "${ROOT_DIR}/backend/build/test_node" 2>/dev/null || true
    pkill -KILL -f "${ROOT_DIR}/backend/build/test_center" 2>/dev/null || true
    for _ in $(seq 1 15); do
        if ! pgrep -f "${ROOT_DIR}/backend/build/test_" >/dev/null 2>&1; then
            break
        fi
        sleep 0.1
    done
fi

rm -f "${RUNTIME_DIR}"/*.pid 2>/dev/null || true
echo "[stop_cluster] 全部测试服务已停止。"
