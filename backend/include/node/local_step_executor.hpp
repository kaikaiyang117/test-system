#pragma once

#include <atomic>
#include <cstdint>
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
    void cancelActiveExecution(bool recover_faults = true, uint64_t cancel_revision = 0);

    uint64_t advanceMinAcceptedRevision(uint64_t rev);
    bool checkOrAdvanceRevision(uint64_t rev, uint64_t* out_min_rev = nullptr);
    uint64_t minAcceptedRevision() const {
        return min_accepted_revision_.load(std::memory_order_acquire);
    }

    static bool evaluateSimpleCondition(const ResourceTree& tree,
                                        const std::string& path,
                                        const std::string& op,
                                        const nlohmann::json& expected);

private:
    nlohmann::json executeSingleStep(const nlohmann::json& step,
                                     const std::string& run_id,
                                     const std::string& stage,
                                     uint64_t plan_revision = 0);
    bool isCancelledOrSuperseded(uint64_t plan_revision) const;

    std::string node_name_;
    ResourceTree& tree_;
    FaultRecoveryTimer& fault_timer_;
    RefreshHook refresh_hook_;
    std::atomic<bool> cancel_requested_{false};
    std::atomic<uint64_t> min_accepted_revision_{0};
};

}  // namespace thesis
