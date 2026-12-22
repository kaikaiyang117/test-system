#pragma once

#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <nlohmann/json.hpp>
#include "center/assertion_evaluator.hpp"
#include "center/sample_aggregator.hpp"
#include "center/sqlite_store.hpp"
#include "center/step_controller.hpp"
#include "center/task_dispatcher.hpp"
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
    void executeRunThread(std::string run_id, nlohmann::json spec, std::string dsl_source);
    bool runStageItems(const std::string& run_id,
                       const std::string& stage_name,
                       const nlohmann::json& items,
                       const nlohmann::json& sampling_rules,
                       int& total_steps,
                       int& passed_steps,
                       int& total_assertions,
                       int& passed_assertions,
                       std::string& first_failure_msg);

    bool executeItemsRecursive(const std::string& run_id,
                               const std::string& stage_name,
                               const nlohmann::json& items,
                               bool is_teardown,
                               int& total_steps,
                               int& passed_steps,
                               int& total_assertions,
                               int& passed_assertions,
                               std::string& first_failure_msg);

    void updateStepState(const std::string& step_id, const std::string& status, const std::string& detail = "");

    TaskDispatcher& dispatcher_;
    StepController& step_ctrl_;
    AssertionEvaluator& assertion_eval_;
    SampleAggregator& sample_agg_;
    SqliteStore& store_;
    WsPushServer& ws_server_;

    std::atomic<bool> running_{false};
    std::atomic<bool> cancel_flag_{false};
    std::thread worker_;

    mutable std::mutex state_mtx_;
    nlohmann::json active_state_ = nlohmann::json::object();
};

}  // namespace thesis
