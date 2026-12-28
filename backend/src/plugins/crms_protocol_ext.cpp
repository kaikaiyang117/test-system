#include "plugin/extension_plugin.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>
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

std::string trimWhitespace(const std::string& s) {
    std::size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    std::size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

int64_t extractReplayIntArg(const nlohmann::json& args, const char* key, int64_t fallback) {
    if (!args.is_object() || !args.contains(key) || args[key].is_null()) return fallback;
    const auto& v = args[key];
    if (v.is_number_integer()) return v.get<int64_t>();
    if (v.is_number()) return static_cast<int64_t>(std::llround(v.get<double>()));
    if (v.is_string()) {
        try {
            std::size_t pos = 0;
            const std::string s = trimWhitespace(v.get<std::string>());
            if (s.empty()) return fallback;
            const int64_t parsed = std::stoll(s, &pos);
            if (pos == s.size()) return parsed;
        } catch (...) {
        }
    }
    return fallback;
}

int connectTcpNoDelay(const std::string& host, int port, int timeout_ms = 2000) {
    if (port <= 0 || port > 65535) return -1;
    const std::string eff_host = host.empty() ? "127.0.0.1" : host;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, eff_host.c_str(), &addr.sin_addr) <= 0) {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* res = nullptr;
        if (::getaddrinfo(eff_host.c_str(), nullptr, &hints, &res) != 0 || !res) {
            if (res) ::freeaddrinfo(res);
            return -1;
        }
        std::memcpy(&addr.sin_addr,
                    &reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr,
                    sizeof(in_addr));
        ::freeaddrinfo(res);
    }

    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    const int orig_flags = ::fcntl(fd, F_GETFL, 0);
    if (orig_flags >= 0) {
        ::fcntl(fd, F_SETFL, orig_flags | O_NONBLOCK);
    }

    bool connected = false;
    const int rc = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (rc == 0) {
        connected = true;
    } else if (errno == EINPROGRESS) {
        pollfd pfd{};
        pfd.fd = fd;
        pfd.events = POLLOUT;
        if (::poll(&pfd, 1, timeout_ms) > 0) {
            int so_err = 0;
            socklen_t slen = sizeof(so_err);
            if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &slen) == 0 && so_err == 0) {
                connected = true;
            }
        }
    }

    if (!connected) {
        ::close(fd);
        return -1;
    }

    if (orig_flags >= 0) {
        ::fcntl(fd, F_SETFL, orig_flags);
    }
    const int one = 1;
    (void)::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

    timeval snd_tv{};
    snd_tv.tv_sec = 2;
    snd_tv.tv_usec = 0;
    (void)::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &snd_tv, sizeof(snd_tv));
    return fd;
}

bool sendAllNoSignal(int fd, const std::string& data) {
    std::size_t total = 0;
    while (total < data.size()) {
        ssize_t n = ::send(fd, data.data() + total, data.size() - total, MSG_NOSIGNAL);
        if (n > 0) {
            total += static_cast<std::size_t>(n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            return false;
        }
    }
    return true;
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
        shutting_down_.store(false, std::memory_order_release);
        node_name_ = cfg_.value("name", "");
        slug_ = cfg_.value("slug", "node");
        for (char& c : slug_) {
            if (c == '-') c = '_';
        }
        host_ip_ = cfg_.value("host_ip", "127.0.0.1");
        cli_port_ = cfg_.value("cli_port", 19898);
        interop_port_ = cfg_.value("interop_port", 19888);
        rest_port_ = cfg_.value("rest_port", 11121);
        sim_port_ = cfg_.value("sim_port", 0);
        table_sync_interval_ms_ = std::max<int64_t>(80, cfg_.value("table_sync_interval_ms", 160));
        bridge_bin_ = cfg_.value("crms_bridge_bin", "");
        business_subtree_ = cfg_.value("business_subtree", "被测软件/业务功能服务");
        native_stmt_cmd_ = cfg_.value("native_stmt_command", "执行CRMS语句");
        support_path_ = "/root/" + node_name_ + "/被测软件/基础支撑软件";
        base_path_ = "/root/" + node_name_ + "/被测软件/业务功能服务";
        sw_ctrl_path_ = "/root/" + node_name_ + "/测试站组件/软件运行控制";
        input_ctrl_path_ = "/root/" + node_name_ + "/测试站组件/测试输入控制";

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

        tree.registerAttribute(support_path_ + "/协议桥接状态", "String", "待连接", true);
        tree.registerAttribute(input_ctrl_path_ + "/最近回放总帧数", "Int", int64_t{0}, true);
        tree.registerAttribute(input_ctrl_path_ + "/最近回放首帧源端时刻ms", "Int", int64_t{0}, true);
        tree.registerAttribute(input_ctrl_path_ + "/最近回放末帧源端时刻ms", "Int", int64_t{0}, true);
        tree.registerDataTable(input_ctrl_path_ + "/回放帧写入记录表", {
            {"frame_idx", "Int"},
            {"sim_time_ms", "Int"},
            {"source_write_epoch_ms", "Int"},
            {"packet_count", "Int"},
            {"target_channel", "String"}
        });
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
            bool session_alive = false;
            if (resp.has_value() && resp->contains("results") && (*resp)["results"].is_array()) {
                for (const auto& r_it : (*resp)["results"]) {
                    if (r_it.is_object() && r_it.value("ok", false)) {
                        session_alive = true;
                        break;
                    }
                }
            }
            if (!resp.has_value() || containsForbiddenTruth(*resp) || (!resp->value("ok", false) && !session_alive)) {
                tree.setAttributeValue(support_path_ + "/协议桥接状态", "未连接");
                if (resp.has_value()) {
                    rest_session_.closeSession();
                }
                return;
            }
            tree.setAttributeValue(support_path_ + "/协议桥接状态", "在线已连接");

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
                        tree.setAttributeValue(wa.local_path, wa.default_val);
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
            if (last_table_sync_ms_ == 0 || (now_ms - last_table_sync_ms_) >= table_sync_interval_ms_) {
                last_table_sync_ms_ = now_ms;
                syncBusinessDataTablesLocked(tree);
            }
        }
    }

    void shutdown() override {
        shutting_down_.store(true, std::memory_order_release);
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
                const std::string sub_hint = wa.value("subtree", "");
                const bool is_support = (sub_hint == "基础支撑软件") ||
                    (src.rfind("业务服务/", 0) == 0) ||
                    (src.find("/业务服务/") != std::string::npos);
                std::string full_local = (is_support ? support_path_ : base_path_) + "/" + local;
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
            sw_ctrl_path_ + "/" + native_stmt_cmd_,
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
            "通过协议桥接器向当前节点发送原生资源操作语句", {support_path_, base_path_}, 30000, "idempotent");

        tree.registerCommand(
            sw_ctrl_path_ + "/读取CRMS资源路径",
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
            "读取当前节点指定资源路径的实时值", {sw_ctrl_path_ + "/读取CRMS资源路径"}, 10000, "readonly");

        tree.registerCommand(
            sw_ctrl_path_ + "/启动基础服务",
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
            "通过 START SERVICE BasicService 动态加载或恢复业务服务", {support_path_, base_path_}, 30000, "idempotent");

        tree.registerCommand(
            sw_ctrl_path_ + "/停止基础服务",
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
            sw_ctrl_path_ + "/调用互操作脚本",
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
            "通过互操作端口触发节点预置互操作脚本", {base_path_}, 30000, "non_idempotent");

        tree.registerCommand(
            input_ctrl_path_ + "/加载并同步回放本地数据包",
            {
                {"dataset_path", "String", "", "本地预录 JSONL 数据包文件路径"},
                {"interval_ms", "Int", 1000, "相邻回放帧周期 (ms)"},
                {"target_input_table", "String", "", "可选本地输入数据表路径；为空或为 sim_port 时写入节点本地观测接入端口"},
                {"max_frames", "Int", 0, "最大回放逻辑帧数 (0 表示回放全部帧)"}
            },
            [this, &tree](const nlohmann::json& args) -> CommandResult {
                return executeLocalPacketReplay(tree, args);
            },
            "读取本地预录 JSONL 数据包并按单调时钟周期同步注入节点本地观测输入通道",
            {input_ctrl_path_ + "/加载并同步回放本地数据包"},
            180000,
            "non_idempotent");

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

                const std::string cc_sub = cc.value("control_subtree", "测试输入控制");
                const std::string cc_se = cc.value("side_effect", "non_idempotent");
                const std::string cc_dir = "/root/" + node_name_ + "/测试站组件/" + cc_sub;
                tree.registerCommand(
                    cc_dir + "/" + cname,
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

    CommandResult executeLocalPacketReplay(ResourceTree& tree, const nlohmann::json& args) {
        if (containsForbiddenTruth(args)) {
            return {false, "安全拦截：回放命令参数包含禁止的客观真值字段", {}};
        }

        const std::string dataset_path =
            (args.contains("dataset_path") && args["dataset_path"].is_string())
                ? trimWhitespace(args["dataset_path"].get<std::string>())
                : std::string("");
        const int64_t interval_ms = std::max<int64_t>(0, extractReplayIntArg(args, "interval_ms", 1000));
        const std::string raw_target_table =
            (args.contains("target_input_table") && args["target_input_table"].is_string())
                ? trimWhitespace(args["target_input_table"].get<std::string>())
                : std::string("");
        const int64_t max_frames = std::max<int64_t>(0, extractReplayIntArg(args, "max_frames", 0));

        if (dataset_path.empty()) {
            return {false, "dataset_path 不能为空", {}};
        }
        std::ifstream ifs(dataset_path);
        if (!ifs.is_open() || !ifs.good()) {
            return {false, "无法打开或读取本地预录数据包文件: " + dataset_path, {}};
        }

        struct SelectedReplayPacket {
            bool has_frame_idx = false;
            int64_t frame_idx = 0;
            int64_t sim_time_ms = 0;
            nlohmann::json raw_json;
        };

        std::vector<SelectedReplayPacket> selected;
        bool any_has_frame_idx = false;
        std::string raw_line;
        std::size_t line_no = 0;
        while (std::getline(ifs, raw_line)) {
            ++line_no;
            const std::string trimmed = trimWhitespace(raw_line);
            if (trimmed.empty()) continue;

            nlohmann::json line_json;
            try {
                line_json = nlohmann::json::parse(trimmed);
            } catch (const std::exception& ex) {
                return {false, "解析本地回放数据包第 " + std::to_string(line_no) + " 行失败: " + ex.what(), {}};
            }
            if (!line_json.is_object()) {
                return {false, "本地回放数据包第 " + std::to_string(line_no) + " 行不是 JSON 对象", {}};
            }
            if (containsForbiddenTruth(line_json)) {
                return {false, "安全拦截：回放数据包包含禁止的客观真值字段", {}};
            }

            const std::string target_node =
                (line_json.contains("target_node") && line_json["target_node"].is_string())
                    ? line_json["target_node"].get<std::string>()
                    : std::string("");
            if (!target_node.empty()) {
                if (target_node != node_name_) {
                    continue;
                }
            } else if (line_json.contains("payload") && line_json["payload"].is_object()) {
                const auto& pl = line_json["payload"];
                const std::string pid =
                    (pl.contains("platform_id") && pl["platform_id"].is_string())
                        ? pl["platform_id"].get<std::string>()
                        : std::string("");
                const std::string oid =
                    (pl.contains("observer_id") && pl["observer_id"].is_string())
                        ? pl["observer_id"].get<std::string>()
                        : std::string("");
                if (!pid.empty() || !oid.empty()) {
                    const bool match_pid = !pid.empty() && (pid == node_name_);
                    const bool match_oid = !oid.empty() && (oid == node_name_);
                    if (!match_pid && !match_oid) {
                        continue;
                    }
                }
            }

            SelectedReplayPacket pkt;
            if (line_json.contains("frame_idx") && line_json["frame_idx"].is_number_integer()) {
                pkt.has_frame_idx = true;
                pkt.frame_idx = line_json["frame_idx"].get<int64_t>();
                any_has_frame_idx = true;
            }
            if (line_json.contains("sim_time_ms") && line_json["sim_time_ms"].is_number()) {
                pkt.sim_time_ms = static_cast<int64_t>(std::llround(line_json["sim_time_ms"].get<double>()));
            } else if (line_json.contains("payload") && line_json["payload"].is_object() &&
                       line_json["payload"].contains("sim_time_ms") &&
                       line_json["payload"]["sim_time_ms"].is_number()) {
                pkt.sim_time_ms =
                    static_cast<int64_t>(std::llround(line_json["payload"]["sim_time_ms"].get<double>()));
            }
            pkt.raw_json = std::move(line_json);
            selected.push_back(std::move(pkt));
        }

        struct ReplayLogicalFrame {
            int64_t sim_time_ms = 0;
            std::vector<nlohmann::json> packets;
        };

        std::vector<ReplayLogicalFrame> frames;
        if (any_has_frame_idx) {
            std::map<int64_t, ReplayLogicalFrame> grouped;
            int64_t auto_next_idx = 0;
            for (auto& sp : selected) {
                const int64_t fkey = sp.has_frame_idx ? sp.frame_idx : auto_next_idx++;
                if (fkey >= auto_next_idx) auto_next_idx = fkey + 1;
                auto& lf = grouped[fkey];
                if (lf.packets.empty() || (lf.sim_time_ms == 0 && sp.sim_time_ms > 0)) {
                    lf.sim_time_ms = sp.sim_time_ms;
                }
                lf.packets.push_back(std::move(sp.raw_json));
            }
            frames.reserve(grouped.size());
            for (auto& [_, lf] : grouped) {
                frames.push_back(std::move(lf));
            }
        } else {
            for (auto& sp : selected) {
                if (!frames.empty() && sp.sim_time_ms > 0 && frames.back().sim_time_ms == sp.sim_time_ms) {
                    frames.back().packets.push_back(std::move(sp.raw_json));
                } else {
                    ReplayLogicalFrame lf;
                    lf.sim_time_ms = sp.sim_time_ms;
                    lf.packets.push_back(std::move(sp.raw_json));
                    frames.push_back(std::move(lf));
                }
            }
        }

        if (max_frames > 0 && frames.size() > static_cast<std::size_t>(max_frames)) {
            frames.resize(static_cast<std::size_t>(max_frames));
        }
        if (frames.empty()) {
            return {false, "数据集中未找到当前节点可回放帧: " + node_name_, {}};
        }

        bool use_local_table = false;
        std::string resolved_table;
        if (!raw_target_table.empty() && raw_target_table != "sim_port") {
            if (tree.hasDataTable(raw_target_table)) {
                use_local_table = true;
                resolved_table = raw_target_table;
            } else if (raw_target_table.front() != '/' &&
                       tree.hasDataTable(base_path_ + "/" + raw_target_table)) {
                use_local_table = true;
                resolved_table = base_path_ + "/" + raw_target_table;
            } else {
                return {false, "目标本地输入数据表不存在: " + raw_target_table, {}};
            }
        }

        const bool want_sim_port =
            (raw_target_table.empty() || raw_target_table == "sim_port" ||
             cfg_.value("replay_also_send_sim_port", false));
        int sim_fd = -1;
        if (want_sim_port && sim_port_ > 0) {
            sim_fd = connectTcpNoDelay(host_ip_, sim_port_, 2000);
            if (sim_fd < 0 && (raw_target_table.empty() || raw_target_table == "sim_port")) {
                return {false, "连接本地观测输入端口失败: " + host_ip_ + ":" + std::to_string(sim_port_), {}};
            }
        }
        if (sim_fd < 0 && !use_local_table) {
            return {false, "连接本地观测输入端口失败: " + host_ip_ + ":" + std::to_string(sim_port_), {}};
        }

        std::string channel_desc;
        if (sim_fd >= 0 && use_local_table) {
            channel_desc = "sim_port:" + std::to_string(sim_port_) + "+" + resolved_table;
        } else if (sim_fd >= 0) {
            channel_desc = "sim_port:" + std::to_string(sim_port_);
        } else {
            channel_desc = resolved_table;
        }

        const std::string record_table_path = input_ctrl_path_ + "/回放帧写入记录表";
        tree.setDataTableRows(record_table_path, {});

        std::size_t total_packets = 0;
        for (const auto& f : frames) {
            total_packets += f.packets.size();
        }
        const std::size_t max_record_rows = std::max<std::size_t>(200, frames.size() + 16);
        const std::size_t max_input_rows = std::max<std::size_t>(200, total_packets + 16);

        const auto t0_steady = std::chrono::steady_clock::now();
        int64_t first_ep = 0;
        int64_t last_ep = 0;
        int64_t auto_seq = 0;
        nlohmann::json records_json = nlohmann::json::array();

        for (std::size_t k = 0; k < frames.size(); ++k) {
            if (shutting_down_.load(std::memory_order_acquire)) {
                if (sim_fd >= 0) ::close(sim_fd);
                return {false, "节点正在退出，已中止本地数据包回放", {}};
            }
            if (k > 0 && interval_ms > 0) {
                std::this_thread::sleep_until(
                    t0_steady + std::chrono::milliseconds(static_cast<int64_t>(k) * interval_ms));
            }
            if (shutting_down_.load(std::memory_order_acquire)) {
                if (sim_fd >= 0) ::close(sim_fd);
                return {false, "节点正在退出，已中止本地数据包回放", {}};
            }

            const int64_t write_epoch_ms = nowEpochMs();
            if (k == 0) first_ep = write_epoch_ms;
            last_ep = write_epoch_ms;

            const auto& frame = frames[k];
            if (sim_fd >= 0) {
                std::string wire_batch;
                for (const auto& pkt : frame.packets) {
                    ++auto_seq;
                    nlohmann::json wire_pkt = pkt;
                    wire_pkt.erase("target_node");
                    wire_pkt.erase("frame_idx");
                    if (wire_pkt.contains("message_type") && wire_pkt.contains("payload")) {
                        if (!wire_pkt.contains("schema_version")) {
                            wire_pkt["schema_version"] = "0.1";
                        }
                        if (!wire_pkt.contains("sim_time_ms")) {
                            wire_pkt["sim_time_ms"] = frame.sim_time_ms;
                        }
                        if (!wire_pkt.contains("sequence")) {
                            wire_pkt["sequence"] = auto_seq;
                        }
                    }
                    wire_batch += wire_pkt.dump();
                    wire_batch.push_back('\n');
                }
                if (!wire_batch.empty() && !sendAllNoSignal(sim_fd, wire_batch)) {
                    ::close(sim_fd);
                    return {
                        false,
                        "向本地观测输入端口发送回放帧失败: " + host_ip_ + ":" + std::to_string(sim_port_),
                        {}
                    };
                }
            }

            if (use_local_table) {
                for (const auto& pkt : frame.packets) {
                    nlohmann::json row_pkt = pkt;
                    row_pkt.erase("target_node");
                    tree.appendDataTableRow(resolved_table, row_pkt, max_input_rows);
                }
            }

            nlohmann::json rec = {
                {"frame_idx", static_cast<int64_t>(k)},
                {"sim_time_ms", frame.sim_time_ms},
                {"source_write_epoch_ms", write_epoch_ms},
                {"packet_count", static_cast<int64_t>(frame.packets.size())},
                {"target_channel", channel_desc}
            };
            tree.appendDataTableRow(record_table_path, rec, max_record_rows);
            records_json.push_back(std::move(rec));
        }

        if (sim_fd >= 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            ::close(sim_fd);
            sim_fd = -1;
        }

        tree.setAttributeValue(input_ctrl_path_ + "/最近回放总帧数", static_cast<int64_t>(frames.size()));
        tree.setAttributeValue(input_ctrl_path_ + "/最近回放首帧源端时刻ms", first_ep);
        tree.setAttributeValue(input_ctrl_path_ + "/最近回放末帧源端时刻ms", last_ep);
        forceImmediateRefresh(tree);

        return CommandResult{
            true,
            "已完成本地数据包周期同步回放",
            {
                {"node_name", node_name_},
                {"frames_sent", frames.size()},
                {"interval_ms", interval_ms},
                {"first_frame_epoch_ms", first_ep},
                {"last_frame_epoch_ms", last_ep},
                {"frame_records", std::move(records_json)}
            }
        };
    }

    nlohmann::json cfg_;
    std::string node_name_;
    std::string slug_;
    std::string host_ip_ = "127.0.0.1";
    std::string business_subtree_;
    std::string native_stmt_cmd_;
    std::string support_path_;
    std::string base_path_;
    std::string sw_ctrl_path_;
    std::string input_ctrl_path_;
    std::string bridge_bin_;
    int cli_port_ = 0;
    int interop_port_ = 0;
    int rest_port_ = 0;
    int sim_port_ = 0;
    int64_t table_sync_interval_ms_ = 160;
    std::atomic<bool> shutting_down_{false};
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
