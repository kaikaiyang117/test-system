#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/assertion_evaluator.hpp"
#include "center/global_resource_tree.hpp"
#include "center/sqlite_store.hpp"
#include "center/task_dispatcher.hpp"
#include "center/ws_push_server.hpp"
#include "compiler/stn_planner.hpp"

namespace thesis {

class DynamicPlanCoordinator {
public:
    DynamicPlanCoordinator(TaskDispatcher& dispatcher,
                           AssertionEvaluator& assertion_eval,
                           GlobalResourceTree& global_tree,
                           SqliteStore& store,
                           WsPushServer& ws_server);

    void resetForRun(const std::string& run_id,
                     int64_t ref_epoch_ms,
                     uint64_t initial_plan_revision,
                     const nlohmann::json& initial_params = nlohmann::json::object());

    static nlohmann::json normalizeParametersMap(const nlohmann::json& raw_params);

    int currentSnapshotSeq() const { return snapshot_seq_.load(std::memory_order_acquire); }
    uint64_t currentPlanRevision() const { return plan_revision_.load(std::memory_order_acquire); }
    nlohmann::json currentParameters() const;
    std::vector<nlohmann::json> collectedDynamicItemOutcomes() const;
    std::vector<nlohmann::json> revisionHistory() const;

    // Evaluates layered live re-read readiness checks on a takeover candidate node
    // (forces immediate node snapshot refresh, checks each condition_tree / attribute /
    // DataTable row timestamp advancement).
    nlohmann::json verifyTakeoverReadiness(const std::string& takeover_node,
                                           const nlohmann::json& readiness_checks,
                                           int timeout_ms = 3000);

    // Executes an online dynamic role takeover / branch switch & active-subgraph STN
    // recomputation transaction:
    //   1. Safe guard-window cancellation of untriggered old-node shards (`MSG_CANCEL_SHARD`),
    //      enforcing the 3 side-effect safety rules:
    //        - outside guard_window_ms -> online cancel;
    //        - offline/unknown terminal state + side_effect=="non_idempotent" -> EXECUTION_UNKNOWN & zero retransmit;
    //        - already-active reversible network perturbation stays locked to original host's steady_clock timer.
    //   2. Layered readiness verification on `takeover_node` (or uses explicit measured readiness time `N_rel_ms`).
    //   3. Increments `snapshot_seq` (sealing old node's `snapshot_seq=1` table_window_rows untouched)
    //      and bumps `plan_revision`, rebinding `target_param` -> `takeover_node`.
    //   4. Anchors observed event times (`F`, `N`, etc.) and solves active constraint subgraph via
    //      `StnPlanner::solveSubgraph` (supporting cross-stage postponement, stage/total budget check,
    //      and automatic pairwise pruning of optional reversible perturbation pairs -> `CANCELLED_WINDOW_INSUFFICIENT`).
    //   5. Optionally dispatches new `MSG_TABLE_WINDOW_CTRL` (`snapshot_seq = k`) and incremental
    //      `MSG_LOAD_SHARD` to `takeover_node` when `execute_dispatch == true`, records dynamic
    //      `test_item_outcomes`, and broadcasts WebSocket `"plan_revision_updated"`.
    nlohmann::json applyDynamicTakeover(const nlohmann::json& request);

private:
    TaskDispatcher& dispatcher_;
    AssertionEvaluator& assertion_eval_;
    GlobalResourceTree& global_tree_;
    SqliteStore& store_;
    WsPushServer& ws_server_;

    mutable std::mutex mtx_;
    std::string run_id_;
    int64_t ref_epoch_ms_ = 0;
    std::atomic<int> snapshot_seq_{1};
    std::atomic<uint64_t> plan_revision_{1};
    nlohmann::json params_ = nlohmann::json::object();
    std::vector<nlohmann::json> dynamic_item_outcomes_;
    std::vector<nlohmann::json> revision_history_;
    std::unordered_set<std::string> unknown_non_idempotent_items_;
};

}  // namespace thesis
