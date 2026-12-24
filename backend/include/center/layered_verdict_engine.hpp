#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"
#include "center/sqlite_store.hpp"

namespace thesis {

// 6 canonical execution statuses for test sub-items (Report Section 7.3)
constexpr const char* EXEC_STATUS_AS_PLANNED          = "EXECUTED_AS_PLANNED";
constexpr const char* EXEC_STATUS_AFTER_ADJUST        = "EXECUTED_AFTER_ADJUST";
constexpr const char* EXEC_STATUS_WINDOW_INSUFFICIENT = "CANCELLED_WINDOW_INSUFFICIENT";
constexpr const char* EXEC_STATUS_PRECOND_UNMET       = "CANCELLED_PRECOND_UNMET";
constexpr const char* EXEC_STATUS_UNKNOWN             = "EXECUTION_UNKNOWN";
constexpr const char* EXEC_STATUS_STIMULUS_FAILED     = "STIMULUS_FAILED";

// Canonical 3-layer timing & validity outcome codes
constexpr const char* OUTCOME_PASS_ON_TIME            = "PASS_ON_TIME";
constexpr const char* OUTCOME_FAIL_TIMEOUT_LATE       = "FAIL_TIMEOUT_LATE";
constexpr const char* OUTCOME_FAIL_FUNCTIONAL         = "FAIL_FUNCTIONAL";
constexpr const char* OUTCOME_INCONCLUSIVE_TIMING     = "INCONCLUSIVE_TIMING";
constexpr const char* OUTCOME_STIMULUS_NOT_EFFECTIVE  = "STIMULUS_NOT_EFFECTIVE";
constexpr const char* OUTCOME_INSUFFICIENT_OBS        = "INSUFFICIENT_OBSERVATION";
constexpr const char* OUTCOME_ITEM_NOT_EXECUTED       = "ITEM_NOT_EXECUTED";

class LayeredVerdictEngine {
public:
    // Evaluates a single structured test sub-item specification / controlled ground-truth sample
    // using the 3-layer progressive dual-end lag & clock-residual interval model:
    //   dt_min = max(0, s - eps_in - eps_out - delta_out)
    //   dt_max = s + eps_in + eps_out + delta_in
    // where s = t_out_src_ms - t_in_src_ms.
    //
    // Supported input sample JSON fields:
    //   run_id, item_id, item_name, optional_flag (bool),
    //   exec_status (default "EXECUTED_AS_PLANNED"),
    //   stimulus_effective (bool, default true),
    //   sim_step_sync_ok (bool, default true),
    //   observation_timestamps_ms (optional array<int64_t> for stream dropout check),
    //   obs_window_start_ms, obs_window_end_ms, max_allowed_gap_ms (default 0 = disabled),
    //   functional_pass_within_deadline (optional bool),
    //   functional_recovered_in_ext (optional bool),
    //   functional_pass (bool, true if target condition + hold_ms achieved in deadline or ext),
    //   hold_required_ms (double, default 0), hold_achieved_ms (double, default 0),
    //   t_in_src_ms (int64_t), t_out_src_ms (int64_t),
    //   eps_in_ms (double), eps_out_ms (double),
    //   delta_in_ms (double), delta_out_ms (double),
    //   biz_deadline_ms (double), extended_observe_ms (double, default 0),
    //   clock_drift_exceeded (bool, default false),
    //   t_in_center_ms (optional int64_t), t_out_center_ms (optional int64_t)
    static nlohmann::json evaluateItemSample(const nlohmann::json& sample);

    // Baseline comparator: evaluates the same sample using naive Center-side single-point
    // send/receive timestamps (dt_center = t_out_center_ms - t_in_center_ms <= biz_deadline_ms)
    // without Layer-1 stimulus/dropout validation or dual-end [dt_min, dt_max] interval bounds.
    static nlohmann::json evaluateSinglePointBaseline(const nlohmann::json& sample);

    // Batch evaluation helper returning both 3D interval verdicts and single-point baseline
    // verdicts for an array of samples.
    static nlohmann::json evaluateBatchComparison(const nlohmann::json& samples_array);

    // Returns true when step_res failed (!ok) due to a node-local gatekeeper interception flag:
    // expired, lock_conflict, lease_frozen, frozen_by_lease, precondition_failed, or dep_failed
    // (checked at top-level, step_res["output"], and step_res["data"]).
    static bool isNodeGatekeeperRejected(const nlohmann::json& step_res);

    // End-of-run synthesis for an executed test run: combines pre-recorded cancelled/unknown
    // item outcomes, step_logs, assertion_results, table_window_rows, metric_samples, and
    // GlobalResourceTree node clock/lag bounds into `test_item_outcomes` rows, persists them
    // via `store.replaceTestItemOutcomes(run_id, outcomes)`, and returns run-level summary:
    //   { "outcomes": [...], "overall_verdict": ..., "verdict_category": ..., "verdict_code": ..., "summary": ... }
    static nlohmann::json finalizeRunOutcomes(const std::string& run_id,
                                              const nlohmann::json& spec,
                                              const std::vector<nlohmann::json>& preset_item_outcomes,
                                              bool clock_drift_exceeded,
                                              bool sim_step_sync_ok,
                                              SqliteStore& store,
                                              const GlobalResourceTree& global_tree);
};

}  // namespace thesis
