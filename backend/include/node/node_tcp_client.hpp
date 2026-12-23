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

    bool isConnected() const { return connected_.load(); }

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

    nlohmann::json node_config_;
    std::string node_name_;
    std::string center_host_;
    uint16_t center_port_ = 10087;
    int heartbeat_interval_ms_ = 5000;

    ResourceTree& tree_;
    DownlinkHandler downlink_handler_;
    PreHeartbeatHook pre_heartbeat_hook_;

    int sock_fd_ = -1;
    std::mutex write_mtx_;
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};

    std::thread conn_thread_;
    std::thread hb_thread_;

    // Controlled worker pool for normal commands / steps (replaces detached threads)
    static constexpr std::size_t kWorkerCount = 4;
    static constexpr std::size_t kMaxTaskQueueSize = 64;
    std::vector<std::thread> worker_threads_;
    std::mutex task_mtx_;
    std::condition_variable task_cv_;
    std::deque<DownlinkTask> task_queue_;

    // Dedicated high-priority fast channel for MSG_CANCEL_TASK / MSG_CONFIG_SAMPLING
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
};

}  // namespace thesis
