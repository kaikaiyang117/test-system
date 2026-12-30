#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"
#include "node/node_tcp_client.hpp"

namespace thesis {

class TableWindowSubscriber {
public:
    using PrePollRefreshHook = std::function<void()>;

    TableWindowSubscriber(const std::string& node_name,
                          ResourceTree& tree,
                          NodeTcpClient& tcp_client);
    ~TableWindowSubscriber();

    void setPrePollRefresh(PrePollRefreshHook fn) { pre_poll_refresh_ = std::move(fn); }

    void start();
    void stop();

    nlohmann::json handleControl(const nlohmann::json& payload);
    void stopAllForRun(const std::string& run_id = "");

private:
    struct ActiveSubscription {
        std::string key;
        std::string run_id;
        std::string sub_id;
        int snapshot_seq = 1;
        std::string table_path;
        std::string stage;
        std::vector<std::string> queries;
        uint64_t last_cursor = 0;
        int poll_interval_ms = 100;
        int64_t next_poll_steady_ms = 0;
    };

    struct PendingDeltaBatch {
        std::string run_id;
        std::string sub_id;
        int snapshot_seq = 1;
        std::string table_path;
        nlohmann::json samples = nlohmann::json::array();
        std::string stage;
        std::vector<nlohmann::json> rows;
    };

    void pollLoop();
    bool collectSubscriptionDeltaLocked(ActiveSubscription& sub, PendingDeltaBatch& out_batch);
    void sendDeltaBatches(const std::vector<PendingDeltaBatch>& batches);

    static constexpr std::size_t kMaxRowsPerFrame = 200;

    std::string node_name_;
    ResourceTree& tree_;
    NodeTcpClient& tcp_client_;
    PrePollRefreshHook pre_poll_refresh_;

    mutable std::mutex mtx_;
    std::condition_variable cv_;
    std::unordered_map<std::string, ActiveSubscription> active_subs_;

    std::atomic<bool> running_{false};
    std::thread worker_;
};

}  // namespace thesis
