#include "center/sqlite_store.hpp"
#include "common/logger.hpp"

namespace thesis {

SqliteStore::~SqliteStore() {
    close();
}

bool SqliteStore::execSqlLocked(const std::string& sql) {
    if (!db_) return false;
    char* err_msg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err_msg);
    if (rc != SQLITE_OK) {
        std::string err = err_msg ? err_msg : "sqlite error";
        if (err_msg) sqlite3_free(err_msg);
        LOG_ERROR("SqliteStore", "SQL 执行失败: " + err);
        return false;
    }
    return true;
}

void SqliteStore::ensureColumnExistsLocked(const std::string& table_name,
                                           const std::string& column_name,
                                           const std::string& column_def) {
    if (!db_) return;
    std::string pragma_sql = "PRAGMA table_info(" + table_name + ");";
    sqlite3_stmt* stmt = nullptr;
    bool found = false;
    if (sqlite3_prepare_v2(db_, pragma_sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const unsigned char* p = sqlite3_column_text(stmt, 1);
            if (p && column_name == reinterpret_cast<const char*>(p)) {
                found = true;
                break;
            }
        }
        sqlite3_finalize(stmt);
    }
    if (!found) {
        execSqlLocked("ALTER TABLE " + table_name + " ADD COLUMN " + column_name + " " + column_def + ";");
    }
}

bool SqliteStore::open(const std::string& db_path) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (db_) return true;
    int rc = sqlite3_open(db_path.c_str(), &db_);
    if (rc != SQLITE_OK) {
        LOG_ERROR("SqliteStore", "无法打开 SQLite 数据库: " + db_path);
        db_ = nullptr;
        return false;
    }

    execSqlLocked("PRAGMA journal_mode=WAL;");
    execSqlLocked("PRAGMA synchronous=NORMAL;");

    const char* schema_sql = R"SQL(
        CREATE TABLE IF NOT EXISTS test_runs (
            run_id TEXT PRIMARY KEY,
            case_name TEXT NOT NULL,
            script_source TEXT NOT NULL,
            verdict TEXT NOT NULL,
            verdict_category TEXT DEFAULT 'SUT_VERDICT',
            verdict_code TEXT DEFAULT 'PASS_ON_TIME',
            summary TEXT NOT NULL,
            start_epoch_ms INTEGER NOT NULL,
            end_epoch_ms INTEGER DEFAULT 0,
            duration_ms REAL DEFAULT 0.0,
            total_steps INTEGER DEFAULT 0,
            passed_steps INTEGER DEFAULT 0,
            total_assertions INTEGER DEFAULT 0,
            passed_assertions INTEGER DEFAULT 0,
            profile_id TEXT DEFAULT ''
        );

        CREATE TABLE IF NOT EXISTS step_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            run_id TEXT NOT NULL,
            stage TEXT NOT NULL,
            step_id TEXT NOT NULL,
            step_name TEXT NOT NULL,
            node_name TEXT NOT NULL,
            action_type TEXT NOT NULL,
            target_path TEXT NOT NULL,
            ok INTEGER NOT NULL,
            message TEXT NOT NULL,
            start_epoch_ms INTEGER NOT NULL,
            end_epoch_ms INTEGER NOT NULL,
            duration_ms REAL NOT NULL,
            output_json TEXT NOT NULL
        );
        CREATE INDEX IF NOT EXISTS idx_step_logs_run ON step_logs(run_id);

        CREATE TABLE IF NOT EXISTS assertion_results (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            run_id TEXT NOT NULL,
            stage TEXT NOT NULL,
            assertion_id TEXT NOT NULL,
            name TEXT NOT NULL,
            mode TEXT NOT NULL,
            expression TEXT NOT NULL,
            passed INTEGER NOT NULL,
            late_recovered INTEGER DEFAULT 0,
            outcome TEXT DEFAULT '',
            actual_value TEXT NOT NULL,
            expected_value TEXT NOT NULL,
            elapsed_ms REAL NOT NULL,
            detail TEXT NOT NULL,
            timestamp_ms INTEGER NOT NULL
        );
        CREATE INDEX IF NOT EXISTS idx_assertions_run ON assertion_results(run_id);

        CREATE TABLE IF NOT EXISTS metric_samples (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            run_id TEXT NOT NULL,
            stage TEXT NOT NULL,
            node_name TEXT NOT NULL,
            metric_path TEXT NOT NULL,
            timestamp_ms INTEGER NOT NULL,
            elapsed_run_ms INTEGER NOT NULL,
            value_text TEXT NOT NULL,
            numeric_value REAL
        );
        CREATE INDEX IF NOT EXISTS idx_samples_run ON metric_samples(run_id, node_name, metric_path);

        CREATE TABLE IF NOT EXISTS run_metrics (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            run_id TEXT NOT NULL,
            metric_name TEXT NOT NULL,
            metric_value REAL NOT NULL,
            unit TEXT NOT NULL,
            detail TEXT NOT NULL
        );
        CREATE INDEX IF NOT EXISTS idx_run_metrics_run ON run_metrics(run_id);

        CREATE TABLE IF NOT EXISTS table_window_rows (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            run_id TEXT NOT NULL,
            snapshot_seq INTEGER DEFAULT 1,
            sub_id TEXT NOT NULL,
            node_name TEXT NOT NULL,
            table_path TEXT NOT NULL,
            row_cursor INTEGER NOT NULL,
            source_timestamp_ms INTEGER NOT NULL,
            collect_timestamp_ms INTEGER NOT NULL,
            center_recv_ms INTEGER NOT NULL,
            row_json TEXT NOT NULL
        );
        CREATE INDEX IF NOT EXISTS idx_table_window_rows_run ON table_window_rows(run_id, snapshot_seq, sub_id);

        CREATE TABLE IF NOT EXISTS test_item_outcomes (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            run_id TEXT NOT NULL,
            item_id TEXT NOT NULL,
            item_name TEXT NOT NULL,
            optional_flag INTEGER DEFAULT 0,
            exec_status TEXT NOT NULL,
            stimulus_valid INTEGER DEFAULT 1,
            functional_pass INTEGER DEFAULT 0,
            timing_outcome TEXT DEFAULT '',
            t_in_src_ms INTEGER DEFAULT 0,
            t_out_src_ms INTEGER DEFAULT 0,
            dt_observed_ms REAL DEFAULT 0.0,
            dt_min_ms REAL DEFAULT 0.0,
            dt_max_ms REAL DEFAULT 0.0,
            biz_deadline_ms REAL DEFAULT 0.0,
            late_recovered INTEGER DEFAULT 0,
            detail TEXT NOT NULL
        );
        CREATE INDEX IF NOT EXISTS idx_test_item_outcomes_run ON test_item_outcomes(run_id);
    )SQL";

    if (!execSqlLocked(schema_sql)) return false;

    // Idempotent schema migration for existing SQLite databases
    ensureColumnExistsLocked("test_runs", "verdict_category", "TEXT DEFAULT 'SUT_VERDICT'");
    ensureColumnExistsLocked("test_runs", "verdict_code", "TEXT DEFAULT 'PASS_ON_TIME'");
    ensureColumnExistsLocked("test_runs", "dispatch_mode", "TEXT DEFAULT 'predispatch'");
    ensureColumnExistsLocked("test_runs", "max_clock_skew_ms", "REAL DEFAULT 0");
    ensureColumnExistsLocked("test_runs", "clock_drift_exceeded", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("test_runs", "sim_step_sync_ok", "INTEGER DEFAULT 1");
    ensureColumnExistsLocked("test_runs", "final_snapshot_seq", "INTEGER DEFAULT 1");
    ensureColumnExistsLocked("test_runs", "profile_id", "TEXT DEFAULT ''");
    ensureColumnExistsLocked("assertion_results", "late_recovered", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "outcome", "TEXT DEFAULT ''");
    ensureColumnExistsLocked("assertion_results", "after_step_id", "TEXT DEFAULT ''");
    ensureColumnExistsLocked("assertion_results", "t_in_src_ms", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "t_in_approx_mode", "TEXT DEFAULT ''");
    ensureColumnExistsLocked("assertion_results", "first_onset_src_ms", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "hold_confirmed_src_ms", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "hold_required_ms", "REAL DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "hold_achieved_ms", "REAL DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "biz_deadline_ms", "REAL DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "extended_observe_ms", "REAL DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "functional_pass", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "center_recv_ms", "INTEGER DEFAULT 0");

    ensureColumnExistsLocked("test_item_outcomes", "t_out_confirmed_src_ms", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("test_item_outcomes", "t_in_approx_mode", "TEXT DEFAULT ''");
    ensureColumnExistsLocked("test_item_outcomes", "hold_required_ms", "REAL DEFAULT 0");
    ensureColumnExistsLocked("test_item_outcomes", "hold_achieved_ms", "REAL DEFAULT 0");
    ensureColumnExistsLocked("test_item_outcomes", "extended_observe_ms", "REAL DEFAULT 0");

    ensureColumnExistsLocked("step_logs", "parent_step_id", "TEXT DEFAULT ''");
    ensureColumnExistsLocked("step_logs", "group_kind", "TEXT DEFAULT ''");
    ensureColumnExistsLocked("step_logs", "optional_flag", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("step_logs", "plan_revision", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("step_logs", "source_start_epoch_ms", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("step_logs", "source_end_epoch_ms", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("step_logs", "stimulus_effective_epoch_ms", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("step_logs", "approx_mode", "TEXT DEFAULT ''");

    LOG_INFO("SqliteStore", "SQLite 测试记录数据库已就绪: " + db_path);
    return true;
}

void SqliteStore::close() {
    std::lock_guard<std::mutex> lk(mtx_);
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void SqliteStore::createRun(const std::string& run_id,
                            const std::string& case_name,
                            const std::string& script_source,
                            int64_t start_epoch_ms,
                            const std::string& dispatch_mode,
                            const std::string& profile_id) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;
    const std::string eff_profile = profile_id;
    const char* sql = "INSERT OR REPLACE INTO test_runs "
                      "(run_id, case_name, script_source, verdict, verdict_category, verdict_code, summary, start_epoch_ms, dispatch_mode, profile_id) "
                      "VALUES (?, ?, ?, 'RUNNING', 'SUT_VERDICT', 'RUNNING', '测试正在执行', ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, case_name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, script_source.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 4, start_epoch_ms);
        sqlite3_bind_text(stmt, 5, dispatch_mode.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 6, eff_profile.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void SqliteStore::updateRunTemporalMetadata(const std::string& run_id,
                                            const std::string& dispatch_mode,
                                            double max_clock_skew_ms,
                                            bool clock_drift_exceeded,
                                            bool sim_step_sync_ok,
                                            int final_snapshot_seq) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_ || run_id.empty()) return;
    const char* sql = "UPDATE test_runs SET dispatch_mode=?, max_clock_skew_ms=?, clock_drift_exceeded=?, "
                      "sim_step_sync_ok=?, final_snapshot_seq=? WHERE run_id=?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, dispatch_mode.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(stmt, 2, max_clock_skew_ms);
        sqlite3_bind_int(stmt, 3, clock_drift_exceeded ? 1 : 0);
        sqlite3_bind_int(stmt, 4, sim_step_sync_ok ? 1 : 0);
        sqlite3_bind_int(stmt, 5, final_snapshot_seq);
        sqlite3_bind_text(stmt, 6, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void SqliteStore::finishRun(const std::string& run_id,
                            const std::string& verdict,
                            const std::string& summary,
                            int64_t end_epoch_ms,
                            double duration_ms,
                            int total_steps,
                            int passed_steps,
                            int total_assertions,
                            int passed_assertions,
                            const std::string& verdict_category,
                            const std::string& verdict_code) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;
    const char* sql = "UPDATE test_runs SET verdict=?, verdict_category=?, verdict_code=?, summary=?, "
                      "end_epoch_ms=?, duration_ms=?, total_steps=?, passed_steps=?, "
                      "total_assertions=?, passed_assertions=? WHERE run_id=?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, verdict.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, verdict_category.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, verdict_code.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, summary.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 5, end_epoch_ms);
        sqlite3_bind_double(stmt, 6, duration_ms);
        sqlite3_bind_int(stmt, 7, total_steps);
        sqlite3_bind_int(stmt, 8, passed_steps);
        sqlite3_bind_int(stmt, 9, total_assertions);
        sqlite3_bind_int(stmt, 10, passed_assertions);
        sqlite3_bind_text(stmt, 11, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void SqliteStore::insertStepLog(const nlohmann::json& s) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;
    const char* sql = "INSERT INTO step_logs "
                      "(run_id, stage, step_id, step_name, node_name, action_type, target_path, "
                      " ok, message, start_epoch_ms, end_epoch_ms, duration_ms, output_json, "
                      " parent_step_id, group_kind, optional_flag, plan_revision, "
                      " source_start_epoch_ms, source_end_epoch_ms, stimulus_effective_epoch_ms, approx_mode) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        std::string run_id = s.value("run_id", "");
        std::string stage = s.value("stage", "");
        std::string step_id = s.value("step_id", "");
        std::string step_name = s.value("name", s.value("step_name", step_id));
        std::string node_name = s.value("node_name", "");
        std::string action = s.value("action", s.value("action_type", "command"));
        if (s.value("category", "") == "fault") {
            action = "fault";
        }
        std::string path = s.value("path", s.value("target_path", ""));
        int ok = s.value("ok", false) ? 1 : 0;
        std::string msg = s.value("message", "");
        int64_t t0 = s.value("start_epoch_ms", int64_t{0});
        int64_t t1 = s.value("end_epoch_ms", int64_t{0});
        double dur = s.value("duration_ms", 0.0);
        const nlohmann::json out_obj = (s.contains("output") && s["output"].is_object())
            ? s["output"]
            : nlohmann::json::object();
        std::string out_j = s.contains("output") ? s["output"].dump() : s.value("output_json", "{}");

        std::string parent_id = s.value("parent_step_id", out_obj.value("parent_step_id", ""));
        std::string group_kind = s.value("group_kind", out_obj.value("group_kind", ""));
        int opt_flag = (s.value("optional", false) || s.value("optional_flag", false) ||
                        out_obj.value("optional", false)) ? 1 : 0;
        int plan_rev = s.value("plan_revision", out_obj.value("plan_revision", 0));
        int64_t src_t0 = s.value("source_start_epoch_ms", out_obj.value("source_start_epoch_ms", int64_t{0}));
        int64_t src_t1 = s.value("source_end_epoch_ms", out_obj.value("source_end_epoch_ms", int64_t{0}));
        int64_t stim_eff = s.value("stimulus_effective_epoch_ms", int64_t{0});
        if (stim_eff <= 0) {
            for (const char* dk : {"stimulus_effective_epoch_ms", "effect_epoch_ms",
                                   "fault_applied_epoch_ms", "sim_effect_epoch_ms"}) {
                if (out_obj.contains(dk) && out_obj[dk].is_number_integer() && out_obj[dk].get<int64_t>() > 0) {
                    stim_eff = out_obj[dk].get<int64_t>();
                    break;
                }
            }
        }
        std::string approx_mode = s.value("approx_mode", out_obj.value("approx_mode", ""));
        if (approx_mode.empty()) {
            if (stim_eff > 0) approx_mode = "driver_effect_ts";
            else if (src_t1 > 0) approx_mode = "node_local_end_bounded";
            else if (t1 > 0) approx_mode = "center_rpc_interval_bounded";
        }
        if (stim_eff <= 0) {
            stim_eff = (src_t1 > 0) ? src_t1 : t1;
        }

        sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, stage.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, step_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, step_name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 5, node_name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 6, action.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 7, path.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 8, ok);
        sqlite3_bind_text(stmt, 9, msg.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 10, t0);
        sqlite3_bind_int64(stmt, 11, t1);
        sqlite3_bind_double(stmt, 12, dur);
        sqlite3_bind_text(stmt, 13, out_j.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 14, parent_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 15, group_kind.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 16, opt_flag);
        sqlite3_bind_int(stmt, 17, plan_rev);
        sqlite3_bind_int64(stmt, 18, src_t0);
        sqlite3_bind_int64(stmt, 19, src_t1);
        sqlite3_bind_int64(stmt, 20, stim_eff);
        sqlite3_bind_text(stmt, 21, approx_mode.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void SqliteStore::insertAssertionResult(const nlohmann::json& a) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;
    const char* sql = "INSERT INTO assertion_results "
                      "(run_id, stage, assertion_id, name, mode, expression, passed, late_recovered, outcome, "
                      " actual_value, expected_value, elapsed_ms, detail, timestamp_ms, "
                      " after_step_id, t_in_src_ms, t_in_approx_mode, first_onset_src_ms, hold_confirmed_src_ms, "
                      " hold_required_ms, hold_achieved_ms, biz_deadline_ms, extended_observe_ms, "
                      " functional_pass, center_recv_ms) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        std::string run_id = a.value("run_id", "");
        std::string stage = a.value("stage", "");
        std::string aid = a.value("assertion_id", "");
        std::string name = a.value("name", aid);
        std::string mode = a.value("mode", "immediate");
        std::string expr = a.value("expression", "");
        bool is_passed = a.value("passed", false);
        bool is_late = a.value("late_recovered", false);
        int passed = is_passed ? 1 : 0;
        int late_rec = is_late ? 1 : 0;
        std::string outcome = a.value("outcome", is_passed ? "PASS_ON_TIME" : (is_late ? "FAIL_TIMEOUT_LATE" : "FAIL_FUNCTIONAL"));
        if (outcome == "TIMEOUT_LATE_RECOVERY") outcome = "FAIL_TIMEOUT_LATE";
        else if (outcome == "FAIL_UNRECOVERED") outcome = "FAIL_FUNCTIONAL";
        std::string actual = a.value("actual_value", "");
        std::string expected = a.value("expected_value", "");
        double elapsed = a.value("elapsed_ms", 0.0);
        std::string detail = a.value("detail", "");
        int64_t ts = a.value("timestamp_ms", int64_t{0});
        std::string after_sid = a.value("after_step_id", "");
        int64_t t_in_src = a.value("t_in_src_ms", int64_t{0});
        std::string t_in_mode = a.value("t_in_approx_mode", "");
        int64_t first_onset = a.value("first_onset_src_ms", int64_t{0});
        int64_t hold_conf = a.value("hold_confirmed_src_ms", int64_t{0});
        double hold_req = a.value("hold_required_ms", 0.0);
        double hold_ach = a.value("hold_achieved_ms", 0.0);
        double biz_dl = a.value("biz_deadline_ms", 0.0);
        double ext_obs = a.value("extended_observe_ms", 0.0);
        int func_pass = a.value("functional_pass", is_passed || is_late) ? 1 : 0;
        int64_t recv_ms = a.value("center_recv_ms", ts);

        sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, stage.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, aid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 5, mode.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 6, expr.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 7, passed);
        sqlite3_bind_int(stmt, 8, late_rec);
        sqlite3_bind_text(stmt, 9, outcome.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 10, actual.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 11, expected.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(stmt, 12, elapsed);
        sqlite3_bind_text(stmt, 13, detail.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 14, ts);
        sqlite3_bind_text(stmt, 15, after_sid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 16, t_in_src);
        sqlite3_bind_text(stmt, 17, t_in_mode.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 18, first_onset);
        sqlite3_bind_int64(stmt, 19, hold_conf);
        sqlite3_bind_double(stmt, 20, hold_req);
        sqlite3_bind_double(stmt, 21, hold_ach);
        sqlite3_bind_double(stmt, 22, biz_dl);
        sqlite3_bind_double(stmt, 23, ext_obs);
        sqlite3_bind_int(stmt, 24, func_pass);
        sqlite3_bind_int64(stmt, 25, recv_ms);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void SqliteStore::updateAssertionOutcome(const std::string& run_id,
                                         const std::string& assertion_id,
                                         const std::string& outcome,
                                         bool passed) {
    if (run_id.empty() || assertion_id.empty()) return;
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;
    const char* sql = "UPDATE assertion_results SET outcome=?, passed=? WHERE run_id=? AND assertion_id=?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, outcome.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, passed ? 1 : 0);
        sqlite3_bind_text(stmt, 3, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, assertion_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void SqliteStore::insertSampleBatch(const std::vector<nlohmann::json>& samples) {
    if (samples.empty()) return;
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;

    execSqlLocked("BEGIN TRANSACTION;");
    const char* sql = "INSERT INTO metric_samples "
                      "(run_id, stage, node_name, metric_path, timestamp_ms, elapsed_run_ms, value_text, numeric_value) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        for (const auto& s : samples) {
            std::string run_id = s.value("run_id", "");
            std::string stage = s.value("stage", "");
            std::string node_name = s.value("node_name", "");
            std::string metric_path = s.value("metric_path", "");
            int64_t ts = s.value("timestamp_ms", int64_t{0});
            int64_t elapsed = s.value("elapsed_run_ms", int64_t{0});
            std::string val_text = s.value("value_text", "");

            sqlite3_reset(stmt);
            sqlite3_clear_bindings(stmt);
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 2, stage.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, node_name.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 4, metric_path.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(stmt, 5, ts);
            sqlite3_bind_int64(stmt, 6, elapsed);
            sqlite3_bind_text(stmt, 7, val_text.c_str(), -1, SQLITE_TRANSIENT);
            if (s.contains("numeric_value") && s["numeric_value"].is_number()) {
                sqlite3_bind_double(stmt, 8, s["numeric_value"].get<double>());
            } else {
                sqlite3_bind_null(stmt, 8);
            }
            sqlite3_step(stmt);
        }
        sqlite3_finalize(stmt);
    }
    execSqlLocked("COMMIT;");
}

void SqliteStore::replaceRunMetrics(const std::string& run_id, const std::vector<nlohmann::json>& metrics) {
    if (run_id.empty()) return;
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;

    execSqlLocked("BEGIN TRANSACTION;");
    {
        const char* del_sql = "DELETE FROM run_metrics WHERE run_id=?;";
        sqlite3_stmt* del_stmt = nullptr;
        if (sqlite3_prepare_v2(db_, del_sql, -1, &del_stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(del_stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(del_stmt);
            sqlite3_finalize(del_stmt);
        }
    }
    if (!metrics.empty()) {
        const char* ins_sql = "INSERT INTO run_metrics "
                              "(run_id, metric_name, metric_value, unit, detail) "
                              "VALUES (?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, ins_sql, -1, &stmt, nullptr) == SQLITE_OK) {
            for (const auto& m : metrics) {
                std::string mname = m.value("metric_name", "");
                double mval = m.value("metric_value", 0.0);
                std::string unit = m.value("unit", "");
                std::string detail = m.value("detail", "");

                sqlite3_reset(stmt);
                sqlite3_clear_bindings(stmt);
                sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 2, mname.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_double(stmt, 3, mval);
                sqlite3_bind_text(stmt, 4, unit.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 5, detail.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_step(stmt);
            }
            sqlite3_finalize(stmt);
        }
    }
    execSqlLocked("COMMIT;");
}

nlohmann::json SqliteStore::queryRunMetrics(const std::string& run_id) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    if (!db_ || run_id.empty()) return arr;

    const char* sql = "SELECT metric_name, metric_value, unit, detail "
                      "FROM run_metrics WHERE run_id=? ORDER BY id ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            auto colStr = [&](int c) -> std::string {
                const unsigned char* p = sqlite3_column_text(stmt, c);
                return p ? reinterpret_cast<const char*>(p) : "";
            };
            arr.push_back({
                {"metric_name", colStr(0)},
                {"metric_value", sqlite3_column_double(stmt, 1)},
                {"unit", colStr(2)},
                {"detail", colStr(3)}
            });
        }
        sqlite3_finalize(stmt);
    }
    return arr;
}

nlohmann::json SqliteStore::listRuns(int limit, const std::string& profile_id) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    if (!db_) return arr;

    const bool filter_all = profile_id.empty() || profile_id == "all";

    std::string sql =
        "SELECT run_id, case_name, verdict, verdict_category, verdict_code, summary, "
        "start_epoch_ms, end_epoch_ms, duration_ms, total_steps, passed_steps, "
        "total_assertions, passed_assertions, profile_id "
        "FROM test_runs ";
    if (!filter_all) {
        sql += "WHERE profile_id = ? ";
    }
    sql += "ORDER BY start_epoch_ms DESC LIMIT ?;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        if (filter_all) {
            sqlite3_bind_int(stmt, 1, limit);
        } else {
            sqlite3_bind_text(stmt, 1, profile_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 2, limit);
        }
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            auto colStr = [&](int c) -> std::string {
                const unsigned char* p = sqlite3_column_text(stmt, c);
                return p ? reinterpret_cast<const char*>(p) : "";
            };
            std::string row_prof = colStr(13);
            // preserve stored profile_id without hardcoding any specific cluster
            arr.push_back({
                {"run_id", colStr(0)},
                {"case_name", colStr(1)},
                {"verdict", colStr(2)},
                {"verdict_category", colStr(3)},
                {"verdict_code", colStr(4)},
                {"summary", colStr(5)},
                {"start_epoch_ms", sqlite3_column_int64(stmt, 6)},
                {"end_epoch_ms", sqlite3_column_int64(stmt, 7)},
                {"duration_ms", sqlite3_column_double(stmt, 8)},
                {"total_steps", sqlite3_column_int(stmt, 9)},
                {"passed_steps", sqlite3_column_int(stmt, 10)},
                {"total_assertions", sqlite3_column_int(stmt, 11)},
                {"passed_assertions", sqlite3_column_int(stmt, 12)},
                {"profile_id", row_prof}
            });
        }
        sqlite3_finalize(stmt);
    }
    return arr;
}

nlohmann::json SqliteStore::getRunDetail(const std::string& run_id) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json out = nlohmann::json::object();
    if (!db_) return out;

    auto colStr = [](sqlite3_stmt* st, int c) -> std::string {
        const unsigned char* p = sqlite3_column_text(st, c);
        return p ? reinterpret_cast<const char*>(p) : "";
    };

    {
        const char* sql = "SELECT run_id, case_name, script_source, verdict, verdict_category, verdict_code, "
                          "summary, start_epoch_ms, end_epoch_ms, duration_ms, total_steps, passed_steps, "
                          "total_assertions, passed_assertions, dispatch_mode, max_clock_skew_ms, "
                          "clock_drift_exceeded, sim_step_sync_ok, final_snapshot_seq, profile_id "
                          "FROM test_runs WHERE run_id=?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                std::string dmode = colStr(stmt, 14);
                if (dmode.empty()) dmode = "predispatch";
                std::string rprof = colStr(stmt, 19);
                // preserve stored profile_id without hardcoding any specific cluster
                out["run"] = {
                    {"run_id", colStr(stmt, 0)},
                    {"case_name", colStr(stmt, 1)},
                    {"script_source", colStr(stmt, 2)},
                    {"verdict", colStr(stmt, 3)},
                    {"verdict_category", colStr(stmt, 4)},
                    {"verdict_code", colStr(stmt, 5)},
                    {"summary", colStr(stmt, 6)},
                    {"start_epoch_ms", sqlite3_column_int64(stmt, 7)},
                    {"end_epoch_ms", sqlite3_column_int64(stmt, 8)},
                    {"duration_ms", sqlite3_column_double(stmt, 9)},
                    {"total_steps", sqlite3_column_int(stmt, 10)},
                    {"passed_steps", sqlite3_column_int(stmt, 11)},
                    {"total_assertions", sqlite3_column_int(stmt, 12)},
                    {"passed_assertions", sqlite3_column_int(stmt, 13)},
                    {"dispatch_mode", dmode},
                    {"max_clock_skew_ms", sqlite3_column_double(stmt, 15)},
                    {"clock_drift_exceeded", sqlite3_column_int(stmt, 16) == 1},
                    {"sim_step_sync_ok", sqlite3_column_type(stmt, 17) == SQLITE_NULL ? true : (sqlite3_column_int(stmt, 17) != 0)},
                    {"final_snapshot_seq", std::max(1, sqlite3_column_int(stmt, 18))},
                    {"profile_id", rprof}
                };
            }
            sqlite3_finalize(stmt);
        }
    }
    if (!out.contains("run")) return out;

    nlohmann::json steps = nlohmann::json::array();
    {
        const char* sql = "SELECT stage, step_id, step_name, node_name, action_type, target_path, "
                          "ok, message, start_epoch_ms, end_epoch_ms, duration_ms, output_json, "
                          "parent_step_id, group_kind, optional_flag, plan_revision, "
                          "source_start_epoch_ms, source_end_epoch_ms, stimulus_effective_epoch_ms, approx_mode "
                          "FROM step_logs WHERE run_id=? ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                const std::string out_raw = colStr(stmt, 11);
                nlohmann::json parsed_out = nlohmann::json::object();
                if (!out_raw.empty()) {
                    try {
                        auto tmp = nlohmann::json::parse(out_raw);
                        if (tmp.is_object()) parsed_out = std::move(tmp);
                    } catch (...) {}
                }
                steps.push_back({
                    {"stage", colStr(stmt, 0)},
                    {"step_id", colStr(stmt, 1)},
                    {"step_name", colStr(stmt, 2)},
                    {"node_name", colStr(stmt, 3)},
                    {"action_type", colStr(stmt, 4)},
                    {"target_path", colStr(stmt, 5)},
                    {"ok", sqlite3_column_int(stmt, 6) == 1},
                    {"message", colStr(stmt, 7)},
                    {"start_epoch_ms", sqlite3_column_int64(stmt, 8)},
                    {"end_epoch_ms", sqlite3_column_int64(stmt, 9)},
                    {"duration_ms", sqlite3_column_double(stmt, 10)},
                    {"output_json", out_raw},
                    {"output", std::move(parsed_out)},
                    {"parent_step_id", colStr(stmt, 12)},
                    {"group_kind", colStr(stmt, 13)},
                    {"optional_flag", sqlite3_column_int(stmt, 14) != 0},
                    {"plan_revision", sqlite3_column_int(stmt, 15)},
                    {"source_start_epoch_ms", sqlite3_column_int64(stmt, 16)},
                    {"source_end_epoch_ms", sqlite3_column_int64(stmt, 17)},
                    {"stimulus_effective_epoch_ms", sqlite3_column_int64(stmt, 18)},
                    {"approx_mode", colStr(stmt, 19)}
                });
            }
            sqlite3_finalize(stmt);
        }
    }
    out["step_logs"] = std::move(steps);

    nlohmann::json assertions = nlohmann::json::array();
    {
        const char* sql = "SELECT stage, assertion_id, name, mode, expression, passed, late_recovered, outcome, "
                          "actual_value, expected_value, elapsed_ms, detail, timestamp_ms, "
                          "after_step_id, t_in_src_ms, t_in_approx_mode, first_onset_src_ms, hold_confirmed_src_ms, "
                          "hold_required_ms, hold_achieved_ms, biz_deadline_ms, extended_observe_ms, "
                          "functional_pass, center_recv_ms "
                          "FROM assertion_results WHERE run_id=? ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                bool is_passed = sqlite3_column_int(stmt, 5) == 1;
                bool late_rec = sqlite3_column_int(stmt, 6) == 1;
                std::string outcome = colStr(stmt, 7);
                if (outcome.empty()) {
                    outcome = is_passed ? "PASS_ON_TIME" : (late_rec ? "FAIL_TIMEOUT_LATE" : "FAIL_FUNCTIONAL");
                } else if (outcome == "TIMEOUT_LATE_RECOVERY") {
                    outcome = "FAIL_TIMEOUT_LATE";
                } else if (outcome == "FAIL_UNRECOVERED") {
                    outcome = "FAIL_FUNCTIONAL";
                }
                const int64_t ts_ms = sqlite3_column_int64(stmt, 12);
                assertions.push_back({
                    {"stage", colStr(stmt, 0)},
                    {"assertion_id", colStr(stmt, 1)},
                    {"name", colStr(stmt, 2)},
                    {"mode", colStr(stmt, 3)},
                    {"expression", colStr(stmt, 4)},
                    {"passed", is_passed},
                    {"late_recovered", late_rec},
                    {"outcome", outcome},
                    {"actual_value", colStr(stmt, 8)},
                    {"expected_value", colStr(stmt, 9)},
                    {"elapsed_ms", sqlite3_column_double(stmt, 10)},
                    {"detail", colStr(stmt, 11)},
                    {"timestamp_ms", ts_ms},
                    {"after_step_id", colStr(stmt, 13)},
                    {"t_in_src_ms", sqlite3_column_int64(stmt, 14)},
                    {"t_in_approx_mode", colStr(stmt, 15)},
                    {"first_onset_src_ms", sqlite3_column_int64(stmt, 16)},
                    {"hold_confirmed_src_ms", sqlite3_column_int64(stmt, 17)},
                    {"hold_required_ms", sqlite3_column_double(stmt, 18)},
                    {"hold_achieved_ms", sqlite3_column_double(stmt, 19)},
                    {"biz_deadline_ms", sqlite3_column_double(stmt, 20)},
                    {"extended_observe_ms", sqlite3_column_double(stmt, 21)},
                    {"functional_pass", sqlite3_column_type(stmt, 22) == SQLITE_NULL ? (is_passed || late_rec) : (sqlite3_column_int(stmt, 22) != 0)},
                    {"center_recv_ms", sqlite3_column_int64(stmt, 23) > 0 ? sqlite3_column_int64(stmt, 23) : ts_ms}
                });
            }
            sqlite3_finalize(stmt);
        }
    }
    out["assertion_results"] = std::move(assertions);

    nlohmann::json series_catalog = nlohmann::json::array();
    {
        const char* sql = "SELECT node_name, metric_path, COUNT(*) "
                          "FROM metric_samples WHERE run_id=? GROUP BY node_name, metric_path;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                series_catalog.push_back({
                    {"node_name", colStr(stmt, 0)},
                    {"metric_path", colStr(stmt, 1)},
                    {"sample_count", sqlite3_column_int(stmt, 2)}
                });
            }
            sqlite3_finalize(stmt);
        }
    }
    out["metric_series"] = std::move(series_catalog);

    nlohmann::json computed_metrics = nlohmann::json::array();
    {
        const char* sql = "SELECT metric_name, metric_value, unit, detail "
                          "FROM run_metrics WHERE run_id=? ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                computed_metrics.push_back({
                    {"metric_name", colStr(stmt, 0)},
                    {"metric_value", sqlite3_column_double(stmt, 1)},
                    {"unit", colStr(stmt, 2)},
                    {"detail", colStr(stmt, 3)}
                });
            }
            sqlite3_finalize(stmt);
        }
    }
    out["computed_metrics"] = std::move(computed_metrics);

    nlohmann::json item_outcomes = nlohmann::json::array();
    {
        const char* sql = "SELECT item_id, item_name, optional_flag, exec_status, stimulus_valid, "
                          "functional_pass, timing_outcome, t_in_src_ms, t_out_src_ms, dt_observed_ms, "
                          "dt_min_ms, dt_max_ms, biz_deadline_ms, late_recovered, detail "
                          "FROM test_item_outcomes WHERE run_id=? ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                item_outcomes.push_back({
                    {"item_id", colStr(stmt, 0)},
                    {"item_name", colStr(stmt, 1)},
                    {"optional_flag", sqlite3_column_int(stmt, 2) == 1},
                    {"exec_status", colStr(stmt, 3)},
                    {"stimulus_valid", sqlite3_column_int(stmt, 4) == 1},
                    {"functional_pass", sqlite3_column_int(stmt, 5) == 1},
                    {"timing_outcome", colStr(stmt, 6)},
                    {"t_in_src_ms", sqlite3_column_int64(stmt, 7)},
                    {"t_out_src_ms", sqlite3_column_int64(stmt, 8)},
                    {"dt_observed_ms", sqlite3_column_double(stmt, 9)},
                    {"dt_min_ms", sqlite3_column_double(stmt, 10)},
                    {"dt_max_ms", sqlite3_column_double(stmt, 11)},
                    {"biz_deadline_ms", sqlite3_column_double(stmt, 12)},
                    {"late_recovered", sqlite3_column_int(stmt, 13) == 1},
                    {"detail", colStr(stmt, 14)}
                });
            }
            sqlite3_finalize(stmt);
        }
    }
    out["test_item_outcomes"] = std::move(item_outcomes);

    nlohmann::json table_window_summary = nlohmann::json::array();
    {
        const char* sql = "SELECT snapshot_seq, sub_id, node_name, table_path, COUNT(*), "
                          "MIN(source_timestamp_ms), MAX(source_timestamp_ms) "
                          "FROM table_window_rows WHERE run_id=? "
                          "GROUP BY snapshot_seq, sub_id, node_name, table_path ORDER BY snapshot_seq ASC, sub_id ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                table_window_summary.push_back({
                    {"snapshot_seq", sqlite3_column_int(stmt, 0)},
                    {"sub_id", colStr(stmt, 1)},
                    {"node_name", colStr(stmt, 2)},
                    {"table_path", colStr(stmt, 3)},
                    {"row_count", sqlite3_column_int(stmt, 4)},
                    {"min_source_timestamp_ms", sqlite3_column_int64(stmt, 5)},
                    {"max_source_timestamp_ms", sqlite3_column_int64(stmt, 6)}
                });
            }
            sqlite3_finalize(stmt);
        }
    }
    out["table_window_summary"] = std::move(table_window_summary);
    return out;
}

nlohmann::json SqliteStore::queryRunSamplesInWindow(const std::string& run_id,
                                                    const std::vector<std::string>& metric_paths,
                                                    int64_t min_ts_ms,
                                                    int64_t max_ts_ms) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    if (!db_ || run_id.empty()) return arr;

    std::string sql = "SELECT node_name, metric_path, timestamp_ms, elapsed_run_ms, value_text, numeric_value "
                      "FROM metric_samples WHERE run_id=? AND timestamp_ms>=? AND timestamp_ms<=?";
    if (!metric_paths.empty()) {
        sql += " AND metric_path IN (";
        for (std::size_t i = 0; i < metric_paths.size(); ++i) {
            if (i > 0) sql += ",";
            sql += "?";
        }
        sql += ")";
    }
    // Preserve arrival order so historical assertions can detect timestamp reversals.
    sql += " ORDER BY id ASC;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        int idx = 1;
        sqlite3_bind_text(stmt, idx++, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, idx++, min_ts_ms);
        sqlite3_bind_int64(stmt, idx++, max_ts_ms);
        for (const auto& mp : metric_paths) {
            sqlite3_bind_text(stmt, idx++, mp.c_str(), -1, SQLITE_TRANSIENT);
        }
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            auto colStr = [&](int c) -> std::string {
                const unsigned char* p = sqlite3_column_text(stmt, c);
                return p ? reinterpret_cast<const char*>(p) : "";
            };
            nlohmann::json item = {
                {"node_name", colStr(0)},
                {"metric_path", colStr(1)},
                {"timestamp_ms", sqlite3_column_int64(stmt, 2)},
                {"elapsed_run_ms", sqlite3_column_int64(stmt, 3)},
                {"value_text", colStr(4)}
            };
            if (sqlite3_column_type(stmt, 5) != SQLITE_NULL) {
                item["numeric_value"] = sqlite3_column_double(stmt, 5);
            }
            arr.push_back(std::move(item));
        }
        sqlite3_finalize(stmt);
    }
    return arr;
}

nlohmann::json SqliteStore::queryTableWindowRowsInWindow(const std::string& run_id,
                                                         const std::vector<std::string>& table_paths,
                                                         int64_t min_ts_ms,
                                                         int64_t max_ts_ms) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    if (!db_ || run_id.empty()) return arr;

    std::string sql = "SELECT snapshot_seq, sub_id, node_name, table_path, row_cursor, "
                      "source_timestamp_ms, center_recv_ms, row_json "
                      "FROM table_window_rows WHERE run_id=? AND center_recv_ms<=?";
    if (min_ts_ms > 0) {
        sql += " AND (source_timestamp_ms>=? OR center_recv_ms>=?)";
    }
    if (!table_paths.empty()) {
        sql += " AND table_path IN (";
        for (std::size_t i = 0; i < table_paths.size(); ++i) {
            if (i > 0) sql += ",";
            sql += "?";
        }
        sql += ")";
    }
    sql += " ORDER BY id ASC;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        int idx = 1;
        sqlite3_bind_text(stmt, idx++, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, idx++, max_ts_ms);
        if (min_ts_ms > 0) {
            sqlite3_bind_int64(stmt, idx++, min_ts_ms);
            sqlite3_bind_int64(stmt, idx++, min_ts_ms);
        }
        for (const auto& tp : table_paths) {
            sqlite3_bind_text(stmt, idx++, tp.c_str(), -1, SQLITE_TRANSIENT);
        }
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            auto colStr = [&](int c) -> std::string {
                const unsigned char* p = sqlite3_column_text(stmt, c);
                return p ? reinterpret_cast<const char*>(p) : "";
            };
            nlohmann::json row_obj = nlohmann::json::object();
            const std::string rj = colStr(7);
            if (!rj.empty()) {
                try {
                    auto parsed = nlohmann::json::parse(rj);
                    if (parsed.is_object()) row_obj = std::move(parsed);
                } catch (...) {}
            }
            arr.push_back({
                {"snapshot_seq", sqlite3_column_int(stmt, 0)},
                {"sub_id", colStr(1)},
                {"node_name", colStr(2)},
                {"table_path", colStr(3)},
                {"row_cursor", sqlite3_column_int64(stmt, 4)},
                {"source_timestamp_ms", sqlite3_column_int64(stmt, 5)},
                {"recv_timestamp_ms", sqlite3_column_int64(stmt, 6)},
                {"row", std::move(row_obj)}
            });
        }
        sqlite3_finalize(stmt);
    }
    return arr;
}

nlohmann::json SqliteStore::queryRunSamples(const std::string& run_id,
                                            const std::string& node_name,
                                            const std::string& metric_path,
                                            int limit) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    if (!db_) return arr;

    std::string sql = "SELECT node_name, metric_path, timestamp_ms, elapsed_run_ms, value_text, numeric_value "
                      "FROM metric_samples WHERE run_id=?";
    if (!node_name.empty()) sql += " AND node_name=?";
    if (!metric_path.empty()) sql += " AND metric_path=?";
    sql += " ORDER BY timestamp_ms ASC LIMIT ?;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        int idx = 1;
        sqlite3_bind_text(stmt, idx++, run_id.c_str(), -1, SQLITE_TRANSIENT);
        if (!node_name.empty()) sqlite3_bind_text(stmt, idx++, node_name.c_str(), -1, SQLITE_TRANSIENT);
        if (!metric_path.empty()) sqlite3_bind_text(stmt, idx++, metric_path.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, idx++, limit);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            auto colStr = [&](int c) -> std::string {
                const unsigned char* p = sqlite3_column_text(stmt, c);
                return p ? reinterpret_cast<const char*>(p) : "";
            };
            bool is_null = (sqlite3_column_type(stmt, 5) == SQLITE_NULL);
            arr.push_back({
                {"node_name", colStr(0)},
                {"metric_path", colStr(1)},
                {"timestamp_ms", sqlite3_column_int64(stmt, 2)},
                {"elapsed_run_ms", sqlite3_column_int64(stmt, 3)},
                {"value_text", colStr(4)},
                {"numeric_value", is_null ? nlohmann::json(nullptr) : nlohmann::json(sqlite3_column_double(stmt, 5))}
            });
        }
        sqlite3_finalize(stmt);
    }
    return arr;
}

void SqliteStore::insertTableWindowRows(const std::vector<nlohmann::json>& rows) {
    if (rows.empty()) return;
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;

    execSqlLocked("BEGIN TRANSACTION;");
    const char* sql = "INSERT INTO table_window_rows "
                      "(run_id, snapshot_seq, sub_id, node_name, table_path, row_cursor, "
                      " source_timestamp_ms, collect_timestamp_ms, center_recv_ms, row_json) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        for (const auto& r : rows) {
            std::string run_id = r.value("run_id", "");
            int snap_seq = r.value("snapshot_seq", 1);
            std::string sub_id = r.value("sub_id", "");
            std::string node_name = r.value("node_name", "");
            std::string table_path = r.value("table_path", "");
            int64_t row_cursor = r.value("row_cursor", r.value("cursor", int64_t{0}));
            int64_t src_ts = r.value("source_timestamp_ms", int64_t{0});
            int64_t col_ts = r.value("collect_timestamp_ms", src_ts);
            int64_t recv_ts = r.value("center_recv_ms", col_ts);
            std::string row_j;
            if (r.contains("row_json") && r["row_json"].is_string()) {
                row_j = r["row_json"].get<std::string>();
            } else if (r.contains("row")) {
                row_j = r["row"].dump();
            } else {
                row_j = "{}";
            }

            sqlite3_reset(stmt);
            sqlite3_clear_bindings(stmt);
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 2, snap_seq);
            sqlite3_bind_text(stmt, 3, sub_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 4, node_name.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 5, table_path.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(stmt, 6, row_cursor);
            sqlite3_bind_int64(stmt, 7, src_ts);
            sqlite3_bind_int64(stmt, 8, col_ts);
            sqlite3_bind_int64(stmt, 9, recv_ts);
            sqlite3_bind_text(stmt, 10, row_j.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(stmt);
        }
        sqlite3_finalize(stmt);
    }
    execSqlLocked("COMMIT;");
}

nlohmann::json SqliteStore::queryTableWindowRows(const std::string& run_id,
                                                 const std::string& sub_id,
                                                 int snapshot_seq,
                                                 const std::string& node_name,
                                                 const std::string& table_path,
                                                 int limit) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    if (!db_ || run_id.empty()) return arr;

    std::string sql = "SELECT id, snapshot_seq, sub_id, node_name, table_path, row_cursor, "
                      "source_timestamp_ms, collect_timestamp_ms, center_recv_ms, row_json "
                      "FROM table_window_rows WHERE run_id=?";
    if (!sub_id.empty()) sql += " AND sub_id=?";
    if (snapshot_seq > 0) sql += " AND snapshot_seq=?";
    if (!node_name.empty()) sql += " AND node_name=?";
    if (!table_path.empty()) sql += " AND table_path=?";
    sql += " ORDER BY id ASC LIMIT ?;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        int idx = 1;
        sqlite3_bind_text(stmt, idx++, run_id.c_str(), -1, SQLITE_TRANSIENT);
        if (!sub_id.empty()) sqlite3_bind_text(stmt, idx++, sub_id.c_str(), -1, SQLITE_TRANSIENT);
        if (snapshot_seq > 0) sqlite3_bind_int(stmt, idx++, snapshot_seq);
        if (!node_name.empty()) sqlite3_bind_text(stmt, idx++, node_name.c_str(), -1, SQLITE_TRANSIENT);
        if (!table_path.empty()) sqlite3_bind_text(stmt, idx++, table_path.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, idx++, limit);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            auto colStr = [&](int c) -> std::string {
                const unsigned char* p = sqlite3_column_text(stmt, c);
                return p ? reinterpret_cast<const char*>(p) : "";
            };
            std::string raw_row = colStr(9);
            nlohmann::json parsed_row = nlohmann::json::object();
            try {
                parsed_row = nlohmann::json::parse(raw_row);
            } catch (...) {
            }
            arr.push_back({
                {"id", sqlite3_column_int64(stmt, 0)},
                {"run_id", run_id},
                {"snapshot_seq", sqlite3_column_int(stmt, 1)},
                {"sub_id", colStr(2)},
                {"node_name", colStr(3)},
                {"table_path", colStr(4)},
                {"row_cursor", sqlite3_column_int64(stmt, 5)},
                {"source_timestamp_ms", sqlite3_column_int64(stmt, 6)},
                {"collect_timestamp_ms", sqlite3_column_int64(stmt, 7)},
                {"center_recv_ms", sqlite3_column_int64(stmt, 8)},
                {"row_json", raw_row},
                {"row", parsed_row}
            });
        }
        sqlite3_finalize(stmt);
    }
    return arr;
}

void SqliteStore::replaceTestItemOutcomes(const std::string& run_id, const std::vector<nlohmann::json>& outcomes) {
    if (run_id.empty()) return;
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;

    execSqlLocked("BEGIN TRANSACTION;");
    {
        const char* del_sql = "DELETE FROM test_item_outcomes WHERE run_id=?;";
        sqlite3_stmt* del_stmt = nullptr;
        if (sqlite3_prepare_v2(db_, del_sql, -1, &del_stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(del_stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(del_stmt);
            sqlite3_finalize(del_stmt);
        }
    }
    if (!outcomes.empty()) {
        const char* ins_sql = "INSERT INTO test_item_outcomes "
                              "(run_id, item_id, item_name, optional_flag, exec_status, stimulus_valid, "
                              " functional_pass, timing_outcome, t_in_src_ms, t_out_src_ms, dt_observed_ms, "
                              " dt_min_ms, dt_max_ms, biz_deadline_ms, late_recovered, detail, "
                              " t_out_confirmed_src_ms, t_in_approx_mode, hold_required_ms, hold_achieved_ms, extended_observe_ms) "
                              "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, ins_sql, -1, &stmt, nullptr) == SQLITE_OK) {
            for (const auto& o : outcomes) {
                std::string item_id = o.value("item_id", "");
                std::string item_name = o.value("item_name", item_id);
                int opt_flag = o.value("optional_flag", false) ? 1 : 0;
                std::string exec_st = o.value("exec_status", "EXECUTED_AS_PLANNED");
                int stim_ok = o.value("stimulus_valid", true) ? 1 : 0;
                int func_ok = o.value("functional_pass", false) ? 1 : 0;
                std::string t_outc = o.value("timing_outcome", "");
                int64_t t_in = o.value("t_in_src_ms", int64_t{0});
                int64_t t_out = o.value("t_out_src_ms", int64_t{0});
                double dt_obs = o.value("dt_observed_ms", 0.0);
                double dt_min = o.value("dt_min_ms", 0.0);
                double dt_max = o.value("dt_max_ms", 0.0);
                double biz_dl = o.value("biz_deadline_ms", 0.0);
                int late_rec = o.value("late_recovered", false) ? 1 : 0;
                std::string detail = o.value("detail", "");
                int64_t t_out_conf = o.value("t_out_confirmed_src_ms", t_out);
                std::string t_in_mode = o.value("t_in_approx_mode", "");
                double hold_req = o.value("hold_required_ms", 0.0);
                double hold_ach = o.value("hold_achieved_ms", 0.0);
                double ext_obs = o.value("extended_observe_ms", 0.0);

                sqlite3_reset(stmt);
                sqlite3_clear_bindings(stmt);
                sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 2, item_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 3, item_name.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(stmt, 4, opt_flag);
                sqlite3_bind_text(stmt, 5, exec_st.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(stmt, 6, stim_ok);
                sqlite3_bind_int(stmt, 7, func_ok);
                sqlite3_bind_text(stmt, 8, t_outc.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(stmt, 9, t_in);
                sqlite3_bind_int64(stmt, 10, t_out);
                sqlite3_bind_double(stmt, 11, dt_obs);
                sqlite3_bind_double(stmt, 12, dt_min);
                sqlite3_bind_double(stmt, 13, dt_max);
                sqlite3_bind_double(stmt, 14, biz_dl);
                sqlite3_bind_int(stmt, 15, late_rec);
                sqlite3_bind_text(stmt, 16, detail.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(stmt, 17, t_out_conf);
                sqlite3_bind_text(stmt, 18, t_in_mode.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_double(stmt, 19, hold_req);
                sqlite3_bind_double(stmt, 20, hold_ach);
                sqlite3_bind_double(stmt, 21, ext_obs);
                sqlite3_step(stmt);
            }
            sqlite3_finalize(stmt);
        }
    }
    execSqlLocked("COMMIT;");
}

void SqliteStore::insertTestItemOutcome(const nlohmann::json& o) {
    std::string run_id = o.value("run_id", "");
    if (run_id.empty()) return;
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;

    const char* ins_sql = "INSERT INTO test_item_outcomes "
                          "(run_id, item_id, item_name, optional_flag, exec_status, stimulus_valid, "
                          " functional_pass, timing_outcome, t_in_src_ms, t_out_src_ms, dt_observed_ms, "
                          " dt_min_ms, dt_max_ms, biz_deadline_ms, late_recovered, detail) "
                          "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, ins_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        std::string item_id = o.value("item_id", "");
        std::string item_name = o.value("item_name", item_id);
        int opt_flag = o.value("optional_flag", false) ? 1 : 0;
        std::string exec_st = o.value("exec_status", "EXECUTED_AS_PLANNED");
        int stim_ok = o.value("stimulus_valid", true) ? 1 : 0;
        int func_ok = o.value("functional_pass", false) ? 1 : 0;
        std::string t_outc = o.value("timing_outcome", "");
        int64_t t_in = o.value("t_in_src_ms", int64_t{0});
        int64_t t_out = o.value("t_out_src_ms", int64_t{0});
        double dt_obs = o.value("dt_observed_ms", 0.0);
        double dt_min = o.value("dt_min_ms", 0.0);
        double dt_max = o.value("dt_max_ms", 0.0);
        double biz_dl = o.value("biz_deadline_ms", 0.0);
        int late_rec = o.value("late_recovered", false) ? 1 : 0;
        std::string detail = o.value("detail", "");

        sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, item_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, item_name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 4, opt_flag);
        sqlite3_bind_text(stmt, 5, exec_st.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 6, stim_ok);
        sqlite3_bind_int(stmt, 7, func_ok);
        sqlite3_bind_text(stmt, 8, t_outc.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 9, t_in);
        sqlite3_bind_int64(stmt, 10, t_out);
        sqlite3_bind_double(stmt, 11, dt_obs);
        sqlite3_bind_double(stmt, 12, dt_min);
        sqlite3_bind_double(stmt, 13, dt_max);
        sqlite3_bind_double(stmt, 14, biz_dl);
        sqlite3_bind_int(stmt, 15, late_rec);
        sqlite3_bind_text(stmt, 16, detail.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

nlohmann::json SqliteStore::queryTestItemOutcomes(const std::string& run_id) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    if (!db_ || run_id.empty()) return arr;

    const char* sql = "SELECT item_id, item_name, optional_flag, exec_status, stimulus_valid, "
                      "functional_pass, timing_outcome, t_in_src_ms, t_out_src_ms, dt_observed_ms, "
                      "dt_min_ms, dt_max_ms, biz_deadline_ms, late_recovered, detail, "
                      "t_out_confirmed_src_ms, t_in_approx_mode, hold_required_ms, hold_achieved_ms, extended_observe_ms "
                      "FROM test_item_outcomes WHERE run_id=? ORDER BY id ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            auto colStr = [&](int c) -> std::string {
                const unsigned char* p = sqlite3_column_text(stmt, c);
                return p ? reinterpret_cast<const char*>(p) : "";
            };
            arr.push_back({
                {"run_id", run_id},
                {"item_id", colStr(0)},
                {"item_name", colStr(1)},
                {"optional_flag", sqlite3_column_int(stmt, 2) == 1},
                {"exec_status", colStr(3)},
                {"stimulus_valid", sqlite3_column_int(stmt, 4) == 1},
                {"functional_pass", sqlite3_column_int(stmt, 5) == 1},
                {"timing_outcome", colStr(6)},
                {"t_in_src_ms", sqlite3_column_int64(stmt, 7)},
                {"t_out_src_ms", sqlite3_column_int64(stmt, 8)},
                {"dt_observed_ms", sqlite3_column_double(stmt, 9)},
                {"dt_min_ms", sqlite3_column_double(stmt, 10)},
                {"dt_max_ms", sqlite3_column_double(stmt, 11)},
                {"biz_deadline_ms", sqlite3_column_double(stmt, 12)},
                {"late_recovered", sqlite3_column_int(stmt, 13) == 1},
                {"detail", colStr(14)},
                {"t_out_confirmed_src_ms", sqlite3_column_int64(stmt, 15)},
                {"t_in_approx_mode", colStr(16)},
                {"hold_required_ms", sqlite3_column_double(stmt, 17)},
                {"hold_achieved_ms", sqlite3_column_double(stmt, 18)},
                {"extended_observe_ms", sqlite3_column_double(stmt, 19)}
            });
        }
        sqlite3_finalize(stmt);
    }
    return arr;
}

}  // namespace thesis
