#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FRONTEND_DIR="${ROOT_DIR}/frontend"
RUNTIME_DIR="${ROOT_DIR}/runtime"
mkdir -p "${RUNTIME_DIR}"

# 1. 加载 NVM Node.js v22 环境（若存在）
export NVM_DIR="${NVM_DIR:-$HOME/.nvm}"
if [ -s "${NVM_DIR}/nvm.sh" ]; then
    # shellcheck disable=SC1090
    . "${NVM_DIR}/nvm.sh"
fi

# 2. 清理 Electron 降级标志与代理环境变量，确保本机回环请求不走代理
unset ELECTRON_RUN_AS_NODE
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY ALL_PROXY all_proxy
export NO_PROXY="127.0.0.1,localhost"
export no_proxy="127.0.0.1,localhost"

VITE_URL="${STAGE5_URL:-http://127.0.0.1:5173/}"
CENTER_URL="${THESIS_CENTER_BASE:-http://127.0.0.1:10088}"

STARTED_VITE=0
VITE_PID=""

cleanup() {
    if [ "${STARTED_VITE}" -eq 1 ] && [ -n "${VITE_PID}" ]; then
        if kill -0 "${VITE_PID}" >/dev/null 2>&1; then
            echo "[verify_stage5_ui] 清理本次临时启动的 Vite 服务 (PID=${VITE_PID})..."
            pkill -TERM -P "${VITE_PID}" >/dev/null 2>&1 || true
            kill -TERM "${VITE_PID}" >/dev/null 2>&1 || true
            wait "${VITE_PID}" >/dev/null 2>&1 || true
        fi
    fi
}
trap cleanup EXIT INT TERM

check_center_ready() {
    python3 - "${CENTER_URL}" <<'PY' >/dev/null 2>&1
import json
import sys
import urllib.request

base = sys.argv[1].rstrip("/")
with urllib.request.urlopen(base + "/api/health", timeout=2.5) as r1:
    h = json.loads(r1.read().decode("utf-8"))
if not h.get("ok"):
    raise SystemExit(1)
with urllib.request.urlopen(base + "/api/status", timeout=2.5) as r2:
    st = json.loads(r2.read().decode("utf-8"))
if int(st.get("online_count", 0)) < 8:
    raise SystemExit(2)
PY
}

# 3. 确认 1+8 测试中心与节点集群在线（未在线时自动调用 start_cluster.sh 拉起）
if ! check_center_ready; then
    echo "[verify_stage5_ui] 检测到 ${CENTER_URL}/api/health 未在线或在线受控节点不足 8 个，自动拉起 1+8 测试服务集群..."
    "${ROOT_DIR}/scripts/start_cluster.sh"
    CENTER_OK=0
    for _ in $(seq 1 40); do
        if check_center_ready; then
            CENTER_OK=1
            break
        fi
        sleep 0.5
    done
    if [ "${CENTER_OK}" -ne 1 ]; then
        echo "[verify_stage5_ui] 错误: ${CENTER_URL} 中心控制节点或 8 个受控节点未能全部上线，请检查 ${RUNTIME_DIR}/test_center.log" >&2
        exit 1
    fi
fi
echo "[verify_stage5_ui] 中心服务 ${CENTER_URL} 与 8 个受控节点已就绪。"

check_vite_ready() {
    local url="${1:-${VITE_URL}}"
    curl -fsS --noproxy '*' --max-time 2 "${url}" >/dev/null 2>&1 || return 1
    local probe_path body
    for probe_path in "/src/stores/testPlatform.ts" "/src/components/views/ClusterTopologyView.vue" "/src/components/views/FlowScriptEditorView.vue"; do
        body="$(curl -fsS --noproxy '*' --max-time 3 "${url%/}${probe_path}" 2>/dev/null || true)"
        if [ -z "${body}" ] || grep -q 'write EPIPE\|Internal Server Error\|ErrorOverlay' <<< "${body}"; then
            return 1
        fi
    done
    return 0
}

# 4. 检测 http://127.0.0.1:5173/ 是否就绪且编译健康；若不可用或 esbuild 异常则在后台临时启动 Vite
if check_vite_ready "${VITE_URL}"; then
    echo "[verify_stage5_ui] 复用已在线的前端服务 ${VITE_URL}"
else
    VITE_PORT=5173
    if curl -fsS --noproxy '*' --max-time 1 "${VITE_URL}" >/dev/null 2>&1; then
        echo "[verify_stage5_ui] 检测到 ${VITE_URL} 已有响应但模块转译异常 (可能 esbuild 已断开)，改用独立端口 5174 启动临时 Vite..."
        VITE_PORT=5174
        VITE_URL="http://127.0.0.1:${VITE_PORT}/"
        export STAGE5_URL="${VITE_URL}"
    else
        echo "[verify_stage5_ui] 未检测到 ${VITE_URL}，在后台启动临时 Vite 服务..."
    fi
    (
        cd "${FRONTEND_DIR}"
        exec npx vite --config vite.web.config.ts --host 127.0.0.1 --port "${VITE_PORT}" --strictPort
    ) > "${RUNTIME_DIR}/stage5_vite.log" 2>&1 &
    VITE_PID=$!
    STARTED_VITE=1

    VITE_OK=0
    for _ in $(seq 1 50); do
        if check_vite_ready "${VITE_URL}"; then
            VITE_OK=1
            break
        fi
        if ! kill -0 "${VITE_PID}" >/dev/null 2>&1; then
            break
        fi
        sleep 0.4
    done

    if [ "${VITE_OK}" -ne 1 ]; then
        echo "[verify_stage5_ui] 错误: Vite 启动失败或端口 ${VITE_PORT} 等待超时，日志如下:" >&2
        cat "${RUNTIME_DIR}/stage5_vite.log" >&2 || true
        exit 1
    fi
    echo "[verify_stage5_ui] 临时 Vite 服务已就绪 (${VITE_URL}, PID=${VITE_PID})。"
fi

# 5. 自动检测本地可用 X11 DISPLAY 或回退使用 xvfb-run
USE_XVFB=0
if [ -z "${DISPLAY:-}" ]; then
    DETECTED_DISPLAY=""
    # 优先匹配当前用户拥有的 X11 套接字，其次匹配任意可用 X11 套接字
    for sock in /tmp/.X11-unix/X*; do
        [ -S "${sock}" ] || continue
        if [ -O "${sock}" ]; then
            xnum="${sock#/tmp/.X11-unix/X}"
            DETECTED_DISPLAY=":${xnum}"
            break
        fi
    done
    if [ -z "${DETECTED_DISPLAY}" ]; then
        for sock in /tmp/.X11-unix/X*; do
            [ -S "${sock}" ] || continue
            xnum="${sock#/tmp/.X11-unix/X}"
            DETECTED_DISPLAY=":${xnum}"
            break
        done
    fi

    if [ -n "${DETECTED_DISPLAY}" ]; then
        export DISPLAY="${DETECTED_DISPLAY}"
        if [ -z "${XAUTHORITY:-}" ] && [ -f "${HOME}/.Xauthority" ]; then
            export XAUTHORITY="${HOME}/.Xauthority"
        fi
        echo "[verify_stage5_ui] 自动检测到本地 X11 套接字，设置 DISPLAY=${DISPLAY}"
    elif command -v xvfb-run >/dev/null 2>&1; then
        USE_XVFB=1
        echo "[verify_stage5_ui] 未检测到本地 X11 套接字，回退使用 xvfb-run -a 虚拟显示服务器"
    else
        echo "[verify_stage5_ui] 错误: 未检测到本地 X11 DISPLAY 套接字且系统未安装 xvfb-run" >&2
        exit 1
    fi
else
    echo "[verify_stage5_ui] 使用当前环境变量 DISPLAY=${DISPLAY}"
fi

# 6. 启动 Electron 桌面窗口执行阶段五全栈 UI 自动化验收
ELECTRON_BIN="${FRONTEND_DIR}/node_modules/.bin/electron"
if [ ! -x "${ELECTRON_BIN}" ]; then
    echo "[verify_stage5_ui] 错误: 未找到可执行文件 ${ELECTRON_BIN}，请先在 frontend/ 执行 npm install" >&2
    exit 1
fi

cd "${ROOT_DIR}"
if [ "${USE_XVFB}" -eq 1 ]; then
    xvfb-run -a "${ELECTRON_BIN}" --no-sandbox --disable-dev-shm-usage scripts/verify_stage5_electron_ui.js
else
    "${ELECTRON_BIN}" --no-sandbox --disable-dev-shm-usage scripts/verify_stage5_electron_ui.js
fi
