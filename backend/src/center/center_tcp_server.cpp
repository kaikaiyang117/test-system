#include "center/center_tcp_server.hpp"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#include <chrono>
#include <cstring>
#include "common/logger.hpp"
#include "common/time_utils.hpp"
#include "protocol/mgmt_protocol.hpp"

namespace thesis {

CenterTcpServer::CenterTcpServer(GlobalResourceTree& global_tree, WsPushServer& ws_server)
    : global_tree_(global_tree), ws_server_(ws_server) {}

CenterTcpServer::~CenterTcpServer() {
    stop();
}

bool CenterTcpServer::start(uint16_t port, int64_t heartbeat_timeout_ms) {
    if (running_.load()) return true;

    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) {
        LOG_ERROR("CenterTcpServer", "创建监听 Socket 失败");
        return false;
    }

    int opt = 1;
    ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        LOG_ERROR("CenterTcpServer", "绑定 TCP 端口失败: " + std::to_string(port));
        ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    }

    if (::listen(listen_fd_, 32) < 0) {
        LOG_ERROR("CenterTcpServer", "监听 TCP 端口失败: " + std::to_string(port));
        ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    }

    running_.store(true);
    accept_thread_ = std::thread(&CenterTcpServer::acceptLoop, this);
    watchdog_thread_ = std::thread(&CenterTcpServer::watchdogLoop, this, heartbeat_timeout_ms);
    LOG_INFO("CenterTcpServer", "主从节点管理通道已启动, 监听 TCP " + std::to_string(port));
    return true;
}

void CenterTcpServer::stop() {
    if (!running_.exchange(false)) return;
    if (listen_fd_ >= 0) {
        ::shutdown(listen_fd_, SHUT_RDWR);
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
    {
        std::lock_guard<std::mutex> lk(sess_mtx_);
        for (auto& [_, sess] : sessions_by_node_) {
            if (sess && sess->fd >= 0) {
                ::shutdown(sess->fd, SHUT_RDWR);
                ::close(sess->fd);
                sess->fd = -1;
            }
        }
        sessions_by_node_.clear();
    }
    {
        std::lock_guard<std::mutex> lk(pending_mtx_);
        for (auto& [_, rpc] : pending_requests_) {
            rpc.promise.set_value(std::nullopt);
        }
        pending_requests_.clear();
    }
    if (accept_thread_.joinable()) accept_thread_.join();
    if (watchdog_thread_.joinable()) watchdog_thread_.join();
    for (auto& t : client_threads_) {
        if (t.joinable()) t.join();
    }
    client_threads_.clear();
}

void CenterTcpServer::acceptLoop() {
    while (running_.load()) {
        sockaddr_in cli_addr{};
        socklen_t cli_len = sizeof(cli_addr);
        int cfd = ::accept(listen_fd_, reinterpret_cast<sockaddr*>(&cli_addr), &cli_len);
        if (cfd < 0) {
            if (!running_.load()) break;
            continue;
        }
        int nodelay = 1;
        ::setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

        char ip_buf[64]{};
        ::inet_ntop(AF_INET, &cli_addr.sin_addr, ip_buf, sizeof(ip_buf));
        auto sess = std::make_shared<Session>();
        sess->fd = cfd;
        sess->remote_addr = std::string(ip_buf) + ":" + std::to_string(ntohs(cli_addr.sin_port));

        std::lock_guard<std::mutex> lk(sess_mtx_);
        client_threads_.emplace_back(&CenterTcpServer::clientLoop, this, sess);
    }
}

void CenterTcpServer::clientLoop(std::shared_ptr<Session> sess) {
    nlohmann::json msg;
    while (running_.load() && proto::recvFrame(sess->fd, msg)) {
        const int64_t t2_ms = nowEpochMs();
        const std::string type = msg.value("type", "");
        const std::string node_name = msg.value("node_name", "");
        const std::string req_id = msg.value("req_id", "");
        const nlohmann::json payload = msg.value("payload", nlohmann::json::object());

        if (type == proto::MSG_REGISTER_NODE && !node_name.empty()) {
            sess->node_name = node_name;
            {
                std::lock_guard<std::mutex> lk(sess_mtx_);
                auto old_it = sessions_by_node_.find(node_name);
                if (old_it != sessions_by_node_.end() && old_it->second != sess && old_it->second->fd >= 0) {
                    ::shutdown(old_it->second->fd, SHUT_RDWR);
                }
                sessions_by_node_[node_name] = sess;
            }
            global_tree_.onNodeRegistered(node_name, sess->remote_addr, payload);
            LOG_INFO("CenterTcpServer", "受控节点已上线注册: " + node_name + " (" + sess->remote_addr + ")");

            nlohmann::json ack_payload = {{"ok", true}};
            if (payload.contains("t1_ms") && payload["t1_ms"].is_number_integer()) {
                ack_payload["t1_ms"] = payload["t1_ms"].get<int64_t>();
                ack_payload["t2_ms"] = t2_ms;
                ack_payload["t3_ms"] = nowEpochMs();
            }
            nlohmann::json ack = proto::makeEnvelope(proto::MSG_REGISTER_ACK, "center", ack_payload, req_id);
            proto::sendFrame(sess->fd, ack, sess->write_mtx);

            ws_server_.broadcastEvent("node_status", global_tree_.getNodesStatusJson());
            continue;
        }

        if (type == proto::MSG_HEARTBEAT && !node_name.empty()) {
            if (payload.contains("last_sync") && payload["last_sync"].is_object()) {
                const auto& ls = payload["last_sync"];
                global_tree_.updateNodeClockSync(
                    node_name,
                    ls.value("t1_ms", int64_t{0}),
                    ls.value("t2_ms", int64_t{0}),
                    ls.value("t3_ms", int64_t{0}),
                    ls.value("t4_ms", int64_t{0}));
            }
            global_tree_.onNodeHeartbeat(node_name, payload);

            if (payload.contains("t1_ms") && payload["t1_ms"].is_number_integer()) {
                nlohmann::json hb_ack_payload = {
                    {"t1_ms", payload["t1_ms"].get<int64_t>()},
                    {"t2_ms", t2_ms},
                    {"t3_ms", nowEpochMs()}
                };
                nlohmann::json hb_ack = proto::makeEnvelope(
                    proto::MSG_HEARTBEAT_ACK, "center", hb_ack_payload, req_id);
                proto::sendFrame(sess->fd, hb_ack, sess->write_mtx);
            }

            ws_server_.broadcastEvent("node_heartbeat", {
                {"node_name", node_name},
                {"timestamp_ms", nowEpochMs()},
                {"clock_offset_ms", global_tree_.getNodeClockOffsetMs(node_name)},
                {"rtt_ms", global_tree_.getNodeRttMs(node_name)},
                {"host_metrics", payload.value("host_metrics", nlohmann::json::object())}
            });
            continue;
        }

        if (type == proto::MSG_SAMPLE_BATCH && !node_name.empty()) {
            if (on_sample_batch_) {
                on_sample_batch_(node_name, payload);
            }
            continue;
        }

        // Check if this message resolves a synchronous request (CMD_RESULT or STEP_RESULT)
        if (!req_id.empty()) {
            std::lock_guard<std::mutex> lk(pending_mtx_);
            auto pit = pending_requests_.find(req_id);
            if (pit != pending_requests_.end()) {
                pit->second.promise.set_value(payload);
                pending_requests_.erase(pit);
                if (type == proto::MSG_STEP_RESULT && on_step_result_) {
                    on_step_result_(node_name, payload);
                }
                continue;
            }
        }

        if (type == proto::MSG_STEP_RESULT && on_step_result_) {
            on_step_result_(node_name, payload);
        }
    }

    if (!sess->node_name.empty()) {
        bool still_same = false;
        {
            std::lock_guard<std::mutex> lk(sess_mtx_);
            auto it = sessions_by_node_.find(sess->node_name);
            if (it != sessions_by_node_.end() && it->second == sess) {
                sessions_by_node_.erase(it);
                still_same = true;
            }
        }
        if (still_same) {
            global_tree_.onNodeDisconnected(sess->node_name);
            {
                std::lock_guard<std::mutex> lk(pending_mtx_);
                for (auto it = pending_requests_.begin(); it != pending_requests_.end(); ) {
                    if (it->second.node_name == sess->node_name) {
                        it->second.promise.set_value(std::nullopt);
                        it = pending_requests_.erase(it);
                    } else {
                        ++it;
                    }
                }
            }
            LOG_WARN("CenterTcpServer", "受控节点连接已断开: " + sess->node_name);
            ws_server_.broadcastEvent("node_status", global_tree_.getNodesStatusJson());
        }
    }
    if (sess->fd >= 0) {
        ::close(sess->fd);
        sess->fd = -1;
    }
}

void CenterTcpServer::watchdogLoop(int64_t timeout_ms) {
    while (running_.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(3));
        if (!running_.load()) break;
        global_tree_.checkHeartbeatTimeouts(timeout_ms);
    }
}

bool CenterTcpServer::sendAsync(const std::string& node_name,
                                const std::string& msg_type,
                                const nlohmann::json& payload,
                                const std::string& req_id) {
    std::shared_ptr<Session> sess;
    {
        std::lock_guard<std::mutex> lk(sess_mtx_);
        auto it = sessions_by_node_.find(node_name);
        if (it == sessions_by_node_.end()) return false;
        sess = it->second;
    }
    if (!sess || sess->fd < 0) return false;
    nlohmann::json env = proto::makeEnvelope(msg_type, "center", payload, req_id);
    return proto::sendFrame(sess->fd, env, sess->write_mtx);
}

std::optional<nlohmann::json> CenterTcpServer::sendRequestAndWait(const std::string& node_name,
                                                                  const std::string& msg_type,
                                                                  const nlohmann::json& payload,
                                                                  int timeout_ms) {
    const std::string req_id = generateUniqueId("rpc");
    std::future<std::optional<nlohmann::json>> fut;
    {
        std::lock_guard<std::mutex> lk(pending_mtx_);
        std::promise<std::optional<nlohmann::json>> prom;
        fut = prom.get_future();
        pending_requests_.emplace(req_id, PendingRpc{node_name, std::move(prom)});
    }

    if (!sendAsync(node_name, msg_type, payload, req_id)) {
        std::lock_guard<std::mutex> lk(pending_mtx_);
        pending_requests_.erase(req_id);
        return std::nullopt;
    }

    if (fut.wait_for(std::chrono::milliseconds(timeout_ms)) == std::future_status::ready) {
        return fut.get();
    }

    {
        std::lock_guard<std::mutex> lk(pending_mtx_);
        pending_requests_.erase(req_id);
    }
    return std::nullopt;
}

}  // namespace thesis
