#!/usr/bin/env bash
# ==============================================================================
# 面向无人群分布式软件簇的测试系统 — 根目录一键启动脚本 (start.sh)
#
# 功能概述：
#   1. 自动加载 NVM (Node.js v22) 与本机 X11 桌面显示环境 (DISPLAY / XAUTHORITY)
#   2. 自动检查（按需编译）C++17 后端二进制与扩展动态库 (backend/build/)
#   3. 自动检查（按需唤醒已停止的）被测七节点 CRMS / Redis Docker 容器集群
#   4. 一键启动中心控制节点 (test_center) 与受控节点执行服务集群 (test_node)
#   5. 一键拉起测试控制桌面客户端 (Electron + Vue 3) 与三维战场仿真联动视窗
#
# 常用命令：
#   ./start.sh                 # 一键启动全部后端服务 + 测试控制桌面端 + 三维仿真视窗
#   ./start.sh --restart       # 强制重启后端集群与前端桌面窗口
#   ./start.sh --build         # 重新编译 C++ 后端后再启动全套系统
#   ./start.sh --web           # 以浏览器 Web 模式 (http://127.0.0.1:5173) 启动前端
#   ./start.sh --backend-only  # 仅启动后端 test_center + test_node 测试集群
#   ./start.sh --no-sim-gui    # 启动时不预先弹出三维战场仿真视窗（运行仿真测试时仍可自动唤起）
#   ./start.sh --profile <id>  # 指定启动的被测集群配置档 (如 generic-air-ground-4node)
#   ./start.sh --status        # 查看当前各服务、端口、容器与桌面窗口运行状态
#   ./start.sh --stop          # 一键停止前端桌面窗口、三维仿真视窗与全部后台测试服务
# ==============================================================================
set -euo pipefail
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY ALL_PROXY all_proxy
export NO_PROXY="127.0.0.1,localhost,172.28.0.0/16"
export no_proxy="127.0.0.1,localhost,172.28.0.0/16"

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BACKEND_DIR="${ROOT_DIR}/backend"
BUILD_DIR="${BACKEND_DIR}/build"
FRONTEND_DIR="${ROOT_DIR}/frontend"
RUNTIME_DIR="${ROOT_DIR}/runtime"
CENTER_JSON="${ROOT_DIR}/configs/center.json"
SIM_NODE_JSON="${ROOT_DIR}/configs/nodes/simulator.json"

mkdir -p "${RUNTIME_DIR}"

ACTION="start"
FORCE_BUILD=0
FORCE_RESTART=0
UI_MODE="electron"       # electron | web | none
OPEN_SIM_GUI=1
REQUESTED_PROFILE=""

print_help() {
    cat <<'EOF'
用法: ./start.sh [选项]

核心操作:
  (无参数)              一键启动后端测试集群 + 测试控制客户端窗口 + 三维战场仿真视窗
  --status, status      查看中心节点、受控节点、前端客户端与被测容器在线状态
  --stop, stop          一键停止桌面客户端、三维仿真视窗及全部后台测试服务进程

启动选项:
  --restart             强制重启后端测试集群与已打开的桌面客户端窗口
  --build               启动前执行 CMake 增量编译 C++ 后端与扩展插件 (.so)
  --profile <id>        指定激活的被测集群配置档 ID (默认读取 configs/profiles.json)
  --web                 使用浏览器 Web 开发服务器模式 (http://127.0.0.1:5173) 代替 Electron 窗口
  --backend-only        仅启动后端 test_center + test_node 服务集群，不启动前端界面
  --no-sim-gui          启动时不主动打开外部三维战场仿真桌面视窗
  -h, --help            显示本帮助说明
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        start|--start)
            ACTION="start"
            shift
            ;;
        stop|--stop)
            ACTION="stop"
            shift
            ;;
        status|--status)
            ACTION="status"
            shift
            ;;
        --build|-b)
            FORCE_BUILD=1
            shift
            ;;
        --restart|-r)
            FORCE_RESTART=1
            shift
            ;;
        --web)
            UI_MODE="web"
            shift
            ;;
        --backend-only)
            UI_MODE="none"
            OPEN_SIM_GUI=0
            shift
            ;;
        --no-sim-gui)
            OPEN_SIM_GUI=0
            shift
            ;;
        --profile|-p)
            if [ $# -lt 2 ]; then
                echo "[start.sh] 错误: --profile 需要传入配置档 ID" >&2
                exit 2
            fi
            REQUESTED_PROFILE="$2"
            shift 2
            ;;
        --profile=*)
            REQUESTED_PROFILE="${1#--profile=}"
            shift
            ;;
        -h|--help|help)
            print_help
            exit 0
            ;;
        *)
            echo "[start.sh] 未知参数: $1 (执行 ./start.sh --help 查看支持的选项)" >&2
            exit 2
            ;;
    esac
done

# ------------------------------------------------------------------------------
# 环境准备：加载 NVM (Node.js v22) 与本机 X11 显示环境变量
# ------------------------------------------------------------------------------
load_node_env() {
    export NVM_DIR="${NVM_DIR:-$HOME/.nvm}"
    if [ -s "${NVM_DIR}/nvm.sh" ]; then
        # shellcheck disable=SC1090
        . "${NVM_DIR}/nvm.sh"
    fi
    unset ELECTRON_RUN_AS_NODE
}

detect_x11_env() {
    if [ -z "${DISPLAY:-}" ] && [ -e "/tmp/.X11-unix/X0" ]; then
        export DISPLAY=":0"
    fi
    if [ -n "${DISPLAY:-}" ] && [ -z "${XAUTHORITY:-}" ]; then
        local detected_xa=""
        detected_xa="$(ps e -u "$(id -u)" 2>/dev/null | grep -o 'XAUTHORITY=[^ ]*' | head -n 1 | cut -d= -f2- || true)"
        if [ -n "${detected_xa}" ] && [ -r "${detected_xa}" ]; then
            export XAUTHORITY="${detected_xa}"
        elif [ -r "/run/user/$(id -u)/gdm/Xauthority" ]; then
            export XAUTHORITY="/run/user/$(id -u)/gdm/Xauthority"
        elif [ -r "$HOME/.Xauthority" ]; then
            export XAUTHORITY="$HOME/.Xauthority"
        fi
    fi
}

resolve_sim_desktop_dir() {
    python3 - "${SIM_NODE_JSON}" <<'PY'
import json, os, pathlib, sys
p = pathlib.Path(sys.argv[1])
sim_root = str(pathlib.Path(sys.argv[1]).resolve().parents[2].parent / "unmanned-cluster-simulator")
if p.is_file():
    try:
        doc = json.loads(p.read_text(encoding="utf-8"))
        if doc.get("simulator_root"):
            raw_sr = str(doc["simulator_root"])
            default_sut = str(pathlib.Path(sys.argv[1]).resolve().parents[2].parent / "unmanned-cluster-simulator")
            sim_root = raw_sr.replace("${SUT_ROOT}", os.environ.get("THESIS_SUT_ROOT", default_sut))
    except Exception:
        pass
desktop = pathlib.Path(sim_root) / "desktop"
print(str(desktop))
PY
}

resolve_effective_profile() {
    python3 - "${ROOT_DIR}/configs/profiles.json" "${REQUESTED_PROFILE}" <<'PY'
import json, pathlib, sys
p = pathlib.Path(sys.argv[1])
req = sys.argv[2].strip()
if req:
    print(req)
elif p.is_file():
    try:
        doc = json.loads(p.read_text(encoding="utf-8"))
        print(doc.get("default_profile_id", "maritime-crms-8node"))
    except Exception:
        print("maritime-crms-8node")
else:
    print("maritime-crms-8node")
PY
}

resolve_http_port() {
    python3 - "${CENTER_JSON}" <<'PY'
import json, pathlib, sys
p = pathlib.Path(sys.argv[1])
port = 10088
if p.is_file():
    try:
        port = int(json.loads(p.read_text(encoding="utf-8")).get("http_port", 10088))
    except Exception:
        pass
print(port)
PY
}

# 精确通过 /proc/<pid>/exe 检查或终止前端 / 三维仿真 GUI 进程（绝不误伤当前 Shell 与其他应用）
is_test_client_electron_alive() {
    python3 - "${FRONTEND_DIR}" <<'PY'
import os, pathlib, sys
fe_dir = sys.argv[1]
for p in pathlib.Path("/proc").iterdir():
    if not p.name.isdigit():
        continue
    try:
        exe = os.path.basename(os.readlink(p / "exe"))
        if exe != "electron":
            continue
        cmd = (p / "cmdline").read_bytes().replace(b"\x00", b" ").decode("utf-8", "replace")
        if "--type=" not in cmd and (fe_dir in cmd or "dist-electron/main.js" in cmd):
            sys.exit(0)
    except Exception:
        continue
sys.exit(1)
PY
}

is_sim_3d_electron_alive() {
    local sim_desktop_dir="$1"
    python3 - "${sim_desktop_dir}" <<'PY'
import os, pathlib, sys
dd = sys.argv[1]
for p in pathlib.Path("/proc").iterdir():
    if not p.name.isdigit():
        continue
    try:
        exe = os.path.basename(os.readlink(p / "exe"))
        if exe not in ("electron", "node"):
            continue
        cmd = (p / "cmdline").read_bytes().replace(b"\x00", b" ").decode("utf-8", "replace")
        if "smoke-test" in cmd:
            continue
        if exe == "electron" and "--type=" not in cmd and dd in cmd:
            sys.exit(0)
        if exe == "node" and "scripts/launch-electron.cjs" in cmd:
            sys.exit(0)
    except Exception:
        continue
sys.exit(1)
PY
}

stop_gui_processes() {
    local stop_sim_gui="${1:-1}"
    local sim_desktop_dir
    sim_desktop_dir="$(resolve_sim_desktop_dir)"
    python3 - "${FRONTEND_DIR}" "${sim_desktop_dir}" "${stop_sim_gui}" <<'PY'
import os, pathlib, signal, sys, time

fe_dir = sys.argv[1]
sim_dir = sys.argv[2]
stop_sim = sys.argv[3] == "1"
my_pid, my_ppid = os.getpid(), os.getppid()

targets = []
for p in pathlib.Path("/proc").iterdir():
    if not p.name.isdigit():
        continue
    pid = int(p.name)
    if pid in (1, my_pid, my_ppid):
        continue
    try:
        exe = os.path.basename(os.readlink(p / "exe"))
        if exe not in ("node", "electron"):
            continue
        cmd = (p / "cmdline").read_bytes().replace(b"\x00", b" ").decode("utf-8", "replace")
        match_fe = (
            fe_dir in cmd
            or "vite --config vite.config.ts" in cmd
            or "vite --config vite.web.config.ts" in cmd
            or "dist-electron/main.js" in cmd
        )
        match_sim = stop_sim and (
            sim_dir in cmd or "scripts/launch-electron.cjs" in cmd
        )
        if match_fe or match_sim:
            targets.append(pid)
    except Exception:
        continue

for pid in targets:
    try:
        os.kill(pid, signal.SIGTERM)
    except OSError:
        pass

if targets:
    time.sleep(0.6)
PY
    rm -f "${RUNTIME_DIR}/electron_dev.pid" "${RUNTIME_DIR}/web_dev.pid" "${RUNTIME_DIR}/sim_desktop_3d.pid" 2>/dev/null || true
}

print_status() {
    local http_port sim_desktop_dir
    http_port="$(resolve_http_port)"
    sim_desktop_dir="$(resolve_sim_desktop_dir)"

    echo "================================================================"
    echo " 无人群分布式软件业务测试系统 — 运行状态总览"
    echo "================================================================"

    python3 - "${http_port}" <<'PY'
import json, sys, urllib.request
port = sys.argv[1]
base = f"http://127.0.0.1:{port}"
try:
    st = json.loads(urllib.request.urlopen(base + "/api/status", timeout=2.0).read().decode("utf-8"))
    cl = json.loads(urllib.request.urlopen(base + "/api/cluster", timeout=2.0).read().decode("utf-8"))
    desc = cl.get("config", {}).get("description", "")
    online = st.get("online_count", 0)
    total = st.get("total_count", 0)
    act = st.get("active_run", {})
    run_str = f"运行中 ({act.get('run_id')} · {act.get('case_name', '')})" if act.get("running") else "空闲就绪"
    print(f" [后端中心] test_center    : 在线 (HTTP 127.0.0.1:{port}) | 当前会话: {run_str}")
    print(f" [受控集群] test_node      : {online} / {total} 节点在线" + (f" ({desc})" if desc else ""))
except Exception:
    print(f" [后端中心] test_center    : 未运行 (HTTP 127.0.0.1:{port} 未监听)")
PY

    if curl -sf "http://127.0.0.1:5173/" >/dev/null 2>&1; then
        if is_test_client_electron_alive; then
            echo " [测试前端] 控制客户端     : 运行中 (Electron 桌面窗口 + http://127.0.0.1:5173)"
        else
            echo " [测试前端] 控制客户端     : 运行中 (Web 浏览器模式 http://127.0.0.1:5173)"
        fi
    else
        echo " [测试前端] 控制客户端     : 未运行"
    fi

    if is_sim_3d_electron_alive "${sim_desktop_dir}"; then
        if ss -tn 2>/dev/null | grep -q ":10090"; then
            echo " [三维视窗] 战场仿真桌面端 : 运行中 (已建立 127.0.0.1:10090 实时快照镜像连接)"
        else
            echo " [三维视窗] 战场仿真桌面端 : 运行中 (待机监听中)"
        fi
    else
        echo " [三维视窗] 战场仿真桌面端 : 未打开 (启动闭环仿真测试时将自动弹出)"
    fi

    if command -v docker >/dev/null 2>&1; then
        local crms_cnt redis_cnt
        crms_cnt="$(docker ps --format '{{.Names}}' 2>/dev/null | grep -c '^crms-' || true)"
        redis_cnt="$(docker ps --format '{{.Names}}' 2>/dev/null | grep -c '^redis-' || true)"
        echo " [被测容器] Docker 集群    : CRMS 业务容器 ${crms_cnt} 个运行中 | Redis 容器 ${redis_cnt} 个运行中"
    fi
    echo "================================================================"
}

# ------------------------------------------------------------------------------
# 分支 1: --stop / --status
# ------------------------------------------------------------------------------
if [ "${ACTION}" = "stop" ]; then
    echo "[1/2] 正在关闭测试控制客户端窗口与三维仿真桌面视窗..."
    stop_gui_processes 1
    echo "[2/2] 正在停止后端 test_center 与受控节点 test_node 集群..."
    "${ROOT_DIR}/scripts/stop_cluster.sh"
    exit 0
fi

if [ "${ACTION}" = "status" ]; then
    print_status
    exit 0
fi

# ------------------------------------------------------------------------------
# 分支 2: 一键全套启动 (ACTION == start)
# ------------------------------------------------------------------------------
load_node_env
detect_x11_env

EFFECTIVE_PROFILE="$(resolve_effective_profile)"
HTTP_PORT="$(resolve_http_port)"
SIM_DESKTOP_DIR="$(resolve_sim_desktop_dir)"

echo "================================================================"
echo " 正在一键启动：面向无人群分布式软件簇的测试系统"
echo " 项目目录 : ${ROOT_DIR}"
echo " 激活配置 : ${EFFECTIVE_PROFILE}"
echo "================================================================"

# Step 1: 检查或编译 C++17 后端二进制与扩展动态库
NEED_BUILD="${FORCE_BUILD}"
if [ ! -x "${BUILD_DIR}/test_center" ] || \
   [ ! -x "${BUILD_DIR}/test_node" ] || \
   [ ! -f "${BUILD_DIR}/libcrms_protocol_ext.so" ] || \
   [ ! -f "${BUILD_DIR}/libsim_replay_ext.so" ]; then
    NEED_BUILD=1
fi

if [ "${NEED_BUILD}" -eq 1 ]; then
    echo "[1/4] 正在编译 C++17 后端与协议扩展动态库 (${BUILD_DIR})..."
    mkdir -p "${BUILD_DIR}"
    cmake -S "${BACKEND_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release
    cmake --build "${BUILD_DIR}" -j"$(nproc)"
else
    echo "[1/4] 后端二进制与扩展动态库已就绪 (如需重编译可加 --build)。"
fi

# Step 2: 若为默认海战 8 节点配置档，检查并唤醒已停止的 CRMS / Redis 容器
if [ "${EFFECTIVE_PROFILE}" = "maritime-crms-8node" ] && command -v docker >/dev/null 2>&1; then
    STOPPED_CONTAINERS="$(docker ps -a --filter 'status=exited' --format '{{.Names}}' 2>/dev/null | grep -E '^(crms|redis)-' || true)"
    if [ -n "${STOPPED_CONTAINERS}" ]; then
        echo "[2/4] 检测到已停止的被测 CRMS/Redis 容器，正在唤醒..."
        # shellcheck disable=SC2086
        docker start ${STOPPED_CONTAINERS} >/dev/null
    fi
    CRMS_RUNNING="$(docker ps --format '{{.Names}}' 2>/dev/null | grep -c '^crms-' || true)"
    REDIS_RUNNING="$(docker ps --format '{{.Names}}' 2>/dev/null | grep -c '^redis-' || true)"
    echo "[2/4] 被测容器环境检查完成 (CRMS=${CRMS_RUNNING}/7, Redis=${REDIS_RUNNING}/7)。"
else
    echo "[2/4] 当前配置档 (${EFFECTIVE_PROFILE}) 跳过海战容器预检。"
fi

# Step 3: 启动后端 1+N 测试控制集群
echo "[3/4] 正在启动中心控制节点与受控节点执行服务集群..."
CLUSTER_ARGS=(--profile "${EFFECTIVE_PROFILE}")
if [ "${FORCE_RESTART}" -eq 1 ]; then
    CLUSTER_ARGS+=(--restart-center)
fi
"${ROOT_DIR}/scripts/start_cluster.sh" "${CLUSTER_ARGS[@]}"

# 等待节点注册收敛
python3 - "${HTTP_PORT}" <<'PY'
import json, sys, time, urllib.request
base = f"http://127.0.0.1:{sys.argv[1]}"
for _ in range(35):
    try:
        st = json.loads(urllib.request.urlopen(base + "/api/status", timeout=2.0).read().decode("utf-8"))
        total = int(st.get("total_count", 0))
        online = int(st.get("online_count", 0))
        if total > 0 and online >= total:
            print(f"      后端集群已全部在线 ({online}/{total} 受控节点已注册)。")
            sys.exit(0)
    except Exception:
        pass
    time.sleep(0.3)
print("      提示: 部分受控节点仍在注册中，请通过 ./start.sh --status 查看。")
PY

# Step 4: 启动前端测试控制客户端与（可选）三维战场仿真视窗
if [ "${UI_MODE}" = "none" ]; then
    echo "[4/4] 已按 --backend-only 模式跳过前端界面启动。"
    print_status
    exit 0
fi

if ! command -v npm >/dev/null 2>&1; then
    echo "[start.sh] 错误: 未检测到 npm / Node.js 环境，请确认 ~/.nvm 已安装 Node.js v22。" >&2
    exit 1
fi

if [ ! -d "${FRONTEND_DIR}/node_modules" ]; then
    echo "[4/4] 首次运行，正在安装前端依赖 (npm install)..."
    npm --prefix "${FRONTEND_DIR}" install
fi

# 若处于无 X11 图形显示环境且用户未指定 --web，自动降级为 Web 模式
if [ "${UI_MODE}" = "electron" ] && [ -z "${DISPLAY:-}" ] && [ -z "${WAYLAND_DISPLAY:-}" ]; then
    echo "      未检测到图形桌面 DISPLAY，自动切换为 Web 浏览器模式 (--web)。"
    UI_MODE="web"
    OPEN_SIM_GUI=0
fi

if [ "${UI_MODE}" = "electron" ]; then
    if [ "${FORCE_RESTART}" -eq 0 ] && is_test_client_electron_alive && curl -sf "http://127.0.0.1:5173/" >/dev/null 2>&1; then
        echo "[4/4] 测试控制桌面客户端已在运行，直接复用现有窗口 (加 --restart 可强制重开)。"
    else
        echo "[4/4] 正在启动测试控制桌面客户端 (Electron + Vite)..."
        stop_gui_processes 0
        rm -f "${RUNTIME_DIR}/electron_dev.log"
        (
            cd "${FRONTEND_DIR}"
            setsid nohup npm run electron:dev </dev/null >> "${RUNTIME_DIR}/electron_dev.log" 2>&1 &
            echo $! > "${RUNTIME_DIR}/electron_dev.pid"
        )
        for _ in $(seq 1 40); do
            if curl -sf "http://127.0.0.1:5173/" >/dev/null 2>&1 && is_test_client_electron_alive; then
                break
            fi
            sleep 0.4
        done
    fi

    # 联动打开外部三维战场仿真桌面视窗（仅针对默认海战联合仿真配置档）
    if [ "${OPEN_SIM_GUI}" -eq 1 ] && [ "${EFFECTIVE_PROFILE}" = "maritime-crms-8node" ] && \
       [ -f "${SIM_DESKTOP_DIR}/scripts/launch-electron.cjs" ]; then
        if [ "${FORCE_RESTART}" -eq 1 ] && is_sim_3d_electron_alive "${SIM_DESKTOP_DIR}"; then
            python3 - "${SIM_DESKTOP_DIR}" <<'PY'
import os, pathlib, signal, sys, time
dd = sys.argv[1]
for p in pathlib.Path("/proc").iterdir():
    if not p.name.isdigit(): continue
    try:
        exe = os.path.basename(os.readlink(p / "exe"))
        if exe not in ("electron", "node"): continue
        cmd = (p / "cmdline").read_bytes().replace(b"\x00", b" ").decode("utf-8", "replace")
        if dd in cmd or "scripts/launch-electron.cjs" in cmd:
            os.kill(int(p.name), signal.SIGTERM)
    except Exception:
        pass
time.sleep(0.5)
PY
        fi

        if is_sim_3d_electron_alive "${SIM_DESKTOP_DIR}"; then
            echo "      三维战场仿真桌面视窗已在运行并保持实时镜像联动。"
        else
            echo "      正在拉起三维战场仿真桌面视窗 (联动 127.0.0.1:10090 实时态势流)..."
            rm -f "${RUNTIME_DIR}/sim_desktop_3d.log"
            (
                unset VITE_DEV_SERVER_URL
                cd "${SIM_DESKTOP_DIR}"
                setsid nohup node scripts/launch-electron.cjs </dev/null >> "${RUNTIME_DIR}/sim_desktop_3d.log" 2>&1 &
                echo $! > "${RUNTIME_DIR}/sim_desktop_3d.pid"
            )
            for _ in $(seq 1 25); do
                if ss -tn 2>/dev/null | grep -q ":10090"; then
                    break
                fi
                sleep 0.3
            done
        fi
    fi
elif [ "${UI_MODE}" = "web" ]; then
    echo "[4/4] 正在启动前端 Web 服务 (http://127.0.0.1:5173)..."
    stop_gui_processes 0
    rm -f "${RUNTIME_DIR}/web_dev.log"
    (
        cd "${FRONTEND_DIR}"
        setsid nohup npm run dev -- --host 127.0.0.1 --port 5173 </dev/null >> "${RUNTIME_DIR}/web_dev.log" 2>&1 &
        echo $! > "${RUNTIME_DIR}/web_dev.pid"
    )
    for _ in $(seq 1 35); do
        if curl -sf "http://127.0.0.1:5173/" >/dev/null 2>&1; then
            break
        fi
        sleep 0.3
    done
fi

print_status
echo " 一键启动完成！测试日志位于: ${RUNTIME_DIR}/"
echo " 如需查看状态: ./start.sh --status  |  一键停止全部服务: ./start.sh --stop"
