#include "node/drivers/packet_replay_driver.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <fstream>
#include <map>
#include <thread>

#include "common/logger.hpp"
#include "common/path_resolver.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {

std::string trimWs(const std::string& s) {
    std::size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    std::size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

int64_t extractIntArg(const nlohmann::json& args, const std::string& key, int64_t def_val) {
    if (!args.is_object() || !args.contains(key)) return def_val;
    const auto& v = args[key];
    if (v.is_number_integer()) return v.get<int64_t>();
    if (v.is_number()) return static_cast<int64_t>(std::llround(v.get<double>()));
    if (v.is_string()) {
        try { return std::stoll(v.get<std::string>()); } catch (...) { return def_val; }
    }
    return def_val;
}

int connectTcpNoDelayLocal(const std::string& host, int port, int timeout_ms) {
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
        if (::poll(&pfd, 1, std::max(100, timeout_ms)) <= 0) {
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

bool sendAllBytes(int fd, const std::string& data) {
    std::size_t off = 0;
    while (off < data.size()) {
        ssize_t n = ::send(fd, data.data() + off, data.size() - off, MSG_NOSIGNAL);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        off += static_cast<std::size_t>(n);
    }
    return true;
}

}  // namespace

PacketReplayDriver::PacketReplayDriver(nlohmann::json node_config, ResourceTree& tree)
    : cfg_(std::move(node_config)), tree_(tree) {
    node_name_ = cfg_.value("name", "node");
    repo_root_ = PathResolver::detectRepoRoot(cfg_.value("_config_file_path", ""));
    host_ip_ = cfg_.value("host_ip", "127.0.0.1");
    replay_port_ = cfg_.value("replay_port", cfg_.value("sim_port", 0));
    const bool is_sim = (cfg_.value("type", "") == "SIM");
    enabled_ = cfg_.value("enable_packet_replay", !is_sim);

    input_ctrl_path_ = "/root/" + node_name_ + "/测试站组件/测试输入控制";
    business_base_path_ = "/root/" + node_name_ + "/" + cfg_.value("business_subtree", "被测软件/业务功能服务");

    forbidden_truth_keys_ = {"truth_target", "truth_position_m", "truth_velocity_mps", "truth_identity"};
    if (cfg_.contains("forbidden_truth_keys") && cfg_["forbidden_truth_keys"].is_array()) {
        for (const auto& k : cfg_["forbidden_truth_keys"]) {
            if (k.is_string() && !k.get<std::string>().empty()) {
                const std::string ks = k.get<std::string>();
                if (std::find(forbidden_truth_keys_.begin(), forbidden_truth_keys_.end(), ks) ==
                    forbidden_truth_keys_.end()) {
                    forbidden_truth_keys_.push_back(ks);
                }
            }
        }
    }
}

PacketReplayDriver::~PacketReplayDriver() {
    shutdown();
}

void PacketReplayDriver::shutdown() {
    shutting_down_.store(true, std::memory_order_release);
}

void PacketReplayDriver::initialize() {
    if (!enabled_) return;

    tree_.ensureObject(input_ctrl_path_);
    tree_.registerAttribute(input_ctrl_path_ + "/最近回放总帧数", "Int", int64_t{0}, true);
    tree_.registerAttribute(input_ctrl_path_ + "/最近回放首帧源端时刻ms", "Int", int64_t{0}, true);
    tree_.registerAttribute(input_ctrl_path_ + "/最近回放末帧源端时刻ms", "Int", int64_t{0}, true);
    tree_.registerDataTable(input_ctrl_path_ + "/回放帧写入记录表", {
        {"frame_idx", "Int"},
        {"sim_time_ms", "Int"},
        {"source_write_epoch_ms", "Int"},
        {"packet_count", "Int"},
        {"target_channel", "String"}
    });

    const std::string cmd_path = input_ctrl_path_ + "/加载并同步回放本地数据包";
    tree_.registerCommand(
        cmd_path,
        {
            {"dataset_path", "String", "", "本地预录 JSONL 数据包文件路径 (支持相对工程根目录路径)"},
            {"interval_ms", "Int", 1000, "相邻回放帧单调时钟周期 (ms)"},
            {"target_input_table", "String", "", "可选本地输入数据表路径；为空或为 sim_port 时写入本地观测接入端口"},
            {"max_frames", "Int", 0, "最大回放逻辑帧数 (0 表示回放全部帧)"}
        },
        [this](const nlohmann::json& args) -> CommandResult {
            return executeLocalPacketReplay(args);
        },
        "读取本地预录 JSONL 数据包并按单调时钟周期同步注入节点观测输入通道",
        {cmd_path},
        180000,
        "non_idempotent");
}

bool PacketReplayDriver::containsForbiddenTruth(const nlohmann::json& j) const {
    const std::string dumped = j.dump();
    for (const auto& fk : forbidden_truth_keys_) {
        if (!fk.empty() && dumped.find(fk) != std::string::npos) return true;
    }
    return false;
}

CommandResult PacketReplayDriver::executeLocalPacketReplay(const nlohmann::json& args) {
    if (containsForbiddenTruth(args)) {
        return {false, "安全拦截：回放命令参数包含禁止的客观真值字段", {}};
    }

    const std::string raw_dataset_path =
        (args.contains("dataset_path") && args["dataset_path"].is_string())
            ? trimWs(args["dataset_path"].get<std::string>())
            : std::string("");
    if (raw_dataset_path.empty()) {
        return {false, "dataset_path 不能为空", {}};
    }
    const std::string dataset_path = PathResolver::resolvePath(raw_dataset_path, repo_root_);
    const int64_t interval_ms = std::max<int64_t>(0, extractIntArg(args, "interval_ms", 1000));
    const std::string raw_target_table =
        (args.contains("target_input_table") && args["target_input_table"].is_string())
            ? trimWs(args["target_input_table"].get<std::string>())
            : std::string("");
    const int64_t max_frames = std::max<int64_t>(0, extractIntArg(args, "max_frames", 0));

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
        const std::string trimmed = trimWs(raw_line);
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

        const std::string target_node = line_json.value("target_node", "");
        if (!target_node.empty()) {
            if (target_node != node_name_) continue;
        } else if (line_json.contains("payload") && line_json["payload"].is_object()) {
            const auto& pl = line_json["payload"];
            const std::string pid = pl.value("platform_id", "");
            const std::string oid = pl.value("observer_id", "");
            if (!pid.empty() || !oid.empty()) {
                if (pid != node_name_ && oid != node_name_) continue;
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
            pkt.sim_time_ms = static_cast<int64_t>(std::llround(line_json["payload"]["sim_time_ms"].get<double>()));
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
        for (auto& [_, lf] : grouped) frames.push_back(std::move(lf));
    } else {
        for (auto& sp : selected) {
            if (!frames.empty() && sp.sim_time_ms > 0 && frames.back().sim_time_ms == sp.sim_time_ms) {
                frames.back().packets.push_back(std::move(sp.raw_json));
            } else {
                frames.push_back({sp.sim_time_ms, {std::move(sp.raw_json)}});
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
        const std::string cand = tree_.resolveLocalPath(raw_target_table);
        if (tree_.hasDataTable(cand)) {
            use_local_table = true;
            resolved_table = cand;
        } else if (raw_target_table.front() != '/' &&
                   tree_.hasDataTable(business_base_path_ + "/" + raw_target_table)) {
            use_local_table = true;
            resolved_table = business_base_path_ + "/" + raw_target_table;
        } else {
            return {false, "目标本地输入数据表不存在: " + raw_target_table, {}};
        }
    }

    const bool want_port =
        (raw_target_table.empty() || raw_target_table == "sim_port" ||
         cfg_.value("replay_also_send_sim_port", false));
    int port_fd = -1;
    if (want_port && replay_port_ > 0) {
        port_fd = connectTcpNoDelayLocal(host_ip_, replay_port_, 2000);
        if (port_fd < 0 && (raw_target_table.empty() || raw_target_table == "sim_port")) {
            return {false, "连接本地观测输入端口失败: " + host_ip_ + ":" + std::to_string(replay_port_), {}};
        }
    }
    if (port_fd < 0 && !use_local_table) {
        return {false, "连接本地观测输入端口失败: " + host_ip_ + ":" + std::to_string(replay_port_), {}};
    }

    std::string channel_desc;
    if (port_fd >= 0 && use_local_table) {
        channel_desc = "replay_port:" + std::to_string(replay_port_) + "+" + resolved_table;
    } else if (port_fd >= 0) {
        channel_desc = "replay_port:" + std::to_string(replay_port_);
    } else {
        channel_desc = resolved_table;
    }

    const std::string record_table_path = input_ctrl_path_ + "/回放帧写入记录表";
    tree_.setDataTableRows(record_table_path, {});

    std::size_t total_packets = 0;
    for (const auto& f : frames) total_packets += f.packets.size();
    const std::size_t max_record_rows = std::max<std::size_t>(200, frames.size() + 16);
    const std::size_t max_input_rows = std::max<std::size_t>(200, total_packets + 16);

    const auto t0_steady = std::chrono::steady_clock::now();
    int64_t first_ep = 0, last_ep = 0, auto_seq = 0;
    nlohmann::json records_json = nlohmann::json::array();

    for (std::size_t k = 0; k < frames.size(); ++k) {
        if (shutting_down_.load(std::memory_order_acquire)) {
            if (port_fd >= 0) ::close(port_fd);
            return {false, "节点正在退出，已中止本地数据包回放", {}};
        }
        if (k > 0 && interval_ms > 0) {
            std::this_thread::sleep_until(
                t0_steady + std::chrono::milliseconds(static_cast<int64_t>(k) * interval_ms));
        }
        if (shutting_down_.load(std::memory_order_acquire)) {
            if (port_fd >= 0) ::close(port_fd);
            return {false, "节点正在退出，已中止本地数据包回放", {}};
        }

        const int64_t write_epoch_ms = nowEpochMs();
        if (k == 0) first_ep = write_epoch_ms;
        last_ep = write_epoch_ms;

        const auto& frame = frames[k];
        if (port_fd >= 0) {
            std::string wire_batch;
            for (const auto& pkt : frame.packets) {
                ++auto_seq;
                nlohmann::json wire_pkt = pkt;
                wire_pkt.erase("target_node");
                wire_pkt.erase("frame_idx");
                if (wire_pkt.contains("message_type") && wire_pkt.contains("payload")) {
                    if (!wire_pkt.contains("schema_version")) wire_pkt["schema_version"] = "0.1";
                    if (!wire_pkt.contains("sim_time_ms")) wire_pkt["sim_time_ms"] = frame.sim_time_ms;
                    if (!wire_pkt.contains("sequence")) wire_pkt["sequence"] = auto_seq;
                }
                wire_batch += wire_pkt.dump();
                wire_batch.push_back('\n');
            }
            if (!wire_batch.empty() && !sendAllBytes(port_fd, wire_batch)) {
                ::close(port_fd);
                return {false, "向本地观测输入端口发送回放帧失败: " + host_ip_ + ":" + std::to_string(replay_port_), {}};
            }
        }

        if (use_local_table) {
            for (const auto& pkt : frame.packets) {
                nlohmann::json row_pkt = pkt;
                row_pkt.erase("target_node");
                tree_.appendDataTableRow(resolved_table, row_pkt, max_input_rows);
            }
        }

        nlohmann::json rec = {
            {"frame_idx", static_cast<int64_t>(k)},
            {"sim_time_ms", frame.sim_time_ms},
            {"source_write_epoch_ms", write_epoch_ms},
            {"packet_count", static_cast<int64_t>(frame.packets.size())},
            {"target_channel", channel_desc}
        };
        tree_.appendDataTableRow(record_table_path, rec, max_record_rows);
        records_json.push_back(std::move(rec));
    }

    if (port_fd >= 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ::close(port_fd);
    }

    tree_.setAttributeValue(input_ctrl_path_ + "/最近回放总帧数", static_cast<int64_t>(frames.size()));
    tree_.setAttributeValue(input_ctrl_path_ + "/最近回放首帧源端时刻ms", first_ep);
    tree_.setAttributeValue(input_ctrl_path_ + "/最近回放末帧源端时刻ms", last_ep);
    if (post_replay_hook_) {
        post_replay_hook_();
    }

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

}  // namespace thesis
