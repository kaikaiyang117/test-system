#include "node/node_tcp_client.hpp"
#include <arpa/inet.h>
#include <netdb.h>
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

NodeTcpClient::NodeTcpClient(nlohmann::json node_config, ResourceTree& tree)
    : node_config_(std::move(node_config)), tree_(tree) {
    node_name_ = node_config_.value("name", "unknown_node");
    center_host_ = node_config_.value("center_host", "127.0.0.1");
    center_port_ = static_cast<uint16_t>(node_config_.value("center_tcp_port", 10087));
    heartbeat_interval_ms_ = node_config_.value("heartbeat_interval_ms", 5000);
}

NodeTcpClient::~NodeTcpClient() {
    stop();
}

void NodeTcpClient::start() {
    if (running_.exchange(true)) return;
    conn_thread_ = std::thread(&NodeTcpClient::connectionLoop, this);
    hb_thread_ = std::thread(&NodeTcpClient::heartbeatLoop, this);
}

void NodeTcpClient::stop() {
    if (!running_.exchange(false)) return;
    connected_.store(false);
    if (sock_fd_ >= 0) {
        ::shutdown(sock_fd_, SHUT_RDWR);
        ::close(sock_fd_);
        sock_fd_ = -1;
    }
    if (conn_thread_.joinable()) conn_thread_.join();
    if (hb_thread_.joinable()) hb_thread_.join();
}

bool NodeTcpClient::sendUplink(const std::string& msg_type,
                               const nlohmann::json& payload,
                               const std::string& req_id) {
    if (!connected_.load() || sock_fd_ < 0) return false;
    nlohmann::json env = proto::makeEnvelope(msg_type, node_name_, payload, req_id);
    return proto::sendFrame(sock_fd_, env, write_mtx_);
}

void NodeTcpClient::connectionLoop() {
    while (running_.load()) {
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }

        sockaddr_in srv{};
        srv.sin_family = AF_INET;
        srv.sin_port = htons(center_port_);
        if (::inet_pton(AF_INET, center_host_.c_str(), &srv.sin_addr) <= 0) {
            hostent* he = ::gethostbyname(center_host_.c_str());
            if (he && he->h_addr_list[0]) {
                std::memcpy(&srv.sin_addr, he->h_addr_list[0], sizeof(in_addr));
            }
        }

        if (::connect(fd, reinterpret_cast<sockaddr*>(&srv), sizeof(srv)) < 0) {
            ::close(fd);
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }

        int nodelay = 1;
        ::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));
        sock_fd_ = fd;
        {
            std::lock_guard<std::mutex> lk(sync_mtx_);
            has_last_sync_ = false;
        }
        connected_.store(true);

        nlohmann::json host_metrics = pre_heartbeat_hook_ ? pre_heartbeat_hook_() : nlohmann::json::object();
        tree_.refreshDynamicAttributes();
        nlohmann::json reg_payload = {
            {"type", node_config_.value("type", "RPI")},
            {"role", node_config_.value("role", "")},
            {"ip", node_config_.value("ip", "127.0.0.1")},
            {"host_metrics", host_metrics},
            {"tree", tree_.toFrontendJson("/root")},
            {"t1_ms", nowEpochMs()}
        };
        sendUplink(proto::MSG_REGISTER_NODE, reg_payload);
        LOG_INFO("NodeTcpClient:" + node_name_,
                 "已连接中心控制节点 TCP " + center_host_ + ":" + std::to_string(center_port_));

        nlohmann::json msg;
        while (running_.load() && proto::recvFrame(sock_fd_, msg)) {
            const int64_t recv_epoch_ms = nowEpochMs();
            const std::string type = msg.value("type", "");
            const std::string req_id = msg.value("req_id", "");
            const nlohmann::json payload = msg.value("payload", nlohmann::json::object());

            if (type == proto::MSG_PING) {
                sendUplink(proto::MSG_PONG, {{"ok", true}}, req_id);
                continue;
            }
            if (type == proto::MSG_REGISTER_ACK) {
                if (payload.contains("t1_ms") && payload.contains("t2_ms") && payload.contains("t3_ms")) {
                    nlohmann::json init_hb = {
                        {"last_sync", {
                            {"t1_ms", payload.value("t1_ms", int64_t{0})},
                            {"t2_ms", payload.value("t2_ms", int64_t{0})},
                            {"t3_ms", payload.value("t3_ms", int64_t{0})},
                            {"t4_ms", recv_epoch_ms}
                        }},
                        {"t1_ms", nowEpochMs()}
                    };
                    sendUplink(proto::MSG_HEARTBEAT, init_hb);
                }
                continue;
            }
            if (type == proto::MSG_HEARTBEAT_ACK) {
                if (payload.contains("t1_ms") && payload.contains("t2_ms") && payload.contains("t3_ms")) {
                    std::lock_guard<std::mutex> lk(sync_mtx_);
                    last_t1_ms_ = payload.value("t1_ms", int64_t{0});
                    last_t2_ms_ = payload.value("t2_ms", int64_t{0});
                    last_t3_ms_ = payload.value("t3_ms", int64_t{0});
                    last_t4_ms_ = recv_epoch_ms;
                    has_last_sync_ = true;
                }
                continue;
            }
            if (downlink_handler_) {
                // Run in detached worker or inline depending on command; use worker thread so recv loop never blocks
                std::thread([this, type, req_id, payload]() {
                    downlink_handler_(type, req_id, payload);
                }).detach();
            }
        }

        connected_.store(false);
        if (sock_fd_ >= 0) {
            ::close(sock_fd_);
            sock_fd_ = -1;
        }
        if (running_.load()) {
            LOG_WARN("NodeTcpClient:" + node_name_, "与中心控制节点连接断开, 2s 后重连...");
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
    }
}

void NodeTcpClient::heartbeatLoop() {
    while (running_.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(heartbeat_interval_ms_));
        if (!running_.load()) break;
        if (!connected_.load()) continue;

        nlohmann::json host_metrics = pre_heartbeat_hook_ ? pre_heartbeat_hook_() : nlohmann::json::object();
        tree_.refreshDynamicAttributes();
        nlohmann::json hb_payload = {
            {"host_metrics", host_metrics},
            {"tree", tree_.toFrontendJson("/root")}
        };
        {
            std::lock_guard<std::mutex> lk(sync_mtx_);
            if (has_last_sync_) {
                hb_payload["last_sync"] = {
                    {"t1_ms", last_t1_ms_},
                    {"t2_ms", last_t2_ms_},
                    {"t3_ms", last_t3_ms_},
                    {"t4_ms", last_t4_ms_}
                };
                has_last_sync_ = false;
            }
        }
        hb_payload["t1_ms"] = nowEpochMs();
        sendUplink(proto::MSG_HEARTBEAT, hb_payload);
    }
}

}  // namespace thesis
