#include "plugin/extension_plugin.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <map>
#include <memory>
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
#include "common/resource_descriptor_loader.hpp"
#include "common/time_utils.hpp"
#include "node/drivers/http_port_driver.hpp"

namespace thesis {

namespace {

int64_t extractRowOrderKey(const nlohmann::json& row, const char* key, int64_t fallback) {
    if (!row.is_object()) return fallback;
    auto it = row.find(key);
    if (it == row.end()) return fallback;
    if (it->is_number_integer()) return it->get<int64_t>();
    if (it->is_number_unsigned()) return static_cast<int64_t>(it->get<uint64_t>());
    if (it->is_number()) return static_cast<int64_t>(it->get<double>());
    return fallback;
}

std::string jsonScalarToPlain(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_unsigned()) return std::to_string(v.get<uint64_t>());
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

std::string urlEncodeComponent(const std::string& value) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex << std::uppercase;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << static_cast<char>(c);
        } else {
            escaped << '%' << std::setw(2) << static_cast<int>(c);
        }
    }
    return escaped.str();
}

std::vector<uint8_t> base64DecodeBytes(const std::string& in) {
    static const std::array<int8_t, 256> kLut = []() {
        std::array<int8_t, 256> t{};
        t.fill(-1);
        for (int i = 0; i < 26; ++i) {
            t[static_cast<std::size_t>('A' + i)] = static_cast<int8_t>(i);
            t[static_cast<std::size_t>('a' + i)] = static_cast<int8_t>(26 + i);
        }
        for (int i = 0; i < 10; ++i) {
            t[static_cast<std::size_t>('0' + i)] = static_cast<int8_t>(52 + i);
        }
        t[static_cast<std::size_t>('+')] = 62;
        t[static_cast<std::size_t>('/')] = 63;
        return t;
    }();

    std::vector<uint8_t> out;
    out.reserve((in.size() * 3) / 4);
    uint32_t val = 0;
    int valb = -8;
    for (unsigned char c : in) {
        if (c == '=') break;
        int8_t d = kLut[c];
        if (d < 0) continue;
        val = (val << 6) | static_cast<uint32_t>(d);
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

double decodeFloat16Le(const uint8_t* p) {
    uint16_t h = static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
    uint32_t sign = (h >> 15) & 0x1;
    uint32_t exp = (h >> 10) & 0x1F;
    uint32_t frac = h & 0x03FF;
    double res = 0.0;
    if (exp == 0) {
        res = std::ldexp(static_cast<double>(frac) / 1024.0, -14);
    } else if (exp == 31) {
        res = (frac == 0) ? INFINITY : NAN;
    } else {
        res = std::ldexp(1.0 + static_cast<double>(frac) / 1024.0, static_cast<int>(exp) - 15);
    }
    return sign ? -res : res;
}

// CRMS DataType enum (0..14):
// 0:int8, 1:int16, 2:int32, 3:int64, 4:uint8, 5:uint16, 6:uint32, 7:uint64,
// 8:float16, 9:float32, 10:float64, 11:char1, 12:uchar1, 13:string, 14:custom
nlohmann::json decodeCrmsPodBase64(const std::string& b64, int type_code) {
    const auto bytes = base64DecodeBytes(b64);
    switch (type_code) {
        case 0: {
            if (bytes.size() < 1) return int64_t{0};
            return static_cast<int64_t>(static_cast<int8_t>(bytes[0]));
        }
        case 1: {
            if (bytes.size() < 2) return int64_t{0};
            int16_t v = 0;
            std::memcpy(&v, bytes.data(), sizeof(v));
            return static_cast<int64_t>(v);
        }
        case 2: {
            if (bytes.size() < 4) return int64_t{0};
            int32_t v = 0;
            std::memcpy(&v, bytes.data(), sizeof(v));
            return static_cast<int64_t>(v);
        }
        case 3: {
            if (bytes.size() < 8) return int64_t{0};
            int64_t v = 0;
            std::memcpy(&v, bytes.data(), sizeof(v));
            return v;
        }
        case 4: {
            if (bytes.size() < 1) return int64_t{0};
            return static_cast<int64_t>(bytes[0]);
        }
        case 5: {
            if (bytes.size() < 2) return int64_t{0};
            uint16_t v = 0;
            std::memcpy(&v, bytes.data(), sizeof(v));
            return static_cast<int64_t>(v);
        }
        case 6: {
            if (bytes.size() < 4) return int64_t{0};
            uint32_t v = 0;
            std::memcpy(&v, bytes.data(), sizeof(v));
            return static_cast<int64_t>(v);
        }
        case 7: {
            if (bytes.size() < 8) return int64_t{0};
            uint64_t v = 0;
            std::memcpy(&v, bytes.data(), sizeof(v));
            if (v <= static_cast<uint64_t>(INT64_MAX)) {
                return static_cast<int64_t>(v);
            }
            return v;
        }
        case 8: {
            if (bytes.size() < 2) return 0.0;
            double v = decodeFloat16Le(bytes.data());
            return std::isfinite(v) ? v : 0.0;
        }
        case 9: {
            if (bytes.size() < 4) return 0.0;
            float v = 0.0f;
            std::memcpy(&v, bytes.data(), sizeof(v));
            return std::isfinite(v) ? static_cast<double>(v) : 0.0;
        }
        case 10: {
            if (bytes.size() < 8) return 0.0;
            double v = 0.0;
            std::memcpy(&v, bytes.data(), sizeof(v));
            return std::isfinite(v) ? v : 0.0;
        }
        case 11:
        case 12:
        case 13:
        case 14:
        default: {
            std::string s(reinterpret_cast<const char*>(bytes.data()), bytes.size());
            while (!s.empty() && s.back() == '\0') s.pop_back();
            return s;
        }
    }
}

nlohmann::json coerceAttributeType(const nlohmann::json& val,
                                   const std::string& target_type,
                                   const nlohmann::json& fallback) {
    if (val.is_null()) return fallback;
    if (target_type == "Int") {
        if (val.is_number_integer()) return val.get<int64_t>();
        if (val.is_number_unsigned()) return static_cast<int64_t>(val.get<uint64_t>());
        if (val.is_number()) return static_cast<int64_t>(std::llround(val.get<double>()));
        if (val.is_boolean()) return val.get<bool>() ? int64_t{1} : int64_t{0};
        if (val.is_string()) {
            const std::string s = trimWhitespace(val.get<std::string>());
            if (s.empty()) return fallback;
            try {
                std::size_t pos = 0;
                int64_t parsed = std::stoll(s, &pos);
                if (pos == s.size()) return parsed;
            } catch (...) {
            }
        }
        return fallback;
    }
    if (target_type == "Double") {
        if (val.is_number()) return val.get<double>();
        if (val.is_boolean()) return val.get<bool>() ? 1.0 : 0.0;
        if (val.is_string()) {
            const std::string s = trimWhitespace(val.get<std::string>());
            if (s.empty()) return fallback;
            try {
                std::size_t pos = 0;
                double parsed = std::stod(s, &pos);
                if (pos == s.size() && std::isfinite(parsed)) return parsed;
            } catch (...) {
            }
        }
        return fallback;
    }
    if (target_type == "Bool") {
        if (val.is_boolean()) return val.get<bool>();
        if (val.is_number()) return val.get<double>() != 0.0;
        if (val.is_string()) {
            const std::string s = trimWhitespace(val.get<std::string>());
            return (s == "true" || s == "1" || s == "TRUE");
        }
        return fallback;
    }
    return jsonScalarToPlain(val);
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

std::string extractServiceShortName(const std::string& spec_or_name) {
    std::string s = trimWhitespace(spec_or_name);
    auto eq = s.find('=');
    if (eq != std::string::npos) {
        s = trimWhitespace(s.substr(0, eq));
    }
    return s;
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
        webview_http_port_ = cfg_.value("webview_http_port", 0);
        attr_sync_interval_ms_ = std::max<int64_t>(80, cfg_.value("attr_sync_interval_ms", 160));
        table_sync_interval_ms_ = std::max<int64_t>(50, cfg_.value("table_sync_interval_ms", 80));
        bridge_bin_ = cfg_.value("crms_bridge_bin", "");
        business_subtree_ = cfg_.value("business_subtree", "被测软件/业务功能服务");
        native_stmt_cmd_ = cfg_.value("native_stmt_command", "执行CRMS语句");
        support_path_ = "/root/" + node_name_ + "/被测软件/基础支撑软件";
        base_path_ = "/root/" + node_name_ + "/被测软件/业务功能服务";
        sw_ctrl_path_ = "/root/" + node_name_ + "/测试站组件/软件运行控制";
        input_ctrl_path_ = "/root/" + node_name_ + "/测试站组件/测试输入控制";
        bridge_status_path_ = "/root/" + node_name_ + "/测试站组件/端口与接口状态/协议桥接状态";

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

        tree.registerAttribute(bridge_status_path_, "String", "待连接", true);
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

        static const std::unordered_set<std::string> kAllowedHandlers = {
            "crms_http_attr",
            "crms_http_table",
            "crms_neighbor_table",
            "crms_cli_template"
        };

        if (ResourceDescriptorLoader::hasTwoLevelDescriptors(cfg_)) {
            auto report = ResourceDescriptorLoader::loadAndValidate(
                cfg_, cfg_.value("_config_file_path", ""), kAllowedHandlers);
            if (!report.ok) {
                for (const auto& err : report.errors) {
                    LOG_ERROR("crms_protocol_ext:" + node_name_, "资源描述校验失败: " + err);
                }
                return false;
            }
            service_to_subtree_path_ = report.service_to_subtree_path;
            std::string mount_err;
            const bool mounted = ResourceDescriptorLoader::mountValidatedResources(
                report,
                tree,
                [this, &tree](const ResolvedResourceDecl& decl) -> CommandHandler {
                    return bindDescriptorCommand(decl, tree);
                },
                &mount_err);
            if (!mounted) {
                LOG_ERROR("crms_protocol_ext:" + node_name_, "挂载子树资源失败: " + mount_err);
                return false;
            }
            registerDescriptorBindings(report);
        } else {
            setupWatchedAttributesFromLegacyConfig(tree);
            setupWatchedTablesFromLegacyConfig(tree);
        }

        setupStandardCommands(tree);
        if (!ResourceDescriptorLoader::hasTwoLevelDescriptors(cfg_)) {
            setupLegacyCustomCommands(tree);
        }

        pollRefresh(tree);
        return true;
    }

    void pollRefresh(ResourceTree& tree) override {
        std::unique_lock<std::mutex> poll_lk(poll_mtx_, std::try_to_lock);
        if (!poll_lk.owns_lock()) return;

        // Liveness gate: verify crms main process port before reading crms_webviewer_backend
        // so paused/stopped containers never return stale sidecar Redis state.
        const int64_t now_ms = nowSteadyMs();
        const int core_port = (rest_port_ > 0) ? rest_port_ : cli_port_;
        if (webview_http_port_ <= 0) {
            resetHttpClientLocked();
            tree.setAttributeValue(bridge_status_path_, "未连接");
            return;
        }
        if (last_core_alive_ms_ == 0 || (now_ms - last_core_alive_ms_) >= 200) {
            if (!HttpPortDriver::probeTcpPort(host_ip_, core_port, 120)) {
                last_core_alive_ms_ = 0;
                resetHttpClientLocked();
                tree.setAttributeValue(bridge_status_path_, "未连接");
                return;
            }
            last_core_alive_ms_ = now_ms;
        }

        const bool due_attrs =
            !watched_attrs_.empty() &&
            (last_attr_sync_ms_ == 0 || (now_ms - last_attr_sync_ms_) >= attr_sync_interval_ms_);
        const bool due_tables =
            !watched_tables_.empty() &&
            (last_table_sync_ms_ == 0 || (now_ms - last_table_sync_ms_) >= table_sync_interval_ms_);
        const bool due_neighbors =
            !neighbor_table_paths_.empty() &&
            (last_neighbor_sync_ms_ == 0 || (now_ms - last_neighbor_sync_ms_) >= 1000);

        bool transport_failed = false;
        bool any_webview_ok = false;

        // Sync active business tables first so 100ms table window subscriptions have minimum observation lag
        if (due_tables) {
            last_table_sync_ms_ = now_ms;
            if (!syncBusinessDataTablesLocked(tree, any_webview_ok)) {
                transport_failed = true;
            }
        }

        if (!transport_failed && due_attrs) {
            last_attr_sync_ms_ = now_ms;
            for (const auto& wa : watched_attrs_) {
                nlohmann::json doc;
                const auto qst = queryWebviewResourceLocked(wa.source_full_path, doc);
                if (qst == WebviewQueryState::TransportError) {
                    transport_failed = true;
                    break;
                }
                any_webview_ok = true;
                if (qst == WebviewQueryState::ResourceNotExist) {
                    tree.setAttributeValue(wa.local_path, wa.default_val);
                    continue;
                }
                if (containsForbiddenTruth(doc)) continue;
                if (doc.value("type", 0) == 1101 && doc.contains("value") && doc["value"].is_object()) {
                    const auto& vobj = doc["value"];
                    if (!vobj.contains("data")) {
                        continue;
                    }
                    const std::string b64 = vobj.value("data", "");
                    const int dtype_code = vobj.value("type", 13);
                    nlohmann::json decoded = decodeCrmsPodBase64(b64, dtype_code);
                    if (containsForbiddenTruth(decoded)) continue;
                    if (wa.transform == "csv_count") {
                        const std::string csv = trimWhitespace(jsonScalarToPlain(decoded));
                        int64_t cnt = 0;
                        if (!csv.empty()) {
                            std::stringstream ss(csv);
                            std::string tok;
                            while (std::getline(ss, tok, ',')) {
                                if (!trimWhitespace(tok).empty()) ++cnt;
                            }
                        }
                        decoded = cnt;
                    }
                    tree.setAttributeValue(
                        wa.local_path,
                        coerceAttributeType(decoded, wa.data_type, wa.default_val));
                }
            }
        }

        if (transport_failed) {
            last_core_alive_ms_ = 0;
            tree.setAttributeValue(bridge_status_path_, "未连接");
            return;
        }

        if (any_webview_ok || last_core_alive_ms_ > 0) {
            tree.setAttributeValue(bridge_status_path_, "在线已连接");
        }

        if (due_neighbors) {
            last_neighbor_sync_ms_ = now_ms;
            syncNeighborTablesLocked(tree);
        }
    }

    void shutdown() override {
        shutting_down_.store(true, std::memory_order_release);
        std::lock_guard<std::mutex> lk(poll_mtx_);
        resetHttpClientLocked();
    }

private:
    enum class WebviewQueryState {
        TransportError,
        ResourceNotExist,
        JsonOk
    };

    struct WatchedAttr {
        std::string source_full_path;
        std::string local_path;
        std::string data_type;
        nlohmann::json default_val;
        std::string transform;
    };

    struct WatchedTable {
        std::string source_full_path;
        std::string local_path;
        int row_limit = 60;
    };

    void resetHttpClientLocked() {
        http_cli_.reset();
    }

    httplib::Client* ensureHttpClientLocked() {
        if (!http_cli_) {
            http_cli_ = std::make_unique<httplib::Client>(host_ip_, webview_http_port_);
            http_cli_->set_keep_alive(true);
            http_cli_->set_tcp_nodelay(true);
            http_cli_->set_connection_timeout(0, 250000);
            http_cli_->set_read_timeout(1, 0);
            http_cli_->set_write_timeout(1, 0);
        }
        return http_cli_.get();
    }

    WebviewQueryState queryWebviewResourceLocked(const std::string& resource_path, nlohmann::json& out_doc) {
        if (webview_http_port_ <= 0 || resource_path.empty()) {
            return WebviewQueryState::TransportError;
        }
        const std::string uri = "/resourceQuery?path=" + urlEncodeComponent(resource_path);
        for (int attempt = 0; attempt < 2; ++attempt) {
            auto* cli = ensureHttpClientLocked();
            auto res = cli->Get(uri.c_str());
            if (!res) {
                resetHttpClientLocked();
                continue;
            }
            if (res->status != 200) {
                return WebviewQueryState::TransportError;
            }
            const std::string body = trimWhitespace(res->body);
            if (body.empty()) {
                return WebviewQueryState::TransportError;
            }
            if (body == "resource not exist" || body.find("not exist") != std::string::npos) {
                if (body.front() != '{') {
                    return WebviewQueryState::ResourceNotExist;
                }
            }
            try {
                out_doc = nlohmann::json::parse(body);
                if (out_doc.is_object()) {
                    return WebviewQueryState::JsonOk;
                }
            } catch (...) {
            }
            return WebviewQueryState::TransportError;
        }
        return WebviewQueryState::TransportError;
    }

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
                if (!fk.empty() && s.find(fk) != std::string::npos) return true;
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
        std::string s = replaceAll(rel_or_abs, "${node_name}", node_name_);
        if (s.rfind("/root/", 0) == 0) return s;
        return "/root/" + node_name_ + "/" + s;
    }

    void registerDescriptorBindings(const DescriptorLoadReport& report) {
        for (const auto& decl : report.resources) {
            const std::string handler = decl.binding.value("handler", "");
            if (decl.kind == ResourceKind::Attribute && handler == "crms_http_attr") {
                const std::string src = decl.binding.value("source_path", "");
                if (!src.empty()) {
                    watched_attrs_.push_back({
                        resolveSourcePath(src),
                        decl.canonical_path,
                        decl.data_type,
                        decl.default_value,
                        decl.binding.value("transform", "")
                    });
                }
            } else if (decl.kind == ResourceKind::DataTable && handler == "crms_http_table") {
                const std::string src = decl.binding.value("source_path", "");
                if (!src.empty()) {
                    watched_tables_.push_back({
                        resolveSourcePath(src),
                        decl.canonical_path,
                        decl.row_limit
                    });
                }
            } else if (decl.kind == ResourceKind::DataTable && handler == "crms_neighbor_table") {
                neighbor_table_paths_.push_back(decl.canonical_path);
            }
        }
    }

    CommandHandler bindDescriptorCommand(const ResolvedResourceDecl& decl, ResourceTree& tree) {
        const std::string handler = decl.binding.value("handler", "");
        if (handler != "crms_cli_template") {
            return nullptr;
        }
        const std::string stmt_tpl = decl.binding.value("statement_template", "");
        const std::string ok_tpl = decl.binding.value("success_message", "命令执行成功");
        const auto param_defs = decl.params;
        if (stmt_tpl.empty()) {
            return nullptr;
        }
        return [this, &tree, param_defs, stmt_tpl, ok_tpl](const nlohmann::json& args) -> CommandResult {
            if (containsForbiddenTruth(args)) {
                return {false, "安全拦截：禁止向被测节点请求传入仿真真值字段", {}};
            }
            std::string stmt = replaceAll(stmt_tpl, "${node_name}", node_name_);
            std::string ok_msg = replaceAll(ok_tpl, "${node_name}", node_name_);
            for (const auto& pd : param_defs) {
                nlohmann::json val = (args.is_object() && args.contains(pd.name)) ? args[pd.name] : pd.default_value;
                std::string s_val = jsonScalarToPlain(val);
                stmt = replaceAll(stmt, "${" + pd.name + "}", s_val);
                ok_msg = replaceAll(ok_msg, "${" + pd.name + "}", s_val);
            }
            if (containsForbiddenTruthText(stmt)) {
                return {false, "安全拦截：构造语句包含禁止的客观真值字段", {}};
            }
            auto [rc, out] = runOneShotBridge({
                bridge_bin_, "--host", host_ip_,
                "--port", std::to_string(cli_port_),
                "--app-name", "thesis_cmd_" + slug_,
                "--cmd", stmt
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
        };
    }

    void setupWatchedAttributesFromLegacyConfig(ResourceTree& tree) {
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
                watched_attrs_.push_back({full_src, full_local, dtype, def_val});
            }
        }
    }

    void setupWatchedTablesFromLegacyConfig(ResourceTree& tree) {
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
                watched_tables_.push_back({full_src, full_local, row_limit});
            }
        }
    }

    bool syncBusinessDataTablesLocked(ResourceTree& tree, bool& any_ok) {
        for (const auto& wt : watched_tables_) {
            nlohmann::json doc;
            const auto qst = queryWebviewResourceLocked(wt.source_full_path, doc);
            if (qst == WebviewQueryState::TransportError) {
                return false;
            }
            any_ok = true;
            if (qst == WebviewQueryState::ResourceNotExist) {
                tree.setDataTableRows(wt.local_path, {});
                continue;
            }
            if (containsForbiddenTruth(doc)) continue;

            const int rtype = doc.value("type", 0);
            if ((rtype != 1102 && rtype != 1103) || !doc.contains("value") || !doc["value"].is_object()) {
                continue;
            }
            const auto& vobj = doc["value"];
            if (!vobj.contains("content") || !vobj["content"].is_object()) {
                continue;
            }
            const auto& content = vobj["content"];
            if (!content.contains("values") || !content["values"].is_array()) {
                continue;
            }

            std::unordered_map<std::string, int> type_by_col;
            std::vector<std::pair<std::string, int>> col_meta;
            if (vobj.contains("columns") && vobj["columns"].is_array()) {
                for (const auto& c : vobj["columns"]) {
                    if (c.is_array() && c.size() >= 2 && c[0].is_string()) {
                        const std::string cn = c[0].get<std::string>();
                        const int tc = c[1].is_number_integer() ? c[1].get<int>() : 13;
                        type_by_col[cn] = tc;
                    } else if (c.is_object() && c.contains("name") && c["name"].is_string()) {
                        const std::string cn = c["name"].get<std::string>();
                        const int tc = c.value("type", 13);
                        type_by_col[cn] = tc;
                    }
                }
            }

            if (content.contains("columns") && content["columns"].is_array() && !content["columns"].empty()) {
                col_meta.reserve(content["columns"].size());
                for (const auto& c : content["columns"]) {
                    if (c.is_string()) {
                        const std::string cn = c.get<std::string>();
                        auto tit = type_by_col.find(cn);
                        col_meta.emplace_back(cn, tit != type_by_col.end() ? tit->second : 13);
                    } else if (c.is_array() && c.size() >= 2 && c[0].is_string()) {
                        const std::string cn = c[0].get<std::string>();
                        const int tc = c[1].is_number_integer() ? c[1].get<int>() : 13;
                        col_meta.emplace_back(cn, tc);
                    }
                }
            } else if (vobj.contains("columns") && vobj["columns"].is_array()) {
                col_meta.reserve(vobj["columns"].size());
                for (const auto& c : vobj["columns"]) {
                    if (c.is_array() && c.size() >= 2 && c[0].is_string()) {
                        const std::string cn = c[0].get<std::string>();
                        const int tc = c[1].is_number_integer() ? c[1].get<int>() : 13;
                        col_meta.emplace_back(cn, tc);
                    }
                }
            }
            if (col_meta.empty()) continue;

            const auto& values = content["values"];
            std::vector<nlohmann::json> raw_rows;
            raw_rows.reserve(values.size());
            for (const auto& row_cells : values) {
                if (!row_cells.is_array()) continue;
                nlohmann::json row_obj = nlohmann::json::object();
                const std::size_t n = std::min(col_meta.size(), row_cells.size());
                for (std::size_t ci = 0; ci < n; ++ci) {
                    const std::string& cname = col_meta[ci].first;
                    const int ctype = col_meta[ci].second;
                    if (row_cells[ci].is_string()) {
                        row_obj[cname] = decodeCrmsPodBase64(row_cells[ci].get<std::string>(), ctype);
                    } else {
                        row_obj[cname] = row_cells[ci];
                    }
                }
                if (containsForbiddenTruth(row_obj)) continue;
                raw_rows.push_back(std::move(row_obj));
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

            const std::size_t limit = static_cast<std::size_t>(std::max(1, wt.row_limit));
            const std::size_t start_idx = (raw_rows.size() > limit) ? (raw_rows.size() - limit) : 0;

            std::vector<nlohmann::json> clean_rows;
            clean_rows.reserve(raw_rows.size() - start_idx);
            for (std::size_t ri = start_idx; ri < raw_rows.size(); ++ri) {
                const auto& row = raw_rows[ri];
                nlohmann::json clean = nlohmann::json::object();
                for (auto it = row.begin(); it != row.end(); ++it) {
                    if (it.key().rfind("__", 0) == 0) continue;
                    clean[it.key()] = it.value();
                }
                clean_rows.push_back(std::move(clean));
            }
            tree.setDataTableRows(wt.local_path, clean_rows);
        }
        return true;
    }

    void syncNeighborTablesLocked(ResourceTree& tree) {
        if (neighbor_table_paths_.empty()) return;
        nlohmann::json doc;
        const auto qst = queryWebviewResourceLocked("/root/global", doc);
        if (qst != WebviewQueryState::JsonOk) return;
        if (doc.value("type", 0) != 1110 || !doc.contains("value") || !doc["value"].is_object()) return;

        const auto& vobj = doc["value"];
        const nlohmann::json liveness =
            (vobj.contains("neighborLiveness") && vobj["neighborLiveness"].is_object())
                ? vobj["neighborLiveness"]
                : nlohmann::json::object();
        const nlohmann::json addrs =
            (vobj.contains("currentNeighborAddresses") && vobj["currentNeighborAddresses"].is_object())
                ? vobj["currentNeighborAddresses"]
                : nlohmann::json::object();

        std::map<std::string, std::pair<std::string, bool>> merged;
        for (auto it = addrs.begin(); it != addrs.end(); ++it) {
            merged[it.key()] = {it.value().is_string() ? it.value().get<std::string>() : "", false};
        }
        for (auto it = liveness.begin(); it != liveness.end(); ++it) {
            bool alive = it.value().is_boolean() ? it.value().get<bool>() : false;
            auto mit = merged.find(it.key());
            if (mit != merged.end()) {
                mit->second.second = alive;
            } else {
                merged[it.key()] = {"", alive};
            }
        }

        std::vector<nlohmann::json> rows;
        rows.reserve(merged.size());
        for (const auto& [peer, info] : merged) {
            if (containsForbiddenTruthText(peer)) continue;
            rows.push_back({
                {"对端节点", peer},
                {"通信地址", info.first},
                {"连接状态", info.second ? "在线" : "离线"}
            });
        }
        for (const auto& nt_path : neighbor_table_paths_) {
            tree.setDataTableRows(nt_path, rows);
        }
    }

    void forceImmediateRefresh(ResourceTree& tree) {
        {
            std::unique_lock<std::mutex> poll_lk(poll_mtx_, std::try_to_lock);
            if (poll_lk.owns_lock()) {
                last_core_alive_ms_ = 0;
                last_attr_sync_ms_ = 0;
                last_table_sync_ms_ = 0;
                last_neighbor_sync_ms_ = 0;
            }
        }
        pollRefresh(tree);
    }

    std::vector<std::string> resolveServiceLockPrefixes(const std::string& cmd_path,
                                                        const std::string& raw_service) const {
        const std::string svc = extractServiceShortName(raw_service);
        if (!svc.empty()) {
            auto it = service_to_subtree_path_.find(svc);
            if (it != service_to_subtree_path_.end()) {
                return {
                    cmd_path,
                    support_path_ + "/已加载服务列表",
                    support_path_ + "/活跃服务数",
                    it->second
                };
            }
        }
        return {cmd_path, base_path_};
    }

    void setupStandardCommands(ResourceTree& tree) {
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
                const int core_port = (rest_port_ > 0) ? rest_port_ : cli_port_;
                if (webview_http_port_ <= 0 || !HttpPortDriver::probeTcpPort(host_ip_, core_port, 150)) {
                    return {false, "读取路径超时或节点未连接: " + rpath, {}};
                }
                nlohmann::json doc;
                WebviewQueryState qst;
                {
                    std::lock_guard<std::mutex> lk(poll_mtx_);
                    qst = queryWebviewResourceLocked(rpath, doc);
                }
                if (qst == WebviewQueryState::TransportError) {
                    return {false, "读取路径失败或显控查询接口不可达: " + rpath, {}};
                }
                if (qst == WebviewQueryState::ResourceNotExist) {
                    return {false, "目标资源路径不存在: " + rpath, {{"status", "Resource_not_exist"}}};
                }
                if (containsForbiddenTruth(doc)) {
                    return {false, "安全拦截：读取结果包含禁止的客观真值字段", {}};
                }
                nlohmann::json out = {{"path", rpath}, {"type", doc.value("type", 0)}};
                if (doc.value("type", 0) == 1101 && doc.contains("value") && doc["value"].is_object()) {
                    out["value"] = decodeCrmsPodBase64(
                        doc["value"].value("data", ""),
                        doc["value"].value("type", 13));
                } else {
                    out["raw"] = doc;
                }
                return {true, "读取完成: " + rpath, out};
            },
            "通过无状态 HTTP 接口读取当前节点指定资源路径的实时值",
            {sw_ctrl_path_ + "/读取CRMS资源路径"},
            10000,
            "readonly");

        const std::string start_svc_cmd = sw_ctrl_path_ + "/启动基础服务";
        tree.registerCommand(
            start_svc_cmd,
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
            "通过 START SERVICE BasicService 动态加载或恢复业务服务",
            {start_svc_cmd, base_path_},
            30000,
            "idempotent");
        tree.setCommandLockResolver(start_svc_cmd, [this, start_svc_cmd](const nlohmann::json& args) {
            return resolveServiceLockPrefixes(start_svc_cmd, args.is_object() ? args.value("service_spec", "") : "");
        });

        const std::string stop_svc_cmd = sw_ctrl_path_ + "/停止基础服务";
        tree.registerCommand(
            stop_svc_cmd,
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
            "通过 STOP SERVICE 卸载指定业务服务以开展服务级故障测试",
            {stop_svc_cmd, base_path_},
            30000,
            "idempotent");
        tree.setCommandLockResolver(stop_svc_cmd, [this, stop_svc_cmd](const nlohmann::json& args) {
            return resolveServiceLockPrefixes(stop_svc_cmd, args.is_object() ? args.value("service_name", "") : "");
        });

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
    }

    void setupLegacyCustomCommands(ResourceTree& tree) {
        if (!cfg_.contains("custom_commands") || !cfg_["custom_commands"].is_array()) return;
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
                {cc_dir + "/" + cname},
                timeout_ms,
                cc_se);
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
    std::string bridge_status_path_;
    std::string bridge_bin_;
    int cli_port_ = 0;
    int interop_port_ = 0;
    int rest_port_ = 0;
    int sim_port_ = 0;
    int webview_http_port_ = 0;
    int64_t attr_sync_interval_ms_ = 160;
    int64_t table_sync_interval_ms_ = 80;
    std::atomic<bool> shutting_down_{false};
    std::vector<std::string> forbidden_truth_keys_;
    std::unique_ptr<httplib::Client> http_cli_;
    std::vector<WatchedAttr> watched_attrs_;
    std::vector<WatchedTable> watched_tables_;
    std::vector<std::string> neighbor_table_paths_;
    std::unordered_map<std::string, std::string> service_to_subtree_path_;
    std::mutex poll_mtx_;
    int64_t last_core_alive_ms_ = 0;
    int64_t last_attr_sync_ms_ = 0;
    int64_t last_table_sync_ms_ = 0;
    int64_t last_neighbor_sync_ms_ = 0;
};

}  // namespace thesis

THESIS_EXPORT_PLUGIN(::thesis::CrmsProtocolExtension)
