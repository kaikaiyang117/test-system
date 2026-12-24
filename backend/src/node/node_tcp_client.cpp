#include "node/node_tcp_client.hpp"
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numeric>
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
    simulated_clock_offset_ms_ = node_config_.value("simulated_clock_offset_ms", 0.0);

    std::string init_mode = node_config_.value("heartbeat_tree_mode", std::string("summary_only"));
    if (init_mode != "full" && init_mode != "summary_only") {
        init_mode = "summary_only";
    }
    heartbeat_tree_mode_ = init_mode;

    estimated_clock_offset_ms_.store(simulated_clock_offset_ms_, std::memory_order_release);
    const int64_t now_st = nowSteadyMs();
    last_center_contact_steady_ms_.store(now_st, std::memory_order_release);
    disconnected_since_steady_ms_.store(now_st, std::memory_order_release);
}

NodeTcpClient::~NodeTcpClient() {
    stop();
}

void NodeTcpClient::setHeartbeatTreeMode(const std::string& mode) {
    if (mode != "summary_only" && mode != "full") return;
    std::lock_guard<std::mutex> lk(mode_mtx_);
    heartbeat_tree_mode_ = mode;
}

std::string NodeTcpClient::heartbeatTreeMode() const {
    std::lock_guard<std::mutex> lk(mode_mtx_);
    return heartbeat_tree_mode_;
}

int64_t NodeTcpClient::nodeWallEpochMs() const {
    return nowEpochMs() + static_cast<int64_t>(std::llround(simulated_clock_offset_ms_));
}

int64_t NodeTcpClient::calibratedReferenceEpochMs() const {
    const double wall_ms = static_cast<double>(nodeWallEpochMs());
    const double offset_ms = estimated_clock_offset_ms_.load(std::memory_order_acquire);
    return static_cast<int64_t>(std::llround(wall_ms - offset_ms));
}

int64_t NodeTcpClient::calibratedReferenceEpochUs() const {
    using namespace std::chrono;
    const int64_t sys_us = duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
    const int64_t sim_us = static_cast<int64_t>(std::llround(simulated_clock_offset_ms_ * 1000.0));
    const int64_t off_us = static_cast<int64_t>(
        std::llround(estimated_clock_offset_ms_.load(std::memory_order_acquire) * 1000.0));
    return (sys_us + sim_us) - off_us;
}

void NodeTcpClient::interruptibleSleepMs(int ms) {
    if (ms <= 0) return;
    std::unique_lock<std::mutex> lk(sleep_mtx_);
    sleep_cv_.wait_for(lk, std::chrono::milliseconds(ms), [this]() {
        return !running_.load(std::memory_order_acquire);
    });
}

void NodeTcpClient::updateClockOffsetFromAck(const nlohmann::json& payload,
                                             int64_t recv_wall_ms,
                                             bool is_register_ack) {
    if (payload.contains("heartbeat_tree_mode") && payload["heartbeat_tree_mode"].is_string()) {
        setHeartbeatTreeMode(payload["heartbeat_tree_mode"].get<std::string>());
    }

    const bool has_explicit_offset =
        payload.contains("clock_offset_ms") && payload["clock_offset_ms"].is_number();
    const double explicit_offset = has_explicit_offset ? payload["clock_offset_ms"].get<double>() : 0.0;

    bool has_4_ts = false;
    double sample_offset_ms = 0.0;
    if (payload.contains("t1_ms") && payload.contains("t2_ms") && payload.contains("t3_ms") &&
        payload["t1_ms"].is_number() && payload["t2_ms"].is_number() && payload["t3_ms"].is_number()) {
        const int64_t t1 = payload["t1_ms"].get<int64_t>();
        const int64_t t2 = payload["t2_ms"].get<int64_t>();
        const int64_t t3 = payload["t3_ms"].get<int64_t>();
        if (t1 > 0 && t2 > 0 && t3 > 0 && recv_wall_ms > 0) {
            has_4_ts = true;
            sample_offset_ms =
                (static_cast<double>(t1 - t2) + static_cast<double>(recv_wall_ms - t3)) / 2.0;
        }
    }

    if (is_register_ack) {
        if (has_explicit_offset && std::fabs(explicit_offset) > 1e-6) {
            estimated_clock_offset_ms_.store(explicit_offset, std::memory_order_release);
        } else if (has_4_ts) {
            std::lock_guard<std::mutex> lk(sync_mtx_);
            local_offset_samples_.clear();
            local_offset_samples_.push_back(sample_offset_ms);
            estimated_clock_offset_ms_.store(sample_offset_ms, std::memory_order_release);
        }
        return;
    }

    if (has_explicit_offset) {
        estimated_clock_offset_ms_.store(explicit_offset, std::memory_order_release);
    } else if (has_4_ts) {
        std::lock_guard<std::mutex> lk(sync_mtx_);
        constexpr std::size_t kWindow = 5;
        local_offset_samples_.push_back(sample_offset_ms);
        if (local_offset_samples_.size() > kWindow) {
            local_offset_samples_.pop_front();
        }
        const double sum = std::accumulate(local_offset_samples_.begin(), local_offset_samples_.end(), 0.0);
        const double mean = sum / static_cast<double>(local_offset_samples_.size());
        estimated_clock_offset_ms_.store(mean, std::memory_order_release);
    }
}

void NodeTcpClient::start() {
    if (running_.exchange(true)) return;
    ctrl_thread_ = std::thread(&NodeTcpClient::controlLoop, this);
    worker_threads_.reserve(kWorkerCount);
    for (std::size_t i = 0; i < kWorkerCount; ++i) {
        worker_threads_.emplace_back(&NodeTcpClient::workerLoop, this);
    }
    conn_thread_ = std::thread(&NodeTcpClient::connectionLoop, this);
    hb_thread_ = std::thread(&NodeTcpClient::heartbeatLoop, this);
}

void NodeTcpClient::stop() {
    if (!running_.exchange(false)) return;
    connected_.store(false, std::memory_order_release);
    if (sock_fd_ >= 0) {
        ::shutdown(sock_fd_, SHUT_RDWR);
        ::close(sock_fd_);
        sock_fd_ = -1;
    }
    task_cv_.notify_all();
    ctrl_cv_.notify_all();
    sleep_cv_.notify_all();

    if (conn_thread_.joinable()) conn_thread_.join();
    if (hb_thread_.joinable()) hb_thread_.join();
    if (ctrl_thread_.joinable()) ctrl_thread_.join();
    for (auto& w : worker_threads_) {
        if (w.joinable()) w.join();
    }
    worker_threads_.clear();
}

bool NodeTcpClient::sendUplink(const std::string& msg_type,
                               const nlohmann::json& payload,
                               const std::string& req_id) {
    if (!connected_.load(std::memory_order_acquire) || sock_fd_ < 0) return false;
    nlohmann::json env = proto::makeEnvelope(msg_type, node_name_, payload, req_id);
    return proto::sendFrame(sock_fd_, env, write_mtx_);
}

void NodeTcpClient::enqueueDownlinkTask(std::string type, std::string req_id, nlohmann::json payload) {
    if (!running_.load(std::memory_order_acquire) || !downlink_handler_) return;

    if (type == proto::MSG_CANCEL_TASK ||
        type == proto::MSG_CONFIG_SAMPLING ||
        type == proto::MSG_LOAD_SHARD ||
        type == proto::MSG_START_REF_TIME ||
        type == proto::MSG_CANCEL_SHARD ||
        type == proto::MSG_EVENT_READY_NOTIFY ||
        type == proto::MSG_TABLE_WINDOW_CTRL ||
        type == proto::MSG_QUERY_TABLE_ROWS) {
        std::lock_guard<std::mutex> lk(ctrl_mtx_);
        ctrl_queue_.push_back({std::move(type), std::move(req_id), std::move(payload)});
        ctrl_cv_.notify_one();
        return;
    }

    {
        std::lock_guard<std::mutex> lk(task_mtx_);
        if (task_queue_.size() >= kMaxTaskQueueSize) {
            LOG_WARN("NodeTcpClient:" + node_name_,
                     "下行任务队列已满 (" + std::to_string(kMaxTaskQueueSize) + ")，拒绝过载请求: " + type);
            if (!req_id.empty()) {
                const std::string resp_type =
                    (type == proto::MSG_EXEC_STEPS) ? proto::MSG_STEP_RESULT : proto::MSG_CMD_RESULT;
                sendUplink(resp_type, {
                    {"ok", false},
                    {"message", "节点执行队列繁忙，请稍后重试"}
                }, req_id);
            }
            return;
        }
        task_queue_.push_back({std::move(type), std::move(req_id), std::move(payload)});
    }
    task_cv_.notify_one();
}

void NodeTcpClient::workerLoop() {
    while (true) {
        DownlinkTask task;
        {
            std::unique_lock<std::mutex> lk(task_mtx_);
            task_cv_.wait(lk, [this]() {
                return !running_.load(std::memory_order_acquire) || !task_queue_.empty();
            });
            if (!running_.load(std::memory_order_acquire) && task_queue_.empty()) {
                break;
            }
            if (task_queue_.empty()) continue;
            task = std::move(task_queue_.front());
            task_queue_.pop_front();
        }
        if (downlink_handler_) {
            try {
                downlink_handler_(task.type, task.req_id, task.payload);
            } catch (const std::exception& ex) {
                LOG_ERROR("NodeTcpClient:" + node_name_,
                          std::string("下行任务执行异常: ") + ex.what());
            } catch (...) {
                LOG_ERROR("NodeTcpClient:" + node_name_, "下行任务执行发生未知异常");
            }
        }
    }
}

void NodeTcpClient::controlLoop() {
    while (true) {
        DownlinkTask task;
        {
            std::unique_lock<std::mutex> lk(ctrl_mtx_);
            ctrl_cv_.wait(lk, [this]() {
                return !running_.load(std::memory_order_acquire) || !ctrl_queue_.empty();
            });
            if (!running_.load(std::memory_order_acquire) && ctrl_queue_.empty()) {
                break;
            }
            if (ctrl_queue_.empty()) continue;
            task = std::move(ctrl_queue_.front());
            ctrl_queue_.pop_front();
        }
        if (downlink_handler_) {
            try {
                downlink_handler_(task.type, task.req_id, task.payload);
            } catch (const std::exception& ex) {
                LOG_ERROR("NodeTcpClient:" + node_name_,
                          std::string("控制信道任务执行异常: ") + ex.what());
            } catch (...) {
                LOG_ERROR("NodeTcpClient:" + node_name_, "控制信道任务执行发生未知异常");
            }
        }
    }
}

void NodeTcpClient::connectionLoop() {
    while (running_.load(std::memory_order_acquire)) {
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) {
            interruptibleSleepMs(2000);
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
            interruptibleSleepMs(2000);
            continue;
        }

        int nodelay = 1;
        ::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));
        sock_fd_ = fd;
        {
            std::lock_guard<std::mutex> lk(sync_mtx_);
            has_last_sync_ = false;
        }
        last_center_contact_steady_ms_.store(nowSteadyMs(), std::memory_order_release);
        disconnected_since_steady_ms_.store(0, std::memory_order_release);
        connected_.store(true, std::memory_order_release);

        nlohmann::json host_metrics = pre_heartbeat_hook_ ? pre_heartbeat_hook_() : nlohmann::json::object();
        tree_.refreshDynamicAttributes();
        nlohmann::json reg_payload = {
            {"type", node_config_.value("type", "RPI")},
            {"role", node_config_.value("role", "")},
            {"ip", node_config_.value("ip", "127.0.0.1")},
            {"host_metrics", host_metrics},
            {"heartbeat_tree_mode", heartbeatTreeMode()},
            {"tree", tree_.toFrontendJson("/root", true)},
            {"t1_ms", nodeWallEpochMs()}
        };
        sendUplink(proto::MSG_REGISTER_NODE, reg_payload);
        LOG_INFO("NodeTcpClient:" + node_name_,
                 "已连接中心控制节点 TCP " + center_host_ + ":" + std::to_string(center_port_));

        nlohmann::json msg;
        while (running_.load(std::memory_order_acquire) && proto::recvFrame(sock_fd_, msg)) {
            last_center_contact_steady_ms_.store(nowSteadyMs(), std::memory_order_release);
            const int64_t recv_wall_ms = nodeWallEpochMs();
            const std::string type = msg.value("type", "");
            const std::string req_id = msg.value("req_id", "");
            const nlohmann::json payload = msg.value("payload", nlohmann::json::object());

            if (type == proto::MSG_PING) {
                sendUplink(proto::MSG_PONG, {{"ok", true}}, req_id);
                continue;
            }
            if (type == proto::MSG_REGISTER_ACK) {
                updateClockOffsetFromAck(payload, recv_wall_ms, true);
                if (payload.contains("t1_ms") && payload.contains("t2_ms") && payload.contains("t3_ms")) {
                    nlohmann::json init_hb = {
                        {"last_sync", {
                            {"t1_ms", payload.value("t1_ms", int64_t{0})},
                            {"t2_ms", payload.value("t2_ms", int64_t{0})},
                            {"t3_ms", payload.value("t3_ms", int64_t{0})},
                            {"t4_ms", recv_wall_ms}
                        }},
                        {"t1_ms", nodeWallEpochMs()}
                    };
                    sendUplink(proto::MSG_HEARTBEAT, init_hb);
                }
                continue;
            }
            if (type == proto::MSG_HEARTBEAT_ACK) {
                updateClockOffsetFromAck(payload, recv_wall_ms, false);
                if (payload.contains("t1_ms") && payload.contains("t2_ms") && payload.contains("t3_ms")) {
                    std::lock_guard<std::mutex> lk(sync_mtx_);
                    last_t1_ms_ = payload.value("t1_ms", int64_t{0});
                    last_t2_ms_ = payload.value("t2_ms", int64_t{0});
                    last_t3_ms_ = payload.value("t3_ms", int64_t{0});
                    last_t4_ms_ = recv_wall_ms;
                    has_last_sync_ = true;
                }
                continue;
            }
            if (downlink_handler_) {
                enqueueDownlinkTask(type, req_id, payload);
            }
        }

        connected_.store(false, std::memory_order_release);
        disconnected_since_steady_ms_.store(nowSteadyMs(), std::memory_order_release);
        if (sock_fd_ >= 0) {
            ::close(sock_fd_);
            sock_fd_ = -1;
        }
        if (running_.load(std::memory_order_acquire)) {
            LOG_WARN("NodeTcpClient:" + node_name_, "与中心控制节点连接断开, 2s 后重连...");
            interruptibleSleepMs(2000);
        }
    }
}

void NodeTcpClient::heartbeatLoop() {
    while (running_.load(std::memory_order_acquire)) {
        interruptibleSleepMs(heartbeat_interval_ms_);
        if (!running_.load(std::memory_order_acquire)) break;
        if (!connected_.load(std::memory_order_acquire)) continue;

        nlohmann::json host_metrics = pre_heartbeat_hook_ ? pre_heartbeat_hook_() : nlohmann::json::object();
        tree_.refreshDynamicAttributes();
        const std::string hb_mode = heartbeatTreeMode();
        nlohmann::json hb_payload = {
            {"host_metrics", host_metrics},
            {"heartbeat_tree_mode", hb_mode},
            {"tree", tree_.toFrontendJson("/root", hb_mode == "full")}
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
        hb_payload["t1_ms"] = nodeWallEpochMs();
        sendUplink(proto::MSG_HEARTBEAT, hb_payload);
    }
}

}  // namespace thesis
