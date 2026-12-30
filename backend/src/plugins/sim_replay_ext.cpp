#include "plugin/extension_plugin.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "common/logger.hpp"
#include "common/path_resolver.hpp"
#include "common/resource_descriptor_loader.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {

int connectTcpWithTimeout(const std::string& host, int port, int timeout_ms) {
    if (host.empty() || port <= 0) return -1;
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags >= 0) ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) <= 0) {
        ::close(fd);
        return -1;
    }

    int rc = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (rc < 0) {
        if (errno != EINPROGRESS) {
            ::close(fd);
            return -1;
        }
        pollfd pfd{};
        pfd.fd = fd;
        pfd.events = POLLOUT;
        int prc = ::poll(&pfd, 1, std::max(100, timeout_ms));
        if (prc <= 0) {
            ::close(fd);
            return -1;
        }
        int so_err = 0;
        socklen_t slen = sizeof(so_err);
        if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &slen) < 0 || so_err != 0) {
            ::close(fd);
            return -1;
        }
    }

    if (flags >= 0) ::fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
    int one = 1;
    ::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    return fd;
}

}  // namespace

class SimReplayExtension final : public ITestExtensionPlugin {
public:
    std::string pluginName() const override { return "外部环境与客观真值适配扩展库"; }

    bool initialize(const nlohmann::json& node_config, ResourceTree& tree) override {
        cfg_ = node_config;
        tree_ptr_ = &tree;
        node_name_ = cfg_.value("name", "仿真环境节点");
        ctrl_path_ = "/root/" + node_name_ + "/测试站组件/仿真运行控制";
        truth_path_ = "/root/" + node_name_ + "/测试站组件/客观真值态势";

        gateway_host_ = cfg_.value("gateway_host", cfg_.value("host_ip", "127.0.0.1"));
        gateway_port_ = cfg_.value("gateway_port", 19090);
        const std::string mode_str = cfg_.value("transport_mode", "");
        const bool has_two_level = ResourceDescriptorLoader::hasTwoLevelDescriptors(cfg_);

        use_gateway_mode_ = (mode_str == "tcp_gateway") || (has_two_level && mode_str != "stdio_ipc");

        if (has_two_level) {
            static const std::unordered_set<std::string> kAllowedHandlers = {
                "sim_gateway_attr",
                "sim_gateway_table",
                "sim_gateway_truth_attr",
                "sim_gateway_truth_table",
                "sim_gateway_cmd"
            };
            auto report = ResourceDescriptorLoader::loadAndValidate(
                cfg_, cfg_.value("_config_file_path", ""), kAllowedHandlers);
            if (!report.ok) {
                for (const auto& err : report.errors) {
                    LOG_ERROR("SimReplayExtension:" + node_name_, "子树描述校验失败: " + err);
                }
                return false;
            }
            registerDeclarativeBindings(report);
            std::string mount_err;
            const bool mounted = ResourceDescriptorLoader::mountValidatedResources(
                report,
                tree,
                [this](const ResolvedResourceDecl& decl) -> CommandHandler {
                    return bindDeclarativeCommand(decl);
                },
                &mount_err);
            if (!mounted) {
                LOG_ERROR("SimReplayExtension:" + node_name_, "挂载环境子树失败: " + mount_err);
                return false;
            }
        } else {
            setupLegacySyntheticBindings(tree);
        }

        if (use_gateway_mode_) {
            gateway_running_.store(true);
            gateway_thread_ = std::thread(&SimReplayExtension::gatewayClientLoop, this);
            LOG_INFO("SimReplayExtension:" + node_name_,
                     "已启用外部独立仿真网关客户端模式 -> " + gateway_host_ + ":" + std::to_string(gateway_port_));
        }
        return true;
    }

    void pollRefresh(ResourceTree& tree) override {
        if (use_gateway_mode_) return;
        std::lock_guard<std::mutex> lk(proc_mtx_);
        if (sim_pid_ > 0) {
            int status = 0;
            pid_t w = ::waitpid(sim_pid_, &status, WNOHANG);
            if (w == sim_pid_) {
                sim_pid_ = -1;
                setBoundAttr("engine_status", "stopped");
                if (!has_declarative_) {
                    tree.setAttributeValue(ctrl_path_ + "/仿真进程状态", "stopped");
                }
            }
        }
    }

    void shutdown() override {
        gateway_running_.store(false);
        {
            std::lock_guard<std::mutex> lk(gw_mtx_);
            if (gateway_fd_ >= 0) {
                ::shutdown(gateway_fd_, SHUT_RDWR);
                ::close(gateway_fd_);
                gateway_fd_ = -1;
            }
        }
        rpc_cv_.notify_all();
        if (gateway_thread_.joinable()) {
            gateway_thread_.join();
        }
        stopLegacyStdioSim();
    }

private:
    struct TruthAttrBinding {
        std::string canonical_path;
        std::string field;
        double default_val = 0.0;
        double precision = 100.0;
    };

    struct PendingRpcReply {
        bool ready = false;
        bool ok = false;
        std::string message;
        nlohmann::json payload = nlohmann::json::object();
    };

    static std::string safeStr(const nlohmann::json& obj, const std::string& key, const std::string& def = "") {
        if (!obj.is_object() || !obj.contains(key) || obj[key].is_null()) return def;
        const auto& v = obj[key];
        if (v.is_string()) return v.get<std::string>();
        if (v.is_object()) {
            if (v.contains("name") && v["name"].is_string()) return v["name"].get<std::string>();
            if (v.contains("label") && v["label"].is_string()) return v["label"].get<std::string>();
            if (v.contains("phase_id") && v["phase_id"].is_string()) return v["phase_id"].get<std::string>();
        }
        return v.dump();
    }

    static double safeDouble(const nlohmann::json& obj, const std::string& key, double def = 0.0) {
        if (!obj.is_object() || !obj.contains(key) || !obj[key].is_number()) return def;
        return obj[key].get<double>();
    }

    static void extractEastNorth(const nlohmann::json& obj, double& east, double& north) {
        if (obj.contains("position_enu_m") && obj["position_enu_m"].is_array() && obj["position_enu_m"].size() >= 2) {
            east = obj["position_enu_m"][0].get<double>();
            north = obj["position_enu_m"][1].get<double>();
        } else if (obj.contains("position") && obj["position"].is_array() && obj["position"].size() >= 2) {
            east = obj["position"][0].get<double>();
            north = obj["position"][1].get<double>();
        } else if (obj.contains("position") && obj["position"].is_object()) {
            east = obj["position"].value("east_m", obj["position"].value("x_m", 0.0));
            north = obj["position"].value("north_m", obj["position"].value("y_m", 0.0));
        } else if (obj.contains("position_m") && obj["position_m"].is_object()) {
            east = obj["position_m"].value("east_m", obj["position_m"].value("x_m", 0.0));
            north = obj["position_m"].value("north_m", obj["position_m"].value("y_m", 0.0));
        } else {
            east = obj.value("east_m", 0.0);
            north = obj.value("north_m", 0.0);
        }
    }

    void registerDeclarativeBindings(const DescriptorLoadReport& report) {
        has_declarative_ = true;
        for (const auto& decl : report.resources) {
            const std::string h = decl.binding.value("handler", "");
            if (decl.kind == ResourceKind::Attribute && h == "sim_gateway_attr") {
                const std::string f = decl.binding.value("field", "");
                if (!f.empty()) {
                    attr_field_paths_[f].push_back(decl.canonical_path);
                }
            } else if (decl.kind == ResourceKind::DataTable && h == "sim_gateway_table") {
                event_table_paths_.push_back({decl.canonical_path, std::max(30, decl.row_limit)});
            } else if (decl.kind == ResourceKind::Attribute && h == "sim_gateway_truth_attr") {
                double def_v = decl.default_value.is_number() ? decl.default_value.get<double>() : 0.0;
                double prec = decl.binding.value("precision", 100.0);
                truth_attr_bindings_.push_back({
                    decl.canonical_path,
                    decl.binding.value("field", ""),
                    def_v,
                    prec
                });
            } else if (decl.kind == ResourceKind::DataTable && h == "sim_gateway_truth_table") {
                truth_table_paths_.push_back(decl.canonical_path);
                std::string tid = decl.binding.value("target_default_id", "");
                if (!tid.empty()) truth_target_default_id_ = tid;
            }
        }
    }

    CommandHandler bindDeclarativeCommand(const ResolvedResourceDecl& decl) {
        if (decl.binding.value("handler", "") != "sim_gateway_cmd") return nullptr;
        const std::string cmd_type = decl.binding.value("command_type", "");
        const bool reset_local = decl.binding.value("reset_local_state", false);
        const bool reset_sync = decl.binding.value("reset_step_sync", false);
        const std::string ok_override = decl.binding.value("success_message", "");
        const int tmo_ms = std::max(1500, decl.timeout_ms > 0 ? decl.timeout_ms : 15000);

        nlohmann::json default_params = nlohmann::json::object();
        for (const auto& p : decl.params) {
            default_params[p.name] = p.default_value;
        }

        return [this, cmd_type, default_params, reset_local, reset_sync, ok_override, tmo_ms](
                   const nlohmann::json& args) -> CommandResult {
            nlohmann::json merged = default_params;
            if (args.is_object()) {
                for (auto it = args.begin(); it != args.end(); ++it) {
                    merged[it.key()] = it.value();
                }
            }
            if (cmd_type == "replay.load" && merged.contains("replay_path")) {
                merged["path"] = merged["replay_path"];
                merged["records_path"] = merged["replay_path"];
            }
            if (reset_local) {
                resetLocalSimAttributes();
            } else if (reset_sync) {
                resetStepSyncTracking();
            }
            if (use_gateway_mode_) {
                auto res = executeGatewayRpc(cmd_type, merged, tmo_ms);
                if (res.ok && !ok_override.empty()) {
                    res.message = ok_override;
                }
                return res;
            }
            if (cmd_type == "sim.launch") {
                bool ok = startLegacyStdioSim(
                    merged.value("profile", "normal"),
                    merged.value("autostart", true),
                    merged.value("auto_task", false));
                return {ok, ok ? "已启动仿真进程" : "启动仿真进程失败", merged};
            }
            if (cmd_type == "sim.terminate") {
                stopLegacyStdioSim();
                return {true, "仿真进程已停止", {}};
            }
            bool ok = sendLegacyStdioCommand(cmd_type, merged);
            return {ok, ok ? (ok_override.empty() ? ("已发送指令 " + cmd_type) : ok_override) : "仿真进程未启动", merged};
        };
    }

    void setBoundAttr(const std::string& field, const nlohmann::json& val) {
        if (!tree_ptr_) return;
        auto it = attr_field_paths_.find(field);
        if (it != attr_field_paths_.end()) {
            for (const auto& p : it->second) {
                tree_ptr_->setAttributeValue(p, val);
            }
        }
    }

    void resetStepSyncTracking() {
        {
            std::lock_guard<std::mutex> lk(step_sync_mtx_);
            last_snap_steady_ms_ = 0;
            last_snap_sim_ms_ = -1;
            max_step_compute_ms_ = 0.0;
            sim_step_sync_ok_ = true;
        }
        setBoundAttr("step_sync_ok", true);
        setBoundAttr("max_step_compute_ms", 0.0);
    }

    void resetLocalSimAttributes() {
        latest_sim_time_ms_.store(0);
        event_count_ = 0;
        active_run_id_.clear();
        resetStepSyncTracking();
        if (!tree_ptr_) return;
        setBoundAttr("engine_status", "stopped");
        setBoundAttr("sim_time_s", 0.0);
        setBoundAttr("phase", "未启动");
        setBoundAttr("connected_nodes_count", int64_t{0});
        setBoundAttr("event_count", int64_t{0});
        for (const auto& tb : truth_attr_bindings_) {
            tree_ptr_->setAttributeValue(tb.canonical_path, tb.default_val);
        }
        for (const auto& [ep, _] : event_table_paths_) {
            tree_ptr_->setDataTableRows(ep, {});
        }
        for (const auto& tp : truth_table_paths_) {
            tree_ptr_->setDataTableRows(tp, {});
        }
    }

    void gatewayClientLoop() {
        while (gateway_running_.load()) {
            int fd = connectTcpWithTimeout(gateway_host_, gateway_port_, 1200);
            if (fd < 0) {
                for (int i = 0; i < 10 && gateway_running_.load(); ++i) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                continue;
            }

            {
                std::lock_guard<std::mutex> lk(gw_mtx_);
                gateway_fd_ = fd;
            }

            std::string buf;
            char chunk[4096];
            while (gateway_running_.load()) {
                pollfd pfd{};
                pfd.fd = fd;
                pfd.events = POLLIN;
                int prc = ::poll(&pfd, 1, 300);
                if (prc < 0) {
                    if (errno == EINTR) continue;
                    break;
                }
                if (prc == 0) continue;
                ssize_t n = ::recv(fd, chunk, sizeof(chunk), 0);
                if (n <= 0) break;
                buf.append(chunk, static_cast<std::size_t>(n));
                std::size_t nl = 0;
                while ((nl = buf.find('\n')) != std::string::npos) {
                    std::string line = buf.substr(0, nl);
                    buf.erase(0, nl + 1);
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    if (!line.empty()) handleSimEnvelopeLine(line);
                }
            }

            {
                std::lock_guard<std::mutex> lk(gw_mtx_);
                if (gateway_fd_ == fd) {
                    ::close(gateway_fd_);
                    gateway_fd_ = -1;
                }
            }
            if (gateway_running_.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
            }
        }
    }

    CommandResult executeGatewayRpc(const std::string& cmd_type,
                                    const nlohmann::json& params,
                                    int timeout_ms) {
        const std::string corr_id = generateUniqueId("gwcmd");
        nlohmann::json req = {
            {"schema_version", "0.1"},
            {"message_id", corr_id},
            {"correlation_id", corr_id},
            {"run_id", active_run_id_.empty() ? "test-gateway-rpc" : active_run_id_},
            {"source_id", "test_node_env_client"},
            {"message_type", "control.command"},
            {"sim_time_ms", latest_sim_time_ms_.load()},
            {"sequence", ++seq_},
            {"payload", {
                {"command_id", corr_id},
                {"command_type", cmd_type},
                {"command_source", "test_node_env_client"},
                {"parameters", params}
            }}
        };
        const std::string wire = req.dump() + "\n";

        {
            std::lock_guard<std::mutex> lk(rpc_mtx_);
            pending_rpcs_[corr_id] = PendingRpcReply{};
        }

        bool sent = false;
        for (int attempt = 0; attempt < 15 && !sent && gateway_running_.load(); ++attempt) {
            int fd = -1;
            {
                std::lock_guard<std::mutex> lk(gw_mtx_);
                fd = gateway_fd_;
            }
            if (fd >= 0) {
                ssize_t wn = ::send(fd, wire.data(), wire.size(), MSG_NOSIGNAL);
                if (wn == static_cast<ssize_t>(wire.size())) {
                    sent = true;
                    break;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (!sent) {
            std::lock_guard<std::mutex> lk(rpc_mtx_);
            pending_rpcs_.erase(corr_id);
            return {
                false,
                "无法连接外部独立仿真守护网关 (" + gateway_host_ + ":" + std::to_string(gateway_port_) + ")",
                {}
            };
        }

        std::unique_lock<std::mutex> lk(rpc_mtx_);
        const bool ok_wait = rpc_cv_.wait_for(
            lk, std::chrono::milliseconds(timeout_ms), [&]() {
                auto it = pending_rpcs_.find(corr_id);
                return !gateway_running_.load() || (it != pending_rpcs_.end() && it->second.ready);
            });
        auto it = pending_rpcs_.find(corr_id);
        if (!ok_wait || it == pending_rpcs_.end() || !it->second.ready) {
            if (it != pending_rpcs_.end()) pending_rpcs_.erase(it);
            return {false, "等待外部仿真网关响应超时 (" + cmd_type + ")", {}};
        }
        PendingRpcReply rep = std::move(it->second);
        pending_rpcs_.erase(it);
        return {rep.ok, rep.message, rep.payload};
    }

    void handleSimEnvelopeLine(const std::string& line) {
        if (!tree_ptr_) return;
        try {
            nlohmann::json env = nlohmann::json::parse(line);
            if (env.contains("run_id") && env["run_id"].is_string()) {
                active_run_id_ = env["run_id"].get<std::string>();
            }
            if (env.contains("sim_time_ms") && env["sim_time_ms"].is_number()) {
                latest_sim_time_ms_.store(static_cast<int64_t>(std::llround(env["sim_time_ms"].get<double>())));
            }

            const std::string mtype = safeStr(env, "message_type", "");
            const auto payload = (env.contains("payload") && env["payload"].is_object())
                                     ? env["payload"]
                                     : nlohmann::json::object();

            if (mtype == "control.command_result") {
                std::string cid = safeStr(payload, "correlation_id", safeStr(env, "correlation_id", ""));
                if (!cid.empty()) {
                    std::lock_guard<std::mutex> lk(rpc_mtx_);
                    auto it = pending_rpcs_.find(cid);
                    if (it != pending_rpcs_.end()) {
                        const std::string st = safeStr(payload, "status", "");
                        nlohmann::json out_payload = payload;
                        const bool is_ok = payload.value("ok", st == "accepted" || st == "ok" || st == "completed");
                        // Receipt of an active acknowledgement is not the simulator's effect time.
                        if (is_ok) out_payload["driver_ack_epoch_ms"] = nowEpochMs();
                        it->second.ready = true;
                        it->second.ok = is_ok;
                        it->second.message = safeStr(payload, "reason", is_ok ? "执行成功" : "执行失败");
                        it->second.payload = std::move(out_payload);
                        rpc_cv_.notify_all();
                    }
                }
                return;
            }

            if (mtype == "sim.process_status") {
                std::string pst = safeStr(payload, "status", "running");
                if (pst == "mirror_connected" || pst == "gateway_connected") {
                    pst = safeStr(payload, "engine_status", "stopped");
                } else if (pst == "external_session_start") {
                    pst = safeStr(payload, "engine_status", "running");
                } else if (pst == "external_session_idle") {
                    pst = "stopped";
                }
                if (pst != "warning") {
                    setBoundAttr("engine_status", pst);
                }
                return;
            }

            if (mtype == "sim.event") {
                ++event_count_;
                setBoundAttr("event_count", event_count_);
                int64_t sim_ms = (env.contains("sim_time_ms") && env["sim_time_ms"].is_number())
                                     ? static_cast<int64_t>(std::llround(env["sim_time_ms"].get<double>()))
                                     : 0;
                nlohmann::json row = {
                    {"仿真时间ms", sim_ms},
                    {"事件编号", safeStr(payload, "event_id", "")},
                    {"事件类型", safeStr(payload, "event_type", "")},
                    {"来源节点", safeStr(env, "source_id", "")},
                    {"事件描述", safeStr(payload, "label", "")}
                };
                for (const auto& [ep, lim] : event_table_paths_) {
                    tree_ptr_->appendDataTableRow(ep, row, static_cast<std::size_t>(lim));
                }
                return;
            }

            if (mtype == "sim.snapshot") {
                double sim_s = safeDouble(payload, "sim_time_s", 0.0);
                int64_t cur_sim_ms = 0;
                if (env.contains("sim_time_ms") && env["sim_time_ms"].is_number()) {
                    cur_sim_ms = static_cast<int64_t>(std::llround(env["sim_time_ms"].get<double>()));
                } else if (payload.contains("sim_time_ms") && payload["sim_time_ms"].is_number()) {
                    cur_sim_ms = static_cast<int64_t>(std::llround(payload["sim_time_ms"].get<double>()));
                } else {
                    cur_sim_ms = static_cast<int64_t>(std::llround(sim_s * 1000.0));
                }
                if (sim_s <= 0.0 && cur_sim_ms > 0) {
                    sim_s = static_cast<double>(cur_sim_ms) / 1000.0;
                }

                setBoundAttr("sim_time_s", std::round(sim_s * 100.0) / 100.0);
                setBoundAttr("phase", safeStr(payload, "phase", ""));
                bool paused = payload.value("paused", false);
                setBoundAttr("engine_status", paused ? "paused" : "running");

                {
                    const int64_t now_st = nowSteadyMs();
                    bool sync_ok = true;
                    double max_comp = 0.0;
                    {
                        std::lock_guard<std::mutex> lk(step_sync_mtx_);
                        if (!paused && last_snap_steady_ms_ > 0 && last_snap_sim_ms_ >= 0 &&
                            cur_sim_ms > last_snap_sim_ms_) {
                            const double wall_dt = static_cast<double>(now_st - last_snap_steady_ms_);
                            const double sim_dt = static_cast<double>(cur_sim_ms - last_snap_sim_ms_);
                            if (sim_dt > 0.0 && wall_dt > max_step_compute_ms_) {
                                max_step_compute_ms_ = std::round(wall_dt * 100.0) / 100.0;
                            }
                            if (sim_dt >= 50.0 && wall_dt > sim_dt * 3.5 + 250.0) {
                                sim_step_sync_ok_ = false;
                            }
                        }
                        last_snap_steady_ms_ = now_st;
                        last_snap_sim_ms_ = cur_sim_ms;
                        sync_ok = sim_step_sync_ok_;
                        max_comp = max_step_compute_ms_;
                    }
                    setBoundAttr("step_sync_ok", sync_ok);
                    setBoundAttr("max_step_compute_ms", max_comp);
                }

                if (payload.contains("business_output") && payload["business_output"].is_object()) {
                    const auto& bo = payload["business_output"];
                    if (bo.contains("connected_nodes") && bo["connected_nodes"].is_array()) {
                        setBoundAttr("connected_nodes_count", static_cast<int64_t>(bo["connected_nodes"].size()));
                    }
                }

                std::vector<nlohmann::json> truth_rows;
                if (payload.contains("truth_target") && payload["truth_target"].is_object()) {
                    const auto& tt = payload["truth_target"];
                    double east = 0.0, north = 0.0;
                    extractEastNorth(tt, east, north);
                    double spd = safeDouble(tt, "speed_mps", 0.0);
                    double hdg = safeDouble(tt, "heading_deg", 0.0);

                    for (const auto& tb : truth_attr_bindings_) {
                        double val = 0.0;
                        if (tb.field == "east_m") val = east;
                        else if (tb.field == "north_m") val = north;
                        else if (tb.field == "speed_mps") val = spd;
                        else if (tb.field == "heading_deg") val = hdg;
                        else val = safeDouble(tt, tb.field, 0.0);
                        double rounded = (tb.precision > 0.0) ? (std::round(val * tb.precision) / tb.precision) : val;
                        tree_ptr_->setAttributeValue(tb.canonical_path, rounded);
                    }

                    truth_rows.push_back({
                        {"平台名称", safeStr(tt, "target_id", truth_target_default_id_)},
                        {"角色类别", "非合作真值目标"},
                        {"东向真值m", std::round(east * 100.0) / 100.0},
                        {"北向真值m", std::round(north * 100.0) / 100.0},
                        {"航向deg", std::round(hdg * 10.0) / 10.0},
                        {"航速mps", std::round(spd * 10.0) / 10.0},
                        {"平台状态", safeStr(tt, "status", "active")}
                    });
                }

                auto appendPlatformRow = [&](const std::string& fallback_id, const nlohmann::json& pf) {
                    if (!pf.is_object()) return;
                    double east = 0.0, north = 0.0;
                    extractEastNorth(pf, east, north);
                    std::string role = safeStr(pf, "role", safeStr(pf, "platform_type", "无人平台"));
                    std::string pst = safeStr(pf, "platform_status", safeStr(pf, "status", "normal"));
                    truth_rows.push_back({
                        {"平台名称", safeStr(pf, "platform_id", fallback_id)},
                        {"角色类别", role},
                        {"东向真值m", std::round(east * 100.0) / 100.0},
                        {"北向真值m", std::round(north * 100.0) / 100.0},
                        {"航向deg", std::round(safeDouble(pf, "heading_deg", 0.0) * 10.0) / 10.0},
                        {"航速mps", std::round(safeDouble(pf, "speed_mps", 0.0) * 10.0) / 10.0},
                        {"平台状态", pst}
                    });
                };

                if (payload.contains("platforms")) {
                    if (payload["platforms"].is_object()) {
                        for (auto it = payload["platforms"].begin(); it != payload["platforms"].end(); ++it) {
                            appendPlatformRow(it.key(), it.value());
                        }
                    } else if (payload["platforms"].is_array()) {
                        for (const auto& pf : payload["platforms"]) {
                            appendPlatformRow("", pf);
                        }
                    }
                }
                if (!truth_rows.empty()) {
                    for (const auto& tp : truth_table_paths_) {
                        tree_ptr_->setDataTableRows(tp, truth_rows);
                    }
                }
            }
        } catch (const std::exception& ex) {
            LOG_WARN("SimReplayExtension", std::string("解析环境流报文异常: ") + ex.what());
        }
    }

    // Legacy synthetic benchmark fallback (used only when no two-level subtrees are declared)
    void setupLegacySyntheticBindings(ResourceTree& tree) {
        sim_root_ = cfg_.value("simulator_root", "");
        truth_target_default_id_ = cfg_.value("truth_target_default_id", "探测目标");
        if (cfg_.contains("simulator_args") && cfg_["simulator_args"].is_array()) {
            for (const auto& a : cfg_["simulator_args"]) {
                if (a.is_string()) simulator_args_.push_back(a.get<std::string>());
            }
        }
        if (simulator_args_.empty()) {
            simulator_args_ = {"-m", "simulator", "--ipc"};
        }

        auto bindLegacyAttr = [&](const std::string& rel, const std::string& field, const std::string& dt, const nlohmann::json& dv) {
            std::string full = ctrl_path_ + "/" + rel;
            tree.registerAttribute(full, dt, dv, true);
            attr_field_paths_[field].push_back(full);
        };
        bindLegacyAttr("仿真进程状态", "engine_status", "String", "stopped");
        bindLegacyAttr("当前仿真时间秒", "sim_time_s", "Double", 0.0);
        bindLegacyAttr("当前想定阶段", "phase", "String", "未启动");
        bindLegacyAttr("累计仿真事件数", "event_count", "Int", 0);
        bindLegacyAttr("等速步进同步正常", "step_sync_ok", "Bool", true);
        bindLegacyAttr("最大单步计算耗时ms", "max_step_compute_ms", "Double", 0.0);

        if (cfg_.contains("truth_target_attributes") && cfg_["truth_target_attributes"].is_array()) {
            for (const auto& item : cfg_["truth_target_attributes"]) {
                if (!item.is_object()) continue;
                std::string aname = item.value("attr_name", "");
                if (aname.empty()) continue;
                std::string full = truth_path_ + "/" + aname;
                std::string dt = item.value("data_type", "Double");
                double dv = item.value("default_value", 0.0);
                double prec = item.value("precision", 100.0);
                tree.registerAttribute(full, dt, dv, true);
                truth_attr_bindings_.push_back({full, item.value("field", ""), dv, prec});
            }
        }
        tree.registerDataTable(truth_path_ + "/真值态势表", {
            {"平台名称", "String"}, {"角色类别", "String"}, {"东向真值m", "Double"},
            {"北向真值m", "Double"}, {"航向deg", "Double"}, {"航速mps", "Double"}, {"平台状态", "String"}
        });
        truth_table_paths_.push_back(truth_path_ + "/真值态势表");

        tree.registerDataTable(ctrl_path_ + "/仿真事件记录表", {
            {"仿真时间ms", "Int"}, {"事件编号", "String"}, {"事件类型", "String"},
            {"来源节点", "String"}, {"事件描述", "String"}
        });
        event_table_paths_.push_back({ctrl_path_ + "/仿真事件记录表", 150});

        tree.registerCommand(
            ctrl_path_ + "/启动仿真进程",
            {{"profile", "String", "normal", "想定配置"}, {"autostart", "Bool", true, "自动步进"}, {"auto_task", "Bool", false, "自动任务"}},
            [this](const nlohmann::json& args) -> CommandResult {
                bool ok = startLegacyStdioSim(args.value("profile", "normal"), args.value("autostart", true), args.value("auto_task", false));
                return {ok, ok ? "仿真进程已启动" : "仿真启动失败", args};
            },
            "启动本地测试用模拟源进程");
        tree.registerCommand(
            ctrl_path_ + "/停止仿真进程", {},
            [this](const nlohmann::json&) -> CommandResult {
                stopLegacyStdioSim();
                return {true, "仿真进程已停止", {}};
            },
            "停止本地测试用模拟源进程");
        tree.registerCommand(
            ctrl_path_ + "/设置仿真倍速",
            {{"rate", "Double", 2.0, "推进倍速"}},
            [this](const nlohmann::json& args) -> CommandResult {
                bool ok = sendLegacyStdioCommand("sim.set_rate", {{"rate", args.value("rate", 2.0)}});
                return {ok, ok ? "已更新推进倍速" : "模拟源未启动", args};
            },
            "调整模拟源倍速");
    }

    bool startLegacyStdioSim(const std::string& profile, bool autostart, bool auto_task) {
        stopLegacyStdioSim();
        std::lock_guard<std::mutex> lk(proc_mtx_);
        int in_pipe[2]{-1, -1}, out_pipe[2]{-1, -1};
        if (::pipe(in_pipe) < 0) return false;
        if (::pipe(out_pipe) < 0) { ::close(in_pipe[0]); ::close(in_pipe[1]); return false; }
        pid_t pid = ::fork();
        if (pid < 0) {
            ::close(in_pipe[0]); ::close(in_pipe[1]); ::close(out_pipe[0]); ::close(out_pipe[1]);
            return false;
        }
        if (pid == 0) {
            if (!sim_root_.empty() && ::chdir(sim_root_.c_str()) != 0) ::_exit(126);
            ::dup2(in_pipe[0], STDIN_FILENO);
            ::dup2(out_pipe[1], STDOUT_FILENO);
            int dn = ::open("/dev/null", O_WRONLY);
            if (dn >= 0) { ::dup2(dn, STDERR_FILENO); ::close(dn); }
            ::close(in_pipe[0]); ::close(in_pipe[1]); ::close(out_pipe[0]); ::close(out_pipe[1]);
            std::vector<std::string> argv_strs = {"python3"};
            argv_strs.insert(argv_strs.end(), simulator_args_.begin(), simulator_args_.end());
            argv_strs.push_back("--profile");
            argv_strs.push_back(profile);
            if (autostart) argv_strs.push_back("--autostart");
            if (auto_task) argv_strs.push_back("--crms-auto-task");
            std::vector<const char*> ptrs;
            for (const auto& s : argv_strs) ptrs.push_back(s.c_str());
            ptrs.push_back(nullptr);
            ::execvp("python3", const_cast<char* const*>(ptrs.data()));
            ::_exit(127);
        }
        ::close(in_pipe[0]); ::close(out_pipe[1]);
        stdin_fd_ = in_pipe[1]; stdout_fd_ = out_pipe[0]; sim_pid_ = pid;
        reader_running_.store(true);
        setBoundAttr("engine_status", autostart ? "running" : "ready");
        reader_thread_ = std::thread([this, fd = stdout_fd_]() {
            std::string buf;
            char chunk[4096];
            while (reader_running_.load()) {
                ssize_t n = ::read(fd, chunk, sizeof(chunk));
                if (n <= 0) break;
                buf.append(chunk, static_cast<std::size_t>(n));
                std::size_t pos = 0;
                while ((pos = buf.find('\n')) != std::string::npos) {
                    std::string line = buf.substr(0, pos);
                    buf.erase(0, pos + 1);
                    if (!line.empty()) handleSimEnvelopeLine(line);
                }
            }
        });
        return true;
    }

    void stopLegacyStdioSim() {
        reader_running_.store(false);
        {
            std::lock_guard<std::mutex> lk(proc_mtx_);
            if (stdin_fd_ >= 0) { ::close(stdin_fd_); stdin_fd_ = -1; }
            if (sim_pid_ > 0) {
                ::kill(sim_pid_, SIGTERM);
                int st = 0;
                ::waitpid(sim_pid_, &st, 0);
                sim_pid_ = -1;
            }
            if (stdout_fd_ >= 0) { ::close(stdout_fd_); stdout_fd_ = -1; }
        }
        if (reader_thread_.joinable()) reader_thread_.join();
    }

    bool sendLegacyStdioCommand(const std::string& cmd_type, const nlohmann::json& params) {
        std::lock_guard<std::mutex> lk(proc_mtx_);
        if (sim_pid_ <= 0 || stdin_fd_ < 0) return false;
        const std::string cid = generateUniqueId("simcmd");
        nlohmann::json env = {
            {"schema_version", "0.1"}, {"message_id", cid}, {"correlation_id", cid},
            {"run_id", "mock-stdio"}, {"source_id", "test_node"}, {"message_type", "control.command"},
            {"sim_time_ms", latest_sim_time_ms_.load()}, {"sequence", ++seq_},
            {"payload", {{"command_id", cid}, {"command_type", cmd_type}, {"parameters", params}}}
        };
        std::string line = env.dump() + "\n";
        return ::write(stdin_fd_, line.data(), line.size()) == static_cast<ssize_t>(line.size());
    }

    nlohmann::json cfg_;
    std::string node_name_;
    std::string ctrl_path_;
    std::string truth_path_;
    std::string gateway_host_ = "127.0.0.1";
    int gateway_port_ = 19090;
    bool use_gateway_mode_ = true;
    bool has_declarative_ = false;
    std::string truth_target_default_id_ = "目标";

    ResourceTree* tree_ptr_ = nullptr;
    std::unordered_map<std::string, std::vector<std::string>> attr_field_paths_;
    std::vector<std::pair<std::string, int>> event_table_paths_;
    std::vector<TruthAttrBinding> truth_attr_bindings_;
    std::vector<std::string> truth_table_paths_;

    std::mutex gw_mtx_;
    int gateway_fd_ = -1;
    std::atomic<bool> gateway_running_{false};
    std::thread gateway_thread_;

    std::mutex rpc_mtx_;
    std::condition_variable rpc_cv_;
    std::unordered_map<std::string, PendingRpcReply> pending_rpcs_;

    std::mutex proc_mtx_;
    std::string sim_root_;
    std::vector<std::string> simulator_args_;
    pid_t sim_pid_ = -1;
    int stdin_fd_ = -1;
    int stdout_fd_ = -1;
    std::atomic<bool> reader_running_{false};
    std::thread reader_thread_;

    std::atomic<int64_t> latest_sim_time_ms_{0};
    int64_t event_count_ = 0;
    uint64_t seq_ = 0;
    std::string active_run_id_;

    std::mutex step_sync_mtx_;
    int64_t last_snap_steady_ms_ = 0;
    int64_t last_snap_sim_ms_ = -1;
    double max_step_compute_ms_ = 0.0;
    bool sim_step_sync_ok_ = true;
};

}  // namespace thesis

THESIS_EXPORT_PLUGIN(thesis::SimReplayExtension)
