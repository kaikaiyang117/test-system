#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/assertion_evaluator.hpp"
#include "center/dynamic_plan_coordinator.hpp"
#include "center/event_watcher.hpp"
#include "center/sample_aggregator.hpp"
#include "center/sqlite_store.hpp"
#include "center/step_controller.hpp"
#include "center/task_dispatcher.hpp"
#include "center/timeline_controller.hpp"
#include "center/ws_push_server.hpp"

namespace thesis {

class StageScheduler {
public:
    StageScheduler(TaskDispatcher& dispatcher,
                   StepController& step_ctrl,
                   AssertionEvaluator& assertion_eval,
                   SampleAggregator& sample_agg,
                   SqliteStore& store,
                   WsPushServer& ws_server);
    ~StageScheduler();

    // Starts asynchronous 3-stage run; returns {ok, run_id, error}
    nlohmann::json startRun(const nlohmann::json& spec,
                            const std::string& dsl_source,
                            bool single_step_mode,
                            const std::set<std::string>& breakpoints);

    bool cancelActiveRun();
    bool isRunning() const { return running_.load(); }
    nlohmann::json activeRunSnapshot() const;

    DynamicPlanCoordinator& dynamicCoordinator() { return dynamic_coord_; }
    const DynamicPlanCoordinator& dynamicCoordinator() const { return dynamic_coord_; }

    // Uplink async callbacks wired from CenterTcpServer
    void onTableDeltaBatch(const std::string& node_name, const nlohmann::json& payload);
    void onEventReadyNotify(const std::string& node_name, const nlohmann::json& payload);
    void onPredispatchStepResult(const std::string& node_name, const nlohmann::json& payload);

private:
    struct RunExecutionContext {
        int total_steps = 0;
        int passed_steps = 0;
        int total_assertions = 0;
        int passed_assertions = 0;

        int setup_failures = 0;
        int exec_failed_assertions = 0;
        int exec_late_recovered_assertions = 0;
        int exec_insufficient_obs_assertions = 0;
        int exec_stimulus_not_effective_assertions = 0;
        bool exec_hard_step_failed = false;
        bool exec_wait_or_env_failed = false;
        bool exec_gatekeeper_rejected = false;
        bool exec_node_offline = false;
        bool timeline_conflict = false;

        std::string failure_msg;
    };

    struct ExpectedShardInfo {
        std::string run_id;
        std::string stage;
        std::string shard_id;
        std::string node_name;
        nlohmann::json step_spec = nlohmann::json::object();
        bool logged = false;
    };

    struct EventReadyRecord {
        bool ok = true;
        int64_t source_epoch_ms = 0;
        std::string detail;
        nlohmann::json payload = nlohmann::json::object();
    };

    struct ActiveTableSubState {
        std::string run_id;
        std::string stage;
        std::string sub_id;
        int snapshot_seq = 1;
        std::vector<std::pair<std::string, std::string>> targets;
        std::string anchor_step_id;
        int64_t lead_ms = 0;
        int64_t cover_ms = 0;
        int poll_interval_ms = 100;
        nlohmann::json stop_condition_tree = nlohmann::json::object();
        int64_t ready_steady_ms = 0;
        int64_t anchor_steady_ms = 0;
        bool anchor_started = false;
        bool anchor_completed = false;
        std::set<std::string> dependent_assertion_ids;
        bool is_cross_phase = false;
        bool stopped = false;
    };

    struct ActiveRebindRuleState {
        std::string rule_id;
        std::string stage;
        nlohmann::json trigger_condition_tree = nlohmann::json::object();
        std::string trigger_condition_text;
        std::string target_param;
        std::string source_query;
        nlohmann::json readiness_checks = nlohmann::json::array();
        bool triggered = false;
    };

    void executeRunThread(std::string run_id, nlohmann::json spec, std::string dsl_source);
    bool runStageItems(const std::string& run_id,
                       const std::string& stage_name,
                       const nlohmann::json& items,
                       const nlohmann::json& sampling_rules,
                       const nlohmann::json& event_watchers,
                       const nlohmann::json& stage_table_subs,
                       const nlohmann::json& stage_rebind_rules = nlohmann::json::array());

    bool executeItemsRecursive(const std::string& run_id,
                               const std::string& stage_name,
                               const nlohmann::json& items,
                               bool is_teardown);

    bool canUsePredispatchNow(bool is_teardown) const;
    bool canPredispatchEntireStage(const std::string& stage_name,
                                   const nlohmann::json& items,
                                   const nlohmann::json& stage_table_subs,
                                   const nlohmann::json& event_watchers,
                                   bool is_teardown) const;

    bool executeParallelBlockPredispatch(const std::string& run_id,
                                         const std::string& stage_name,
                                         const nlohmann::json& parallel_item);

    bool executeFullStagePredispatch(const std::string& run_id,
                                     const std::string& stage_name,
                                     const nlohmann::json& items,
                                     const nlohmann::json& stage_table_subs);

    bool executeControllableSegmentPredispatch(const std::string& run_id,
                                               const std::string& stage_name,
                                               const std::vector<nlohmann::json>& raw_seg_items);

    bool executeRetrieveAssignItem(const std::string& run_id,
                                   const std::string& stage_name,
                                   const nlohmann::json& raw_item,
                                   bool is_teardown);

    bool dispatchAndAwaitShardBatch(const std::string& run_id,
                                    const std::string& stage_name,
                                    uint64_t plan_rev,
                                    const std::vector<nlohmann::json>& shard_descriptors,
                                    int64_t* out_lead_ms = nullptr);

    bool startStageTableSubscriptions(const std::string& run_id,
                                      const std::string& stage_name,
                                      const nlohmann::json& stage_table_subs,
                                      bool defer_unanchored_lead,
                                      bool is_cross_phase = false);
    void ensureTableSubMonitorRunning();
    void beforeAnchorStepInWalker(const std::string& step_id,
                                  const std::vector<std::string>& branch_ids = {});
    void bindPredispatchSubscriptionAnchors(
        int64_t ref_steady_ms,
        const std::unordered_map<std::string, int64_t>& planned_start_ms);
    void awaitAndStopStageTableSubscriptions(bool wait_for_coverage,
                                             bool include_cross_phase = false);

    bool checkAndRecordTimelineWindow(const std::string& run_id,
                                      const std::string& stage_name,
                                      const nlohmann::json& item,
                                      bool& should_skip_optional);

    void recordStepOutcome(const std::string& stage_name,
                           const nlohmann::json& step_spec,
                           const nlohmann::json& step_res);

    void recordAssertionOutcome(const std::string& stage_name,
                                const nlohmann::json& assert_spec,
                                const nlohmann::json& assert_res);

    AssertionReferenceAnchor resolveAssertionAnchor(const nlohmann::json& assert_spec) const;

    bool isStepNodeOffline(const std::string& node_name, const nlohmann::json& step_res) const;
    bool isAssertionNodeOffline(const nlohmann::json& assert_spec, const nlohmann::json& assert_res) const;
    void setFailureMessageIfEmpty(const std::string& msg, bool overwrite = false);

    void updateStepState(const std::string& step_id, const std::string& status, const std::string& detail = "");

    void startStageRebindMonitor(const std::string& run_id, const std::string& stage_name);
    void stopStageRebindMonitor();
    bool evaluatePendingRebindRulesLocked(const std::string& run_id, const std::string& stage_name);
    void syncRebindBeforeItem(const std::string& run_id,
                              const std::string& stage_name,
                              const nlohmann::json& item);
    nlohmann::json materializeItemWithRuntimeParams(const nlohmann::json& item,
                                                    bool& was_adjusted) const;
    nlohmann::json materializeTableSubscriptionsWithRuntimeParams(
        const nlohmann::json& stage_table_subs) const;
    nlohmann::json materializeSpecForVerdict(const nlohmann::json& spec) const;
    void reconfigureStageSamplingForRebind(const std::string& run_id,
                                           const std::string& stage_name,
                                           const std::string& target_param,
                                           const std::string& old_node,
                                           const std::string& takeover_node);
    nlohmann::json buildRemainingStageSubgraph(const std::string& stage_name,
                                               int64_t stage_start_epoch_ms) const;
    bool isItemPrunedByRebind(const nlohmann::json& item) const;
    bool isCompanionOptionalSkipped(const nlohmann::json& item) const;
    void recordGateSkippedOptionalItem(const nlohmann::json& item);
    void recordPresetItemOutcome(const nlohmann::json& outcome, bool allow_overwrite_adjusted = true);

    TaskDispatcher& dispatcher_;
    StepController& step_ctrl_;
    AssertionEvaluator& assertion_eval_;
    SampleAggregator& sample_agg_;
    SqliteStore& store_;
    WsPushServer& ws_server_;

    TimelineController timeline_;
    EventWatcher event_watcher_;
    DynamicPlanCoordinator dynamic_coord_;

    std::atomic<bool> running_{false};
    std::atomic<bool> cancel_flag_{false};
    std::atomic<bool> timeline_conflict_{false};
    std::atomic<int> current_snapshot_seq_{1};
    std::atomic<int64_t> run_start_epoch_ms_{0};
    std::atomic<int64_t> stage_start_epoch_ms_{0};
    std::thread worker_;

    mutable std::mutex run_ctx_mtx_;
    RunExecutionContext run_ctx_;
    struct TaskGroupRuntimeMeta {
        std::string group_id;
        std::string group_kind;
        std::vector<std::string> mandatory_children;
        std::vector<std::string> optional_children;
    };

    std::unordered_map<std::string, AssertionReferenceAnchor> step_anchors_;
    std::unordered_map<std::string, TaskGroupRuntimeMeta> task_groups_;
    std::unordered_map<std::string, std::string> child_to_parent_group_;
    std::vector<nlohmann::json> preset_item_outcomes_;
    std::string active_run_id_;
    std::string run_dispatch_mode_ = "predispatch";
    nlohmann::json active_spec_ = nlohmann::json::object();
    std::string active_stage_for_watcher_;

    mutable std::mutex state_mtx_;
    nlohmann::json active_state_ = nlohmann::json::object();

    mutable std::mutex predispatch_mtx_;
    std::condition_variable predispatch_cv_;
    std::unordered_map<std::string, ExpectedShardInfo> expected_shards_;
    std::unordered_map<std::string, nlohmann::json> predispatch_results_;

    mutable std::mutex event_mtx_;
    std::condition_variable event_cv_;
    std::unordered_map<std::string, EventReadyRecord> ready_events_;
    std::unordered_map<std::string, std::unordered_map<std::string, EventReadyRecord>> ready_events_by_node_;
    std::unordered_map<std::string, std::set<std::string>> expected_event_nodes_;
    std::unordered_map<std::string, std::set<std::string>> event_subscribers_;

    mutable std::mutex table_sub_mtx_;
    std::vector<ActiveTableSubState> active_table_subs_;
    std::atomic<bool> table_sub_monitor_stop_{false};
    std::thread table_sub_monitor_thread_;

    mutable std::mutex rebind_eval_mtx_;
    mutable std::mutex rebind_state_mtx_;
    nlohmann::json runtime_params_ = nlohmann::json::object();
    std::set<std::string> adjusted_rebind_params_;
    std::set<std::string> adjusted_executed_step_ids_;
    std::set<std::string> pruned_rebind_pairs_;
    std::set<std::string> pruned_rebind_steps_;
    std::set<std::string> pruned_rebind_items_;
    std::set<std::string> skipped_optional_items_;
    std::set<std::string> started_or_completed_steps_;
    nlohmann::json stage_items_spec_ = nlohmann::json::array();
    nlohmann::json stage_table_subs_specs_ = nlohmann::json::array();
    nlohmann::json stage_sampling_rules_ = nlohmann::json::array();
    std::vector<ActiveRebindRuleState> active_rebind_rules_;

    mutable std::mutex rebind_cv_mtx_;
    std::condition_variable rebind_monitor_cv_;
    std::atomic<bool> rebind_monitor_stop_{false};
    std::thread rebind_monitor_thread_;
};

}  // namespace thesis
