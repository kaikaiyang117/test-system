#include "plugin/extension_plugin.hpp"

#include <fcntl.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <httplib.h>

#include "common/logger.hpp"
#include "common/path_resolver.hpp"
#include "common/resource_descriptor_loader.hpp"
#include "common/source_time_normalizer.hpp"
#include "common/time_utils.hpp"

namespace fs = std::filesystem;

namespace thesis {

namespace {

std::string replaceTemplateTokens(std::string tpl, const nlohmann::json& args) {
    if (!args.is_object()) return tpl;
    for (auto it = args.begin(); it != args.end(); ++it) {
        std::string token = "${" + it.key() + "}";
        std::string val_str;
        if (it.value().is_string()) val_str = it.value().get<std::string>();
        else if (it.value().is_boolean()) val_str = it.value().get<bool>() ? "true" : "false";
        else if (it.value().is_number_integer()) val_str = std::to_string(it.value().get<int64_t>());
        else if (it.value().is_number()) {
            std::ostringstream oss;
            oss << it.value().get<double>();
            val_str = oss.str();
        } else {
            val_str = it.value().dump();
        }
        std::size_t pos = 0;
        while ((pos = tpl.find(token, pos)) != std::string::npos) {
            tpl.replace(pos, token.size(), val_str);
            pos += val_str.size();
        }
    }
    return tpl;
}

const nlohmann::json* resolveJsonSubPath(const nlohmann::json& root, const std::string& raw_path) {
    if (raw_path.empty()) return &root;
    const nlohmann::json* cur = &root;
    std::stringstream ss(raw_path);
    std::string seg;
    char delim = (raw_path.find('/') != std::string::npos) ? '/' : '.';
    while (std::getline(ss, seg, delim)) {
        if (seg.empty()) continue;
        if (!cur->is_object()) return nullptr;
        auto it = cur->find(seg);
        if (it == cur->end()) return nullptr;
        cur = &(*it);
    }
    return cur;
}

nlohmann::json coerceJsonValue(const nlohmann::json& raw,
                               const std::string& data_type,
                               const nlohmann::json& fallback) {
    if (raw.is_null()) return fallback;
    if (data_type == "Int") {
        if (raw.is_number_integer()) return raw.get<int64_t>();
        if (raw.is_number()) return static_cast<int64_t>(std::llround(raw.get<double>()));
        if (raw.is_boolean()) return raw.get<bool>() ? int64_t{1} : int64_t{0};
        if (raw.is_string()) {
            try { return std::stoll(raw.get<std::string>()); } catch (...) { return fallback; }
        }
        return fallback;
    }
    if (data_type == "Double") {
        if (raw.is_number()) return raw.get<double>();
        if (raw.is_boolean()) return raw.get<bool>() ? 1.0 : 0.0;
        if (raw.is_string()) {
            try { return std::stod(raw.get<std::string>()); } catch (...) { return fallback; }
        }
        return fallback;
    }
    if (data_type == "Bool") {
        if (raw.is_boolean()) return raw.get<bool>();
        if (raw.is_number()) return raw.get<double>() != 0.0;
        if (raw.is_string()) {
            const std::string s = raw.get<std::string>();
            return (s == "true" || s == "1" || s == "yes");
        }
        return fallback;
    }
    if (raw.is_string()) return raw.get<std::string>();
    if (raw.is_boolean()) return raw.get<bool>() ? "true" : "false";
    if (raw.is_number_integer()) return std::to_string(raw.get<int64_t>());
    if (raw.is_number()) {
        std::ostringstream oss;
        oss << raw.get<double>();
        return oss.str();
    }
    return raw.dump();
}

std::pair<int, std::string> runSafeArgvCapture(const std::vector<std::string>& argv_vec, int timeout_ms) {
    if (argv_vec.empty()) return {-1, "argv 不能为空"};
    int out_pipe[2]{-1, -1};
    if (::pipe(out_pipe) < 0) return {-1, "pipe failed"};

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(out_pipe[0]);
        ::close(out_pipe[1]);
        return {-1, "fork failed"};
    }
    if (pid == 0) {
        ::dup2(out_pipe[1], STDOUT_FILENO);
        ::dup2(out_pipe[1], STDERR_FILENO);
        ::close(out_pipe[0]);
        ::close(out_pipe[1]);
        std::vector<const char*> ptrs;
        ptrs.reserve(argv_vec.size() + 1);
        for (const auto& s : argv_vec) ptrs.push_back(s.c_str());
        ptrs.push_back(nullptr);
        ::execvp(argv_vec[0].c_str(), const_cast<char* const*>(ptrs.data()));
        ::_exit(127);
    }

    ::close(out_pipe[1]);
    std::string out;
    char buf[1024];
    const int64_t deadline = nowSteadyMs() + std::max(500, timeout_ms);
    while (nowSteadyMs() < deadline) {
        pollfd pfd{out_pipe[0], POLLIN, 0};
        int prc = ::poll(&pfd, 1, 100);
        if (prc > 0 && (pfd.revents & (POLLIN | POLLHUP))) {
            ssize_t n = ::read(out_pipe[0], buf, sizeof(buf));
            if (n <= 0) break;
            out.append(buf, static_cast<std::size_t>(n));
        } else if (prc < 0 && errno != EINTR) {
            break;
        }
    }
    ::close(out_pipe[0]);

    int status = 0;
    pid_t w = ::waitpid(pid, &status, WNOHANG);
    if (w == 0) {
        ::kill(pid, SIGTERM);
        ::waitpid(pid, &status, 0);
        return {-2, "CLI 命令执行超时"};
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    int rc = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    return {rc, out};
}

}  // namespace

class JsonTelemetryExtensionPlugin final : public ITestExtensionPlugin {
public:
    std::string pluginName() const override { return "通用协议与JSONL桥接适配扩展库"; }

    bool initialize(const nlohmann::json& node_config, ResourceTree& tree) override {
        cfg_ = node_config;
        tree_ptr_ = &tree;
        node_name_ = cfg_.value("name", "node");
        repo_root_ = PathResolver::detectRepoRoot(cfg_.value("_config_file_path", ""));
        support_path_ = "/root/" + node_name_ + "/被测软件/基础支撑软件";
        base_path_ = "/root/" + node_name_ + "/被测软件/业务功能服务";
        input_ctrl_path_ = "/root/" + node_name_ + "/测试站组件/测试输入控制";

        state_file_ = cfg_.value("state_file", "");
        if (!state_file_.empty()) state_file_ = PathResolver::resolvePath(state_file_, repo_root_);
        command_file_ = cfg_.value("command_file", "");
        if (!command_file_.empty()) command_file_ = PathResolver::resolvePath(command_file_, repo_root_);

        control_host_ = cfg_.value("control_http_host", cfg_.value("host_ip", "127.0.0.1"));
        control_port_ = cfg_.value("control_http_port", 0);
        control_path_ = cfg_.value("control_http_path", "/command");
        telemetry_http_path_ = cfg_.value("telemetry_http_path", "/state");

        if (cfg_.contains("stdio_bridge_argv") && cfg_["stdio_bridge_argv"].is_array()) {
            for (const auto& a : cfg_["stdio_bridge_argv"]) {
                if (a.is_string()) bridge_argv_.push_back(PathResolver::expandTokens(a.get<std::string>(), repo_root_));
            }
        }

        tree.ensureObject(support_path_);
        tree.ensureObject(base_path_);
        tree.ensureObject(input_ctrl_path_);

        static const std::unordered_set<std::string> kAllowedHandlers = {
            "json_state_attr",
            "json_state_table",
            "http_json_attr",
            "http_json_table",
            "http_json_post",
            "http_json_cmd",
            "cli_argv_cmd",
            "stdio_bridge_attr",
            "stdio_bridge_table",
            "stdio_bridge_cmd"
        };

        if (ResourceDescriptorLoader::hasTwoLevelDescriptors(cfg_)) {
            auto report = ResourceDescriptorLoader::loadAndValidate(
                cfg_, cfg_.value("_config_file_path", ""), kAllowedHandlers);
            if (!report.ok) {
                for (const auto& err : report.errors) {
                    LOG_ERROR("generic_adapter_ext:" + node_name_, "资源描述校验失败: " + err);
                }
                return false;
            }
            for (const auto& decl : report.resources) {
                const std::string handler = decl.binding.value("handler", "");
                if (decl.kind == ResourceKind::Attribute &&
                    (handler == "json_state_attr" || handler == "http_json_attr" || handler == "stdio_bridge_attr")) {
                    watched_attrs_.push_back({
                        handler,
                        decl.binding.value("source_path", decl.name),
                        decl.canonical_path,
                        decl.data_type,
                        decl.default_value,
                        decl.binding
                    });
                } else if (decl.kind == ResourceKind::DataTable &&
                           (handler == "json_state_table" || handler == "http_json_table" || handler == "stdio_bridge_table")) {
                    watched_tables_.push_back({
                        handler,
                        decl.binding.value("source_path", decl.name),
                        decl.canonical_path,
                        decl.row_limit,
                        decl.columns,
                        decl.binding
                    });
                }
            }
            std::string mount_err;
            const bool mounted = ResourceDescriptorLoader::mountValidatedResources(
                report,
                tree,
                [this](const ResolvedResourceDecl& decl) -> CommandHandler {
                    return bindDeclarativeCommand(decl);
                },
                &mount_err);
            if (!mounted) {
                LOG_ERROR("generic_adapter_ext:" + node_name_, "挂载子树资源失败: " + mount_err);
                return false;
            }
        } else {
            setupFromLegacyInlineConfig(tree);
        }

        if (!bridge_argv_.empty()) {
            startStdioBridgeProcess();
        }
        pollRefresh(tree);
        return true;
    }

    void pollRefresh(ResourceTree& tree) override {
        std::lock_guard<std::mutex> lk(poll_mtx_);

        nlohmann::json file_doc;
        bool has_file_doc = false;
        if (!state_file_.empty()) {
            std::error_code ec;
            if (fs::is_regular_file(state_file_, ec)) {
                try {
                    std::ifstream ifs(state_file_);
                    if (ifs.is_open()) {
                        file_doc = nlohmann::json::parse(ifs);
                        has_file_doc = file_doc.is_object();
                    }
                } catch (...) {}
            }
        }

        std::unordered_map<std::string, nlohmann::json> http_cache;
        auto fetchHttpDoc = [&](const nlohmann::json& binding) -> const nlohmann::json* {
            const std::string h = binding.value("http_host", control_host_);
            const int p = binding.value("http_port", control_port_);
            const std::string ep = binding.value("http_path", telemetry_http_path_);
            if (p <= 0) return nullptr;
            const std::string key = h + ":" + std::to_string(p) + ep;
            auto it = http_cache.find(key);
            if (it != http_cache.end()) return &it->second;
            httplib::Client cli(h, p);
            cli.set_connection_timeout(0, 400000);
            cli.set_read_timeout(0, 800000);
            auto res = cli.Get(ep.c_str());
            if (!res || res->status < 200 || res->status >= 300 || res->body.empty()) return nullptr;
            try {
                auto parsed = nlohmann::json::parse(res->body);
                auto [ins_it, _] = http_cache.emplace(key, std::move(parsed));
                return &ins_it->second;
            } catch (...) {
                return nullptr;
            }
        };

        nlohmann::json bridge_doc;
        bool has_bridge_doc = false;
        const bool need_bridge = std::any_of(watched_attrs_.begin(), watched_attrs_.end(),
                                             [](const auto& a) { return a.handler == "stdio_bridge_attr"; }) ||
                                 std::any_of(watched_tables_.begin(), watched_tables_.end(),
                                             [](const auto& t) { return t.handler == "stdio_bridge_table"; });
        if (need_bridge && bridge_pid_ > 0) {
            has_bridge_doc = requestStdioBridgeLocked({{"op", "poll"}}, bridge_doc);
        }

        for (const auto& wa : watched_attrs_) {
            const nlohmann::json* root_doc = nullptr;
            if (wa.handler == "json_state_attr" && has_file_doc) root_doc = &file_doc;
            else if (wa.handler == "http_json_attr") root_doc = fetchHttpDoc(wa.binding);
            else if (wa.handler == "stdio_bridge_attr" && has_bridge_doc) root_doc = &bridge_doc;

            if (!root_doc) continue;
            const nlohmann::json* hit = resolveJsonSubPath(*root_doc, wa.source_path);
            if (hit != nullptr) {
                tree.setAttributeValue(wa.target_path, coerceJsonValue(*hit, wa.data_type, wa.default_val));
            }
        }

        for (const auto& wt : watched_tables_) {
            const nlohmann::json* root_doc = nullptr;
            if (wt.handler == "json_state_table" && has_file_doc) root_doc = &file_doc;
            else if (wt.handler == "http_json_table") root_doc = fetchHttpDoc(wt.binding);
            else if (wt.handler == "stdio_bridge_table" && has_bridge_doc) root_doc = &bridge_doc;

            if (!root_doc) continue;
            const nlohmann::json* hit = resolveJsonSubPath(*root_doc, wt.source_path);
            if (hit != nullptr && hit->is_array()) {
                std::vector<nlohmann::json> rows;
                const std::size_t total = hit->size();
                const std::size_t start_idx =
                    (total > static_cast<std::size_t>(wt.row_limit))
                        ? (total - static_cast<std::size_t>(wt.row_limit))
                        : 0;
                for (std::size_t i = start_idx; i < total; ++i) {
                    const auto& raw_row = (*hit)[i];
                    if (!raw_row.is_object()) continue;
                    nlohmann::json normalized = raw_row;
                    normalizeRowSourceTimeMs(normalized, wt.binding);
                    nlohmann::json out_row = nlohmann::json::object();
                    for (const auto& [col_name, col_type] : wt.columns) {
                        nlohmann::json def_cell =
                            (col_type == "Int") ? nlohmann::json(0)
                                                : ((col_type == "Double") ? nlohmann::json(0.0)
                                                                          : ((col_type == "Bool") ? nlohmann::json(false)
                                                                                                  : nlohmann::json("")));
                        if (normalized.contains(col_name)) {
                            out_row[col_name] = coerceJsonValue(normalized[col_name], col_type, def_cell);
                        } else {
                            out_row[col_name] = def_cell;
                        }
                    }
                    rows.push_back(std::move(out_row));
                }
                tree.setDataTableRows(wt.target_path, rows);
            }
        }
    }

    void shutdown() override {
        std::lock_guard<std::mutex> lk(poll_mtx_);
        stopStdioBridgeProcessLocked();
    }

private:
    struct WatchedAttrSpec {
        std::string handler;
        std::string source_path;
        std::string target_path;
        std::string data_type;
        nlohmann::json default_val;
        nlohmann::json binding = nlohmann::json::object();
    };

    struct WatchedTableSpec {
        std::string handler;
        std::string source_path;
        std::string target_path;
        int row_limit = 50;
        std::vector<std::pair<std::string, std::string>> columns;
        nlohmann::json binding = nlohmann::json::object();
    };

    bool startStdioBridgeProcess() {
        if (bridge_argv_.empty()) return false;
        int in_p[2]{-1, -1}, out_p[2]{-1, -1};
        if (::pipe(in_p) < 0) return false;
        if (::pipe(out_p) < 0) { ::close(in_p[0]); ::close(in_p[1]); return false; }
        pid_t pid = ::fork();
        if (pid < 0) {
            ::close(in_p[0]); ::close(in_p[1]); ::close(out_p[0]); ::close(out_p[1]);
            return false;
        }
        if (pid == 0) {
            ::dup2(in_p[0], STDIN_FILENO);
            ::dup2(out_p[1], STDOUT_FILENO);
            int dn = ::open("/dev/null", O_WRONLY);
            if (dn >= 0) { ::dup2(dn, STDERR_FILENO); ::close(dn); }
            ::close(in_p[0]); ::close(in_p[1]); ::close(out_p[0]); ::close(out_p[1]);
            std::vector<const char*> ptrs;
            for (const auto& s : bridge_argv_) ptrs.push_back(s.c_str());
            ptrs.push_back(nullptr);
            ::execvp(bridge_argv_[0].c_str(), const_cast<char* const*>(ptrs.data()));
            ::_exit(127);
        }
        ::close(in_p[0]); ::close(out_p[1]);
        bridge_in_fd_ = in_p[1];
        bridge_out_fd_ = out_p[0];
        bridge_pid_ = pid;
        LOG_INFO("generic_adapter_ext:" + node_name_, "已启动通用 stdio JSONL 桥接进程 PID=" + std::to_string(pid));
        return true;
    }

    void stopStdioBridgeProcessLocked() {
        if (bridge_in_fd_ >= 0) { ::close(bridge_in_fd_); bridge_in_fd_ = -1; }
        if (bridge_pid_ > 0) {
            ::kill(bridge_pid_, SIGTERM);
            int st = 0;
            ::waitpid(bridge_pid_, &st, 0);
            bridge_pid_ = -1;
        }
        if (bridge_out_fd_ >= 0) { ::close(bridge_out_fd_); bridge_out_fd_ = -1; }
    }

    bool requestStdioBridgeLocked(const nlohmann::json& req, nlohmann::json& resp_out, int timeout_ms = 2000) {
        if (bridge_pid_ <= 0 || bridge_in_fd_ < 0 || bridge_out_fd_ < 0) return false;
        std::string line = req.dump() + "\n";
        if (::write(bridge_in_fd_, line.data(), line.size()) != static_cast<ssize_t>(line.size())) {
            return false;
        }
        std::string acc;
        char ch = 0;
        const int64_t dl = nowSteadyMs() + std::max(200, timeout_ms);
        while (nowSteadyMs() < dl) {
            pollfd pfd{bridge_out_fd_, POLLIN, 0};
            int prc = ::poll(&pfd, 1, 100);
            if (prc > 0 && (pfd.revents & POLLIN)) {
                ssize_t n = ::read(bridge_out_fd_, &ch, 1);
                if (n <= 0) return false;
                if (ch == '\n') {
                    try {
                        resp_out = nlohmann::json::parse(acc);
                        return resp_out.is_object();
                    } catch (...) {
                        return false;
                    }
                }
                if (ch != '\r') acc.push_back(ch);
            }
        }
        return false;
    }

    CommandHandler makeHttpPostHandler(const std::string& cmd_name,
                                       const std::string& action_type,
                                       const nlohmann::json& default_args,
                                       const std::string& success_tpl,
                                       int timeout_ms,
                                       const std::string& cmd_host,
                                       int cmd_port,
                                       const std::string& cmd_path) {
        return [this, cmd_name, action_type, default_args, success_tpl, timeout_ms, cmd_host, cmd_port, cmd_path](
                   const nlohmann::json& args) -> CommandResult {
            nlohmann::json merged = default_args;
            if (args.is_object()) {
                for (auto it = args.begin(); it != args.end(); ++it) merged[it.key()] = it.value();
            }

            if (cmd_port > 0) {
                httplib::Client cli(cmd_host, cmd_port);
                int sec = std::max(1, timeout_ms / 1000);
                int usec = (timeout_ms % 1000) * 1000;
                cli.set_connection_timeout(1, 500000);
                cli.set_read_timeout(sec, usec);
                cli.set_write_timeout(sec, usec);

                nlohmann::json req_body = {
                    {"action", action_type},
                    {"command_name", cmd_name},
                    {"node_name", node_name_},
                    {"args", merged},
                    {"timestamp_ms", nowEpochMs()}
                };
                auto res = cli.Post(cmd_path.c_str(), req_body.dump(), "application/json");
                if (!res) {
                    return {false, "连接业务进程控制接口失败 (" + cmd_host + ":" + std::to_string(cmd_port) + cmd_path + ")", {}};
                }
                nlohmann::json resp_json = nlohmann::json::object();
                try {
                    if (!res->body.empty()) resp_json = nlohmann::json::parse(res->body);
                } catch (...) {}
                const bool ok = (res->status >= 200 && res->status < 300) && resp_json.value("ok", true);
                if (tree_ptr_) pollRefresh(*tree_ptr_);
                const std::string msg = resp_json.value(
                    "message",
                    ok ? replaceTemplateTokens(success_tpl, merged)
                       : ("业务接口返回错误 HTTP " + std::to_string(res->status)));
                return {ok, msg, resp_json};
            }

            if (!command_file_.empty()) {
                try {
                    fs::create_directories(fs::path(command_file_).parent_path());
                    std::ofstream ofs(command_file_, std::ios::app);
                    nlohmann::json line_obj = {
                        {"action", action_type},
                        {"command_name", cmd_name},
                        {"node_name", node_name_},
                        {"args", merged},
                        {"timestamp_ms", nowEpochMs()}
                    };
                    ofs << line_obj.dump() << "\n";
                } catch (const std::exception& ex) {
                    return {false, std::string("写入控制命令文件失败: ") + ex.what(), {}};
                }
                if (tree_ptr_) pollRefresh(*tree_ptr_);
                return {true, replaceTemplateTokens(success_tpl, merged), merged};
            }

            return {false, "未配置 control_http_port 或 command_file", {}};
        };
    }

    CommandHandler bindDeclarativeCommand(const ResolvedResourceDecl& decl) {
        const std::string handler = decl.binding.value("handler", "");
        nlohmann::json default_args = nlohmann::json::object();
        for (const auto& p : decl.params) default_args[p.name] = p.default_value;
        const int timeout_ms = std::max(500, decl.timeout_ms > 0 ? decl.timeout_ms : 10000);
        const std::string success_tpl = decl.binding.value("success_message", "已执行命令: " + decl.name);

        if (handler == "http_json_post" || handler == "http_json_cmd") {
            const std::string action_type = decl.binding.value("action_type", decl.name);
            const int cmd_port = decl.binding.value("http_port", control_port_);
            const std::string cmd_host = decl.binding.value("http_host", control_host_);
            const std::string cmd_path = decl.binding.value("http_path", control_path_);
            return makeHttpPostHandler(
                decl.name, action_type, default_args, success_tpl, timeout_ms, cmd_host, cmd_port, cmd_path);
        }

        if (handler == "cli_argv_cmd") {
            std::vector<std::string> argv_tpl;
            if (decl.binding.contains("argv") && decl.binding["argv"].is_array()) {
                for (const auto& a : decl.binding["argv"]) {
                    if (a.is_string()) argv_tpl.push_back(a.get<std::string>());
                }
            }
            if (argv_tpl.empty()) return nullptr;
            return [this, argv_tpl, default_args, success_tpl, timeout_ms](const nlohmann::json& args) -> CommandResult {
                nlohmann::json merged = default_args;
                if (args.is_object()) {
                    for (auto it = args.begin(); it != args.end(); ++it) merged[it.key()] = it.value();
                }
                merged["node_name"] = node_name_;
                std::vector<std::string> rendered;
                rendered.reserve(argv_tpl.size());
                for (const auto& t : argv_tpl) {
                    rendered.push_back(PathResolver::expandTokens(replaceTemplateTokens(t, merged), repo_root_));
                }
                auto [rc, out] = runSafeArgvCapture(rendered, timeout_ms);
                if (tree_ptr_) pollRefresh(*tree_ptr_);
                return {rc == 0, rc == 0 ? replaceTemplateTokens(success_tpl, merged) : out, {{"rc", rc}, {"output", out}}};
            };
        }

        if (handler == "stdio_bridge_cmd") {
            const std::string op_cmd = decl.binding.value("bridge_command", decl.name);
            return [this, op_cmd, default_args, success_tpl, timeout_ms](const nlohmann::json& args) -> CommandResult {
                nlohmann::json merged = default_args;
                if (args.is_object()) {
                    for (auto it = args.begin(); it != args.end(); ++it) merged[it.key()] = it.value();
                }
                nlohmann::json resp;
                bool ok_io = false;
                {
                    std::lock_guard<std::mutex> lk(poll_mtx_);
                    ok_io = requestStdioBridgeLocked(
                        {{"op", "exec"}, {"command", op_cmd}, {"node_name", node_name_}, {"args", merged}},
                        resp,
                        timeout_ms);
                }
                if (!ok_io) return {false, "通用 stdio JSONL 桥接进程未响应", {}};
                bool ok = resp.value("ok", true);
                return {ok, resp.value("message", ok ? replaceTemplateTokens(success_tpl, merged) : "桥接执行失败"), resp};
            };
        }
        return nullptr;
    }

    void setupFromLegacyInlineConfig(ResourceTree& tree) {
        if (cfg_.contains("watched_attributes") && cfg_["watched_attributes"].is_array()) {
            for (const auto& item : cfg_["watched_attributes"]) {
                if (!item.is_object()) continue;
                const std::string src = item.value("source_path", "");
                const std::string local = item.value("local_name", src);
                const std::string dtype = item.value("data_type", "String");
                nlohmann::json def_val = item.contains("default_value")
                    ? item["default_value"]
                    : ((dtype == "Int") ? nlohmann::json(0)
                                        : ((dtype == "Double") ? nlohmann::json(0.0)
                                                               : ((dtype == "Bool") ? nlohmann::json(false)
                                                                                    : nlohmann::json(""))));
                if (local.empty()) continue;
                const std::string target = ((local == "业务服务在线") ? support_path_ : base_path_) + "/" + local;
                tree.registerAttribute(target, dtype, def_val, true);
                watched_attrs_.push_back({"json_state_attr", src, target, dtype, def_val, item});
            }
        }

        if (cfg_.contains("watched_tables") && cfg_["watched_tables"].is_array()) {
            for (const auto& item : cfg_["watched_tables"]) {
                if (!item.is_object()) continue;
                WatchedTableSpec tspec;
                tspec.handler = "json_state_table";
                tspec.source_path = item.value("source_path", "");
                const std::string local = item.value("local_name", tspec.source_path);
                tspec.row_limit = std::max(1, item.value("row_limit", 50));
                tspec.binding = item;
                if (item.contains("columns") && item["columns"].is_array()) {
                    for (const auto& c : item["columns"]) {
                        if (c.is_array() && c.size() >= 2 && c[0].is_string() && c[1].is_string()) {
                            tspec.columns.emplace_back(c[0].get<std::string>(), c[1].get<std::string>());
                        } else if (c.is_object()) {
                            std::string cn = c.value("name", "");
                            std::string ct = c.value("type", "String");
                            if (!cn.empty()) tspec.columns.emplace_back(cn, ct);
                        }
                    }
                }
                if (local.empty() || tspec.columns.empty()) continue;
                tspec.target_path = base_path_ + "/" + local;
                tree.registerDataTable(tspec.target_path, tspec.columns);
                watched_tables_.push_back(std::move(tspec));
            }
        }

        if (cfg_.contains("custom_commands") && cfg_["custom_commands"].is_array()) {
            for (const auto& cmd : cfg_["custom_commands"]) {
                if (!cmd.is_object()) continue;
                const std::string cmd_name = cmd.value("name", "");
                if (cmd_name.empty()) continue;
                const std::string desc = cmd.value("description", "执行节点协同业务控制命令");
                const int timeout_ms = std::max(500, cmd.value("timeout_ms", 10000));
                const std::string action_type = cmd.value("action_type", cmd_name);
                const std::string success_tpl = cmd.value("success_message", "已执行命令: " + cmd_name);
                const int cmd_port = cmd.value("http_port", control_port_);
                const std::string cmd_host = cmd.value("http_host", control_host_);
                const std::string cmd_path = cmd.value("http_path", control_path_);

                std::vector<CommandParamDef> param_defs;
                nlohmann::json default_args = nlohmann::json::object();
                if (cmd.contains("params") && cmd["params"].is_array()) {
                    for (const auto& p : cmd["params"]) {
                        if (!p.is_object()) continue;
                        std::string pname = p.value("name", "");
                        if (pname.empty()) continue;
                        std::string ptype = p.value("type", "String");
                        nlohmann::json pdef = p.contains("default") ? p["default"] : nlohmann::json("");
                        std::string pdesc = p.value("description", "");
                        param_defs.push_back({pname, ptype, pdef, pdesc});
                        default_args[pname] = pdef;
                    }
                }
                const std::string cmd_se = cmd.value(
                    "side_effect", (action_type == "preset_assemble") ? "idempotent" : "non_idempotent");
                tree.registerCommand(
                    input_ctrl_path_ + "/" + cmd_name,
                    param_defs,
                    makeHttpPostHandler(
                        cmd_name, action_type, default_args, success_tpl, timeout_ms, cmd_host, cmd_port, cmd_path),
                    desc,
                    {input_ctrl_path_ + "/" + cmd_name},
                    timeout_ms,
                    cmd_se);
            }
        }
    }

    nlohmann::json cfg_;
    ResourceTree* tree_ptr_ = nullptr;
    std::string node_name_;
    std::string repo_root_;
    std::string support_path_;
    std::string base_path_;
    std::string input_ctrl_path_;
    std::string state_file_;
    std::string command_file_;
    std::string control_host_ = "127.0.0.1";
    int control_port_ = 0;
    std::string control_path_ = "/command";
    std::string telemetry_http_path_ = "/state";

    std::vector<std::string> bridge_argv_;
    pid_t bridge_pid_ = -1;
    int bridge_in_fd_ = -1;
    int bridge_out_fd_ = -1;

    std::vector<WatchedAttrSpec> watched_attrs_;
    std::vector<WatchedTableSpec> watched_tables_;
    std::mutex poll_mtx_;
};

}  // namespace thesis

THESIS_EXPORT_PLUGIN(thesis::JsonTelemetryExtensionPlugin)
