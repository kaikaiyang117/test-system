#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"

namespace thesis {

class NodeTcpClient {
public:
    using DownlinkHandler = std::function<void(const std::string& type,
                                               const std::string& req_id,
                                               const nlohmann::json& payload)>;
    using PreHeartbeatHook = std::function<nlohmann::json()>;

    NodeTcpClient(nlohmann::json node_config, ResourceTree& tree);
    ~NodeTcpClient();

    void setDownlinkHandler(DownlinkHandler h) { downlink_handler_ = std::move(h); }
    void setPreHeartbeatHook(PreHeartbeatHook h) { pre_heartbeat_hook_ = std::move(h); }

    void start();
    void stop();

    bool sendUplink(const std::string& msg_type,
                    const nlohmann::json& payload,
                    const std::string& req_id = "");

    bool isConnected() const { return connected_.load(std::memory_order_acquire); }

    void setHeartbeatTreeMode(const std::string& mode);
    std::string heartbeatTreeMode() const;

    int64_t nodeWallEpochMs() const;
    int64_t calibratedReferenceEpochMs() const;
    int64_t calibratedReferenceEpochUs() const;
    double estimatedClockOffsetMs() const {
        return estimated_clock_offset_ms_.load(std::memory_order_acquire);
    }
    double simulatedClockOffsetMs() const { return simulated_clock_offset_ms_; }
    int64_t lastCenterContactSteadyMs() const {
        return last_center_contact_steady_ms_.load(std::memory_order_acquire);
    }
    int64_t disconnectedSinceSteadyMs() const {
        return disconnected_since_steady_ms_.load(std::memory_order_acquire);
    }

private:
    struct DownlinkTask {
        std::string type;
        std::string req_id;
        nlohmann::json payload;
    };

    void connectionLoop();
    void heartbeatLoop();
    void workerLoop();
    void controlLoop();
    void enqueueDownlinkTask(std::string type, std::string req_id, nlohmann::json payload);
    void updateClockOffsetFromAck(const nlohmann::json& payload, int64_t recv_wall_ms, bool is_register_ack);
    void interruptibleSleepMs(int ms);

    nlohmann::json node_config_;
    std::string node_name_;
    std::string center_host_;
    uint16_t center_port_ = 10087;
    int heartbeat_interval_ms_ = 5000;
    double simulated_clock_offset_ms_ = 0.0;

    mutable std::mutex mode_mtx_;
    std::string heartbeat_tree_mode_ = "summary_only";

    std::atomic<double> estimated_clock_offset_ms_{0.0};
    std::atomic<int64_t> last_center_contact_steady_ms_{0};
    std::atomic<int64_t> disconnected_since_steady_ms_{0};

    ResourceTree& tree_;
    DownlinkHandler downlink_handler_;
    PreHeartbeatHook pre_heartbeat_hook_;

    int sock_fd_ = -1;
    std::mutex write_mtx_;
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};

    std::mutex sleep_mtx_;
    std::condition_variable sleep_cv_;

    std::thread conn_thread_;
    std::thread hb_thread_;

    // Controlled worker pool for normal commands / steps (replaces detached threads)
    static constexpr std::size_t kWorkerCount = 4;
    static constexpr std::size_t kMaxTaskQueueSize = 64;
    std::vector<std::thread> worker_threads_;
    std::mutex task_mtx_;
    std::condition_variable task_cv_;
    std::deque<DownlinkTask> task_queue_;

    // Dedicated high-priority fast channel for management & scheduling control frames
    std::thread ctrl_thread_;
    std::mutex ctrl_mtx_;
    std::condition_variable ctrl_cv_;
    std::deque<DownlinkTask> ctrl_queue_;

    std::mutex sync_mtx_;
    bool has_last_sync_ = false;
    int64_t last_t1_ms_ = 0;
    int64_t last_t2_ms_ = 0;
    int64_t last_t3_ms_ = 0;
    int64_t last_t4_ms_ = 0;
    std::deque<double> local_offset_samples_;
};

}  // namespace thesis
