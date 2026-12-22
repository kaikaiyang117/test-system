#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"
#include "node/node_tcp_client.hpp"

namespace thesis {

class PeriodicSampler {
public:
    using PreSampleRefreshFn = std::function<void()>;

    PeriodicSampler(const std::string& node_name, ResourceTree& tree, NodeTcpClient& tcp_client);
    ~PeriodicSampler();

    void setPreSampleRefresh(PreSampleRefreshFn fn) { pre_sample_refresh_ = std::move(fn); }

    void start();
    void stop();

    void configure(const nlohmann::json& cfg);
    void stopSampling();

private:
    void sampleLoop();
    void flushBufferLocked();

    std::string node_name_;
    ResourceTree& tree_;
    NodeTcpClient& tcp_client_;
    PreSampleRefreshFn pre_sample_refresh_;

    mutable std::mutex mtx_;
    std::condition_variable cv_;
    bool active_ = false;
    std::string run_id_;
    std::string stage_;
    int interval_ms_ = 500;
    std::size_t batch_size_ = 10;
    std::vector<std::string> paths_;
    std::vector<nlohmann::json> buffer_;

    std::atomic<bool> running_{false};
    std::thread worker_;
};

}  // namespace thesis
