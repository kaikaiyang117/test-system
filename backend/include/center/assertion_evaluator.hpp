#pragma once

#include <atomic>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"
#include "center/sqlite_store.hpp"
#include "center/task_dispatcher.hpp"

namespace thesis {

struct AssertionReferenceAnchor {
    bool has_explicit_after = false;
    std::string after_step_id;
    bool step_found = false;
    bool step_ok = false;
    std::string node_name;
    int64_t planned_trigger_epoch_ms = 0;
    int64_t exec_start_epoch_ms = 0;
    int64_t stimulus_effective_src_ms = 0;
    int64_t stimulus_effective_cal_ms = 0;
    int64_t stimulus_steady_ms = 0;
    std::string approx_mode;  // "driver_effect_ts" | "node_local_end_bounded" | "center_rpc_interval_bounded"
};

class AssertionEvaluator {
public:
    AssertionEvaluator(GlobalResourceTree& global_tree, TaskDispatcher& dispatcher);

    void setStore(SqliteStore* store) { store_ = store; }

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
                            const std::atomic<bool>& cancel_flag,
                            const AssertionReferenceAnchor* ref_anchor = nullptr);

    // Evaluate a single or compound cross-node condition immediately (used by StageScheduler if_branch & EventWatcher)
    bool evaluateConditionNow(const nlohmann::json& cond_spec,
                              std::string& detail_out,
                              bool refresh_snapshots = true);

    static void collectReferencedNodes(const nlohmann::json& spec_or_tree,
                                       std::set<std::string>& nodes_out);

    static void collectReferencedPaths(const nlohmann::json& spec_or_tree,
                                       std::set<std::string>& paths_out);

    static std::string extractOwnerNodeFromPath(const std::string& path);

    const GlobalResourceTree& globalTree() const { return global_tree_; }

private:
    struct SamplePollMeta {
        bool all_fresh = true;
        int64_t sample_src_epoch_ms = 0;
        int64_t min_cal_epoch_ms = 0;
        int64_t max_cal_epoch_ms = 0;
        int64_t max_cross_node_skew_ms = 0;
        std::unordered_map<std::string, int64_t> per_node_cal_ms;
        std::string stale_reason;
    };

    using PathValueReader = std::function<std::optional<nlohmann::json>(const std::string&)>;

    bool checkOnce(const nlohmann::json& spec,
                   std::string& actual_str,
                   std::string& expected_str,
                   std::string& reason,
                   bool refresh_snapshots = true,
                   SamplePollMeta* out_meta = nullptr);

    bool evalConditionNode(const nlohmann::json& cnode,
                           std::string& actual_str,
                           std::string& expected_str,
                           std::string& reason);

    static bool evalConditionNodeWithReader(const nlohmann::json& cnode,
                                            const PathValueReader& reader,
                                            std::string& actual_str,
                                            std::string& expected_str,
                                            std::string& reason);

    GlobalResourceTree& global_tree_;
    TaskDispatcher& dispatcher_;
    SqliteStore* store_ = nullptr;
};

}  // namespace thesis
