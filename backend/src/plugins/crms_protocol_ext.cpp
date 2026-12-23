#include "plugin/extension_plugin.hpp"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>
#include "common/logger.hpp"
#include "common/time_utils.hpp"
#include "node/drivers/http_port_driver.hpp"

namespace thesis {

namespace {

int64_t extractRowOrderKey(const nlohmann::json& row, const char* key, int64_t fallback) {
    if (!row.is_object()) return fallback;
    auto it = row.find(key);
    if (it == row.end()) return fallback;
    if (it->is_number_integer()) return it->get<int64_t>();
    if (it->is_number()) return static_cast<int64_t>(it->get<double>());
    return fallback;
}

std::string jsonScalarToPlain(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
    }
    if (v.is_null()) return "";
    return v.dump();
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

// Persistent pipe wrapper for `crms-control-bridge --host <host> --rest-port <rest> --jsonl-stdio`
class PersistentBridgeSession {
public:
    PersistentBridgeSession() = default;
    ~PersistentBridgeSession() { closeSession(); }

    void configure(std::string bin_path, std::string host_ip, int cli_port, int rest_port, std::string app_name) {
        bin_path_ = std::move(bin_path);
        host_ip_ = host_ip.empty() ? "127.0.0.1" : std::move(host_ip);
        cli_port_ = cli_port;
        rest_port_ = rest_port;
        app_name_ = std::move(app_name);
    }

    void closeSession() {
        std::lock_guard<std::mutex> lk(mtx_);
        closeSessionUnlocked();
    }

    std::optional<nlohmann::json> requestJson(nlohmann::json req, int timeout_ms = 2800) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (!ensureStartedUnlocked()) return std::nullopt;
        const std::string req_id = "req_" + std::to_string(++seq_);
        req["id"] = req_id;
        std::string line = req.dump() + "\n";
        if (::write(stdin_fd_, line.data(), line.size()) != static_cast<ssize_t>(line.size())) {
            closeSessionUnlocked();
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
                closeSessionUnlocked();
                return std::nullopt;
            }
            char tmp[4096];
            ssize_t n = ::read(stdout_fd_, tmp, sizeof(tmp));
            if (n <= 0) {
                closeSessionUnlocked();
                return std::nullopt;
            }
            read_buf_.append(tmp, static_cast<std::size_t>(n));
        }
        closeSessionUnlocked();
        return std::nullopt;
    }

private:
    void closeSessionUnlocked() {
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

    bool ensureStartedUnlocked() {
        if (pid_ > 0) {
            int status = 0;
            pid_t w = ::waitpid(pid_, &status, WNOHANG);
            if (w == 0) return true;
            pid_ = -1;
            closeSessionUnlocked();
        }
        if (bin_path_.empty()) return false;
        int target_port = (rest_port_ > 0) ? rest_port_ : cli_port_;
        if (!HttpPortDriver::probeTcpPort(host_ip_, target_port, 120)) {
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
                        "--host", host_ip_.c_str(),
                        "--port", port_s.c_str(),
                        "--rest-port", rest_s.c_str(),
                        "--app-name", app_name_.c_str(),
                        "--timeout-ms", "2500",
                        "--jsonl-stdio",
                        static_cast<char*>(nullptr));
            } else {
                ::execl(bin_path_.c_str(), bin_path_.c_str(),
                        "--host", host_ip_.c_str(),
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

    std::string bin_path_;
    std::string host_ip_ = "127.0.0.1";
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
    std::string pluginName() const override { return "软件协议桥接扩展动态库"; }

    bool initialize(const nlohmann::json& node_config, ResourceTree& tree) override {
        cfg_ = node_config;
        node_name_ = cfg_.value("name", "");
        slug_ = cfg_.value("slug", "node");
        for (char& c : slug_) {
            if (c == '-') c = '_';
        }
        host_ip_ = cfg_.value("host_ip", "127.0.0.1");
        cli_port_ = cfg_.value("cli_port", 19898);
        interop_port_ = cfg_.value("interop_port", 19888);
        rest_port_ = cfg_.value("rest_port", 11121);
        bridge_bin_ = cfg_.value("crms_bridge_bin", "");
        business_subtree_ = cfg_.value("business_subtree", "CRMS业务状态");
        native_stmt_cmd_ = cfg_.value("native_stmt_command", "执行CRMS语句");
        base_path_ = "/root/" + node_name_ + "/" + business_subtree_;

        // Load truth-isolation keywords from node config (always retain core generic truth keys)
        forbidden_truth_keys_ = {"truth_target", "truth_position_m", "truth_velocity_mps", "truth_identity"};
        if (cfg_.contains("forbidden_truth_keys") && cfg_["forbidden_truth_keys"].is_array()) {
            for (const auto& k : cfg_["forbidden_truth_keys"]) {
                if (k.is_string()) {
                    const std::string ks = k.get<std::string>();
                    if (!ks.empty() &&
                        std::find(forbidden_truth_keys_.begin(), forbidden_truth_keys_.end(), ks) ==
                            forbidden_truth_keys_.end()) {
                        forbidden_truth_keys_.push_back(ks);
                    }
                }
            }
        }

        rest_session_.configure(bridge_bin_, host_ip_, cli_port_, rest_port_, "thesis_obs_" + slug_);

        tree.registerAttribute(base_path_ + "/协议桥接状态", "String", "待连接", true);
        setupWatchedAttributesFromConfig(tree);
        setupWatchedTablesFromConfig(tree);
        setupCommands(tree);
        pollRefresh(tree);
        return true;
    }

    void pollRefresh(ResourceTree& tree) override {
        std::unique_lock<std::mutex> poll_lk(poll_mtx_, std::try_to_lock);
        if (!poll_lk.owns_lock()) return;

        if (!watched_attrs_.empty()) {
            nlohmann::json batch = nlohmann::json::array();
            for (const auto& w : watched_attrs_) {
                batch.push_back(w.source_full_path);
            }
            auto resp = rest_session_.requestJson({
                {"batch_retrieve", batch},
                {"timeout_ms", 2000}
            });
            if (!resp.has_value() || containsForbiddenTruth(*resp) || !resp->value("ok", false)) {
                tree.setAttributeValue(base_path_ + "/协议桥接状态", "未连接");
                if (resp.has_value() && !resp->value("ok", false)) {
                    rest_session_.closeSession();
                }
                return;
            }
            tree.setAttributeValue(base_path_ + "/协议桥接状态", "在线已连接");

            if (resp->contains("results") && (*resp)["results"].is_array()) {
                const auto& results = (*resp)["results"];
                for (std::size_t i = 0; i < results.size(); ++i) {
                    const auto& item = results[i];
                    if (!item.is_object()) continue;

                    std::size_t target_idx = i;
                    const std::string item_to = item.value("to", "");
                    if (!item_to.empty()) {
                        auto mit = attr_idx_by_source_.find(item_to);
                        if (mit != attr_idx_by_source_.end()) {
                            target_idx = mit->second;
                        } else {
                            continue;
                        }
                    }
                    if (target_idx >= watched_attrs_.size()) continue;
                    const auto& wa = watched_attrs_[target_idx];

                    if (!item.value("ok", false)) {
                        if (item.value("status_name", "") == "Resource_not_exist") {
                            tree.setAttributeValue(wa.local_path, wa.default_val);
                        }
                        continue;
                    }
                    if (item.contains("responses") && item["responses"].is_array() && !item["responses"].empty()) {
                        const auto& r0 = item["responses"][0];
                        if (r0.contains("content") && r0["content"].is_object() && r0["content"].contains("value")) {
                            const auto& val = r0["content"]["value"];
                            if (containsForbiddenTruth(val)) continue;
                            if ((wa.data_type == "Int" || wa.data_type == "Double") && val.is_string()) {
                                const std::string vs = val.get<std::string>();
                                try {
                                    std::size_t pos = 0;
                                    (void)std::stod(vs, &pos);
                                    if (pos != vs.size()) continue;
                                } catch (...) {
                                    continue;
                                }
                            }
                            tree.setAttributeValue(wa.local_path, val);
                        }
                    }
                }
            }
        }

        if (!watched_tables_.empty()) {
            const int64_t now_ms = nowSteadyMs();
            if (last_table_sync_ms_ == 0 || (now_ms - last_table_sync_ms_) >= 1000) {
                last_table_sync_ms_ = now_ms;
                syncBusinessDataTablesLocked(tree);
            }
        }
    }

    void shutdown() override {
        rest_session_.closeSession();
    }

private:
    struct WatchedAttr {
        std::string source_full_path;
        std::string local_path;
        std::string data_type;
        nlohmann::json default_val;
    };

    struct WatchedTable {
        std::string source_full_path;
        std::string local_path;
        int row_limit = 60;
    };

    bool containsForbiddenTruth(const nlohmann::json& j) const {
        if (j.is_object()) {
            for (auto it = j.begin(); it != j.end(); ++it) {
                for (const auto& fk : forbidden_truth_keys_) {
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
            for (const auto& fk : forbidden_truth_keys_) {
                if (s.find(fk) != std::string::npos) return true;
            }
        }
        return false;
    }

    bool containsForbiddenTruthText(const std::string& s) const {
        for (const auto& fk : forbidden_truth_keys_) {
            if (!fk.empty() && s.find(fk) != std::string::npos) return true;
        }
        return false;
    }

    std::string resolveSourcePath(const std::string& rel_or_abs) const {
        if (rel_or_abs.rfind("/root/", 0) == 0) return rel_or_abs;
        return "/root/" + node_name_ + "/" + rel_or_abs;
    }

    void setupWatchedAttributesFromConfig(ResourceTree& tree) {
        if (cfg_.contains("watched_attributes") && cfg_["watched_attributes"].is_array()) {
            for (const auto& wa : cfg_["watched_attributes"]) {
                if (!wa.is_object()) continue;
                const std::string src = wa.value("source_path", "");
                const std::string local = wa.value("local_name", "");
                const std::string dtype = wa.value("data_type", "String");
                const nlohmann::json def_val = wa.contains("default_value") ? wa["default_value"] : nlohmann::json("");
                if (src.empty() || local.empty()) continue;

                std::string full_src = resolveSourcePath(src);
                std::string full_local = base_path_ + "/" + local;
                tree.registerAttribute(full_local, dtype, def_val, true);
                attr_idx_by_source_[full_src] = watched_attrs_.size();
                watched_attrs_.push_back({full_src, full_local, dtype, def_val});
            }
        }
    }

    void setupWatchedTablesFromConfig(ResourceTree& tree) {
        if (cfg_.contains("watched_tables") && cfg_["watched_tables"].is_array()) {
            for (const auto& wt : cfg_["watched_tables"]) {
                if (!wt.is_object()) continue;
                const std::string src = wt.value("source_path", "");
                const std::string local = wt.value("local_name", "");
                const int row_limit = std::max(1, wt.value("row_limit", 60));
                if (src.empty() || local.empty()) continue;

                std::vector<std::pair<std::string, std::string>> cols;
                if (wt.contains("columns") && wt["columns"].is_array()) {
                    for (const auto& col : wt["columns"]) {
                        if (col.is_array() && col.size() >= 2) {
                            cols.emplace_back(col[0].get<std::string>(), col[1].get<std::string>());
                        } else if (col.is_object()) {
                            cols.emplace_back(col.value("name", ""), col.value("type", "String"));
                        }
                    }
                }
                std::string full_src = resolveSourcePath(src);
                std::string full_local = base_path_ + "/" + local;
                tree.registerDataTable(full_local, cols);
                table_idx_by_source_[full_src] = watched_tables_.size();
                watched_tables_.push_back({full_src, full_local, row_limit});
            }
        }
    }

    void syncBusinessDataTablesLocked(ResourceTree& tree) {
        nlohmann::json batch = nlohmann::json::array();
        for (const auto& wt : watched_tables_) {
            batch.push_back({
                {"path", wt.source_full_path},
                {"limit", wt.row_limit},
                {"tail", true}
            });
        }
        auto resp = rest_session_.requestJson({
            {"batch_retrieve", batch},
            {"timeout_ms", 2000}
        });
        if (!resp.has_value() || containsForbiddenTruth(*resp)) {
            return;
        }
        if (!resp->contains("results") || !(*resp)["results"].is_array()) {
            return;
        }

        const auto& results = (*resp)["results"];
        for (std::size_t i = 0; i < results.size(); ++i) {
            const auto& item = results[i];
            if (!item.is_object()) continue;
            std::size_t target_idx = i;
            const std::string item_to = item.value("to", "");
            if (!item_to.empty()) {
                auto mit = table_idx_by_source_.find(item_to);
                if (mit != table_idx_by_source_.end()) {
                    target_idx = mit->second;
                } else {
                    continue;
                }
            }
            if (target_idx >= watched_tables_.size()) continue;
            const auto& wt = watched_tables_[target_idx];

            if (!item.value("ok", false)) {
                if (item.value("status_name", "") == "Resource_not_exist") {
                    tree.setDataTableRows(wt.local_path, {});
                }
                continue;
            }
            if (!item.contains("responses") || !item["responses"].is_array() || item["responses"].empty()) {
                continue;
            }
            const auto& r0 = item["responses"][0];
            if (!r0.contains("content") || !r0["content"].is_object()) continue;
            const auto& content = r0["content"];
            if (!content.contains("rows") || !content["rows"].is_array()) continue;

            std::vector<nlohmann::json> raw_rows;
            raw_rows.reserve(content["rows"].size());
            for (const auto& row : content["rows"]) {
                if (!row.is_object() || containsForbiddenTruth(row)) continue;
                raw_rows.push_back(row);
            }

            std::stable_sort(raw_rows.begin(), raw_rows.end(),
                             [](const nlohmann::json& a, const nlohmann::json& b) {
                                 const int64_t ida = extractRowOrderKey(a, "__default_internal_row_id", -1);
                                 const int64_t idb = extractRowOrderKey(b, "__default_internal_row_id", -1);
                                 if (ida >= 0 && idb >= 0 && ida != idb) return ida < idb;
                                 const int64_t tsa = extractRowOrderKey(a, "sim_time_ms", 0);
                                 const int64_t tsb = extractRowOrderKey(b, "sim_time_ms", 0);
                                 return tsa < tsb;
                             });

            std::vector<nlohmann::json> clean_rows;
            clean_rows.reserve(raw_rows.size());
            for (const auto& row : raw_rows) {
                nlohmann::json clean = nlohmann::json::object();
                for (auto it = row.begin(); it != row.end(); ++it) {
                    if (it.key().rfind("__", 0) == 0) continue;
                    clean[it.key()] = it.value();
                }
                clean_rows.push_back(std::move(clean));
            }
            tree.setDataTableRows(wt.local_path, clean_rows);
        }
    }

    void forceImmediateRefresh(ResourceTree& tree) {
        {
            std::unique_lock<std::mutex> poll_lk(poll_mtx_, std::try_to_lock);
            if (poll_lk.owns_lock()) {
                last_table_sync_ms_ = 0;
            }
        }
        pollRefresh(tree);
    }

    void setupCommands(ResourceTree& tree) {
        tree.registerCommand(
            base_path_ + "/" + native_stmt_cmd_,
            {{"sql_cmd", "String", "RETRIEVE FROM /root/" + node_name_ + "/业务服务/已加载服务列表;", "原生资源操作语句"}},
            [this](const nlohmann::json& args) -> CommandResult {
                if (containsForbiddenTruth(args)) {
                    return {false, "安全拦截：禁止向被测节点写入仿真真值字段", {}};
                }
                std::string sql = args.value("sql_cmd", "");
                if (sql.empty()) return {false, "sql_cmd 不能为空", {}};
                auto [rc, out] = runOneShotBridge({
                    bridge_bin_, "--host", host_ip_,
                    "--port", std::to_string(cli_port_),
                    "--app-name", "thesis_cmd_" + slug_,
                    "--cmd", sql
                });
                try {
                    auto j = nlohmann::json::parse(out);
                    if (containsForbiddenTruth(j)) {
                        return {false, "安全拦截：返回结果包含禁止的客观真值字段", {}};
                    }
                    bool ok = j.value("ok", rc == 0);
                    return {ok, j.value("detail_message", ok ? "资源控制语句执行成功" : "资源控制语句执行失败"), j};
                } catch (...) {
                    return {rc == 0, out.empty() ? "执行失败" : out, {{"raw", out}}};
                }
            },
            "通过协议桥接器向当前节点发送原生资源操作语句");

        tree.registerCommand(
            base_path_ + "/读取CRMS资源路径",
            {{"resource_path", "String", "/root/" + node_name_ + "/业务服务/已加载服务列表", "目标资源路径"}},
            [this](const nlohmann::json& args) -> CommandResult {
                if (containsForbiddenTruth(args)) {
                    return {false, "安全拦截：禁止在节点查询中使用真值关键字", {}};
                }
                std::string rpath = args.value("resource_path", "");
                if (rpath.empty()) return {false, "resource_path 不能为空", {}};
                auto resp = rest_session_.requestJson({
                    {"batch_retrieve", nlohmann::json::array({rpath})},
                    {"timeout_ms", 2500}
                });
                if (!resp.has_value()) {
                    return {false, "读取路径超时或节点未连接: " + rpath, {}};
                }
                if (containsForbiddenTruth(*resp)) {
                    return {false, "安全拦截：读取结果包含禁止的客观真值字段", {}};
                }
                return {resp->value("ok", true), "读取完成: " + rpath, *resp};
            },
            "读取当前节点指定资源路径的实时值");

        tree.registerCommand(
            base_path_ + "/启动基础服务",
            {{"service_spec", "String", "", "基础服务名称或 Name=/opt/crms-dut/lib/libName.so"}},
            [this, &tree](const nlohmann::json& args) -> CommandResult {
                if (containsForbiddenTruth(args)) {
                    return {false, "安全拦截：禁止向被测节点写入仿真真值字段", {}};
                }
                std::string spec = args.value("service_spec", "");
                if (spec.empty()) return {false, "service_spec 不能为空", {}};
                if (spec.find('=') == std::string::npos && spec.find('/') == std::string::npos) {
                    spec = spec + "=/opt/crms-dut/lib/lib" + spec + ".so";
                }
                auto [rc, out] = runOneShotBridge({
                    bridge_bin_, "--host", host_ip_,
                    "--port", std::to_string(cli_port_),
                    "--app-name", "thesis_cmd_" + slug_,
                    "--start-service", spec
                });
                forceImmediateRefresh(tree);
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
            {{"service_name", "String", "", "基础服务名称"}},
            [this, &tree](const nlohmann::json& args) -> CommandResult {
                if (containsForbiddenTruth(args)) {
                    return {false, "安全拦截：禁止向被测节点写入仿真真值字段", {}};
                }
                std::string sname = args.value("service_name", "");
                if (sname.empty()) return {false, "service_name 不能为空", {}};
                auto [rc, out] = runOneShotBridge({
                    bridge_bin_, "--host", host_ip_,
                    "--port", std::to_string(cli_port_),
                    "--app-name", "thesis_cmd_" + slug_,
                    "--stop-service", sname
                });
                forceImmediateRefresh(tree);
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
                if (containsForbiddenTruth(args)) {
                    return {false, "安全拦截：禁止向互操作脚本传入仿真真值字段", {}};
                }
                std::string sname = args.value("script_name", "");
                if (sname.empty()) return {false, "script_name 不能为空", {}};
                std::vector<std::string> cmd = {
                    bridge_bin_, "--host", host_ip_,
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
            "通过互操作端口触发节点预置互操作脚本");

        // Config-driven custom commands (e.g. mission dispatch command defined in configs/nodes/*.json)
        if (cfg_.contains("custom_commands") && cfg_["custom_commands"].is_array()) {
            for (const auto& cc : cfg_["custom_commands"]) {
                if (!cc.is_object()) continue;
                const std::string cname = cc.value("name", "");
                const std::string cdesc = cc.value("description", "");
                const std::string sql_tpl = cc.value("sql_template", "");
                const std::string ok_tpl = cc.value("success_message", "命令执行成功");
                const int timeout_ms = cc.value("timeout_ms", 0);
                if (cname.empty() || sql_tpl.empty()) continue;

                std::vector<CommandParamDef> param_defs;
                if (cc.contains("params") && cc["params"].is_array()) {
                    for (const auto& pd : cc["params"]) {
                        if (!pd.is_object()) continue;
                        param_defs.push_back({
                            pd.value("name", ""),
                            pd.value("type", "String"),
                            pd.contains("default") ? pd["default"] : nlohmann::json(""),
                            pd.value("description", "")
                        });
                    }
                }

                tree.registerCommand(
                    base_path_ + "/" + cname,
                    param_defs,
                    [this, &tree, param_defs, sql_tpl, ok_tpl](const nlohmann::json& args) -> CommandResult {
                        if (containsForbiddenTruth(args)) {
                            return {false, "安全拦截：禁止向被测节点请求传入仿真真值字段", {}};
                        }
                        std::string sql = sql_tpl;
                        std::string ok_msg = ok_tpl;
                        for (const auto& pd : param_defs) {
                            nlohmann::json val = args.contains(pd.name) ? args[pd.name] : pd.default_value;
                            std::string s_val = jsonScalarToPlain(val);
                            sql = replaceAll(sql, "${" + pd.name + "}", s_val);
                            ok_msg = replaceAll(ok_msg, "${" + pd.name + "}", s_val);
                        }
                        if (containsForbiddenTruthText(sql)) {
                            return {false, "安全拦截：构造语句包含禁止的客观真值字段", {}};
                        }
                        auto [rc, out] = runOneShotBridge({
                            bridge_bin_, "--host", host_ip_,
                            "--port", std::to_string(cli_port_),
                            "--app-name", "thesis_cmd_" + slug_,
                            "--cmd", sql
                        });
                        forceImmediateRefresh(tree);
                        try {
                            auto j = nlohmann::json::parse(out);
                            if (containsForbiddenTruth(j)) {
                                return {false, "安全拦截：返回结果包含禁止的客观真值字段", {}};
                            }
                            bool ok = j.value("ok", rc == 0);
                            return {ok, ok ? ok_msg : j.value("detail_message", out), j};
                        } catch (...) {
                            return {rc == 0, out, {{"raw", out}}};
                        }
                    },
                    cdesc,
                    {},
                    timeout_ms);
            }
        }
    }

    nlohmann::json cfg_;
    std::string node_name_;
    std::string slug_;
    std::string host_ip_ = "127.0.0.1";
    std::string business_subtree_;
    std::string native_stmt_cmd_;
    std::string base_path_;
    std::string bridge_bin_;
    int cli_port_ = 0;
    int interop_port_ = 0;
    int rest_port_ = 0;
    std::vector<std::string> forbidden_truth_keys_;
    PersistentBridgeSession rest_session_;
    std::vector<WatchedAttr> watched_attrs_;
    std::unordered_map<std::string, std::size_t> attr_idx_by_source_;
    std::vector<WatchedTable> watched_tables_;
    std::unordered_map<std::string, std::size_t> table_idx_by_source_;
    std::mutex poll_mtx_;
    int64_t last_table_sync_ms_ = 0;
};

}  // namespace thesis

THESIS_EXPORT_PLUGIN(::thesis::CrmsProtocolExtension)
