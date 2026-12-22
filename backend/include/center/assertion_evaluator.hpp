#pragma once

#include <atomic>
#include <set>
#include <string>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"
#include "center/task_dispatcher.hpp"

namespace thesis {

class AssertionEvaluator {
public:
    AssertionEvaluator(GlobalResourceTree& global_tree, TaskDispatcher& dispatcher);

    // assertion_spec fields:
    //   assertion_id, name, mode ("immediate" | "within" | "hold"),
    //   condition_tree (optional recursive && / || / compare tree),
    //   path, op ("=="|"!="|">"|">="|"<"|"<="|"contains"|"abs_diff_le"),
    //   expected (literal or {"ref_path": "...", "tolerance": 25.0}),
    //   within_ms (for mode == "within"),
    //   hold_ms   (for mode == "hold"),
    //   extended_observe_ms (optional Stage 3 late recovery window),
    //   poll_ms   (default 300)
    nlohmann::json evaluate(const std::string& run_id,
                            const std::string& stage,
                            const nlohmann::json& assertion_spec,
                            const std::atomic<bool>& cancel_flag);

    // Evaluate a single or compound cross-node condition immediately (used by StageScheduler if_branch & EventWatcher)
    bool evaluateConditionNow(const nlohmann::json& cond_spec,
                              std::string& detail_out,
                              bool refresh_snapshots = true);

    static void collectReferencedNodes(const nlohmann::json& spec_or_tree,
                                       std::set<std::string>& nodes_out);

    static std::string extractOwnerNodeFromPath(const std::string& path);

    const GlobalResourceTree& globalTree() const { return global_tree_; }

private:
    bool checkOnce(const nlohmann::json& spec,
                   std::string& actual_str,
                   std::string& expected_str,
                   std::string& reason,
                   bool refresh_snapshots = true);

    bool evalConditionNode(const nlohmann::json& cnode,
                           std::string& actual_str,
                           std::string& expected_str,
                           std::string& reason);

    GlobalResourceTree& global_tree_;
    TaskDispatcher& dispatcher_;
};

}  // namespace thesis
