#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"
#include "center/ws_push_server.hpp"

namespace thesis {

class CenterTcpServer {
public:
    using SampleBatchCallback = std::function<void(const std::string& node_name, const nlohmann::json& payload)>;
    using StepResultCallback  = std::function<void(const std::string& node_name, const nlohmann::json& payload)>;
    using EventReadyCallback  = std::function<void(const std::string& node_name, const nlohmann::json& payload)>;
    using TableDeltaCallback  = std::function<void(const std::string& node_name, const nlohmann::json& payload)>;

    CenterTcpServer(GlobalResourceTree& global_tree, WsPushServer& ws_server);
    ~CenterTcpServer();

    bool start(uint16_t port, int64_t heartbeat_timeout_ms = 15000);
    void stop();
    void disconnectAllNodeSessions();

    void setSampleBatchCallback(SampleBatchCallback cb) { on_sample_batch_ = std::move(cb); }
    void setStepResultCallback(StepResultCallback cb) { on_step_result_ = std::move(cb); }
    void setEventReadyCallback(EventReadyCallback cb) { on_event_ready_ = std::move(cb); }
    void setTableDeltaCallback(TableDeltaCallback cb) { on_table_delta_ = std::move(cb); }

    void setHeartbeatTreeMode(const std::string& mode);
    std::string heartbeatTreeMode() const;

    nlohmann::json getTrafficStatsJson() const;
    void resetTrafficStats();

    void setSimulatedDownlinkJitterMs(int min_ms, int max_ms);
    int simulatedJitterMinMs() const { return jitter_min_ms_.load(std::memory_order_acquire); }
    int simulatedJitterMaxMs() const { return jitter_max_ms_.load(std::memory_order_acquire); }

    bool sendAsync(const std::string& node_name,
                   const std::string& msg_type,
                   const nlohmann::json& payload,
                   const std::string& req_id = "");

    std::optional<nlohmann::json> sendRequestAndWait(const std::string& node_name,
                                                     const std::string& msg_type,
                                                     const nlohmann::json& payload,
                                                     int timeout_ms = 15000);

private:
    struct Session {
        int fd = -1;
        std::string node_name;
        std::string remote_addr;
        std::mutex write_mtx;
    };

    bool sendEnvelopeToSession(const std::shared_ptr<Session>& sess, const nlohmann::json& env);
    void maybeInjectDownlinkJitter(const std::string& msg_type, const nlohmann::json& payload);

    void acceptLoop();
    void clientLoop(std::shared_ptr<Session> sess);
    void watchdogLoop(int64_t timeout_ms);

    GlobalResourceTree& global_tree_;
    WsPushServer& ws_server_;

    int listen_fd_ = -1;
    std::atomic<bool> running_{false};
    std::thread accept_thread_;
    std::thread watchdog_thread_;

    mutable std::mutex sess_mtx_;
    std::unordered_map<std::string, std::shared_ptr<Session>> sessions_by_node_;
    std::vector<std::thread> client_threads_;

    struct PendingRpc {
        std::string node_name;
        std::promise<std::optional<nlohmann::json>> promise;
    };

    std::mutex pending_mtx_;
    std::unordered_map<std::string, PendingRpc> pending_requests_;

    mutable std::mutex mode_mtx_;
    std::string heartbeat_tree_mode_ = "summary_only";

    std::atomic<uint64_t> heartbeat_frames_{0};
    std::atomic<uint64_t> heartbeat_bytes_{0};
    std::atomic<uint64_t> table_delta_frames_{0};
    std::atomic<uint64_t> table_delta_bytes_{0};
    std::atomic<uint64_t> sample_batch_frames_{0};
    std::atomic<uint64_t> sample_batch_bytes_{0};
    std::atomic<uint64_t> step_result_frames_{0};
    std::atomic<uint64_t> step_result_bytes_{0};
    std::atomic<uint64_t> total_uplink_frames_{0};
    std::atomic<uint64_t> total_uplink_bytes_{0};
    std::atomic<uint64_t> total_downlink_frames_{0};
    std::atomic<uint64_t> total_downlink_bytes_{0};

    std::atomic<int> jitter_min_ms_{0};
    std::atomic<int> jitter_max_ms_{0};
    std::mutex jitter_rng_mtx_;
    std::mt19937 jitter_rng_;

    SampleBatchCallback on_sample_batch_;
    StepResultCallback on_step_result_;
    EventReadyCallback on_event_ready_;
    TableDeltaCallback on_table_delta_;
};

}  // namespace thesis
