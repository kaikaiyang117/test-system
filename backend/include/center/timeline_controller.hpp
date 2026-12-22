#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <nlohmann/json.hpp>

namespace thesis {

enum class TimelineStatus {
    OK,
    CANCELLED,
    MISSING_DEPENDENCY,
    EXCEEDED_UPPER
};

struct TimelineCheckResult {
    TimelineStatus status = TimelineStatus::OK;
    int64_t anchor_elapsed_ms = 0;
    int64_t waited_ms = 0;
    int64_t at_least_ms = 0;
    int64_t at_most_ms = 0;
    std::string after_step_id;
    std::string message;
};

class TimelineController {
public:
    TimelineController();

    void resetForNewRun();
    void beginStage(const std::string& stage_name);
    void recordStepCompleted(const std::string& step_id, int64_t end_steady_ms = -1);

    std::optional<int64_t> getStepEndSteadyMs(const std::string& step_id) const;
    int64_t stageStartSteadyMs() const;

    // Evaluates optional item["time_window"] = {"at_least_ms", "at_most_ms", "after_step_id"}.
    // Waits interruptibly if current relative elapsed < at_least_ms, and validates <= at_most_ms.
    TimelineCheckResult awaitAndValidateWindow(const nlohmann::json& item,
                                               const std::atomic<bool>& cancel_flag) const;

private:
    mutable std::mutex mtx_;
    std::string current_stage_;
    int64_t stage_start_steady_ms_ = 0;
    std::unordered_map<std::string, int64_t> step_end_steady_ms_;
};

}  // namespace thesis
