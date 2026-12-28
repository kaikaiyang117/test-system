#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"
#include "node/local_step_executor.hpp"
#include "node/node_tcp_client.hpp"

namespace thesis {

class ScheduledTaskRunner {
public:
    using RefreshHook = std::function<void()>;

    ScheduledTaskRunner(const std::string& node_name,
                        const nlohmann::json& node_config,
                        ResourceTree& tree,
                        NodeTcpClient& tcp_client,
                        LocalStepExecutor& executor);
    ~ScheduledTaskRunner();

    void setRefreshHook(RefreshHook fn) { refresh_hook_ = std::move(fn); }

    void start();
    void stop();

    nlohmann::json handleLoadShard(const nlohmann::json& payload);
    void handleStartRefTime(const nlohmann::json& payload);
    nlohmann::json handleCancelShard(const nlohmann::json& payload);
    void handleEventReadyNotify(const nlohmann::json& payload);

    void cancelAllForRun(uint64_t cancel_revision = 0, const std::string& run_id = "");

    int64_t frozenShardCount() const { return frozen_shard_count_.load(std::memory_order_acquire); }
    int64_t pendingShardCount() const { return pending_shard_count_.load(std::memory_order_acquire); }

private:
    enum class ShardState {
        LOADED,
        ARMED,
        LOCKED,
        WAITING_DEPS,
        EXECUTING,
        COMPLETED,
        CANCELLED,
        FROZEN_LEASE_EXPIRED
    };

    struct ScheduledShard {
        std::string internal_key;
        std::string shard_id;
        std::string step_id;
        std::string step_name;
        std::string run_id;
        std::string stage = "测试执行";
        uint64_t plan_revision = 0;

        int64_t target_ref_ms = 0;
        bool has_explicit_target_epoch = false;
        int64_t explicit_target_epoch_ms = 0;

        int64_t target_epoch_ms = 0;
        int64_t target_local_steady_us = 0;
        int64_t target_local_steady_ms = 0;
        std::chrono::steady_clock::time_point target_local_tp{};

        int64_t guard_window_ms = 80;
        int64_t lease_freeze_ms = 10000;
        int64_t dep_wait_timeout_ms = 5000;

        std::string action = "command";
        std::string effective_action = "command";
        std::string category = "command";
        std::string side_effect;
        std::string test_item;
        bool optional_flag = false;
        std::string target_path;
        std::vector<std::string> lock_prefixes;
        std::vector<std::string> wait_deps;
        nlohmann::json gate_condition_tree = nlohmann::json::object();
        nlohmann::json step = nlohmann::json::object();

        ShardState state = ShardState::LOADED;
    };

    struct RunRefState {
        int64_t ref_epoch_ms = 0;
        uint64_t plan_revision = 0;
        bool started = false;
        int64_t created_steady_ms = 0;
    };

    struct ReadyEventInfo {
        bool ok = true;
        bool gate_blocked = false;
        int64_t source_epoch_ms = 0;
        std::string detail;
    };

    struct TriggeredWorkItem {
        std::string internal_key;
        int64_t actual_wakeup_steady_us = 0;
    };

    static bool isWriteShard(const ScheduledShard& s);
    static bool isPendingState(ShardState st);

    void schedulerLoop();
    void execWorkerLoop();
    void executeTriggeredShard(const TriggeredWorkItem& item);

    void armShardLocked(ScheduledShard& shard,
                        int64_t ref_epoch_ms,
                        std::chrono::steady_clock::time_point steady_now_tp,
                        int64_t steady_now_us,
                        int64_t calibrated_now_us);
    bool isLeaseExpired(int64_t threshold_ms) const;
    bool checkAndFreezeExpiredLeaseLocked();
    nlohmann::json buildFrozenStepResult(const ScheduledShard& s) const;
    void recomputePendingCountLocked();
    void syncMonitorAttributes();
    void sendOrQueueStepResult(nlohmann::json res);
    void recordLocalReadyAndNotify(const std::string& run_id,
                                   const std::string& shard_id,
                                   const std::string& step_id,
                                   bool ok,
                                   int64_t source_epoch_ms,
                                   const std::string& detail,
                                   bool gate_blocked = false);
    bool lookupReadyEventLocked(const std::string& run_id,
                                const std::string& dep_id,
                                ReadyEventInfo& out_info) const;
    std::vector<std::string> resolveControlledReadPrefixes(const ScheduledShard& shard) const;
    bool evaluateConditionTree(const nlohmann::json& cnode, std::string& detail_out) const;
    nlohmann::json executeLocalAssertShard(const ScheduledShard& shard);
    void pruneFinishedRunsLocked(const std::string& active_run_id);

    static constexpr std::size_t kExecWorkerCount = 4;

    std::string node_name_;
    ResourceTree& tree_;
    NodeTcpClient& tcp_client_;
    LocalStepExecutor& executor_;
    RefreshHook refresh_hook_;

    int64_t default_lease_freeze_ms_ = 10000;
    int64_t default_guard_window_ms_ = 80;
    std::string frozen_attr_path_;
    std::string pending_attr_path_;

    std::atomic<int64_t> frozen_shard_count_{0};
    std::atomic<int64_t> pending_shard_count_{0};

    mutable std::mutex mtx_;
    std::condition_variable cv_;
    std::unordered_map<std::string, ScheduledShard> shards_;
    std::unordered_map<std::string, RunRefState> run_refs_;
    std::unordered_map<std::string, ReadyEventInfo> ready_events_;
    std::deque<nlohmann::json> pending_uplink_results_;

    std::mutex exec_mtx_;
    std::condition_variable exec_cv_;
    std::deque<TriggeredWorkItem> exec_queue_;

    std::atomic<bool> running_{false};
    std::thread scheduler_thread_;
    std::vector<std::thread> exec_workers_;
};

}  // namespace thesis
