#pragma once

#include <condition_variable>
#include <mutex>
#include <set>
#include <string>
#include <nlohmann/json.hpp>
#include "center/ws_push_server.hpp"

namespace thesis {

class StepController {
public:
    explicit StepController(WsPushServer& ws_server);

    void resetForNewRun(bool step_mode, const std::set<std::string>& breakpoints);
    void setStepMode(bool enabled);
    void setBreakpoints(const std::set<std::string>& breakpoints);
    void requestPause();
    void stepNext();
    void resumeContinuous();
    void abortWait();

    // Returns false if aborted/cancelled while waiting at breakpoint
    bool gateBeforeStep(const std::string& run_id,
                        const std::string& stage,
                        const std::string& step_id,
                        const std::string& step_name);

    nlohmann::json statusJson() const;

private:
    WsPushServer& ws_server_;
    mutable std::mutex mtx_;
    std::condition_variable cv_;

    bool step_mode_ = false;
    bool pause_requested_ = false;
    bool is_paused_ = false;
    int step_tokens_ = 0;
    bool aborted_ = false;

    std::string paused_run_id_;
    std::string paused_stage_;
    std::string paused_step_id_;
    std::string paused_step_name_;
    std::set<std::string> breakpoints_;
};

}  // namespace thesis
