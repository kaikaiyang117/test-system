#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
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

    CenterTcpServer(GlobalResourceTree& global_tree, WsPushServer& ws_server);
    ~CenterTcpServer();

    bool start(uint16_t port, int64_t heartbeat_timeout_ms = 15000);
    void stop();

    void setSampleBatchCallback(SampleBatchCallback cb) { on_sample_batch_ = std::move(cb); }
    void setStepResultCallback(StepResultCallback cb) { on_step_result_ = std::move(cb); }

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

    SampleBatchCallback on_sample_batch_;
    StepResultCallback on_step_result_;
};

}  // namespace thesis
