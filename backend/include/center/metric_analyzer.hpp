#pragma once

#include <string>
#include <nlohmann/json.hpp>
#include "center/sqlite_store.hpp"

namespace thesis {

class MetricAnalyzer {
public:
    // Scans metric_samples, step_logs, and assertion_results for `run_id`,
    // persists derived localization error curve into `metric_samples` and
    // quantitative summary indicators into `run_metrics`, and returns the
    // computed_metrics JSON array.
    static nlohmann::json analyzeAndPersist(const std::string& run_id,
                                            SqliteStore& store,
                                            const nlohmann::json& cluster_config = nlohmann::json::object());

    // Pure evaluation helper for `type == "escort_formation_error"` rules.
    // Evaluates 4 spatial formation error metrics (radial, tangential, Euclidean
    // position, bearing deviation) and simultaneous all-slot continuous hold
    // convergence across an aligned timeline from `truth_table_rows` and/or
    // `metric_samples`.
    static nlohmann::json evaluateEscortFormationRuleData(
        const nlohmann::json& rule,
        const nlohmann::json& truth_table_rows,
        const nlohmann::json& metric_samples = nlohmann::json::array());
};

}  // namespace thesis
