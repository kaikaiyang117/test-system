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
};

}  // namespace thesis
