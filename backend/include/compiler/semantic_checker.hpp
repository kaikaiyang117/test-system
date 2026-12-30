#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"

namespace thesis {

class SemanticChecker {
public:
    // Perform pre-run static semantic validation on compiled TestCaseSpec:
    // 1. Unique step_id across all stages, parallel branches, and if/else blocks
    // 2. Configured node check against cluster_nodes.json & offline node warning
    // 3. Path permission check against online GlobalResourceTree:
    //    - Call / Fault targets must be Command or writable Attribute (reject read-only Attribute/DataTable)
    //    - Assert / Sample / WaitUntil / If targets must be Attribute or valid DataTable query
    // 4. Fault injection duration_ms safety bounds check [500, 300000] ms
    // Appends diagnostics {line, column, severity, message}; returns true if no "error" diagnostic was added.
    static bool validate(const nlohmann::json& spec,
                         const GlobalResourceTree* global_tree,
                         std::vector<nlohmann::json>& diagnostics,
                         bool require_online_nodes = false);
};

}  // namespace thesis
