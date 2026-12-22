#include "plugin/extension_plugin.hpp"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <sstream>
#include <utility>
#include <vector>
#include "common/logger.hpp"
#include "node/drivers/http_port_driver.hpp"

namespace thesis {

namespace {

bool containsForbiddenTruth(const nlohmann::json& j) {
    static const std::vector<std::string> kForbidden = {
        "truth_target", "truth_position_m", "truth_velocity_mps", "truth_identity", "可疑目标船"
    };
    if (j.is_object()) {
        for (auto it = j.begin(); it != j.end(); ++it) {
            for (const auto& fk : kForbidden) {
                if (it.key() == fk) return true;
            }
            if (containsForbiddenTruth(it.value())) return true;
        }
    } else if (j.is_array()) {
        for (const auto& item : j) {
            if (containsForbiddenTruth(item)) return true;
        }
    } else if (j.is_string()) {
        const std::string s = j.get<std::string>();
        for (const auto& fk : kForbidden) {
            if (s.find(fk) != std::string::npos) return true;
        }
    }
    return false;
}

// Persistent pipe wrapper for `crms-control-bridge --rest-port <rest> --jsonl-stdio`
class PersistentBridgeSession {
public:
    PersistentBridgeSession() = default;
    ~PersistentBridgeSession() { closeSession(); }

    void configure(std::string bin_path, int cli_port, int rest_port, std::string app_name) {
        bin_path_ = std::move(bin_path);
        cli_port_ = cli_port;
        rest_port_ = rest_port;
        app_name_ = std::move(app_name);
    }

    void closeSession() {
        if (stdin_fd_ >= 0) { ::close(stdin_fd_); stdin_fd_ = -1; }
        if (stdout_fd_ >= 0) { ::close(stdout_fd_); stdout_fd_ = -1; }
        if (pid_ > 0) {
            ::kill(pid_, SIGTERM);
            int status = 0;
            ::waitpid(pid_, &status, 0);
            pid_ = -1;
        }
        read_buf_.clear();
    }

    bool ensureStarted() {
        if (pid_ > 0) {
            int status = 0;
            pid_t w = ::waitpid(pid_, &status, WNOHANG);
            if (w == 0) return true;
            pid_ = -1;
            closeSession();
        }
        int target_port = (rest_port_ > 0) ? rest_port_ : cli_port_;
        if (!HttpPortDriver::probeTcpPort("127.0.0.1", target_port, 120)) {
            return false;
        }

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
            ::dup2(in_pipe[0], STDIN_FILENO);
            ::dup2(out_pipe[1], STDOUT_FILENO);
            int devnull = ::open("/dev/null", O_WRONLY);
            if (devnull >= 0) {
                ::dup2(devnull, STDERR_FILENO);
                ::close(devnull);
            }
            ::close(in_pipe[0]); ::close(in_pipe[1]);
            ::close(out_pipe[0]); ::close(out_pipe[1]);

            std::string port_s = std::to_string(cli_port_);
            std::string rest_s = std::to_string(rest_port_);
            if (rest_port_ > 0) {
                ::execl(bin_path_.c_str(), bin_path_.c_str(),
                        "--host", "127.0.0.1",
                        "--port", port_s.c_str(),
                        "--rest-port", rest_s.c_str(),
                        "--app-name", app_name_.c_str(),
                        "--timeout-ms", "2500",
                        "--jsonl-stdio",
                        static_cast<char*>(nullptr));
            } else {
                ::execl(bin_path_.c_str(), bin_path_.c_str(),
                        "--host", "127.0.0.1",
                        "--port", port_s.c_str(),
                        "--app-name", app_name_.c_str(),
                        "--timeout-ms", "2500",
                        "--jsonl-stdio",
                        static_cast<char*>(nullptr));
            }
            ::_exit(127);
        }

        ::close(in_pipe[0]);
        ::close(out_pipe[1]);
        stdin_fd_ = in_pipe[1];
        stdout_fd_ = out_pipe[0];
        pid_ = pid;
        return true;
    }

    std::optional<nlohmann::json> requestJson(nlohmann::json req, int timeout_ms = 2800) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (!ensureStarted()) return std::nullopt;
        const std::string req_id = "req_" + std::to_string(++seq_);
        req["id"] = req_id;
        std::string line = req.dump() + "\n";
        if (::write(stdin_fd_, line.data(), line.size()) != static_cast<ssize_t>(line.size())) {
            closeSession();
            return std::nullopt;
        }

        const int64_t deadline = nowSteadyMs() + timeout_ms;
        while (nowSteadyMs() < deadline) {
            auto nl = read_buf_.find('\n');
            if (nl != std::string::npos) {
                std::string one = read_buf_.substr(0, nl);
                read_buf_.erase(0, nl + 1);
                if (one.empty()) continue;
                try {
                    auto msg = nlohmann::json::parse(one);
                    if (msg.value("event", "") == "notification") continue;
                    if (msg.value("id", "") == req_id) return msg;
                } catch (...) {
                }
                continue;
            }

            pollfd pfd{};
            pfd.fd = stdout_fd_;
            pfd.events = POLLIN;
            int wait_ms = static_cast<int>(std::max<int64_t>(10, deadline - nowSteadyMs()));
            int pr = ::poll(&pfd, 1, wait_ms);
            if (pr <= 0) {
                closeSession();
                return std::nullopt;
            }
            char tmp[2048];
            ssize_t n = ::read(stdout_fd_, tmp, sizeof(tmp));
            if (n <= 0) {
                closeSession();
                return std::nullopt;
            }
            read_buf_.append(tmp, static_cast<std::size_t>(n));
        }
        return std::nullopt;
    }

private:
    std::string bin_path_;
    int cli_port_ = 0;
    int rest_port_ = 0;
    std::string app_name_;
    pid_t pid_ = -1;
    int stdin_fd_ = -1;
    int stdout_fd_ = -1;
    uint64_t seq_ = 0;
    std::string read_buf_;
    std::mutex mtx_;
};

std::pair<int, std::string> runOneShotBridge(const std::vector<std::string>& argv_list) {
    // Build safely quoted shell invocation since args come from internal structured fields
    auto shellQuote = [](const std::string& s) {
        std::string q = "'";
        for (char c : s) {
            if (c == '\'') q += "'\\''";
            else q += c;
        }
        q += "'";
        return q;
    };
    std::ostringstream cmd;
    for (std::size_t i = 0; i < argv_list.size(); ++i) {
        if (i > 0) cmd << ' ';
        cmd << shellQuote(argv_list[i]);
    }
    cmd << " 2>/dev/null";
    FILE* pipe = ::popen(cmd.str().c_str(), "r");
    if (!pipe) return {-1, ""};
    std::array<char, 1024> buf{};
    std::string out;
    while (::fgets(buf.data(), static_cast<int>(buf.size()), pipe) != nullptr) {
        out += buf.data();
    }
    int rc = ::pclose(pipe);
    return {rc, out};
}

}  // namespace

class CrmsProtocolExtension final : public ITestExtensionPlugin {
public:
    std::string pluginName() const override { return "CRMS软件协议扩展动态库"; }

    bool initialize(const nlohmann::json& node_config, ResourceTree& tree) override {
        cfg_ = node_config;
        node_name_ = cfg_.value("name", "");
        slug_ = cfg_.value("slug", "node");
        for (char& c : slug_) {
            if (c == '-') c = '_';
        }
        cli_port_ = cfg_.value("cli_port", 19898);
        interop_port_ = cfg_.value("interop_port", 19888);
        rest_port_ = cfg_.value("rest_port", 11121);
        bridge_bin_ = cfg_.value("crms_bridge_bin",
            "/home/mars/CLionProjects/unmanned-cluster-simulator/connector/control-bridge/build/crms-control-bridge");
        base_path_ = "/root/" + node_name_ + "/CRMS业务状态";

        rest_session_.configure(bridge_bin_, cli_port_, rest_port_, "thesis_obs_" + slug_);

        // Common attributes
        tree.registerAttribute(base_path_ + "/协议桥接状态", "String", "待连接", true);
        setupWatchedCrmsAttributes(tree);
        setupCommands(tree);
        pollRefresh(tree);
        return true;
    }

    void pollRefresh(ResourceTree& tree) override {
        if (watched_attrs_.empty()) return;
        nlohmann::json batch = nlohmann::json::array();
        for (const auto& w : watched_attrs_) {
            batch.push_back(w.crms_path);
        }
        auto resp = rest_session_.requestJson({
            {"batch_retrieve", batch},
            {"timeout_ms", 2000}
        });
        if (!resp.has_value() || containsForbiddenTruth(*resp)) {
            tree.setAttributeValue(base_path_ + "/协议桥接状态", "未连接");
            return;
        }
        tree.setAttributeValue(base_path_ + "/协议桥接状态", "在线已连接");

        const nlohmann::json* results = nullptr;
        if (resp->contains("results") && (*resp)["results"].is_array()) {
            results = &(*resp)["results"];
        }
        if (!results) return;

        for (std::size_t i = 0; i < watched_attrs_.size() && i < results->size(); ++i) {
            const auto& item = (*results)[i];
            if (!item.is_object() || !item.value("ok", false)) continue;
            if (item.contains("responses") && item["responses"].is_array() && !item["responses"].empty()) {
                const auto& r0 = item["responses"][0];
                if (r0.contains("content") && r0["content"].is_object() && r0["content"].contains("value")) {
                    tree.setAttributeValue(watched_attrs_[i].local_path, r0["content"]["value"]);
                }
            }
        }
    }

    void shutdown() override {
        rest_session_.closeSession();
    }

private:
    struct WatchedAttr {
        std::string crms_path;
        std::string local_path;
        std::string data_type;
    };

    void addWatched(ResourceTree& tree,
                    const std::string& crms_rel,
                    const std::string& local_name,
                    const std::string& dtype,
                    const nlohmann::json& init_val) {
        std::string crms_full = "/root/" + node_name_ + "/" + crms_rel;
        std::string local_full = base_path_ + "/" + local_name;
        tree.registerAttribute(local_full, dtype, init_val, true);
        watched_attrs_.push_back({crms_full, local_full, dtype});
    }

    void setupWatchedCrmsAttributes(ResourceTree& tree) {
        addWatched(tree, "业务服务/服务在线", "业务服务在线", "Int", 0);
        addWatched(tree, "业务服务/已加载服务列表", "已加载服务列表", "String", "");

        if (node_name_ == "岸基指挥节点") {
            addWatched(tree, "业务服务/部署变体", "部署方案", "String", "");
            addWatched(tree, "任务管理/阶段状态/任务激活", "任务激活", "Int", 0);
            addWatched(tree, "任务管理/阶段状态/当前任务编号", "当前任务编号", "String", "");
            addWatched(tree, "任务管理/阶段状态/当前协同阶段", "当前协同阶段", "String", "IDLE");
            addWatched(tree, "任务管理/阶段状态/融合宿主节点", "融合宿主节点", "String", "");
            addWatched(tree, "任务管理/阶段状态/态势移交就绪", "态势移交就绪", "Int", 0);
            addWatched(tree, "多源航迹融合/融合状态/融合航迹已建立", "融合航迹已建立", "Int", 0);
            addWatched(tree, "多源航迹融合/融合状态/融合置信度", "融合置信度", "Double", 0.0);
        } else if (node_name_ == "1号无人艇") {
            addWatched(tree, "协同编排/角色分配/协同任务编号", "协同任务编号", "String", "");
            addWatched(tree, "协同编排/角色分配/协同编排阶段", "协同编排阶段", "String", "IDLE");
            addWatched(tree, "协同编排/角色分配/在线协同成员", "在线协同成员", "String", "");
            addWatched(tree, "协同编排/角色分配/搜索已下发", "搜索已下发", "Int", 0);
            addWatched(tree, "协同编排/角色分配/查证已下发", "查证已下发", "Int", 0);
            addWatched(tree, "协同编排/角色分配/双侧围控激活", "双侧围控激活", "Int", 0);
            addWatched(tree, "协同编排/角色分配/北侧伴随节点", "北侧伴随节点", "String", "");
            addWatched(tree, "协同编排/角色分配/南侧伴随节点", "南侧伴随节点", "String", "");
            addWatched(tree, "协同编排/角色分配/替补备用节点", "替补备用节点", "String", "");
            addWatched(tree, "协同编排/围控态势/双侧围控就绪", "双侧围控就绪", "Int", 0);
            addWatched(tree, "协同编排/围控态势/北侧阵位误差", "北侧阵位误差m", "Double", 0.0);
            addWatched(tree, "协同编排/围控态势/南侧阵位误差", "南侧阵位误差m", "Double", 0.0);
            addWatched(tree, "协同编排/围控态势/南侧故障已检出", "南侧故障已检出", "Int", 0);
            addWatched(tree, "协同编排/围控态势/南侧故障原因", "南侧故障原因", "String", "");
            addWatched(tree, "协同编排/围控态势/替补接替进行中", "替补接替进行中", "Int", 0);
            addWatched(tree, "协同编排/围控态势/替补接替已就位", "替补接替已就位", "Int", 0);
            addWatched(tree, "多源航迹融合/融合状态/融合航迹已建立", "融合航迹已建立", "Int", 0);
            addWatched(tree, "多源航迹融合/融合状态/融合航迹编号", "融合航迹编号", "String", "");
            addWatched(tree, "多源航迹融合/融合状态/融合东向坐标", "融合东向坐标m", "Double", 0.0);
            addWatched(tree, "多源航迹融合/融合状态/融合北向坐标", "融合北向坐标m", "Double", 0.0);
            addWatched(tree, "多源航迹融合/融合状态/融合置信度", "融合置信度", "Double", 0.0);
            addWatched(tree, "多源航迹融合/融合状态/融合更新次数", "融合更新次数", "Int", 0);
        } else if (node_name_ == "多旋翼无人机") {
            addWatched(tree, "光电查证/查证已指派", "查证已指派", "Int", 0);
            addWatched(tree, "光电查证/目标已确认", "目标已确认", "Int", 0);
            addWatched(tree, "光电查证/已确认航迹号", "已确认航迹号", "String", "");
            addWatched(tree, "光电查证/确认目标类别", "确认目标类别", "String", "");
            addWatched(tree, "光电查证/已返航待命", "已返航待命", "Int", 0);
        } else if (node_name_ == "中继浮标节点") {
            addWatched(tree, "中继转发/中继转发使能", "中继转发使能", "Int", 0);
            addWatched(tree, "中继转发/空中链路可达", "空中链路可达", "Int", 0);
            addWatched(tree, "中继转发/累计转发计数", "累计转发计数", "Int", 0);
        }
    }

    void setupCommands(ResourceTree& tree) {
        tree.registerCommand(
            base_path_ + "/执行CRMS语句",
            {{"sql_cmd", "String", "RETRIEVE FROM /root/" + node_name_ + "/业务服务/已加载服务列表;", "CRMS 资源操作语句"}},
            [this](const nlohmann::json& args) -> CommandResult {
                if (containsForbiddenTruth(args)) {
                    return {false, "安全拦截：禁止向 CRMS 节点写入仿真真值字段", {}};
                }
                std::string sql = args.value("sql_cmd", "");
                if (sql.empty()) return {false, "sql_cmd 不能为空", {}};
                auto [rc, out] = runOneShotBridge({
                    bridge_bin_, "--host", "127.0.0.1",
                    "--port", std::to_string(cli_port_),
                    "--app-name", "thesis_cmd_" + slug_,
                    "--cmd", sql
                });
                try {
                    auto j = nlohmann::json::parse(out);
                    bool ok = j.value("ok", rc == 0);
                    return {ok, j.value("detail_message", ok ? "CRMS 语句执行成功" : "CRMS 语句执行失败"), j};
                } catch (...) {
                    return {rc == 0, out.empty() ? "执行失败" : out, {{"raw", out}}};
                }
            },
            "通过官方 CmdClient 桥接器向当前 CRMS 节点发送资源操作语句");

        tree.registerCommand(
            base_path_ + "/读取CRMS资源路径",
            {{"resource_path", "String", "/root/" + node_name_ + "/业务服务/已加载服务列表", "CRMS 资源路径"}},
            [this](const nlohmann::json& args) -> CommandResult {
                std::string rpath = args.value("resource_path", "");
                if (rpath.empty()) return {false, "resource_path 不能为空", {}};
                auto resp = rest_session_.requestJson({
                    {"batch_retrieve", nlohmann::json::array({rpath})},
                    {"timeout_ms", 2500}
                });
                if (!resp.has_value()) {
                    return {false, "读取 CRMS 路径超时或节点未连接: " + rpath, {}};
                }
                return {resp->value("ok", true), "读取完成: " + rpath, *resp};
            },
            "读取当前 CRMS 节点指定资源路径的实时值");

        tree.registerCommand(
            base_path_ + "/启动基础服务",
            {{"service_spec", "String", "", "基础服务名称或 Name=/path/to/lib.so"}},
            [this, &tree](const nlohmann::json& args) -> CommandResult {
                std::string spec = args.value("service_spec", "");
                if (spec.empty()) return {false, "service_spec 不能为空", {}};
                auto [rc, out] = runOneShotBridge({
                    bridge_bin_, "--host", "127.0.0.1",
                    "--port", std::to_string(cli_port_),
                    "--app-name", "thesis_cmd_" + slug_,
                    "--start-service", spec
                });
                pollRefresh(tree);
                try {
                    auto j = nlohmann::json::parse(out);
                    bool ok = j.value("ok", rc == 0);
                    return {ok, ok ? ("已启动基础服务: " + spec) : j.value("detail_message", out), j};
                } catch (...) {
                    return {rc == 0, out, {{"raw", out}}};
                }
            },
            "通过 START SERVICE BasicService 动态加载或恢复业务服务");

        tree.registerCommand(
            base_path_ + "/停止基础服务",
            {{"service_name", "String", "", "基础服务名称 (如 UsvManeuverEscortService)"}},
            [this, &tree](const nlohmann::json& args) -> CommandResult {
                std::string sname = args.value("service_name", "");
                if (sname.empty()) return {false, "service_name 不能为空", {}};
                auto [rc, out] = runOneShotBridge({
                    bridge_bin_, "--host", "127.0.0.1",
                    "--port", std::to_string(cli_port_),
                    "--app-name", "thesis_cmd_" + slug_,
                    "--stop-service", sname
                });
                pollRefresh(tree);
                try {
                    auto j = nlohmann::json::parse(out);
                    bool ok = j.value("ok", rc == 0);
                    return {ok, ok ? ("已停止基础服务: " + sname) : j.value("detail_message", out), j};
                } catch (...) {
                    return {rc == 0, out, {{"raw", out}}};
                }
            },
            "通过 STOP SERVICE 卸载指定业务服务以开展服务级故障测试");

        tree.registerCommand(
            base_path_ + "/调用互操作脚本",
            {
                {"script_name", "String", "", "互操作模板名称"},
                {"param_key", "String", "", "可选参数键"},
                {"param_val", "String", "", "可选参数值"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                std::string sname = args.value("script_name", "");
                if (sname.empty()) return {false, "script_name 不能为空", {}};
                std::vector<std::string> cmd = {
                    bridge_bin_, "--host", "127.0.0.1",
                    "--port", std::to_string(cli_port_),
                    "--interop-port", std::to_string(interop_port_),
                    "--app-name", "thesis_cmd_" + slug_,
                    "--run-script", sname
                };
                std::string pk = args.value("param_key", "");
                if (!pk.empty()) {
                    cmd.push_back("--script-param");
                    cmd.push_back(pk + "=" + args.value("param_val", ""));
                }
                auto [rc, out] = runOneShotBridge(cmd);
                try {
                    auto j = nlohmann::json::parse(out);
                    bool ok = j.value("ok", rc == 0);
                    return {ok, ok ? ("互操作脚本已触发: " + sname) : j.value("detail_message", out), j};
                } catch (...) {
                    return {rc == 0, out, {{"raw", out}}};
                }
            },
            "通过 9888 互操作端口触发节点预置互操作脚本");

        if (node_name_ == "岸基指挥节点") {
            tree.registerCommand(
                base_path_ + "/下发协同任务请求",
                {
                    {"task_id", "String", "TASK-A-01", "协同任务编号"},
                    {"coordinator_node", "String", "1号无人艇", "编队协同领航节点"},
                    {"sim_time_ms", "Int", 20000, "任务下发仿真时刻 (ms)"}
                },
                [this, &tree](const nlohmann::json& args) -> CommandResult {
                    std::string task_id = args.value("task_id", "TASK-A-01");
                    std::string coord = args.value("coordinator_node", "1号无人艇");
                    int sim_ms = args.value("sim_time_ms", 20000);
                    std::ostringstream sql;
                    sql << "UPDATE Command(content: Content(Row("
                        << "sim_time_ms: " << sim_ms
                        << ", task_id: '" << task_id << "'"
                        << ", command_type: 'mission.start'"
                        << ", region_west_m: -500.0, region_east_m: 1500.0"
                        << ", region_south_m: -500.0, region_north_m: 500.0"
                        << ", coordinator_node: '" << coord << "'"
                        << "))) TO /root/岸基指挥节点/任务管理/协同任务请求;";
                    auto [rc, out] = runOneShotBridge({
                        bridge_bin_, "--host", "127.0.0.1",
                        "--port", std::to_string(cli_port_),
                        "--app-name", "thesis_cmd_" + slug_,
                        "--cmd", sql.str()
                    });
                    pollRefresh(tree);
                    try {
                        auto j = nlohmann::json::parse(out);
                        bool ok = j.value("ok", rc == 0);
                        return {ok, ok ? ("已下发协同任务请求: " + task_id) : j.value("detail_message", out), j};
                    } catch (...) {
                        return {rc == 0, out, {{"raw", out}}};
                    }
                },
                "向岸基指挥节点下发标准七节点协同搜探查证与围控任务请求");
        }
    }

    nlohmann::json cfg_;
    std::string node_name_;
    std::string slug_;
    std::string base_path_;
    std::string bridge_bin_;
    int cli_port_ = 0;
    int interop_port_ = 0;
    int rest_port_ = 0;
    PersistentBridgeSession rest_session_;
    std::vector<WatchedAttr> watched_attrs_;
};

}  // namespace thesis

THESIS_EXPORT_PLUGIN(::thesis::CrmsProtocolExtension)
