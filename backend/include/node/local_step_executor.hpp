#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"
#include "node/fault_recovery_timer.hpp"

namespace thesis {

class LocalStepExecutor {
public:
    using RefreshHook = std::function<void()>;

    LocalStepExecutor(const std::string& node_name,
                      ResourceTree& tree,
                      FaultRecoveryTimer& fault_timer);

    void setRefreshHook(RefreshHook fn) { refresh_hook_ = std::move(fn); }

    nlohmann::json executeStepsPayload(const nlohmann::json& payload);
    void cancelActiveExecution(bool recover_faults = true);

    static bool evaluateSimpleCondition(const ResourceTree& tree,
                                        const std::string& path,
                                        const std::string& op,
                                        const nlohmann::json& expected);

private:
    nlohmann::json executeSingleStep(const nlohmann::json& step, const std::string& run_id, const std::string& stage);

    std::string node_name_;
    ResourceTree& tree_;
    FaultRecoveryTimer& fault_timer_;
    RefreshHook refresh_hook_;
    std::atomic<bool> cancel_requested_{false};
};

}  // namespace thesis
