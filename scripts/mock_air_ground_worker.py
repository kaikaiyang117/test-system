#!/usr/bin/env python3
"""
通用空地协同进程簇本地模拟业务进程 (scripts/mock_air_ground_worker.py)
支持 4 类受控角色 (gcs-coord / uav-lead / uav-wing / ugv-scout)，无 Docker 与三维仿真依赖：
  - 维护本地 JSON 状态文件 (runtime/mock_swarm/<slug>.json)，包含协同角色、任务阶段、
    编队心跳计数、三维/二维航向与坐标、长机在线与协同接管标志、协同指令回执表；
  - 提供本地轻量 HTTP 控制端点 (/command 与 /health)，接收预设装配、任务下发与状态重置指令；
  - 周期读取同目录伙伴节点状态文件：当长机无人机进程被 SIGSTOP 暂停导致心跳冻结超过阈值时，
    僚机无人机自动接管长机职责 (TAKEOVER_LEAD)，待长机恢复 (SIGCONT) 后自动平滑归位。
"""
from __future__ import annotations

import argparse
import json
import math
import os
import pathlib
import signal
import sys
import threading
import time
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any, Dict, List


ROLE_DEFAULTS: Dict[str, Dict[str, Any]] = {
    "gcs-coord": {
        "node_name": "地面指挥站",
        "role_code": "GCS_COORD",
        "nominal_role": "COORD_CENTER",
        "mem_mb": 12,
        "port": 19101,
        "init_east_m": 0.0,
        "init_north_m": 0.0,
        "heading_deg": 0.0,
    },
    "uav-lead": {
        "node_name": "长机无人机",
        "role_code": "UAV_LEAD",
        "nominal_role": "LEAD_PRIMARY",
        "mem_mb": 16,
        "port": 19102,
        "init_east_m": 120.0,
        "init_north_m": 80.0,
        "heading_deg": 45.0,
    },
    "uav-wing": {
        "node_name": "僚机无人机",
        "role_code": "UAV_WING",
        "nominal_role": "WING_FOLLOW",
        "mem_mb": 14,
        "port": 19103,
        "init_east_m": 95.0,
        "init_north_m": 60.0,
        "heading_deg": 45.0,
    },
    "ugv-scout": {
        "node_name": "侦察无人车",
        "role_code": "UGV_SCOUT",
        "nominal_role": "GROUND_SCOUT",
        "mem_mb": 18,
        "port": 19104,
        "init_east_m": 110.0,
        "init_north_m": 72.0,
        "heading_deg": 42.0,
    },
}

PEER_PORTS = {slug: spec["port"] for slug, spec in ROLE_DEFAULTS.items()}


def now_ms() -> int:
    return int(time.time() * 1000)


class AirGroundWorker:
    def __init__(self, role: str, port: int, state_file: pathlib.Path, pid_file: pathlib.Path, mem_mb: int) -> None:
        self.role = role
        self.spec = ROLE_DEFAULTS.get(
            role,
            {
                "node_name": role,
                "role_code": role.upper(),
                "nominal_role": "WORKER_READY",
                "mem_mb": mem_mb,
                "port": port,
                "init_east_m": 50.0,
                "init_north_m": 50.0,
                "heading_deg": 30.0,
            },
        )
        self.port = port
        self.state_file = state_file
        self.state_dir = state_file.parent
        self.pid_file = pid_file
        self.lock = threading.Lock()
        self.stop_event = threading.Event()

        # Deterministic memory footprint so each process has distinct measurable RSS MB
        eff_mb = max(4, mem_mb)
        self._balloon = bytearray(eff_mb * 1024 * 1024)
        for idx in range(0, len(self._balloon), 4096):
            self._balloon[idx] = (idx // 4096) & 0xFF

        self.receipt_seq = 0
        self.state: Dict[str, Any] = {}
        self._reset_state_locked(preset_mode="STANDARD", reason="进程初始化就绪")

    def _append_receipt_locked(self, cmd_type: str, source: str, detail: str, status: str = "ACK") -> None:
        self.receipt_seq += 1
        rows: List[Dict[str, Any]] = self.state.setdefault("command_receipts", [])
        rows.append(
            {
                "seq": self.receipt_seq,
                "timestamp_ms": now_ms(),
                "cmd_type": cmd_type,
                "source": source,
                "status": status,
                "detail": detail,
            }
        )
        if len(rows) > 40:
            del rows[:-40]

    def _reset_state_locked(self, preset_mode: str, reason: str) -> None:
        ts = now_ms()
        prev_hb = int(self.state.get("heartbeat_seq", 0)) if isinstance(self.state, dict) else 0
        self.state = {
            "slug": self.role,
            "node_name": self.spec["node_name"],
            "service_online": 1,
            "role_code": self.spec["role_code"],
            "active_role": self.spec["nominal_role"],
            "preset_mode": preset_mode,
            "assembled": 1,
            "task_active": 0,
            "task_id": "",
            "task_start_ms": 0,
            "mission_phase": "ASSEMBLED",
            "formation_health": "NOMINAL",
            "lead_online": 1,
            "takeover_active": 0,
            "recon_verified": 0,
            "handover_ready": 0,
            "heartbeat_seq": prev_hb + 1,
            "heading_deg": float(self.spec["heading_deg"]),
            "pos_east_m": float(self.spec["init_east_m"]),
            "pos_north_m": float(self.spec["init_north_m"]),
            "target_east_m": 160.0,
            "target_north_m": 120.0,
            "updated_epoch_ms": ts,
            "command_receipts": [],
        }
        self.receipt_seq = 0
        self._append_receipt_locked("PRESET_ASSEMBLE", "system", f"{reason} (mode={preset_mode})")

    def flush_state_file(self) -> None:
        self.state_dir.mkdir(parents=True, exist_ok=True)
        with self.lock:
            self.state["updated_epoch_ms"] = now_ms()
            payload = json.dumps(self.state, ensure_ascii=False, indent=2)
        tmp_path = self.state_file.with_suffix(".json.tmp")
        tmp_path.write_text(payload, encoding="utf-8")
        os.replace(tmp_path, self.state_file)

    def _read_peer_state(self, peer_slug: str) -> Dict[str, Any] | None:
        p = self.state_dir / f"{peer_slug}.json"
        if not p.is_file():
            return None
        try:
            return json.loads(p.read_text(encoding="utf-8"))
        except Exception:
            return None

    def _broadcast_to_peers_async(self, action: str, args: Dict[str, Any]) -> None:
        def _worker() -> None:
            body = json.dumps({"action": action, "args": args, "source": self.role}, ensure_ascii=False).encode("utf-8")
            for peer_slug, pport in PEER_PORTS.items():
                if peer_slug == self.role:
                    continue
                req = urllib.request.Request(
                    f"http://127.0.0.1:{pport}/command",
                    data=body,
                    headers={"Content-Type": "application/json"},
                    method="POST",
                )
                try:
                    with urllib.request.urlopen(req, timeout=0.25):
                        pass
                except Exception:
                    pass

        threading.Thread(target=_worker, daemon=True).start()

    def handle_command(self, action: str, args: Dict[str, Any], source: str = "test_center") -> Dict[str, Any]:
        act = (action or "").strip()
        with self.lock:
            if act in ("preset_assemble", "reset_swarm"):
                mode = str(args.get("preset_mode") or args.get("variant") or "STANDARD")
                self._reset_state_locked(preset_mode=mode, reason="收到集群预设装配指令")
                should_bcast = args.get("broadcast", True) and self.role == "gcs-coord"
                msg = f"空地四节点集群已装配为 {mode} 协同基线"
                if should_bcast:
                    self._broadcast_to_peers_async("sync_preset", {"preset_mode": mode, "broadcast": False})
            elif act == "sync_preset":
                mode = str(args.get("preset_mode") or "STANDARD")
                self._reset_state_locked(preset_mode=mode, reason="同步地面站预设装配")
                msg = f"节点 {self.role} 已同步预设 {mode}"
            elif act in ("dispatch_mission", "start_mission"):
                task_id = str(args.get("task_id") or "AG-TASK-01")
                target_e = float(args.get("target_east_m", 180.0))
                target_n = float(args.get("target_north_m", 140.0))
                ts = now_ms()
                self.state["task_active"] = 1
                self.state["task_id"] = task_id
                self.state["task_start_ms"] = ts
                self.state["mission_phase"] = "AIR_GROUND_COOP"
                self.state["target_east_m"] = target_e
                self.state["target_north_m"] = target_n
                self.state["recon_verified"] = 0
                self.state["handover_ready"] = 0
                self._append_receipt_locked("MISSION_START", source, f"启动协同任务 {task_id} -> ({target_e}, {target_n})")
                if args.get("broadcast", True) and self.role == "gcs-coord":
                    self._broadcast_to_peers_async(
                        "sync_mission",
                        {
                            "task_id": task_id,
                            "target_east_m": target_e,
                            "target_north_m": target_n,
                            "task_start_ms": ts,
                            "broadcast": False,
                        },
                    )
                msg = f"已下发空地协同任务 {task_id}"
            elif act == "sync_mission":
                task_id = str(args.get("task_id") or "AG-TASK-01")
                self.state["task_active"] = 1
                self.state["task_id"] = task_id
                self.state["task_start_ms"] = int(args.get("task_start_ms") or now_ms())
                self.state["mission_phase"] = "AIR_GROUND_COOP"
                self.state["target_east_m"] = float(args.get("target_east_m", 180.0))
                self.state["target_north_m"] = float(args.get("target_north_m", 140.0))
                self.state["recon_verified"] = 1
                self._append_receipt_locked("MISSION_SYNC", source, f"接收地面站协同任务 {task_id}")
                msg = f"节点 {self.role} 已进入协同任务 {task_id}"
            elif act == "confirm_handover":
                self.state["handover_ready"] = 1
                self.state["mission_phase"] = "HANDOVER_COMPLETE"
                self._append_receipt_locked("HANDOVER_CONFIRM", source, "完成空地态势移交确认")
                msg = "已完成空地协同态势移交"
            else:
                self._append_receipt_locked(act or "CUSTOM_CMD", source, json.dumps(args, ensure_ascii=False))
                msg = f"已执行命令 {act}"

        self.flush_state_file()
        return {"ok": True, "role": self.role, "action": act, "message": msg}

    def tick_loop(self) -> None:
        acc = 0.0
        while not self.stop_event.is_set():
            # Light deterministic CPU work so /proc/<pid>/stat CPU% is measurable (>0%)
            for i in range(1, 2800):
                acc += math.sin(i * 0.01)

            ts = now_ms()
            gcs_doc = self._read_peer_state("gcs-coord") if self.role != "gcs-coord" else None
            lead_doc = self._read_peer_state("uav-lead") if self.role != "uav-lead" else None
            wing_doc = self._read_peer_state("uav-wing") if self.role != "uav-wing" else None
            ugv_doc = self._read_peer_state("ugv-scout") if self.role != "ugv-scout" else None

            with self.lock:
                self.state["heartbeat_seq"] = int(self.state.get("heartbeat_seq", 0)) + 1

                # Sync mission state from GCS state file if HTTP broadcast was missed while paused
                if gcs_doc and self.role != "gcs-coord":
                    gcs_task_active = int(gcs_doc.get("task_active", 0))
                    gcs_task_id = str(gcs_doc.get("task_id", ""))
                    if gcs_task_active == 1 and gcs_task_id and self.state.get("task_id") != gcs_task_id:
                        self.state["task_active"] = 1
                        self.state["task_id"] = gcs_task_id
                        self.state["task_start_ms"] = int(gcs_doc.get("task_start_ms") or ts)
                        self.state["mission_phase"] = "AIR_GROUND_COOP"
                        self.state["target_east_m"] = float(gcs_doc.get("target_east_m", 180.0))
                        self.state["target_north_m"] = float(gcs_doc.get("target_north_m", 140.0))
                        self.state["recon_verified"] = 1
                        self._append_receipt_locked("MISSION_RESYNC", "gcs-coord", f"状态文件同步任务 {gcs_task_id}")
                    elif gcs_task_active == 0 and int(self.state.get("task_active", 0)) == 1:
                        self.state["task_active"] = 0
                        self.state["task_id"] = ""
                        self.state["mission_phase"] = "ASSEMBLED"
                        self.state["recon_verified"] = 0
                        self.state["handover_ready"] = 0

                # Lead UAV heartbeat liveness & autonomous wingman takeover detection
                if self.role == "uav-lead":
                    self.state["lead_online"] = 1
                    self.state["active_role"] = "LEAD_PRIMARY"
                    self.state["takeover_active"] = 0
                    self.state["formation_health"] = "NOMINAL"
                else:
                    lead_updated = int(lead_doc.get("updated_epoch_ms", 0)) if lead_doc else 0
                    lead_alive = (lead_updated > 0) and ((ts - lead_updated) <= 600)
                    prev_takeover = int(self.state.get("takeover_active", 0))

                    if not lead_alive:
                        self.state["lead_online"] = 0
                        self.state["takeover_active"] = 1
                        self.state["formation_health"] = "TAKEOVER_ACTIVE"
                        if self.role == "uav-wing":
                            self.state["active_role"] = "TAKEOVER_LEAD"
                        if prev_takeover == 0:
                            self._append_receipt_locked(
                                "AUTO_TAKEOVER",
                                "uav-wing",
                                "检测到长机心跳超时，僚机自动接管编队长机职责",
                            )
                    else:
                        self.state["lead_online"] = 1
                        self.state["takeover_active"] = 0
                        self.state["formation_health"] = "NOMINAL"
                        self.state["active_role"] = self.spec["nominal_role"]
                        if prev_takeover == 1:
                            self._append_receipt_locked(
                                "LEAD_RESTORED",
                                "uav-lead",
                                "长机心跳已恢复，编队协同回归正常主从拓扑",
                            )

                # Cooperative kinematics & handover readiness
                if int(self.state.get("task_active", 0)) == 1:
                    t_start = int(self.state.get("task_start_ms") or ts)
                    elapsed_s = max(0.0, (ts - t_start) / 1000.0)
                    tgt_e = 180.0 + 4.0 * elapsed_s
                    tgt_n = 140.0 + 3.0 * elapsed_s
                    self.state["target_east_m"] = round(tgt_e, 2)
                    self.state["target_north_m"] = round(tgt_n, 2)

                    if self.role == "gcs-coord":
                        wing_ok = bool(wing_doc and int(wing_doc.get("recon_verified", 0)) == 1)
                        ugv_ok = bool(ugv_doc and int(ugv_doc.get("recon_verified", 0)) == 1)
                        if elapsed_s >= 0.45 and wing_ok and ugv_ok:
                            if int(self.state.get("handover_ready", 0)) == 0:
                                self._append_receipt_locked(
                                    "HANDOVER_READY",
                                    "swarm",
                                    "空地多节点侦察核验完成，态势移交条件满足",
                                )
                            self.state["recon_verified"] = 1
                            self.state["handover_ready"] = 1
                            if self.state.get("mission_phase") == "AIR_GROUND_COOP":
                                self.state["mission_phase"] = "HANDOVER_READY"
                    else:
                        offset_e = 1.4 if self.role == "uav-lead" else (-1.8 if self.role == "uav-wing" else 0.9)
                        offset_n = -1.1 if self.role == "uav-lead" else (1.5 if self.role == "uav-wing" else -0.8)
                        self.state["pos_east_m"] = round(tgt_e + offset_e * math.cos(elapsed_s), 2)
                        self.state["pos_north_m"] = round(tgt_n + offset_n * math.sin(elapsed_s), 2)
                        self.state["heading_deg"] = round(36.87 + 2.0 * math.sin(elapsed_s * 0.8), 2)
                        self.state["recon_verified"] = 1
                        if elapsed_s >= 0.45:
                            self.state["handover_ready"] = 1

            self.flush_state_file()
            self.stop_event.wait(0.15)


def build_http_server(worker: AirGroundWorker) -> ThreadingHTTPServer:
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, format: str, *args: Any) -> None:  # noqa: A003
            return

        def _send_json(self, code: int, obj: Dict[str, Any]) -> None:
            raw = json.dumps(obj, ensure_ascii=False).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def do_GET(self) -> None:  # noqa: N802
            if self.path.startswith("/health") or self.path.startswith("/status"):
                with worker.lock:
                    snap = dict(worker.state)
                self._send_json(200, {"ok": True, "role": worker.role, "state": snap})
                return
            self._send_json(404, {"ok": False, "error": "not found"})

        def do_POST(self) -> None:  # noqa: N802
            length = int(self.headers.get("Content-Length", "0") or "0")
            raw = self.rfile.read(length) if length > 0 else b"{}"
            try:
                body = json.loads(raw.decode("utf-8"))
            except Exception as exc:
                self._send_json(400, {"ok": False, "error": str(exc)})
                return
            action = str(body.get("action") or body.get("command_name") or "")
            args = body.get("args") if isinstance(body.get("args"), dict) else {}
            source = str(body.get("source") or body.get("node_name") or "test_center")
            res = worker.handle_command(action, args, source=source)
            self._send_json(200, res)

    ThreadingHTTPServer.allow_reuse_address = True
    return ThreadingHTTPServer(("127.0.0.1", worker.port), Handler)


def main() -> int:
    parser = argparse.ArgumentParser(description="通用空地协同进程簇本地模拟业务进程")
    parser.add_argument("--role", required=True, help="节点标识 slug (如 gcs-coord / uav-lead / uav-wing / ugv-scout)")
    parser.add_argument("--port", type=int, default=0, help="本地 HTTP 控制端口")
    parser.add_argument("--state-file", default="", help="状态 JSON 文件路径")
    parser.add_argument("--state-dir", default="", help="状态目录路径")
    parser.add_argument("--pid-file", default="", help="PID 文件路径")
    parser.add_argument("--mem-mb", type=int, default=0, help="模拟常驻内存占用 MB")
    ns = parser.parse_args()

    repo_root = pathlib.Path(__file__).resolve().parent.parent
    role = ns.role.strip()
    role_spec = ROLE_DEFAULTS.get(role, {})
    port = ns.port if ns.port > 0 else int(role_spec.get("port", 19110))
    mem_mb = ns.mem_mb if ns.mem_mb > 0 else int(role_spec.get("mem_mb", 12))

    if ns.state_file:
        state_file = pathlib.Path(ns.state_file).resolve()
    elif ns.state_dir:
        state_file = pathlib.Path(ns.state_dir).resolve() / f"{role}.json"
    else:
        state_file = repo_root / "runtime" / "mock_swarm" / f"{role}.json"

    pid_file = pathlib.Path(ns.pid_file).resolve() if ns.pid_file else state_file.with_suffix(".pid")
    pid_file.parent.mkdir(parents=True, exist_ok=True)
    pid_file.write_text(f"{os.getpid()}\n", encoding="utf-8")

    worker = AirGroundWorker(role=role, port=port, state_file=state_file, pid_file=pid_file, mem_mb=mem_mb)
    worker.flush_state_file()

    httpd = build_http_server(worker)

    def _on_signal(_sig: int, _frm: Any) -> None:
        worker.stop_event.set()
        threading.Thread(target=httpd.shutdown, daemon=True).start()

    signal.signal(signal.SIGTERM, _on_signal)
    signal.signal(signal.SIGINT, _on_signal)

    http_thread = threading.Thread(target=httpd.serve_forever, daemon=True)
    http_thread.start()

    try:
        worker.tick_loop()
    finally:
        httpd.server_close()
        try:
            if pid_file.exists():
                pid_file.unlink()
        except OSError:
            pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
