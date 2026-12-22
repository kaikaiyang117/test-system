#include "plugin/extension_plugin.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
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

bool probeLoopbackTcpPort(int port, int timeout_ms = 150) {
    if (port <= 0 || port > 65535) return false;
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    int flags = ::fcntl(fd, F_GETFL, 0);
    ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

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

struct CrmsEndpointSpec {
    const char* name;
    const char* app_slug;
    int cli_port;
    int sim_port;
};

constexpr std::array<CrmsEndpointSpec, 7> kCrmsClusterNodes = {{
    {"岸基指挥节点", "shore",      29898, 29901},
    {"固定翼无人机", "fixedwing",  39898, 39901},
    {"多旋翼无人机", "multirotor", 49898, 49901},
    {"1号无人艇",    "usv_1",      19898, 19901},
    {"2号无人艇",    "usv_2",      59898, 59901},
    {"3号无人艇",    "usv_3",      60898, 60901},
    {"中继浮标节点", "relay",      61898, 61901},
}};

}  // namespace

class SimReplayExtension final : public ITestExtensionPlugin {
public:
    ~SimReplayExtension() override { shutdown(); }

    std::string pluginName() const override { return "战场仿真与离线回放扩展动态库"; }

    bool initialize(const nlohmann::json& node_config, ResourceTree& tree) override {
        cfg_ = node_config;
        node_name_ = cfg_.value("name", "仿真环境节点");
        sim_root_ = cfg_.value("simulator_root", "/home/mars/CLionProjects/unmanned-cluster-simulator");
        ctrl_path_ = "/root/" + node_name_ + "/仿真引擎控制";
        truth_path_ = "/root/" + node_name_ + "/客观真值态势";
        tree_ptr_ = &tree;

        tree.registerAttribute(ctrl_path_ + "/仿真进程状态", "String", "stopped", true);
        tree.registerAttribute(ctrl_path_ + "/当前仿真时间秒", "Double", 0.0, true);
        tree.registerAttribute(ctrl_path_ + "/当前想定阶段", "String", "未启动", true);
        tree.registerAttribute(ctrl_path_ + "/已接入CRMS节点数", "Int", 0, true);
        tree.registerAttribute(ctrl_path_ + "/累计仿真事件数", "Int", 0, true);

        tree.registerAttribute(truth_path_ + "/可疑目标船东向真值m", "Double", 0.0, true);
        tree.registerAttribute(truth_path_ + "/可疑目标船北向真值m", "Double", 0.0, true);
        tree.registerAttribute(truth_path_ + "/可疑目标船航速mps", "Double", 0.0, true);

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

    void resetLocalSimAttributes() {
        latest_sim_time_ms_.store(0);
        event_count_ = 0;
        active_run_id_.clear();
        if (tree_ptr_) {
            tree_ptr_->setAttributeValue(ctrl_path_ + "/仿真进程状态", "stopped");
            tree_ptr_->setAttributeValue(ctrl_path_ + "/当前仿真时间秒", 0.0);
            tree_ptr_->setAttributeValue(ctrl_path_ + "/当前想定阶段", "未启动");
            tree_ptr_->setAttributeValue(ctrl_path_ + "/已接入CRMS节点数", 0);
            tree_ptr_->setAttributeValue(ctrl_path_ + "/累计仿真事件数", 0);
            tree_ptr_->setAttributeValue(truth_path_ + "/可疑目标船东向真值m", 0.0);
            tree_ptr_->setAttributeValue(truth_path_ + "/可疑目标船北向真值m", 0.0);
            tree_ptr_->setAttributeValue(truth_path_ + "/可疑目标船航速mps", 0.0);
            tree_ptr_->setDataTableRows(ctrl_path_ + "/仿真事件记录表", {});
            tree_ptr_->setDataTableRows(truth_path_ + "/真值态势表", {});
        }
    }

    bool waitSevenNodeClusterReady(const std::string& variant, int timeout_ms, std::string& detail_out) {
        const std::string bridge_bin =
            sim_root_ + "/connector/control-bridge/build/crms-control-bridge";
        const std::string fusion_host = (variant == "V2") ? "岸基指挥节点" : "1号无人艇";
        const int64_t deadline = nowSteadyMs() + std::max(5000, timeout_ms);

        std::string last_pending = "waiting for ports";
        while (nowSteadyMs() < deadline) {
            bool all_sim_ports_up = true;
            for (const auto& ep : kCrmsClusterNodes) {
                if (!probeLoopbackTcpPort(ep.sim_port, 150) || !probeLoopbackTcpPort(ep.cli_port, 150)) {
                    all_sim_ports_up = false;
                    last_pending = std::string(ep.name) + " SimAdapter/CLI 端口未就绪";
                    break;
                }
            }
            if (!all_sim_ports_up) {
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
                continue;
            }

            bool all_services_up = true;
            for (const auto& ep : kCrmsClusterNodes) {
                const bool is_fusion_host = (fusion_host == ep.name);
                std::ostringstream cmd;
                cmd << shellQuoteArg(bridge_bin)
                    << " --host 127.0.0.1"
                    << " --port " << ep.cli_port
                    << " --app-name " << shellQuoteArg(std::string("thesis_obs_") + ep.app_slug)
                    << " --timeout-ms 2500"
                    << " --cmd " << shellQuoteArg("RETRIEVE FROM /root/global;")
                    << " --cmd " << shellQuoteArg(std::string("RETRIEVE FROM /root/") + ep.name + "/业务服务/服务在线;");
                if (is_fusion_host) {
                    cmd << " --cmd " << shellQuoteArg(
                        std::string("RETRIEVE FROM /root/") + ep.name + "/多源航迹融合/融合状态/服务进程号;");
                }
                cmd << " 2>/dev/null";

                auto [rc, out] = runShellCapture(cmd.str());
                if (rc != 0 || out.empty()) {
                    all_services_up = false;
                    last_pending = std::string(ep.name) + " CRMS 查询尚未就绪";
                    break;
                }

                try {
                    auto j = nlohmann::json::parse(out);
                    if (!j.contains("results") || !j["results"].is_array() || j["results"].size() < 2) {
                        all_services_up = false;
                        last_pending = std::string(ep.name) + " 返回结构不完整";
                        break;
                    }

                    // 1. Check 2nd-loop neighborLiveness (6 peers)
                    int live_peers = 0;
                    const auto& r_global = j["results"][0];
                    if (r_global.value("ok", false) &&
                        r_global.contains("responses") && !r_global["responses"].empty()) {
                        const auto& gc = r_global["responses"][0].value("content", nlohmann::json::object());
                        if (gc.contains("neighborLiveness") && gc["neighborLiveness"].is_object()) {
                            for (const auto& peer : kCrmsClusterNodes) {
                                if (std::string(peer.name) == ep.name) continue;
                                if (gc["neighborLiveness"].value(peer.name, false)) {
                                    ++live_peers;
                                }
                            }
                        }
                    }
                    if (live_peers < 6) {
                        all_services_up = false;
                        last_pending = std::string(ep.name) + " 二环邻居同步中 (" + std::to_string(live_peers) + "/6)";
                        break;
                    }

                    // 2. Check BasicService online == 1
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
                        last_pending = std::string(ep.name) + " 业务服务尚未在线";
                        break;
                    }

                    // 3. Check TrackFusionService PID > 0 on active fusion host
                    if (is_fusion_host && j["results"].size() >= 3) {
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
                            last_pending = fusion_host + " TrackFusionService 尚未就绪";
                            break;
                        }
                    }
                } catch (...) {
                    all_services_up = false;
                    last_pending = std::string(ep.name) + " JSON 解析等待重试";
                    break;
                }
            }

            if (all_services_up) {
                detail_out = "七节点 CRMS 容器、42 条二环单播邻居边及全部 BasicService 已恢复就绪 (variant=" + variant + ")";
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(400));
        }

        detail_out = "等待七节点集群恢复超时: " + last_pending;
        return false;
    }

    bool startSimDaemon(const std::string& profile, bool autostart, bool auto_task) {
        stopSimDaemon();

        std::lock_guard<std::mutex> lk(proc_mtx_);
        int in_pipe[2]{-1, -1};
        int out_pipe[2]{-1, -1};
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
            if (::chdir(sim_root_.c_str()) != 0) {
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

            std::vector<const char*> argv_ptrs = {
                "python3", "-m", "simulator",
                "--ipc", "--crms-7nodes", "--no-record",
                "--profile", profile.c_str()
            };
            if (autostart) argv_ptrs.push_back("--autostart");
            if (auto_task) argv_ptrs.push_back("--crms-auto-task");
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

        if (tree_ptr_) {
            tree_ptr_->setAttributeValue(ctrl_path_ + "/仿真进程状态", autostart ? "running" : "ready");
            tree_ptr_->setDataTableRows(ctrl_path_ + "/仿真事件记录表", {});
        }

        reader_thread_ = std::thread(&SimReplayExtension::stdoutReaderLoop, this, stdout_fd_);
        LOG_INFO("SimReplayExtension", "已启动联合仿真引擎 IPC 守护进程, PID=" + std::to_string(pid));
        return true;
    }

    void stopSimDaemon() {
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
                tree_ptr_->setAttributeValue(ctrl_path_ + "/当前仿真时间秒", std::round(sim_s * 100.0) / 100.0);
                tree_ptr_->setAttributeValue(ctrl_path_ + "/当前想定阶段", safeStr(payload, "phase", ""));
                if (payload.contains("clock") && payload["clock"].is_object() &&
                    payload["clock"].contains("paused") && payload["clock"]["paused"].is_boolean()) {
                    tree_ptr_->setAttributeValue(ctrl_path_ + "/仿真进程状态",
                                                 payload["clock"]["paused"].get<bool>() ? "paused" : "running");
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
                    tree_ptr_->setAttributeValue(truth_path_ + "/可疑目标船东向真值m", std::round(east * 100.0) / 100.0);
                    tree_ptr_->setAttributeValue(truth_path_ + "/可疑目标船北向真值m", std::round(north * 100.0) / 100.0);
                    tree_ptr_->setAttributeValue(truth_path_ + "/可疑目标船航速mps", std::round(spd * 100.0) / 100.0);

                    truth_rows.push_back({
                        {"平台名称", safeStr(tt, "target_id", "可疑目标船")},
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
        tree.registerCommand(
            ctrl_path_ + "/重置七节点实验环境",
            {
                {"variant", "String", "V1", "部署方案变体 (V1: 1号无人艇融合 / V2: 岸基指挥节点融合)"},
                {"wait_timeout_ms", "Int", 45000, "等待七节点业务服务与二环邻居收敛超时时间 (ms)"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                std::string variant = args.value("variant", "V1");
                if (variant != "V1" && variant != "V2") {
                    return {false, "非法部署方案 variant (仅支持 V1 或 V2): " + variant, {}};
                }
                int wait_tmo_ms = args.value("wait_timeout_ms", 45000);

                // 1. Safely stop any running simulation daemon and clear local truth/event state
                stopSimDaemon();
                resetLocalSimAttributes();

                // 2. Run external reset_experiment.sh --all --7nodes --variant <V1|V2>
                const std::string reset_script = sim_root_ + "/deploy/scripts/reset_experiment.sh";
                std::ostringstream cmd;
                cmd << "cd " << shellQuoteArg(sim_root_)
                    << " && bash " << shellQuoteArg(reset_script)
                    << " --all --7nodes --variant " << shellQuoteArg(variant)
                    << " 2>&1";
                LOG_INFO("SimReplayExtension", "开始重置七节点 CRMS 实验环境 (variant=" + variant + ")...");
                auto [rc, script_out] = runShellCapture(cmd.str());
                if (rc != 0) {
                    return {
                        false,
                        "执行 reset_experiment.sh 失败 (rc=" + std::to_string(rc) + "): " + script_out,
                        {{"variant", variant}, {"rc", rc}, {"output", script_out}}
                    };
                }

                // 3. Wait until all 7 nodes' SimAdapter ports, BasicServices, and 42 2nd-loop edges are ready
                std::string ready_detail;
                bool ready = waitSevenNodeClusterReady(variant, wait_tmo_ms, ready_detail);
                return {
                    ready,
                    ready_detail,
                    {{"variant", variant}, {"ready", ready}, {"reset_output", script_out}}
                };
            },
            "停止运行中的仿真进程，调用 reset_experiment.sh 将七节点容器与 Redis 状态干净归零并等待服务恢复就绪");

        tree.registerCommand(
            ctrl_path_ + "/启动仿真进程",
            {
                {"profile", "String", "normal", "想定配置 (normal / tc07_normal_recovery / tc07_timeout_recovery)"},
                {"autostart", "Bool", true, "启动后立即推进仿真时钟"},
                {"auto_task", "Bool", false, "t=20s 自动触发岸基协同任务请求"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                std::string prof = args.value("profile", "normal");
                bool autostart = args.value("autostart", true);
                bool auto_task = args.value("auto_task", false);
                bool ok = startSimDaemon(prof, autostart, auto_task);
                return {ok, ok ? ("联合仿真进程已启动 (profile=" + prof + ")") : "启动联合仿真进程失败",
                        {{"profile", prof}, {"autostart", autostart}}};
            },
            "以 JSON Lines IPC 联合实验模式启动战场物理环境仿真引擎并连接七个 CRMS 节点");

        tree.registerCommand(
            ctrl_path_ + "/停止仿真进程", {},
            [this](const nlohmann::json&) -> CommandResult {
                stopSimDaemon();
                return {true, "联合仿真进程已停止", {}};
            },
            "停止运行中的战场物理环境仿真进程");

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

        tree.registerCommand(
            ctrl_path_ + "/注入仿真故障TC07", {},
            [this](const nlohmann::json&) -> CommandResult {
                bool ok = sendSimCommand("fault.inject_tc07");
                return {ok, ok ? "已向仿真环境注入 TC07 协同故障条件" : "仿真进程未启动", {}};
            },
            "触发仿真环境预置的 TC07 伴随艇异常与替补接管场景条件");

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
    std::string ctrl_path_;
    std::string truth_path_;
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
};

}  // namespace thesis

THESIS_EXPORT_PLUGIN(::thesis::SimReplayExtension)
