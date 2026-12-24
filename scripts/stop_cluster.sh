#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RUNTIME_DIR="${ROOT_DIR}/runtime"

cleanup_mock_workers() {
    pkill -CONT -f "${ROOT_DIR}/scripts/mock_air_ground_worker.py" 2>/dev/null || true
    pkill -TERM -f "${ROOT_DIR}/scripts/mock_air_ground_worker.py" 2>/dev/null || true
    for pidf in "${RUNTIME_DIR}"/mock_worker_*.pid "${RUNTIME_DIR}"/mock_swarm/*.pid; do
        [ -f "${pidf}" ] || continue
        wpid="$(tr -d '[:space:]' < "${pidf}" 2>/dev/null || true)"
        if [[ "${wpid}" =~ ^[0-9]+$ ]] && [ "${wpid}" -gt 1 ] && [ -r "/proc/${wpid}/cmdline" ]; then
            cmd="$(tr '\0' ' ' < "/proc/${wpid}/cmdline" 2>/dev/null || true)"
            if [[ "${cmd}" != *"docker"* && "${cmd}" != *"containerd"* ]]; then
                kill -CONT "${wpid}" 2>/dev/null || true
                kill -TERM "${wpid}" 2>/dev/null || true
            fi
        fi
        rm -f "${pidf}" 2>/dev/null || true
    done
}

pkill -TERM -f "${ROOT_DIR}/backend/build/test_node" 2>/dev/null || true
pkill -TERM -f "${ROOT_DIR}/backend/build/test_center" 2>/dev/null || true
cleanup_mock_workers

for _ in $(seq 1 40); do
    if ! pgrep -f "${ROOT_DIR}/backend/build/test_" >/dev/null 2>&1 && \
       ! pgrep -f "${ROOT_DIR}/scripts/mock_air_ground_worker.py" >/dev/null 2>&1; then
        break
    fi
    sleep 0.15
done

if pgrep -f "${ROOT_DIR}/backend/build/test_" >/dev/null 2>&1 || \
   pgrep -f "${ROOT_DIR}/scripts/mock_air_ground_worker.py" >/dev/null 2>&1; then
    pkill -KILL -f "${ROOT_DIR}/backend/build/test_node" 2>/dev/null || true
    pkill -KILL -f "${ROOT_DIR}/backend/build/test_center" 2>/dev/null || true
    pkill -KILL -f "${ROOT_DIR}/scripts/mock_air_ground_worker.py" 2>/dev/null || true
    for _ in $(seq 1 15); do
        if ! pgrep -f "${ROOT_DIR}/backend/build/test_" >/dev/null 2>&1; then
            break
        fi
        sleep 0.1
    done
fi

rm -f "${RUNTIME_DIR}"/*.pid 2>/dev/null || true
echo "[stop_cluster] 全部测试服务已停止。"
