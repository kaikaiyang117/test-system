#!/usr/bin/env bash
set -euo pipefail
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY ALL_PROXY all_proxy
export NO_PROXY="127.0.0.1,localhost,172.28.0.0/16"
export no_proxy="127.0.0.1,localhost,172.28.0.0/16"

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/backend/build"
RUNTIME_DIR="${ROOT_DIR}/runtime"
PROFILES_JSON="${ROOT_DIR}/configs/profiles.json"
CENTER_JSON="${ROOT_DIR}/configs/center.json"
mkdir -p "${RUNTIME_DIR}"

REQUESTED_PROFILE=""
FORCE_RESTART_CENTER=0
CENTER_ONLY=0
while [ $# -gt 0 ]; do
    case "$1" in
        --profile|-p)
            if [ $# -lt 2 ]; then
                echo "[start_cluster] 错误: --profile 需要传入配置档 ID" >&2
                exit 2
            fi
            REQUESTED_PROFILE="$2"
            shift 2
            ;;
        --profile=*)
            REQUESTED_PROFILE="${1#--profile=}"
            shift
            ;;
        --restart-center)
            FORCE_RESTART_CENTER=1
            shift
            ;;
        --center-only)
            CENTER_ONLY=1
            shift
            ;;
        *)
            echo "[start_cluster] 未知参数: $1" >&2
            exit 2
            ;;
    esac
done

exec 9>"${RUNTIME_DIR}/.cluster_lifecycle.lock"
if ! flock -w 25 9; then
    echo "[start_cluster] 无法获取集群启停锁 (${RUNTIME_DIR}/.cluster_lifecycle.lock)" >&2
    exit 1
fi

# 1. 解析目标 profile 的 id / cluster_config / nodes_dir
mapfile -t PROFILE_META < <(python3 - "${ROOT_DIR}" "${PROFILES_JSON}" "${REQUESTED_PROFILE}" <<'PY'
import json, pathlib, sys

root_dir = pathlib.Path(sys.argv[1]).resolve()
profiles_path = pathlib.Path(sys.argv[2])
req_id = sys.argv[3].strip()

if profiles_path.is_file():
    doc = json.loads(profiles_path.read_text(encoding="utf-8"))
    profs = doc.get("profiles", [])
    target_id = req_id or doc.get("default_profile_id", "") or (profs[0].get("id", "") if profs else "")
    matched = None
    for item in profs:
        if item.get("id") == target_id:
            matched = item
            break
    if matched is None:
        sys.stderr.write(f"[start_cluster] 未在 {profiles_path} 中找到配置档: {target_id}\n")
        sys.exit(2)
    cc_rel = matched.get("cluster_config", "configs/cluster_nodes.json")
    nd_rel = matched.get("nodes_dir", "configs/nodes")
    cc_abs = (root_dir / cc_rel).resolve() if not pathlib.Path(cc_rel).is_absolute() else pathlib.Path(cc_rel)
    nd_abs = (root_dir / nd_rel).resolve() if not pathlib.Path(nd_rel).is_absolute() else pathlib.Path(nd_rel)
    print(target_id)
    print(str(cc_abs))
    print(str(nd_abs))
    print(matched.get("name", target_id))
else:
    target_id = req_id or "default-cluster"
    print(target_id)
    print(str(root_dir / "configs" / "cluster_nodes.json"))
    print(str(root_dir / "configs" / "nodes"))
    print(target_id)
PY
)

PROFILE_ID="${PROFILE_META[0]}"
CLUSTER_CFG_ABS="${PROFILE_META[1]}"
NODES_DIR_ABS="${PROFILE_META[2]}"
PROFILE_NAME="${PROFILE_META[3]}"

if [ "${CENTER_ONLY}" -eq 1 ]; then
    if [ "${FORCE_RESTART_CENTER}" -eq 0 ] && pgrep -f "${ROOT_DIR}/backend/build/test_center" >/dev/null 2>&1; then
        echo "[start_cluster] 中心控制节点 test_center 已在运行 (--center-only 模式，不自动启动受控节点)。"
        exit 0
    fi
    pkill -TERM -f "${ROOT_DIR}/backend/build/test_center" 2>/dev/null || true
    for _ in $(seq 1 30); do
        if ! pgrep -f "${ROOT_DIR}/backend/build/test_center" >/dev/null 2>&1; then
            break
        fi
        sleep 0.15
    done
    rm -f "${RUNTIME_DIR}/test_center.log"
    echo "[start_cluster] 启动中心控制节点 test_center (--center-only，待启动界面选择集群后再拉起节点)..."
    nohup "${BUILD_DIR}/test_center" --config "${CENTER_JSON}" --profile "${PROFILE_ID}" 9>&- >> "${RUNTIME_DIR}/test_center.log" 2>&1 &
    CENTER_PID=$!
    echo "${CENTER_PID}" > "${RUNTIME_DIR}/test_center.pid"
    python3 - "${CENTER_JSON}" "${CENTER_PID}" <<'PY'
import json, os, sys, time, urllib.request
cfg = json.load(open(sys.argv[1], encoding="utf-8"))
pid = int(sys.argv[2])
http_port = int(cfg.get("http_port", 10088))
url = f"http://127.0.0.1:{http_port}/api/health"
deadline = time.monotonic() + 8.0
while time.monotonic() < deadline:
    try:
        os.kill(pid, 0)
    except OSError:
        sys.stderr.write("[start_cluster] test_center 启动后提前退出，请检查 runtime/test_center.log\n")
        sys.exit(1)
    try:
        with urllib.request.urlopen(url, timeout=1.0) as r:
            if r.status == 200:
                sys.exit(0)
    except Exception:
        pass
    time.sleep(0.15)
sys.stderr.write("[start_cluster] 等待 test_center HTTP 就绪超时\n")
sys.exit(1)
PY
    echo "[start_cluster] 中心控制节点已就绪 (HTTP=10088)，请在客户端启动页选择或新建集群配置。"
    exit 0
fi

# 2. 先清理旧的 test_node 进程与上一套 profile 遗留的本地模拟 worker 进程（严禁触碰任何 Docker 容器）
pkill -TERM -f "${ROOT_DIR}/backend/build/test_node" 2>/dev/null || true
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

for _ in $(seq 1 35); do
    if ! pgrep -f "${ROOT_DIR}/backend/build/test_node" >/dev/null 2>&1 && \
       ! pgrep -f "${ROOT_DIR}/scripts/mock_air_ground_worker.py" >/dev/null 2>&1; then
        break
    fi
    sleep 0.12
done
if pgrep -f "${ROOT_DIR}/backend/build/test_node" >/dev/null 2>&1; then
    pkill -KILL -f "${ROOT_DIR}/backend/build/test_node" 2>/dev/null || true
fi
if pgrep -f "${ROOT_DIR}/scripts/mock_air_ground_worker.py" >/dev/null 2>&1; then
    pkill -KILL -f "${ROOT_DIR}/scripts/mock_air_ground_worker.py" 2>/dev/null || true
fi
rm -f "${RUNTIME_DIR}"/test_node_*.pid "${RUNTIME_DIR}"/test_node_*.log "${RUNTIME_DIR}"/mock_worker_*.pid 2>/dev/null || true

# 3. 若 test_center 已在线且支持 /api/profiles/activate（且二进制未更新），在线切换激活该 profile；否则启动新的 test_center --profile <id>
CENTER_ACTIVATED_ONLINE=0
if [ "${FORCE_RESTART_CENTER}" -eq 0 ] && pgrep -f "${ROOT_DIR}/backend/build/test_center" >/dev/null 2>&1; then
    if python3 - "${CENTER_JSON}" "${PROFILE_ID}" "${BUILD_DIR}/test_center" <<'PY'
import json, os, sys, time, urllib.request

cfg = json.load(open(sys.argv[1], encoding="utf-8"))
profile_id = sys.argv[2]
bin_path = os.path.realpath(sys.argv[3])
http_port = int(cfg.get("http_port", 10088))
base = f"http://127.0.0.1:{http_port}"

# Verify running test_center is not a deleted/stale binary from an older compile
for entry in os.listdir("/proc"):
    if not entry.isdigit():
        continue
    try:
        cmdline = open(f"/proc/{entry}/cmdline", "rb").read().decode("utf-8", "ignore").replace("\0", " ")
        if "backend/build/test_center" in cmdline:
            exe_link = os.readlink(f"/proc/{entry}/exe")
            if "(deleted)" in exe_link:
                sys.exit(1)
    except OSError:
        continue

try:
    with urllib.request.urlopen(base + "/api/health", timeout=1.5) as r:
        h = json.loads(r.read().decode("utf-8"))
    if not h.get("ok"):
        sys.exit(1)
    if h.get("running_test"):
        req_cancel = urllib.request.Request(base + "/api/runs/cancel", data=b"{}", headers={"Content-Type": "application/json"}, method="POST")
        urllib.request.urlopen(req_cancel, timeout=2.0).read()
        for _ in range(25):
            time.sleep(0.15)
            with urllib.request.urlopen(base + "/api/health", timeout=1.5) as r2:
                if not json.loads(r2.read().decode("utf-8")).get("running_test"):
                    break
    payload = json.dumps({"profile_id": profile_id}).encode("utf-8")
    req = urllib.request.Request(base + "/api/profiles/activate", data=payload, headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(req, timeout=4.0) as resp:
        res = json.loads(resp.read().decode("utf-8"))
        if resp.status == 200 and res.get("ok"):
            sys.exit(0)
except Exception:
    sys.exit(1)
sys.exit(1)
PY
    then
        CENTER_ACTIVATED_ONLINE=1
        echo "[start_cluster] 已通知运行中的 test_center 在线切换激活配置档: ${PROFILE_ID} (${PROFILE_NAME})"
    fi
fi

if [ "${CENTER_ACTIVATED_ONLINE}" -ne 1 ]; then
    pkill -TERM -f "${ROOT_DIR}/backend/build/test_center" 2>/dev/null || true
    for _ in $(seq 1 30); do
        if ! pgrep -f "${ROOT_DIR}/backend/build/test_center" >/dev/null 2>&1; then
            break
        fi
        sleep 0.15
    done
    if pgrep -f "${ROOT_DIR}/backend/build/test_center" >/dev/null 2>&1; then
        pkill -KILL -f "${ROOT_DIR}/backend/build/test_center" 2>/dev/null || true
    fi

    python3 - "${CENTER_JSON}" <<'PY'
import json, sys, time
cfg = json.load(open(sys.argv[1], encoding="utf-8"))
ports = {int(cfg.get("tcp_mgmt_port", 10087)), int(cfg.get("http_port", 10088)), int(cfg.get("ws_port", 10089))}
def listening_ports():
    out = set()
    for pfile in ("/proc/net/tcp", "/proc/net/tcp6"):
        try:
            with open(pfile, encoding="utf-8") as f:
                next(f)
                for line in f:
                    cols = line.split()
                    if len(cols) >= 4 and cols[3] == "0A":
                        port = int(cols[1].split(":")[1], 16)
                        out.add(port)
        except OSError:
            pass
    return out
deadline = time.monotonic() + 8.0
while time.monotonic() < deadline:
    if not (ports & listening_ports()):
        sys.exit(0)
    time.sleep(0.15)
sys.stderr.write(f"[start_cluster] 警告: 端口 {sorted(ports & listening_ports())} 仍处于 LISTEN 状态...\n")
PY

    rm -f "${RUNTIME_DIR}/test_center.log"
    echo "[start_cluster] 启动中心控制节点 test_center (--profile ${PROFILE_ID})..."
    nohup "${BUILD_DIR}/test_center" --config "${CENTER_JSON}" --profile "${PROFILE_ID}" 9>&- >> "${RUNTIME_DIR}/test_center.log" 2>&1 &
    CENTER_PID=$!
    echo "${CENTER_PID}" > "${RUNTIME_DIR}/test_center.pid"

    python3 - "${CENTER_JSON}" "${CENTER_PID}" <<'PY'
import json, os, sys, time, urllib.request
cfg = json.load(open(sys.argv[1], encoding="utf-8"))
pid = int(sys.argv[2])
http_port = int(cfg.get("http_port", 10088))
url = f"http://127.0.0.1:{http_port}/api/health"
deadline = time.monotonic() + 8.0
while time.monotonic() < deadline:
    try:
        os.kill(pid, 0)
    except OSError:
        sys.stderr.write("[start_cluster] test_center 启动后提前退出，请检查 runtime/test_center.log\n")
        sys.exit(1)
    try:
        with urllib.request.urlopen(url, timeout=1.0) as r:
            if r.status == 200:
                sys.exit(0)
    except Exception:
        pass
    time.sleep(0.15)
sys.stderr.write("[start_cluster] 等待 test_center HTTP 就绪超时\n")
sys.exit(1)
PY
fi

# 4. 读取当前 profile 下的全部节点 slug，若节点为 process 模式且配置了 start_cmd 且尚未运行则先行拉起
mapfile -t SLUGS < <(python3 - "${CLUSTER_CFG_ABS}" <<'PY'
import json, sys
cfg = json.load(open(sys.argv[1], encoding="utf-8"))
for n in cfg.get("nodes", []):
    s = n.get("slug", "").strip()
    if s:
        print(s)
PY
)

python3 - "${ROOT_DIR}" "${NODES_DIR_ABS}" "${RUNTIME_DIR}" "${SLUGS[@]}" <<'PY'
import json, os, pathlib, subprocess, sys, time

root_dir = pathlib.Path(sys.argv[1])
nodes_dir = pathlib.Path(sys.argv[2])
runtime_dir = pathlib.Path(sys.argv[3])
slugs = sys.argv[4:]

def proc_running(pid_file: str, match_str: str) -> bool:
    if pid_file and os.path.isfile(pid_file):
        try:
            pid = int(open(pid_file, encoding="utf-8").read().strip())
            if pid > 1 and os.path.exists(f"/proc/{pid}"):
                cmd = open(f"/proc/{pid}/cmdline", "rb").read().decode("utf-8", "ignore").replace("\0", " ")
                if not match_str or match_str in cmd:
                    return True
        except Exception:
            pass
    if match_str:
        for entry in os.listdir("/proc"):
            if not entry.isdigit():
                continue
            try:
                cmd = open(f"/proc/{entry}/cmdline", "rb").read().decode("utf-8", "ignore").replace("\0", " ")
                if "test_node" in cmd or "test_center" in cmd:
                    continue
                if match_str in cmd:
                    return True
            except Exception:
                continue
    return False

launched = []
for slug in slugs:
    nf = nodes_dir / f"{slug}.json"
    if not nf.is_file():
        continue
    ncfg = json.loads(nf.read_text(encoding="utf-8"))
    rt = ncfg.get("runtime") if isinstance(ncfg.get("runtime"), dict) else {}
    if rt.get("mode") != "process":
        continue
    start_cmd = (rt.get("start_cmd") or "").strip()
    if not start_cmd:
        continue
    pid_file = (rt.get("pid_file") or "").strip()
    match_str = (rt.get("process_match") or "").strip()
    if proc_running(pid_file, match_str):
        continue
    workdir = (rt.get("workdir") or str(root_dir)).strip() or str(root_dir)
    log_path = runtime_dir / f"mock_worker_{slug}.log"
    log_f = open(log_path, "w", encoding="utf-8")
    proc = subprocess.Popen(
        ["bash", "-c", f"exec {start_cmd}"],
        cwd=workdir,
        stdout=log_f,
        stderr=subprocess.STDOUT,
        start_new_session=True,
        close_fds=True,
    )
    (runtime_dir / f"mock_worker_{slug}.pid").write_text(f"{proc.pid}\n", encoding="utf-8")
    launched.append((slug, pid_file, match_str))
    print(f"[start_cluster] 已拉起本地原生业务进程 ({slug}, PID={proc.pid})")

if launched:
    deadline = time.monotonic() + 4.0
    while time.monotonic() < deadline:
        if all(proc_running(pf, ms) for _, pf, ms in launched):
            break
        time.sleep(0.1)
PY

# 5. 逐一启动当前 profile 的受控节点服务 test_node
for slug in "${SLUGS[@]}"; do
    NODE_CFG="${NODES_DIR_ABS}/${slug}.json"
    if [ ! -f "${NODE_CFG}" ]; then
        echo "[start_cluster] 警告: 未找到节点配置文件 ${NODE_CFG}，跳过" >&2
        continue
    fi
    echo "[start_cluster] 启动节点测试执行服务 test_node (${slug})..."
    nohup "${BUILD_DIR}/test_node" --config "${NODE_CFG}" 9>&- >> "${RUNTIME_DIR}/test_node_${slug}.log" 2>&1 &
    echo $! > "${RUNTIME_DIR}/test_node_${slug}.pid"
done

# 等待全部节点完成 TCP 10087 注册上线
python3 - "${CENTER_JSON}" "${#SLUGS[@]}" <<'PY'
import json, sys, time, urllib.request
cfg = json.load(open(sys.argv[1], encoding="utf-8"))
expected = int(sys.argv[2])
if expected <= 0:
    sys.exit(0)
http_port = int(cfg.get("http_port", 10088))
url = f"http://127.0.0.1:{http_port}/api/status"
deadline = time.monotonic() + 6.0
while time.monotonic() < deadline:
    try:
        with urllib.request.urlopen(url, timeout=1.5) as r:
            st = json.loads(r.read().decode("utf-8"))
            if int(st.get("online_count", 0)) >= expected:
                sys.exit(0)
    except Exception:
        pass
    time.sleep(0.15)
PY

flock -u 9 || true
exec 9>&-
echo "[start_cluster] 配置档 [${PROFILE_ID}] 全部进程已启动 (1 个中心节点 + ${#SLUGS[@]} 个受控节点)。"
