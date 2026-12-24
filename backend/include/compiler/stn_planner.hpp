#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"

namespace thesis {

struct StnSolveResult {
    bool feasible = true;
    std::vector<nlohmann::json> diagnostics;
    nlohmann::json plan_json = nlohmann::json::object();
    double solve_time_ms = 0.0;
};

class StnPlanner {
public:
    // Pre-test static STN constraint graph construction, Bellman-Ford negative cycle detection
    // with simple conflict cycle traceback, if/else candidate branch local precheck, earliest
    // compatible schedule t_plan = -d_{i,0}, feasible intervals [t_min, t_max], and same-host
    // overlapping subtree read/write lock scan.
    static StnSolveResult solveSpec(const nlohmann::json& spec,
                                    const GlobalResourceTree* global_tree = nullptr);

    // Online / incremental STN solver on an explicit active vertex & difference-constraint subgraph
    // anchored to observed event timestamps, with optional automatic pruning of optional reversible
    // perturbation pairs (same pair_id) when a negative-weight directed cycle is detected.
    static StnSolveResult solveSubgraph(const nlohmann::json& subgraph_req);
};

}  // namespace thesis
