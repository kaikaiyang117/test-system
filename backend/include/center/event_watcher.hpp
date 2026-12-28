#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/assertion_evaluator.hpp"
#include "center/sqlite_store.hpp"
#include "center/task_dispatcher.hpp"
#include "center/ws_push_server.hpp"

namespace thesis {

class EventWatcher {
public:
    using StepStateCallback = std::function<void(const std::string& step_id,
                                                 const std::string& status,
                                                 const std::string& detail)>;
    using StepResultCallback = std::function<void(const nlohmann::json& step_spec,
                                                  const nlohmann::json& step_res)>;
    using AssertionResultCallback = std::function<void(const nlohmann::json& assert_spec,
                                                       const nlohmann::json& assert_res)>;
    using TriggerRecordedCallback = std::function<void(const std::string& watcher_id,
                                                       int64_t steady_ms)>;
    using CustomItemCallback = std::function<bool(const std::string& run_id,
                                                  const std::string& stage_name,
                                                  const nlohmann::json& item)>;

    EventWatcher(TaskDispatcher& dispatcher,
                 AssertionEvaluator& assertion_eval,
                 SqliteStore& store,
                 WsPushServer& ws_server,
                 int64_t poll_interval_ms = 200);
    ~EventWatcher();

    EventWatcher(const EventWatcher&) = delete;
    EventWatcher& operator=(const EventWatcher&) = delete;

    void setStepStateCallback(StepStateCallback cb) { on_step_state_ = std::move(cb); }
    void setStepResultCallback(StepResultCallback cb) { on_step_result_ = std::move(cb); }
    void setAssertionResultCallback(AssertionResultCallback cb) { on_assertion_result_ = std::move(cb); }
    void setTriggerRecordedCallback(TriggerRecordedCallback cb) { on_trigger_recorded_ = std::move(cb); }
    void setCustomItemCallback(CustomItemCallback cb) { on_custom_item_ = std::move(cb); }

    void startStageWatchers(const std::string& run_id,
                            const std::string& stage_name,
                            const nlohmann::json& all_watchers,
                            const std::atomic<bool>& cancel_flag);

    // Stops polling new events, gracefully waits for already-triggered in-flight actions, and unregisters watchers.
    void stopStageWatchers();

private:
    struct WatcherEntry {
        std::string watcher_id;
        std::string stage;
        std::string condition_text;
        std::string owner_node;
        std::string primary_path;
        int64_t delay_ms = 0;
        int max_triggers = 1;
        nlohmann::json spec;
        nlohmann::json actions = nlohmann::json::array();

        int trigger_count = 0;
        bool armed = true;
        std::atomic<bool> in_flight{false};
    };

    void pollLoop(std::string run_id,
                  std::string stage_name,
                  const std::atomic<bool>* cancel_flag);

    void executeTriggeredWatcher(std::shared_ptr<WatcherEntry> entry,
                                 std::string run_id,
                                 std::string stage_name,
                                 std::string cond_detail,
                                 int trigger_index,
                                 int64_t detect_epoch_ms,
                                 int64_t detect_steady_us,
                                 const std::atomic<bool>* cancel_flag);

    void executeActionItems(const std::string& run_id,
                            const std::string& stage_name,
                            const nlohmann::json& actions,
                            const std::atomic<bool>& cancel_flag);

    TaskDispatcher& dispatcher_;
    AssertionEvaluator& assertion_eval_;
    SqliteStore& store_;
    WsPushServer& ws_server_;
    int64_t poll_interval_ms_ = 200;

    StepStateCallback on_step_state_;
    StepResultCallback on_step_result_;
    AssertionResultCallback on_assertion_result_;
    TriggerRecordedCallback on_trigger_recorded_;
    CustomItemCallback on_custom_item_;

    std::atomic<bool> polling_active_{false};
    std::mutex mtx_;
    std::condition_variable cv_;
    std::thread poll_thread_;
    std::vector<std::shared_ptr<WatcherEntry>> watchers_;
    std::vector<std::thread> action_threads_;
};

}  // namespace thesis
