#include "plugin/extension_plugin.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {

std::string shellQuoteArg(const std::string& s) {
    std::string q = "'";
    for (char c : s) {
        if (c == '\'') q += "'\\''";
        else q += c;
    }
    q += "'";
    return q;
}

std::string replaceAll(std::string s, const std::string& from, const std::string& to) {
    if (from.empty()) return s;
    std::size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

std::pair<int, std::string> runShellCapture(const std::string& cmd) {
    FILE* pipe = ::popen(cmd.c_str(), "r");
    if (!pipe) return {-1, "popen failed"};
    std::array<char, 1024> buf{};
    std::string out;
    while (::fgets(buf.data(), static_cast<int>(buf.size()), pipe) != nullptr) {
        out += buf.data();
    }
    int status = ::pclose(pipe);
    int exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : status;
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return {exit_code, out};
}

bool probeTcpHostPort(const std::string& host, int port, int timeout_ms = 150) {
    if (port <= 0 || port > 65535) return false;
    const std::string eff_host = host.empty() ? "127.0.0.1" : host;
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    int flags = ::fcntl(fd, F_GETFL, 0);
    ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, eff_host.c_str(), &addr.sin_addr) <= 0) {
        hostent* he = ::gethostbyname(eff_host.c_str());
        if (he && he->h_addr_list[0]) {
            std::memcpy(&addr.sin_addr, he->h_addr_list[0], sizeof(in_addr));
        } else {
            ::close(fd);
            return false;
        }
    }

    int rc = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    bool ok = false;
    if (rc == 0) {
        ok = true;
    } else if (errno == EINPROGRESS) {
        pollfd pfd{};
        pfd.fd = fd;
        pfd.events = POLLOUT;
        if (::poll(&pfd, 1, timeout_ms) > 0) {
            int so_err = 0;
            socklen_t slen = sizeof(so_err);
            if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &slen) == 0 && so_err == 0) {
                ok = true;
            }
        }
    }
    ::close(fd);
    return ok;
}

struct ProbeEndpointSpec {
    std::string name;
    std::string host = "127.0.0.1";
    std::string app_slug;
    int cli_port = 0;
    int sim_port = 0;
};

struct TruthTargetAttrDef {
    std::string attr_name;
    std::string field;
    std::string data_type = "Double";
    nlohmann::json default_val = 0.0;
    double precision = 100.0;
};

}  // namespace

class SimReplayExtension final : public ITestExtensionPlugin {
public:
    ~SimReplayExtension() override { shutdown(); }

    std::string pluginName() const override { return "物理仿真与离线回放扩展动态库"; }

    bool initialize(const nlohmann::json& node_config, ResourceTree& tree) override {
        cfg_ = node_config;
        node_name_ = cfg_.value("name", "仿真节点");
        sim_root_ = cfg_.value("simulator_root", "");
        bridge_bin_ = cfg_.value("crms_bridge_bin",
                                 sim_root_.empty() ? "" : (sim_root_ + "/connector/control-bridge/build/crms-control-bridge"));
        const std::string ctrl_subtree = cfg_.value("control_subtree", "测试站组件/仿真运行控制");
        const std::string truth_subtree = cfg_.value("truth_subtree", "测试站组件/客观真值态势");
        ctrl_path_ = "/root/" + node_name_ + "/" + ctrl_subtree;
        truth_path_ = "/root/" + node_name_ + "/" + truth_subtree;
        tree_ptr_ = &tree;

        truth_target_default_id_ = cfg_.value("truth_target_default_id", "真值目标");

        if (cfg_.contains("simulator_args") && cfg_["simulator_args"].is_array()) {
            for (const auto& a : cfg_["simulator_args"]) {
                if (a.is_string()) simulator_args_.push_back(a.get<std::string>());
            }
        }
        if (simulator_args_.empty()) {
            simulator_args_ = {"-m", "simulator", "--ipc", "--no-record"};
        }

        if (cfg_.contains("truth_target_attributes") && cfg_["truth_target_attributes"].is_array()) {
            for (const auto& ta : cfg_["truth_target_attributes"]) {
                if (!ta.is_object()) continue;
                std::string aname = ta.value("attr_name", "");
                std::string field = ta.value("field", "");
                if (aname.empty() || field.empty()) continue;
                truth_attrs_.push_back({
                    aname,
                    field,
                    ta.value("data_type", "Double"),
                    ta.contains("default_value") ? ta["default_value"] : nlohmann::json(0.0),
                    ta.value("precision", 100.0)
                });
            }
        }
        if (truth_attrs_.empty()) {
            truth_attrs_ = {
                {"目标东向真值m", "east_m", "Double", 0.0, 100.0},
                {"目标北向真值m", "north_m", "Double", 0.0, 100.0},
                {"目标航速mps", "speed_mps", "Double", 0.0, 100.0}
            };
        }

        tree.registerAttribute(ctrl_path_ + "/仿真进程状态", "String", "stopped", true);
        tree.registerAttribute(ctrl_path_ + "/当前仿真时间秒", "Double", 0.0, true);
        tree.registerAttribute(ctrl_path_ + "/当前想定阶段", "String", "未启动", true);
        tree.registerAttribute(ctrl_path_ + "/已接入CRMS节点数", "Int", 0, true);
        tree.registerAttribute(ctrl_path_ + "/累计仿真事件数", "Int", 0, true);
        tree.registerAttribute(ctrl_path_ + "/等速步进同步正常", "Bool", true, true);
        tree.registerAttribute(ctrl_path_ + "/最大单步计算耗时ms", "Double", 0.0, true);

        for (const auto& ta : truth_attrs_) {
            tree.registerAttribute(truth_path_ + "/" + ta.attr_name, ta.data_type, ta.default_val, true);
        }

        tree.registerDataTable(truth_path_ + "/真值态势表", {
            {"平台名称", "String"},
            {"角色类别", "String"},
            {"东向真值m", "Double"},
            {"北向真值m", "Double"},
            {"航向deg", "Double"},
            {"航速mps", "Double"},
            {"平台状态", "String"}
        });

        tree.registerDataTable(ctrl_path_ + "/仿真事件记录表", {
            {"仿真时间ms", "Int"},
            {"事件编号", "String"},
            {"事件类型", "String"},
            {"来源节点", "String"},
            {"事件描述", "String"}
        });

        setupCommands(tree);
        sim_mirror_port_ = cfg_.value("sim_mirror_port", 0);
        if (sim_mirror_port_ > 0) {
            startMirrorServer(sim_mirror_port_);
        }
        return true;
    }

    void pollRefresh(ResourceTree& tree) override {
        std::lock_guard<std::mutex> lk(proc_mtx_);
        if (sim_pid_ > 0) {
            int status = 0;
            pid_t w = ::waitpid(sim_pid_, &status, WNOHANG);
            if (w == sim_pid_) {
                sim_pid_ = -1;
                tree.setAttributeValue(ctrl_path_ + "/仿真进程状态", "stopped");
            }
        }
    }

    void shutdown() override {
        stopSimDaemon();
        stopMirrorServer();
    }

private:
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

    void resetStepSyncTracking() {
        {
            std::lock_guard<std::mutex> lk(step_sync_mtx_);
            last_snap_steady_ms_ = 0;
            last_snap_sim_ms_ = -1;
            max_step_compute_ms_ = 0.0;
            sim_step_sync_ok_ = true;
        }
        if (tree_ptr_) {
            tree_ptr_->setAttributeValue(ctrl_path_ + "/等速步进同步正常", true);
            tree_ptr_->setAttributeValue(ctrl_path_ + "/最大单步计算耗时ms", 0.0);
        }
    }

    void resetLocalSimAttributes() {
        latest_sim_time_ms_.store(0);
        event_count_ = 0;
        active_run_id_.clear();
        resetStepSyncTracking();
        if (tree_ptr_) {
            tree_ptr_->setAttributeValue(ctrl_path_ + "/仿真进程状态", "stopped");
            tree_ptr_->setAttributeValue(ctrl_path_ + "/当前仿真时间秒", 0.0);
            tree_ptr_->setAttributeValue(ctrl_path_ + "/当前想定阶段", "未启动");
            tree_ptr_->setAttributeValue(ctrl_path_ + "/已接入CRMS节点数", 0);
            tree_ptr_->setAttributeValue(ctrl_path_ + "/累计仿真事件数", 0);
            for (const auto& ta : truth_attrs_) {
                tree_ptr_->setAttributeValue(truth_path_ + "/" + ta.attr_name, ta.default_val);
            }
            tree_ptr_->setDataTableRows(ctrl_path_ + "/仿真事件记录表", {});
            tree_ptr_->setDataTableRows(truth_path_ + "/真值态势表", {});
        }
    }

    bool waitConfiguredClusterReady(const nlohmann::json& readiness_cfg,
                                    const std::string& variant,
                                    int timeout_ms,
                                    std::string& detail_out) {
        std::vector<ProbeEndpointSpec> probe_nodes;
        if (readiness_cfg.contains("probe_nodes") && readiness_cfg["probe_nodes"].is_array()) {
            for (const auto& item : readiness_cfg["probe_nodes"]) {
                if (!item.is_object()) continue;
                ProbeEndpointSpec ep;
                ep.name = item.value("name", "");
                ep.host = item.value("host", "127.0.0.1");
                ep.app_slug = item.value("app_slug", item.value("slug", "node"));
                ep.cli_port = item.value("cli_port", 0);
                ep.sim_port = item.value("sim_port", 0);
                if (!ep.name.empty() && ep.cli_port > 0) {
                    probe_nodes.push_back(std::move(ep));
                }
            }
        }
        if (probe_nodes.empty()) {
            detail_out = "集群环境重置脚本执行完成";
            return true;
        }

        std::string focus_host;
        if (readiness_cfg.contains("variant_focus_nodes") && readiness_cfg["variant_focus_nodes"].is_object()) {
            focus_host = readiness_cfg["variant_focus_nodes"].value(variant, "");
        }
        const std::string extra_query_rel = readiness_cfg.value("focus_node_extra_query", "");
        const std::string extra_label = readiness_cfg.value("focus_node_extra_label", "FocusService");
        const std::string ready_tpl = readiness_cfg.value(
            "ready_summary_template", "受控节点与业务服务已全部恢复就绪 (variant=${variant})");

        const int64_t deadline = nowSteadyMs() + std::max(5000, timeout_ms);
        const int expected_peers = static_cast<int>(probe_nodes.size()) - 1;

        std::string last_pending = "waiting for ports";
        while (nowSteadyMs() < deadline) {
            bool all_ports_up = true;
            for (const auto& ep : probe_nodes) {
                const bool sim_ok = (ep.sim_port <= 0) || probeTcpHostPort(ep.host, ep.sim_port, 600);
                const bool cli_ok = probeTcpHostPort(ep.host, ep.cli_port, 600);
                if (!sim_ok || !cli_ok) {
                    all_ports_up = false;
                    last_pending = ep.name + " SimAdapter/CLI 端口未就绪";
                    break;
                }
            }
            if (!all_ports_up) {
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
                continue;
            }

            if (bridge_bin_.empty()) {
                detail_out = replaceAll(ready_tpl, "${variant}", variant);
                return true;
            }

            bool all_services_up = true;
            for (const auto& ep : probe_nodes) {
                const bool is_focus = (!focus_host.empty() && focus_host == ep.name && !extra_query_rel.empty());
                std::ostringstream cmd;
                cmd << shellQuoteArg(bridge_bin_)
                    << " --host " << shellQuoteArg(ep.host)
                    << " --port " << ep.cli_port
                    << " --app-name " << shellQuoteArg(std::string("thesis_obs_") + ep.app_slug)
                    << " --timeout-ms 2500"
                    << " --cmd " << shellQuoteArg("RETRIEVE FROM /root/global;")
                    << " --cmd " << shellQuoteArg("RETRIEVE FROM /root/" + ep.name + "/业务服务/服务在线;");
                if (is_focus) {
                    cmd << " --cmd " << shellQuoteArg("RETRIEVE FROM /root/" + ep.name + "/" + extra_query_rel + ";");
                }
                cmd << " 2>/dev/null";

                auto [rc, out] = runShellCapture(cmd.str());
                if (rc != 0 || out.empty()) {
                    all_services_up = false;
                    last_pending = ep.name + " 协议桥接查询尚未就绪";
                    break;
                }

                try {
                    auto j = nlohmann::json::parse(out);
                    if (!j.contains("results") || !j["results"].is_array() || j["results"].size() < 2) {
                        all_services_up = false;
                        last_pending = ep.name + " 返回结构不完整";
                        break;
                    }

                    if (expected_peers > 0) {
                        int live_peers = 0;
                        const auto& r_global = j["results"][0];
                        if (r_global.value("ok", false) &&
                            r_global.contains("responses") && !r_global["responses"].empty()) {
                            const auto& gc = r_global["responses"][0].value("content", nlohmann::json::object());
                            if (gc.contains("neighborLiveness") && gc["neighborLiveness"].is_object()) {
                                for (const auto& peer : probe_nodes) {
                                    if (peer.name == ep.name) continue;
                                    if (gc["neighborLiveness"].value(peer.name, false)) {
                                        ++live_peers;
                                    }
                                }
                            }
                        }
                        if (live_peers < expected_peers) {
                            all_services_up = false;
                            last_pending = ep.name + " 邻居同步中 (" + std::to_string(live_peers) + "/" +
                                           std::to_string(expected_peers) + ")";
                            break;
                        }
                    }

                    int64_t svc_online = 0;
                    const auto& r_svc = j["results"][1];
                    if (r_svc.value("ok", false) &&
                        r_svc.contains("responses") && !r_svc["responses"].empty()) {
                        const auto& sc = r_svc["responses"][0].value("content", nlohmann::json::object());
                        if (sc.contains("value") && sc["value"].is_number()) {
                            svc_online = sc["value"].get<int64_t>();
                        }
                    }
                    if (svc_online != 1) {
                        all_services_up = false;
                        last_pending = ep.name + " 业务服务尚未在线";
                        break;
                    }

                    if (is_focus && j["results"].size() >= 3) {
                        int64_t fpid = 0;
                        const auto& r_fus = j["results"][2];
                        if (r_fus.value("ok", false) &&
                            r_fus.contains("responses") && !r_fus["responses"].empty()) {
                            const auto& fc = r_fus["responses"][0].value("content", nlohmann::json::object());
                            if (fc.contains("value") && fc["value"].is_number()) {
                                fpid = fc["value"].get<int64_t>();
                            }
                        }
                        if (fpid <= 0) {
                            all_services_up = false;
                            last_pending = focus_host + " " + extra_label + " 尚未就绪";
                            break;
                        }
                    }
                } catch (...) {
                    all_services_up = false;
                    last_pending = ep.name + " JSON 解析等待重试";
                    break;
                }
            }

            if (all_services_up) {
                detail_out = replaceAll(ready_tpl, "${variant}", variant);
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(400));
        }

        detail_out = "等待集群恢复超时: " + last_pending;
        return false;
    }

    bool startSimDaemon(const std::string& profile, bool autostart, bool auto_task) {
        stopSimDaemon();

        std::lock_guard<std::mutex> lk(proc_mtx_);
        int in_pipe[2]{-1, -1};
        int out_pipe[2]{-1, -1};
        {
            bool has_mirror_clients = false;
            {
                std::lock_guard<std::mutex> lk(mirror_mtx_);
                pruneClosedMirrorClientsLocked();
                has_mirror_clients = !mirror_clients_.empty();
            }
            if (has_mirror_clients) {
                broadcastMirrorStatus("external_session_start",
                                      "外部测试编排系统即将启动物理仿真，正在切换实时镜像流",
                                      true);
                std::this_thread::sleep_for(std::chrono::milliseconds(120));
            }
        }
        if (::pipe(in_pipe) < 0) return false;
        if (::pipe(out_pipe) < 0) {
            ::close(in_pipe[0]); ::close(in_pipe[1]);
            return false;
        }

        pid_t pid = ::fork();
        if (pid < 0) {
            ::close(in_pipe[0]); ::close(in_pipe[1]);
            ::close(out_pipe[0]); ::close(out_pipe[1]);
            return false;
        }
        if (pid == 0) {
            if (!sim_root_.empty() && ::chdir(sim_root_.c_str()) != 0) {
                ::_exit(126);
            }
            ::dup2(in_pipe[0], STDIN_FILENO);
            ::dup2(out_pipe[1], STDOUT_FILENO);
            int devnull = ::open("/dev/null", O_WRONLY);
            if (devnull >= 0) {
                ::dup2(devnull, STDERR_FILENO);
                ::close(devnull);
            }
            ::close(in_pipe[0]); ::close(in_pipe[1]);
            ::close(out_pipe[0]); ::close(out_pipe[1]);

            std::vector<std::string> argv_strs = {"python3"};
            argv_strs.insert(argv_strs.end(), simulator_args_.begin(), simulator_args_.end());
            argv_strs.push_back("--profile");
            argv_strs.push_back(profile);
            if (autostart) argv_strs.push_back("--autostart");
            if (auto_task) argv_strs.push_back("--crms-auto-task");

            std::vector<const char*> argv_ptrs;
            argv_ptrs.reserve(argv_strs.size() + 1);
            for (const auto& s : argv_strs) argv_ptrs.push_back(s.c_str());
            argv_ptrs.push_back(nullptr);

            ::execvp("python3", const_cast<char* const*>(argv_ptrs.data()));
            ::_exit(127);
        }

        ::close(in_pipe[0]);
        ::close(out_pipe[1]);
        stdin_fd_ = in_pipe[1];
        stdout_fd_ = out_pipe[0];
        sim_pid_ = pid;
        reader_running_.store(true);
        event_count_ = 0;
        resetStepSyncTracking();

        if (tree_ptr_) {
            tree_ptr_->setAttributeValue(ctrl_path_ + "/仿真进程状态", autostart ? "running" : "ready");
            tree_ptr_->setDataTableRows(ctrl_path_ + "/仿真事件记录表", {});
        }

        broadcastMirrorStatus("external_session_start",
                              "外部测试编排系统已启动新一轮物理仿真 (PID=" + std::to_string(pid) + ")",
                              true);
        ensureSimDesktopGuiOpenIfConfigured();

        reader_thread_ = std::thread(&SimReplayExtension::stdoutReaderLoop, this, stdout_fd_);
        LOG_INFO("SimReplayExtension", "已启动联合仿真引擎 IPC 守护进程, PID=" + std::to_string(pid));
        return true;
    }

    void stopSimDaemon() {
        const bool was_running = (sim_pid_ > 0);
        reader_running_.store(false);
        {
            std::lock_guard<std::mutex> lk(proc_mtx_);
            if (stdin_fd_ >= 0) { ::close(stdin_fd_); stdin_fd_ = -1; }
            if (sim_pid_ > 0) {
                ::kill(sim_pid_, SIGTERM);
                int status = 0;
                ::waitpid(sim_pid_, &status, 0);
                sim_pid_ = -1;
            }
            if (stdout_fd_ >= 0) { ::close(stdout_fd_); stdout_fd_ = -1; }
        }
        if (reader_thread_.joinable()) {
            reader_thread_.join();
        }
        if (was_running) {
            broadcastMirrorStatus("external_session_idle",
                                  "外部测试编排回合已收束（保留末帧三维战场态势）",
                                  false);
        }
        if (tree_ptr_) {
            tree_ptr_->setAttributeValue(ctrl_path_ + "/仿真进程状态", "stopped");
            tree_ptr_->setAttributeValue(ctrl_path_ + "/已接入CRMS节点数", 0);
        }
    }

    bool sendSimCommand(const std::string& command_type,
                        const nlohmann::json& parameters = nlohmann::json::object(),
                        const std::string& target_platform_id = "") {
        std::lock_guard<std::mutex> lk(proc_mtx_);
        if (sim_pid_ <= 0 || stdin_fd_ < 0) return false;

        ++seq_;
        const std::string cmd_id = generateUniqueId("simcmd");
        nlohmann::json env = {
            {"schema_version", "0.1"},
            {"message_id", cmd_id},
            {"correlation_id", cmd_id},
            {"run_id", active_run_id_.empty() ? "thesis-sim-ipc" : active_run_id_},
            {"source_id", "thesis_test_node"},
            {"message_type", "control.command"},
            {"sim_time_ms", latest_sim_time_ms_.load()},
            {"timestamp_utc", "2026-12-22T00:00:00Z"},
            {"sequence", seq_},
            {"payload", {
                {"command_id", cmd_id},
                {"command_type", command_type},
                {"command_source", "thesis_test_node"},
                {"target_platform_id", target_platform_id.empty() ? nlohmann::json(nullptr) : nlohmann::json(target_platform_id)},
                {"parameters", parameters}
            }}
        };
        std::string line = env.dump() + "\n";
        ssize_t n = ::write(stdin_fd_, line.data(), line.size());
        return n == static_cast<ssize_t>(line.size());
    }

    void stdoutReaderLoop(int fd) {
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
    }

    void handleSimEnvelopeLine(const std::string& line) {
        if (!tree_ptr_) return;
        try {
            nlohmann::json env = nlohmann::json::parse(line);

            if (env.contains("run_id") && env["run_id"].is_string()) {
                active_run_id_ = env["run_id"].get<std::string>();
            }
            if (env.contains("sim_time_ms") && env["sim_time_ms"].is_number_integer()) {
                latest_sim_time_ms_.store(env["sim_time_ms"].get<int64_t>());
            }

            const std::string mtype = safeStr(env, "message_type", "");
            broadcastMirrorRawLine(line, mtype == "sim.snapshot");
            const auto payload = (env.contains("payload") && env["payload"].is_object())
                                     ? env["payload"]
                                     : nlohmann::json::object();

            if (mtype == "sim.process_status") {
                std::string pst = safeStr(payload, "status", "running");
                if (pst != "warning") {
                    tree_ptr_->setAttributeValue(ctrl_path_ + "/仿真进程状态", pst);
                }
                return;
            }

            if (mtype == "sim.event") {
                ++event_count_;
                tree_ptr_->setAttributeValue(ctrl_path_ + "/累计仿真事件数", event_count_);
                int64_t sim_ms = (env.contains("sim_time_ms") && env["sim_time_ms"].is_number_integer())
                                     ? env["sim_time_ms"].get<int64_t>()
                                     : 0;
                tree_ptr_->appendDataTableRow(ctrl_path_ + "/仿真事件记录表", {
                    {"仿真时间ms", sim_ms},
                    {"事件编号", safeStr(payload, "event_id", "")},
                    {"事件类型", safeStr(payload, "event_type", "")},
                    {"来源节点", safeStr(env, "source_id", "")},
                    {"事件描述", safeStr(payload, "label", "")}
                }, 150);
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

                tree_ptr_->setAttributeValue(ctrl_path_ + "/当前仿真时间秒", std::round(sim_s * 100.0) / 100.0);
                tree_ptr_->setAttributeValue(ctrl_path_ + "/当前想定阶段", safeStr(payload, "phase", ""));
                bool paused = false;
                if (payload.contains("clock") && payload["clock"].is_object() &&
                    payload["clock"].contains("paused") && payload["clock"]["paused"].is_boolean()) {
                    paused = payload["clock"]["paused"].get<bool>();
                    tree_ptr_->setAttributeValue(ctrl_path_ + "/仿真进程状态",
                                                 paused ? "paused" : "running");
                }

                {
                    std::lock_guard<std::mutex> lk(step_sync_mtx_);
                    if (paused) {
                        last_snap_steady_ms_ = 0;
                        last_snap_sim_ms_ = -1;
                    } else {
                        const int64_t now_steady_ms = nowSteadyMs();
                        if (last_snap_steady_ms_ > 0 && last_snap_sim_ms_ >= 0 && cur_sim_ms >= last_snap_sim_ms_) {
                            const double wall_dt_ms =
                                static_cast<double>(std::max<int64_t>(0, now_steady_ms - last_snap_steady_ms_));
                            const int64_t sim_dt_ms = cur_sim_ms - last_snap_sim_ms_;
                            if (sim_dt_ms > 0) {
                                last_snap_steady_ms_ = now_steady_ms;
                                last_snap_sim_ms_ = cur_sim_ms;
                                max_step_compute_ms_ = std::max(max_step_compute_ms_, wall_dt_ms);
                                tree_ptr_->setAttributeValue(
                                    ctrl_path_ + "/最大单步计算耗时ms",
                                    std::round(max_step_compute_ms_ * 100.0) / 100.0);

                                const double max_allowed_step_wall_ms = cfg_.value("sim_step_max_wall_ms", 3000.0);
                                const double step_limit_ms = std::max(
                                    max_allowed_step_wall_ms,
                                    static_cast<double>(sim_dt_ms) * 3.5 + 1500.0);
                                if (wall_dt_ms > step_limit_ms) {
                                    sim_step_sync_ok_ = false;
                                }
                                if (cfg_.value("enforce_1x_rate_check", false)) {
                                    const double ratio_tol = cfg_.value("sim_1x_ratio_tolerance", 0.75);
                                    const double sim_dt_d = static_cast<double>(sim_dt_ms);
                                    if (sim_dt_d >= 100.0 &&
                                        std::fabs(wall_dt_ms - sim_dt_d) > std::max(500.0, sim_dt_d * ratio_tol)) {
                                        sim_step_sync_ok_ = false;
                                    }
                                }
                                tree_ptr_->setAttributeValue(ctrl_path_ + "/等速步进同步正常", sim_step_sync_ok_);
                            }
                        } else {
                            last_snap_steady_ms_ = now_steady_ms;
                            last_snap_sim_ms_ = cur_sim_ms;
                        }
                    }
                }
                if (payload.contains("business_output") && payload["business_output"].is_object()) {
                    const auto& bo = payload["business_output"];
                    if (bo.contains("connected_nodes") && bo["connected_nodes"].is_array()) {
                        tree_ptr_->setAttributeValue(ctrl_path_ + "/已接入CRMS节点数",
                                                     static_cast<int64_t>(bo["connected_nodes"].size()));
                    }
                }

                std::vector<nlohmann::json> truth_rows;
                if (payload.contains("truth_target") && payload["truth_target"].is_object()) {
                    const auto& tt = payload["truth_target"];
                    double east = 0.0, north = 0.0;
                    extractEastNorth(tt, east, north);
                    double spd = safeDouble(tt, "speed_mps", 0.0);
                    double hdg = safeDouble(tt, "heading_deg", 0.0);

                    for (const auto& ta : truth_attrs_) {
                        double val = 0.0;
                        if (ta.field == "east_m") val = east;
                        else if (ta.field == "north_m") val = north;
                        else if (ta.field == "speed_mps") val = spd;
                        else if (ta.field == "heading_deg") val = hdg;
                        else val = safeDouble(tt, ta.field, 0.0);
                        double rounded = (ta.precision > 0.0) ? (std::round(val * ta.precision) / ta.precision) : val;
                        tree_ptr_->setAttributeValue(truth_path_ + "/" + ta.attr_name, rounded);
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
                    tree_ptr_->setDataTableRows(truth_path_ + "/真值态势表", truth_rows);
                }
            }
        } catch (const std::exception& ex) {
            LOG_WARN("SimReplayExtension", std::string("解析仿真快照行异常: ") + ex.what());
        }
    }

    void setupCommands(ResourceTree& tree) {
        if (cfg_.contains("cluster_readiness") && cfg_["cluster_readiness"].is_object()) {
            const auto rcfg = cfg_["cluster_readiness"];
            const std::string reset_cmd_name = rcfg.value("reset_command_name", "");
            if (!reset_cmd_name.empty()) {
                const int reset_tmo_ms = rcfg.value("reset_timeout_ms", 90000);
                const std::string reset_desc = rcfg.value("reset_command_description", "重置实验环境并等待集群恢复就绪");
                const std::string var_def = rcfg.value("variant_default", "");
                const std::string var_desc = rcfg.value("variant_description", "部署方案变体");

                tree.registerCommand(
                    ctrl_path_ + "/" + reset_cmd_name,
                    {
                        {"variant", "String", var_def, var_desc},
                        {"wait_timeout_ms", "Int", 45000, "等待受控节点业务服务收敛超时时间 (ms)"}
                    },
                    [this, rcfg, var_def](const nlohmann::json& args) -> CommandResult {
                        std::string variant = args.value("variant", var_def);
                        if (rcfg.contains("variant_focus_nodes") && rcfg["variant_focus_nodes"].is_object() &&
                            !rcfg["variant_focus_nodes"].empty() &&
                            !rcfg["variant_focus_nodes"].contains(variant)) {
                            return {false, "非法部署方案 variant: " + variant, {}};
                        }
                        int wait_tmo_ms = args.value("wait_timeout_ms", 45000);

                        stopSimDaemon();
                        resetLocalSimAttributes();

                        const std::string reset_script = rcfg.value("reset_script", "");
                        if (!reset_script.empty()) {
                            std::ostringstream cmd;
                            if (!sim_root_.empty()) {
                                cmd << "cd " << shellQuoteArg(sim_root_) << " && ";
                            }
                            cmd << "bash " << shellQuoteArg(reset_script);
                            if (rcfg.contains("reset_script_args") && rcfg["reset_script_args"].is_array()) {
                                for (const auto& a : rcfg["reset_script_args"]) {
                                    if (!a.is_string()) continue;
                                    cmd << " " << shellQuoteArg(replaceAll(a.get<std::string>(), "${variant}", variant));
                                }
                            }
                            cmd << " 2>&1";
                            LOG_INFO("SimReplayExtension", "开始重置实验环境 (variant=" + variant + ")...");
                            auto [rc, script_out] = runShellCapture(cmd.str());
                            if (rc != 0 && script_out.find("address already in use") != std::string::npos) {
                                LOG_WARN("SimReplayExtension",
                                         "重置容器时遇到宿主机临时端口占用 (address already in use)，1.2s 后自动重试一次...");
                                std::this_thread::sleep_for(std::chrono::milliseconds(1200));
                                auto retry_res = runShellCapture(cmd.str());
                                rc = retry_res.first;
                                script_out = retry_res.second;
                            }
                            if (rc != 0) {
                                return {
                                    false,
                                    "执行重置脚本失败 (rc=" + std::to_string(rc) + "): " + script_out,
                                    {{"variant", variant}, {"rc", rc}, {"output", script_out}}
                                };
                            }

                            std::string ready_detail;
                            bool ready = waitConfiguredClusterReady(rcfg, variant, wait_tmo_ms, ready_detail);
                            return {
                                ready,
                                ready_detail,
                                {{"variant", variant}, {"ready", ready}, {"reset_output", script_out}}
                            };
                        }

                        std::string ready_detail;
                        bool ready = waitConfiguredClusterReady(rcfg, variant, wait_tmo_ms, ready_detail);
                        return {ready, ready_detail, {{"variant", variant}, {"ready", ready}}};
                    },
                    reset_desc,
                    {},
                    reset_tmo_ms);
            }
        }

        const std::string prof_desc = cfg_.value("profile_param_description", "想定配置名称");
        tree.registerCommand(
            ctrl_path_ + "/启动仿真进程",
            {
                {"profile", "String", "normal", prof_desc},
                {"autostart", "Bool", true, "启动后立即推进仿真时钟"},
                {"auto_task", "Bool", false, "是否自动触发初始协同任务"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                std::string prof = args.value("profile", "normal");
                bool autostart = args.value("autostart", true);
                bool auto_task = args.value("auto_task", false);
                bool ok = startSimDaemon(prof, autostart, auto_task);
                return {ok, ok ? ("联合仿真进程已启动 (profile=" + prof + ")") : "启动联合仿真进程失败",
                        {{"profile", prof}, {"autostart", autostart}}};
            },
            "以 JSON Lines IPC 模式启动物理环境仿真引擎并接入被测节点");

        tree.registerCommand(
            ctrl_path_ + "/停止仿真进程", {},
            [this](const nlohmann::json&) -> CommandResult {
                stopSimDaemon();
                return {true, "联合仿真进程已停止", {}};
            },
            "停止运行中的物理环境仿真进程");

        tree.registerCommand(
            ctrl_path_ + "/暂停仿真推进", {},
            [this](const nlohmann::json&) -> CommandResult {
                bool ok = sendSimCommand("sim.pause");
                return {ok, ok ? "已发送暂停仿真指令" : "仿真进程未启动", {}};
            },
            "暂停仿真时钟推进");

        tree.registerCommand(
            ctrl_path_ + "/继续仿真推进", {},
            [this](const nlohmann::json&) -> CommandResult {
                bool ok = sendSimCommand("sim.resume");
                return {ok, ok ? "已发送继续仿真指令" : "仿真进程未启动", {}};
            },
            "恢复仿真时钟推进");

        tree.registerCommand(
            ctrl_path_ + "/重置仿真场景",
            {{"profile", "String", "normal", "重置后使用的想定配置"}},
            [this](const nlohmann::json& args) -> CommandResult {
                std::string prof = args.value("profile", "normal");
                bool ok = sendSimCommand("sim.reset", {{"profile", prof}});
                if (ok) {
                    resetStepSyncTracking();
                }
                return {ok, ok ? ("已重置仿真场景: " + prof) : "仿真进程未启动", {}};
            },
            "将仿真世界时钟与全部平台真值姿态重置到初始状态");

        tree.registerCommand(
            ctrl_path_ + "/设置仿真倍速",
            {{"rate", "Double", 2.0, "仿真推进倍速 (如 1.0, 2.0, 4.0, 12.0)"}},
            [this](const nlohmann::json& args) -> CommandResult {
                double rate = args.value("rate", 2.0);
                bool ok = sendSimCommand("sim.set_rate", {{"rate", rate}});
                return {ok, ok ? ("已设置仿真倍速: " + std::to_string(rate) + "x") : "仿真进程未启动",
                        {{"rate", rate}}};
            },
            "动态调整仿真时钟推进倍速");

        // Config-driven simulation fault commands
        if (cfg_.contains("fault_commands") && cfg_["fault_commands"].is_array()) {
            for (const auto& fc : cfg_["fault_commands"]) {
                if (!fc.is_object()) continue;
                const std::string fname = fc.value("name", "");
                const std::string cmd_type = fc.value("sim_command_type", "");
                const std::string fdesc = fc.value("description", "触发仿真环境预置故障条件");
                const std::string ok_msg = fc.value("success_message", "已向仿真环境注入故障条件");
                if (fname.empty() || cmd_type.empty()) continue;

                const std::string f_se = fc.value("side_effect", "non_idempotent");
                tree.registerCommand(
                    ctrl_path_ + "/" + fname, {},
                    [this, cmd_type, ok_msg](const nlohmann::json&) -> CommandResult {
                        bool ok = sendSimCommand(cmd_type);
                        return {ok, ok ? ok_msg : "仿真进程未启动", {}};
                    },
                    fdesc,
                    {ctrl_path_ + "/" + fname},
                    30000,
                    f_se);
            }
        }

        tree.registerCommand(
            ctrl_path_ + "/清除仿真故障", {},
            [this](const nlohmann::json&) -> CommandResult {
                bool ok = sendSimCommand("fault.clear");
                return {ok, ok ? "已清除仿真环境故障条件" : "仿真进程未启动", {}};
            },
            "清除仿真环境中的注入故障条件");

        tree.registerCommand(
            ctrl_path_ + "/加载离线回放数据包",
            {{"replay_path", "String", "", "离线回放 JSONL 数据包文件路径"}},
            [this](const nlohmann::json& args) -> CommandResult {
                std::string rpath = args.value("replay_path", "");
                if (rpath.empty()) return {false, "replay_path 不能为空", {}};
                bool ok = sendSimCommand("replay.load", {{"path", rpath}, {"records_path", rpath}});
                return {ok, ok ? ("已加载离线回放数据包: " + rpath) : "仿真进程未启动", {{"path", rpath}}};
            },
            "加载离线采集的数据包开展确定性回放验证");
    }

    nlohmann::json cfg_;
    std::string node_name_;
    std::string sim_root_;
    std::string bridge_bin_;
    std::string ctrl_path_;
    std::string truth_path_;
    std::string truth_target_default_id_;
    std::vector<std::string> simulator_args_;
    std::vector<TruthTargetAttrDef> truth_attrs_;
    ResourceTree* tree_ptr_ = nullptr;

    std::mutex proc_mtx_;
    pid_t sim_pid_ = -1;
    int stdin_fd_ = -1;
    int stdout_fd_ = -1;
    int64_t seq_ = 0;
    int64_t event_count_ = 0;
    std::string active_run_id_;
    std::atomic<int64_t> latest_sim_time_ms_{0};
    std::atomic<bool> reader_running_{false};
    std::thread reader_thread_;

    std::mutex step_sync_mtx_;
    int64_t last_snap_steady_ms_ = 0;
    int64_t last_snap_sim_ms_ = -1;
    double max_step_compute_ms_ = 0.0;
    bool sim_step_sync_ok_ = true;

    int sim_mirror_port_ = 0;
    int mirror_listen_fd_ = -1;
    std::atomic<bool> mirror_running_{false};
    std::thread mirror_accept_thread_;
    std::mutex mirror_mtx_;
    std::vector<int> mirror_clients_;
    std::string latest_snapshot_line_;

    void startMirrorServer(int port) {
        if (port <= 0 || mirror_running_.load()) return;
        int lfd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (lfd < 0) return;
        int opt = 1;
        ::setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port));
        ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        if (::bind(lfd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 ||
            ::listen(lfd, 8) != 0) {
            LOG_WARN("SimReplayExtension", "无法绑定本地三维仿真快照镜像端口: " + std::to_string(port));
            ::close(lfd);
            return;
        }
        mirror_listen_fd_ = lfd;
        mirror_running_.store(true);
        mirror_accept_thread_ = std::thread([this, port]() {
            LOG_INFO("SimReplayExtension", "三维仿真界面实时快照镜像服务已启动: 127.0.0.1:" + std::to_string(port));
            while (mirror_running_.load()) {
                pollfd pfd{};
                pfd.fd = mirror_listen_fd_;
                pfd.events = POLLIN;
                int pr = ::poll(&pfd, 1, 250);
                if (pr <= 0) continue;
                sockaddr_in caddr{};
                socklen_t clen = sizeof(caddr);
                int cfd = ::accept4(mirror_listen_fd_, reinterpret_cast<sockaddr*>(&caddr), &clen,
                                    SOCK_NONBLOCK | SOCK_CLOEXEC);
                if (cfd < 0) continue;

                nlohmann::json hello = {
                    {"schema_version", "0.1"},
                    {"message_id", generateUniqueId("mirror")},
                    {"correlation_id", "mirror_hello"},
                    {"run_id", active_run_id_.empty() ? "thesis-mirror" : active_run_id_},
                    {"source_id", "thesis_test_node"},
                    {"message_type", "sim.process_status"},
                    {"sim_time_ms", latest_sim_time_ms_.load()},
                    {"timestamp_utc", "2026-12-24T00:00:00Z"},
                    {"sequence", 0},
                    {"payload", {
                        {"status", "mirror_connected"},
                        {"session_active", (sim_pid_ > 0)},
                        {"detail", (sim_pid_ > 0)
                            ? ("已接入测试编排系统实时仿真镜像流 (127.0.0.1:" + std::to_string(port) + ")")
                            : ("测试编排系统镜像通道已就绪 (空闲待命，当前为独立三维仿真模式)")}
                    }}
                };
                std::string welcome = hello.dump() + "\n";
                {
                    std::lock_guard<std::mutex> lk(mirror_mtx_);
                    if (sim_pid_ > 0 && !latest_snapshot_line_.empty()) {
                        welcome += latest_snapshot_line_ + "\n";
                    }
                    (void)::send(cfd, welcome.data(), welcome.size(), MSG_DONTWAIT | MSG_NOSIGNAL);
                    mirror_clients_.push_back(cfd);
                }
            }
        });
    }

    void stopMirrorServer() {
        mirror_running_.store(false);
        if (mirror_listen_fd_ >= 0) {
            ::shutdown(mirror_listen_fd_, SHUT_RDWR);
            ::close(mirror_listen_fd_);
            mirror_listen_fd_ = -1;
        }
        if (mirror_accept_thread_.joinable()) {
            mirror_accept_thread_.join();
        }
        std::lock_guard<std::mutex> lk(mirror_mtx_);
        for (int fd : mirror_clients_) {
            if (fd >= 0) ::close(fd);
        }
        mirror_clients_.clear();
    }

    void pruneClosedMirrorClientsLocked() {
        std::vector<int> alive;
        alive.reserve(mirror_clients_.size());
        for (int fd : mirror_clients_) {
            if (fd < 0) continue;
            pollfd pfd{};
            pfd.fd = fd;
            pfd.events = POLLIN | POLLERR | POLLHUP;
            int pr = ::poll(&pfd, 1, 0);
            bool peer_closed = false;
            if (pr > 0 && (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))) {
                peer_closed = true;
            }
            if (!peer_closed) {
                char discard[256];
                for (;;) {
                    ssize_t r = ::recv(fd, discard, sizeof(discard), MSG_DONTWAIT);
                    if (r > 0) continue;
                    if (r == 0) {
                        peer_closed = true;
                    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                        peer_closed = true;
                    }
                    break;
                }
            }
            if (peer_closed) {
                ::close(fd);
            } else {
                alive.push_back(fd);
            }
        }
        mirror_clients_.swap(alive);
    }

    void broadcastMirrorRawLine(const std::string& raw_line, bool is_snapshot) {
        if (sim_mirror_port_ <= 0) return;
        std::string payload = raw_line + "\n";
        std::lock_guard<std::mutex> lk(mirror_mtx_);
        if (is_snapshot) {
            latest_snapshot_line_ = raw_line;
        }
        pruneClosedMirrorClientsLocked();
        std::vector<int> alive;
        alive.reserve(mirror_clients_.size());
        for (int fd : mirror_clients_) {
            if (fd < 0) continue;
            ssize_t sent = ::send(fd, payload.data(), payload.size(), MSG_DONTWAIT | MSG_NOSIGNAL);
            if (sent >= 0 || errno == EAGAIN || errno == EWOULDBLOCK) {
                alive.push_back(fd);
            } else {
                ::close(fd);
            }
        }
        mirror_clients_.swap(alive);
    }

    void broadcastMirrorStatus(const std::string& status_code, const std::string& detail, bool clear_cached_snap) {
        if (sim_mirror_port_ <= 0) return;
        if (clear_cached_snap) {
            std::lock_guard<std::mutex> lk(mirror_mtx_);
            latest_snapshot_line_.clear();
        }
        nlohmann::json st_env = {
            {"schema_version", "0.1"},
            {"message_id", generateUniqueId("mstat")},
            {"correlation_id", status_code},
            {"run_id", active_run_id_.empty() ? "thesis-mirror" : active_run_id_},
            {"source_id", "thesis_test_node"},
            {"message_type", "sim.process_status"},
            {"sim_time_ms", latest_sim_time_ms_.load()},
            {"timestamp_utc", "2026-12-24T00:00:00Z"},
            {"sequence", 0},
            {"payload", {{"status", status_code}, {"detail", detail}}}
        };
        broadcastMirrorRawLine(st_env.dump(), false);
    }

    static bool isExternalSimGuiProcessAlive(const std::string& desktop_dir) {
        std::error_code ec;
        const pid_t self_pid = ::getpid();
        for (const auto& entry : std::filesystem::directory_iterator("/proc", ec)) {
            const std::string fname = entry.path().filename().string();
            if (fname.empty() || fname[0] < '0' || fname[0] > '9') continue;
            pid_t pid = static_cast<pid_t>(std::atoi(fname.c_str()));
            if (pid <= 1 || pid == self_pid) continue;
            std::error_code sym_ec;
            const auto exe_path = std::filesystem::read_symlink(entry.path() / "exe", sym_ec);
            if (sym_ec) continue;
            const std::string exe_name = exe_path.filename().string();
            const bool is_electron = (exe_name == "electron");
            const bool is_node = (exe_name == "node");
            if (!is_electron && !is_node) continue;

            std::ifstream ifs(entry.path() / "cmdline", std::ios::binary);
            if (!ifs.is_open()) continue;
            std::string raw((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            if (raw.empty()) continue;
            for (char& ch : raw) {
                if (ch == '\0') ch = ' ';
            }
            if (raw.find("smoke-test") != std::string::npos) continue;
            if (is_electron && raw.find("--type=") == std::string::npos &&
                raw.find(desktop_dir) != std::string::npos) {
                return true;
            }
            if (is_node && raw.find("scripts/launch-electron.cjs") != std::string::npos) {
                return true;
            }
        }
        return false;
    }

    void ensureSimDesktopGuiOpenIfConfigured() {
        if (sim_mirror_port_ <= 0 || !cfg_.value("auto_open_sim_gui", false) || sim_root_.empty()) {
            return;
        }
        {
            std::lock_guard<std::mutex> lk(mirror_mtx_);
            pruneClosedMirrorClientsLocked();
            if (!mirror_clients_.empty()) {
                return;
            }
        }
        const std::string desktop_dir = sim_root_ + "/desktop";
        const std::string launcher_js = desktop_dir + "/scripts/launch-electron.cjs";
        if (::access(launcher_js.c_str(), R_OK) != 0) {
            return;
        }
        if (isExternalSimGuiProcessAlive(desktop_dir)) {
            return;
        }
        const char* env_disp = std::getenv("DISPLAY");
        const bool has_x0 = (::access("/tmp/.X11-unix/X0", F_OK) == 0);
        if ((!env_disp || std::strlen(env_disp) == 0) && !has_x0) {
            return;
        }
        const std::string disp_val = (env_disp && std::strlen(env_disp) > 0) ? std::string(env_disp) : std::string(":0");

        std::error_code mk_ec;
        std::filesystem::create_directories("/tmp/opencode", mk_ec);

        std::ostringstream sh;
        sh << "export NVM_DIR=\"$HOME/.nvm\"; [ -s \"$NVM_DIR/nvm.sh\" ] && . \"$NVM_DIR/nvm.sh\"; "
           << "unset ELECTRON_RUN_AS_NODE VITE_DEV_SERVER_URL; "
           << "export DISPLAY=" << shellQuoteArg(disp_val) << "; "
           << "if [ -z \"${XAUTHORITY:-}\" ]; then "
           << "  XA=$(ps e -u \"$(id -u)\" 2>/dev/null | grep -o 'XAUTHORITY=[^ ]*' | head -n 1 | cut -d= -f2- || true); "
           << "  if [ -n \"$XA\" ] && [ -r \"$XA\" ]; then export XAUTHORITY=\"$XA\"; "
           << "  elif [ -r \"/run/user/$(id -u)/gdm/Xauthority\" ]; then export XAUTHORITY=\"/run/user/$(id -u)/gdm/Xauthority\"; "
           << "  elif [ -r \"$HOME/.Xauthority\" ]; then export XAUTHORITY=\"$HOME/.Xauthority\"; fi; "
           << "fi; "
           << "cd " << shellQuoteArg(desktop_dir) << " && "
           << "exec node scripts/launch-electron.cjs";
        const std::string launch_cmd = sh.str();

        pid_t p1 = ::fork();
        if (p1 == 0) {
            (void)::setsid();
            pid_t p2 = ::fork();
            if (p2 == 0) {
                int null_fd = ::open("/dev/null", O_RDONLY);
                if (null_fd >= 0) {
                    ::dup2(null_fd, STDIN_FILENO);
                    if (null_fd > STDERR_FILENO) ::close(null_fd);
                }
                int log_fd = ::open("/tmp/opencode/thesis_sim_3d_auto.log",
                                    O_WRONLY | O_CREAT | O_APPEND, 0644);
                if (log_fd < 0) {
                    log_fd = ::open("/dev/null", O_WRONLY);
                }
                if (log_fd >= 0) {
                    ::dup2(log_fd, STDOUT_FILENO);
                    ::dup2(log_fd, STDERR_FILENO);
                    if (log_fd > STDERR_FILENO) ::close(log_fd);
                }
                long max_fd = ::sysconf(_SC_OPEN_MAX);
                if (max_fd < 64 || max_fd > 4096) max_fd = 1024;
                for (int fd = 3; fd < static_cast<int>(max_fd); ++fd) {
                    ::close(fd);
                }
                ::execl("/bin/bash", "bash", "-c", launch_cmd.c_str(), static_cast<char*>(nullptr));
                ::_exit(127);
            }
            ::_exit(0);
        }
        if (p1 > 0) {
            int st = 0;
            (void)::waitpid(p1, &st, 0);
            LOG_INFO("SimReplayExtension", "检测到三维仿真桌面视窗未打开，已自动拉起联动窗口 (" + desktop_dir + ")");
        }
    }
};

}  // namespace thesis

THESIS_EXPORT_PLUGIN(::thesis::SimReplayExtension)
