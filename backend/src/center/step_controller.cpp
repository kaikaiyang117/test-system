#include "center/step_controller.hpp"
#include "common/logger.hpp"

namespace thesis {

StepController::StepController(WsPushServer& ws_server) : ws_server_(ws_server) {}

void StepController::resetForNewRun(bool step_mode, const std::set<std::string>& breakpoints) {
    std::lock_guard<std::mutex> lk(mtx_);
    step_mode_ = step_mode;
    pause_requested_ = false;
    is_paused_ = false;
    step_tokens_ = 0;
    aborted_ = false;
    paused_run_id_.clear();
    paused_stage_.clear();
    paused_step_id_.clear();
    paused_step_name_.clear();
    breakpoints_ = breakpoints;
}

void StepController::setStepMode(bool enabled) {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        step_mode_ = enabled;
        if (!enabled && is_paused_) {
            is_paused_ = false;
            pause_requested_ = false;
        }
    }
    cv_.notify_all();
    ws_server_.broadcastEvent("debug_state", statusJson());
}

void StepController::setBreakpoints(const std::set<std::string>& breakpoints) {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        breakpoints_ = breakpoints;
    }
    ws_server_.broadcastEvent("debug_state", statusJson());
}

void StepController::requestPause() {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        pause_requested_ = true;
    }
    ws_server_.broadcastEvent("debug_state", statusJson());
}

void StepController::stepNext() {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        ++step_tokens_;
        pause_requested_ = false;
    }
    cv_.notify_all();
}

void StepController::resumeContinuous() {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        step_mode_ = false;
        pause_requested_ = false;
        is_paused_ = false;
        step_tokens_ = 0;
    }
    cv_.notify_all();
    ws_server_.broadcastEvent("debug_state", statusJson());
}

void StepController::abortWait() {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        aborted_ = true;
        is_paused_ = false;
    }
    cv_.notify_all();
}

bool StepController::gateBeforeStep(const std::string& run_id,
                                    const std::string& stage,
                                    const std::string& step_id,
                                    const std::string& step_name) {
    std::unique_lock<std::mutex> lk(mtx_);
    if (aborted_) return false;

    const bool hit_bp = (breakpoints_.count(step_id) > 0) || (breakpoints_.count("阶段:" + stage) > 0);
    if (!step_mode_ && !pause_requested_ && !hit_bp) {
        return true;
    }

    is_paused_ = true;
    pause_requested_ = false;
    paused_run_id_ = run_id;
    paused_stage_ = stage;
    paused_step_id_ = step_id;
    paused_step_name_ = step_name;

    LOG_INFO("StepController", "断点/单步已拦截步骤 [" + step_id + "] " + step_name + " (等待单步放行或继续)");

    nlohmann::json st = {
        {"step_mode", step_mode_},
        {"is_paused", true},
        {"run_id", run_id},
        {"stage", stage},
        {"step_id", step_id},
        {"step_name", step_name},
        {"breakpoints", breakpoints_}
    };
    lk.unlock();
    ws_server_.broadcastEvent("step_paused", st);
    ws_server_.broadcastEvent("debug_state", st);
    lk.lock();

    cv_.wait(lk, [this]() {
        return aborted_ || (!step_mode_ && !is_paused_) || step_tokens_ > 0;
    });

    if (aborted_) {
        is_paused_ = false;
        return false;
    }

    if (step_tokens_ > 0) {
        --step_tokens_;
        // Keep step_mode_ active so next step will also pause if in single-step mode
        if (!step_mode_) {
            // Was paused by breakpoint; stepNext lets this step pass and pauses at next step
            step_mode_ = true;
        }
    }
    is_paused_ = false;
    paused_step_id_.clear();
    paused_step_name_.clear();

    nlohmann::json resumed_st = {
        {"step_mode", step_mode_},
        {"is_paused", false},
        {"run_id", run_id},
        {"stage", stage},
        {"step_id", ""},
        {"step_name", ""},
        {"breakpoints", breakpoints_}
    };
    lk.unlock();
    ws_server_.broadcastEvent("debug_state", resumed_st);
    return true;
}

nlohmann::json StepController::statusJson() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return {
        {"step_mode", step_mode_},
        {"pause_requested", pause_requested_},
        {"is_paused", is_paused_},
        {"run_id", paused_run_id_},
        {"stage", paused_stage_},
        {"step_id", paused_step_id_},
        {"step_name", paused_step_name_},
        {"breakpoints", breakpoints_}
    };
}

}  // namespace thesis
