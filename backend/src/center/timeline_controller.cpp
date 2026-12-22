#include "center/timeline_controller.hpp"
#include <algorithm>
#include <chrono>
#include <thread>
#include "common/time_utils.hpp"

namespace thesis {

TimelineController::TimelineController()
    : stage_start_steady_ms_(nowSteadyMs()) {}

void TimelineController::resetForNewRun() {
    std::lock_guard<std::mutex> lk(mtx_);
    current_stage_.clear();
    stage_start_steady_ms_ = nowSteadyMs();
    step_end_steady_ms_.clear();
}

void TimelineController::beginStage(const std::string& stage_name) {
    std::lock_guard<std::mutex> lk(mtx_);
    current_stage_ = stage_name;
    stage_start_steady_ms_ = nowSteadyMs();
}

void TimelineController::recordStepCompleted(const std::string& step_id, int64_t end_steady_ms) {
    if (step_id.empty()) return;
    const int64_t ts = (end_steady_ms >= 0) ? end_steady_ms : nowSteadyMs();
    std::lock_guard<std::mutex> lk(mtx_);
    step_end_steady_ms_[step_id] = ts;
}

std::optional<int64_t> TimelineController::getStepEndSteadyMs(const std::string& step_id) const {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = step_end_steady_ms_.find(step_id);
    if (it == step_end_steady_ms_.end()) return std::nullopt;
    return it->second;
}

int64_t TimelineController::stageStartSteadyMs() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return stage_start_steady_ms_;
}

TimelineCheckResult TimelineController::awaitAndValidateWindow(
    const nlohmann::json& item,
    const std::atomic<bool>& cancel_flag) const {
    TimelineCheckResult res;
    if (!item.is_object() || !item.contains("time_window") || !item["time_window"].is_object()) {
        res.status = TimelineStatus::OK;
        return res;
    }

    const auto& tw = item["time_window"];
    const int64_t lo = tw.value("at_least_ms", int64_t{0});
    const int64_t hi = tw.value("at_most_ms", int64_t{0});
    const std::string ref_id = tw.value("after_step_id", std::string{});

    res.at_least_ms = lo;
    res.at_most_ms = hi;
    res.after_step_id = ref_id;

    int64_t anchor_ms = 0;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (ref_id.empty()) {
            anchor_ms = stage_start_steady_ms_;
        } else {
            auto it = step_end_steady_ms_.find(ref_id);
            if (it == step_end_steady_ms_.end()) {
                res.status = TimelineStatus::MISSING_DEPENDENCY;
                res.message = "时序约束违约: 前置依赖步骤 [" + ref_id +
                              "] 尚未完成或未记录，无法满足时间窗口 [" +
                              std::to_string(lo) + "ms, " + std::to_string(hi) + "ms]";
                return res;
            }
            anchor_ms = it->second;
        }
    }

    const std::string anchor_desc = ref_id.empty()
        ? std::string("当前阶段起点")
        : ("前置步骤 [" + ref_id + "] 完成时刻");

    int64_t now_ms = nowSteadyMs();
    int64_t elapsed = std::max<int64_t>(0, now_ms - anchor_ms);

    if (elapsed < lo) {
        const int64_t target_ms = anchor_ms + lo;
        const int64_t wait_start = now_ms;
        while (!cancel_flag.load()) {
            const int64_t cur = nowSteadyMs();
            if (cur >= target_ms) break;
            const int64_t rem = target_ms - cur;
            const int64_t slice = (rem > 15) ? 15 : std::max<int64_t>(1, rem);
            std::this_thread::sleep_for(std::chrono::milliseconds(slice));
        }
        now_ms = nowSteadyMs();
        res.waited_ms = std::max<int64_t>(0, now_ms - wait_start);
        elapsed = std::max<int64_t>(0, now_ms - anchor_ms);

        if (cancel_flag.load()) {
            res.status = TimelineStatus::CANCELLED;
            res.anchor_elapsed_ms = elapsed;
            res.message = "等待时间窗口期间测试任务被取消";
            return res;
        }
    }

    res.anchor_elapsed_ms = elapsed;
    if (elapsed > hi) {
        res.status = TimelineStatus::EXCEEDED_UPPER;
        res.message = "时序约束违约: 相对" + anchor_desc + "已耗时 " +
                      std::to_string(elapsed) + "ms，超出允许时间窗口 [" +
                      std::to_string(lo) + "ms, " + std::to_string(hi) + "ms] 上界";
        return res;
    }

    res.status = TimelineStatus::OK;
    res.message = "满足时间窗口约束: 相对" + anchor_desc + "耗时 " +
                  std::to_string(elapsed) + "ms ∈ [" +
                  std::to_string(lo) + "ms, " + std::to_string(hi) + "ms]";
    return res;
}

}  // namespace thesis
