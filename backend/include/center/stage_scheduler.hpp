#pragma once

#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <nlohmann/json.hpp>
#include "center/assertion_evaluator.hpp"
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

private:
    struct RunExecutionContext {
        int total_steps = 0;
        int passed_steps = 0;
        int total_assertions = 0;
        int passed_assertions = 0;

        int setup_failures = 0;
        int exec_failed_assertions = 0;
        int exec_late_recovered_assertions = 0;
        bool exec_hard_step_failed = false;
        bool exec_node_offline = false;
        bool timeline_conflict = false;

        std::string failure_msg;
    };

    void executeRunThread(std::string run_id, nlohmann::json spec, std::string dsl_source);
    bool runStageItems(const std::string& run_id,
                       const std::string& stage_name,
                       const nlohmann::json& items,
                       const nlohmann::json& sampling_rules,
                       const nlohmann::json& event_watchers);

    bool executeItemsRecursive(const std::string& run_id,
                               const std::string& stage_name,
                               const nlohmann::json& items,
                               bool is_teardown);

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

    bool isStepNodeOffline(const std::string& node_name, const nlohmann::json& step_res) const;
    bool isAssertionNodeOffline(const nlohmann::json& assert_spec, const nlohmann::json& assert_res) const;
    void setFailureMessageIfEmpty(const std::string& msg, bool overwrite = false);

    void updateStepState(const std::string& step_id, const std::string& status, const std::string& detail = "");

    TaskDispatcher& dispatcher_;
    StepController& step_ctrl_;
    AssertionEvaluator& assertion_eval_;
    SampleAggregator& sample_agg_;
    SqliteStore& store_;
    WsPushServer& ws_server_;

    TimelineController timeline_;
    EventWatcher event_watcher_;

    std::atomic<bool> running_{false};
    std::atomic<bool> cancel_flag_{false};
    std::atomic<bool> timeline_conflict_{false};
    std::thread worker_;

    mutable std::mutex run_ctx_mtx_;
    RunExecutionContext run_ctx_;
    std::string active_stage_for_watcher_;

    mutable std::mutex state_mtx_;
    nlohmann::json active_state_ = nlohmann::json::object();
};

}  // namespace thesis
