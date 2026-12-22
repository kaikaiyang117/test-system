#pragma once

#include <atomic>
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
    //   path, op ("=="|"!="|">"|">="|"<"|"<="|"contains"|"abs_diff_le"),
    //   expected (literal or {"ref_path": "...", "tolerance": 25.0}),
    //   within_ms (for mode == "within"),
    //   hold_ms   (for mode == "hold"),
    //   poll_ms   (default 300)
    nlohmann::json evaluate(const std::string& run_id,
                            const std::string& stage,
                            const nlohmann::json& assertion_spec,
                            const std::atomic<bool>& cancel_flag);

    static std::string extractOwnerNodeFromPath(const std::string& path);

private:
    bool checkOnce(const nlohmann::json& spec,
                   std::string& actual_str,
                   std::string& expected_str,
                   std::string& reason);

    GlobalResourceTree& global_tree_;
    TaskDispatcher& dispatcher_;
};

}  // namespace thesis
