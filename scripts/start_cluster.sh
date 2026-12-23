#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/backend/build"
RUNTIME_DIR="${ROOT_DIR}/runtime"
mkdir -p "${RUNTIME_DIR}"

exec 9>"${RUNTIME_DIR}/.cluster_lifecycle.lock"
if ! flock -w 20 9; then
    echo "[start_cluster] 无法获取集群启停锁 (${RUNTIME_DIR}/.cluster_lifecycle.lock)" >&2
    exit 1
fi

"${ROOT_DIR}/scripts/stop_cluster.sh" >/dev/null 2>&1 || true

# Ensure center TCP/HTTP/WS ports are no longer in LISTEN state before starting new test_center
python3 - "${ROOT_DIR}/configs/center.json" <<'PY'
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
                    if len(cols) >= 4 and cols[3] == "0A":  # TCP_LISTEN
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

rm -f "${RUNTIME_DIR}/test_center.log" "${RUNTIME_DIR}"/test_node_*.log

echo "[start_cluster] 启动中心控制节点 test_center..."
nohup "${BUILD_DIR}/test_center" --config "${ROOT_DIR}/configs/center.json" 9>&- >> "${RUNTIME_DIR}/test_center.log" 2>&1 &
CENTER_PID=$!
echo "${CENTER_PID}" > "${RUNTIME_DIR}/test_center.pid"

# Wait for test_center HTTP health endpoint instead of fixed blind sleep
python3 - "${ROOT_DIR}/configs/center.json" "${CENTER_PID}" <<'PY'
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

mapfile -t SLUGS < <(python3 - "${ROOT_DIR}/configs/cluster_nodes.json" <<'PY'
import json, sys
cfg = json.load(open(sys.argv[1], encoding="utf-8"))
for n in cfg.get("nodes", []):
    s = n.get("slug", "").strip()
    if s:
        print(s)
PY
)

for slug in "${SLUGS[@]}"; do
    echo "[start_cluster] 启动节点测试执行服务 test_node (${slug})..."
    nohup "${BUILD_DIR}/test_node" --config "${ROOT_DIR}/configs/nodes/${slug}.json" 9>&- >> "${RUNTIME_DIR}/test_node_${slug}.log" 2>&1 &
    echo $! > "${RUNTIME_DIR}/test_node_${slug}.pid"
done

flock -u 9 || true
exec 9>&-
echo "[start_cluster] 全部进程已启动 (1 个中心节点 + ${#SLUGS[@]} 个受控节点)。"
