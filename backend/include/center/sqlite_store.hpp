#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "sqlite3.h"

namespace thesis {

class SqliteStore {
public:
    SqliteStore() = default;
    ~SqliteStore();

    SqliteStore(const SqliteStore&) = delete;
    SqliteStore& operator=(const SqliteStore&) = delete;

    bool open(const std::string& db_path);
    void close();

    void createRun(const std::string& run_id,
                   const std::string& case_name,
                   const std::string& script_source,
                   int64_t start_epoch_ms,
                   const std::string& dispatch_mode = "predispatch",
                   const std::string& profile_id = "");

    void updateRunTemporalMetadata(const std::string& run_id,
                                   const std::string& dispatch_mode,
                                   double max_clock_skew_ms,
                                   bool clock_drift_exceeded,
                                   bool sim_step_sync_ok,
                                   int final_snapshot_seq);

    void finishRun(const std::string& run_id,
                   const std::string& verdict,
                   const std::string& summary,
                   int64_t end_epoch_ms,
                   double duration_ms,
                   int total_steps,
                   int passed_steps,
                   int total_assertions,
                   int passed_assertions,
                   const std::string& verdict_category = "SUT_VERDICT",
                   const std::string& verdict_code = "PASS_ON_TIME");

    void insertStepLog(const nlohmann::json& step_log);
    void insertAssertionResult(const nlohmann::json& assertion_res);
    void updateAssertionOutcome(const std::string& run_id,
                                const std::string& assertion_id,
                                const std::string& outcome,
                                bool passed);
    void insertSampleBatch(const std::vector<nlohmann::json>& samples);
    void replaceRunMetrics(const std::string& run_id, const std::vector<nlohmann::json>& metrics);
    nlohmann::json queryRunMetrics(const std::string& run_id);

    void insertTableWindowRows(const std::vector<nlohmann::json>& rows);
    nlohmann::json queryTableWindowRows(const std::string& run_id,
                                        const std::string& sub_id = "",
                                        int snapshot_seq = 0,
                                        const std::string& node_name = "",
                                        const std::string& table_path = "",
                                        int limit = 5000);

    void replaceTestItemOutcomes(const std::string& run_id, const std::vector<nlohmann::json>& outcomes);
    void insertTestItemOutcome(const nlohmann::json& outcome);
    nlohmann::json queryTestItemOutcomes(const std::string& run_id);

    nlohmann::json listRuns(int limit = 50, const std::string& profile_id = "");
    nlohmann::json getRunDetail(const std::string& run_id);
    nlohmann::json queryRunSamples(const std::string& run_id,
                                   const std::string& node_name = "",
                                   const std::string& metric_path = "",
                                   int limit = 5000);

    nlohmann::json queryRunSamplesInWindow(const std::string& run_id,
                                           const std::vector<std::string>& metric_paths,
                                           int64_t min_ts_ms,
                                           int64_t max_ts_ms);

    nlohmann::json queryTableWindowRowsInWindow(const std::string& run_id,
                                                const std::vector<std::string>& table_paths,
                                                int64_t min_ts_ms,
                                                int64_t max_ts_ms);

private:
    bool execSqlLocked(const std::string& sql);
    void ensureColumnExistsLocked(const std::string& table_name,
                                  const std::string& column_name,
                                  const std::string& column_def);

    sqlite3* db_ = nullptr;
    mutable std::mutex mtx_;
};

}  // namespace thesis
