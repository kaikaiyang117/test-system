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
            passed_assertions INTEGER DEFAULT 0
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
    )SQL";

    if (!execSqlLocked(schema_sql)) return false;

    // Idempotent schema migration for existing SQLite databases
    ensureColumnExistsLocked("test_runs", "verdict_category", "TEXT DEFAULT 'SUT_VERDICT'");
    ensureColumnExistsLocked("test_runs", "verdict_code", "TEXT DEFAULT 'PASS_ON_TIME'");
    ensureColumnExistsLocked("assertion_results", "late_recovered", "INTEGER DEFAULT 0");
    ensureColumnExistsLocked("assertion_results", "outcome", "TEXT DEFAULT ''");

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
                            int64_t start_epoch_ms) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;
    const char* sql = "INSERT OR REPLACE INTO test_runs "
                      "(run_id, case_name, script_source, verdict, verdict_category, verdict_code, summary, start_epoch_ms) "
                      "VALUES (?, ?, ?, 'RUNNING', 'SUT_VERDICT', 'RUNNING', '测试正在执行', ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, case_name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, script_source.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 4, start_epoch_ms);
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
                      " ok, message, start_epoch_ms, end_epoch_ms, duration_ms, output_json) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        std::string run_id = s.value("run_id", "");
        std::string stage = s.value("stage", "");
        std::string step_id = s.value("step_id", "");
        std::string step_name = s.value("name", step_id);
        std::string node_name = s.value("node_name", "");
        std::string action = s.value("action", "command");
        if (s.value("category", "") == "fault") {
            action = "fault";
        }
        std::string path = s.value("path", "");
        int ok = s.value("ok", false) ? 1 : 0;
        std::string msg = s.value("message", "");
        int64_t t0 = s.value("start_epoch_ms", int64_t{0});
        int64_t t1 = s.value("end_epoch_ms", int64_t{0});
        double dur = s.value("duration_ms", 0.0);
        std::string out_j = s.contains("output") ? s["output"].dump() : "{}";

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
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void SqliteStore::insertAssertionResult(const nlohmann::json& a) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!db_) return;
    const char* sql = "INSERT INTO assertion_results "
                      "(run_id, stage, assertion_id, name, mode, expression, passed, late_recovered, outcome, "
                      " actual_value, expected_value, elapsed_ms, detail, timestamp_ms) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        std::string run_id = a.value("run_id", "");
        std::string stage = a.value("stage", "");
        std::string aid = a.value("assertion_id", "");
        std::string name = a.value("name", aid);
        std::string mode = a.value("mode", "immediate");
        std::string expr = a.value("expression", "");
        bool is_passed = a.value("passed", false);
        int passed = is_passed ? 1 : 0;
        int late_rec = a.value("late_recovered", false) ? 1 : 0;
        std::string outcome = a.value("outcome", is_passed ? "PASS_ON_TIME" : "FAIL_FUNCTIONAL");
        std::string actual = a.value("actual_value", "");
        std::string expected = a.value("expected_value", "");
        double elapsed = a.value("elapsed_ms", 0.0);
        std::string detail = a.value("detail", "");
        int64_t ts = a.value("timestamp_ms", int64_t{0});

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

nlohmann::json SqliteStore::listRuns(int limit) {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    if (!db_) return arr;

    const char* sql = "SELECT run_id, case_name, verdict, verdict_category, verdict_code, summary, "
                      "start_epoch_ms, end_epoch_ms, duration_ms, total_steps, passed_steps, "
                      "total_assertions, passed_assertions "
                      "FROM test_runs ORDER BY start_epoch_ms DESC LIMIT ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, limit);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            auto colStr = [&](int c) -> std::string {
                const unsigned char* p = sqlite3_column_text(stmt, c);
                return p ? reinterpret_cast<const char*>(p) : "";
            };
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
                {"passed_assertions", sqlite3_column_int(stmt, 12)}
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
                          "total_assertions, passed_assertions FROM test_runs WHERE run_id=?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            if (sqlite3_step(stmt) == SQLITE_ROW) {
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
                    {"passed_assertions", sqlite3_column_int(stmt, 13)}
                };
            }
            sqlite3_finalize(stmt);
        }
    }
    if (!out.contains("run")) return out;

    nlohmann::json steps = nlohmann::json::array();
    {
        const char* sql = "SELECT stage, step_id, step_name, node_name, action_type, target_path, "
                          "ok, message, start_epoch_ms, end_epoch_ms, duration_ms, output_json "
                          "FROM step_logs WHERE run_id=? ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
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
                    {"output_json", colStr(stmt, 11)}
                });
            }
            sqlite3_finalize(stmt);
        }
    }
    out["step_logs"] = std::move(steps);

    nlohmann::json assertions = nlohmann::json::array();
    {
        const char* sql = "SELECT stage, assertion_id, name, mode, expression, passed, late_recovered, outcome, "
                          "actual_value, expected_value, elapsed_ms, detail, timestamp_ms "
                          "FROM assertion_results WHERE run_id=? ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                bool is_passed = sqlite3_column_int(stmt, 5) == 1;
                bool late_rec = sqlite3_column_int(stmt, 6) == 1;
                std::string outcome = colStr(stmt, 7);
                if (outcome.empty()) {
                    outcome = is_passed ? "PASS_ON_TIME" : (late_rec ? "TIMEOUT_LATE_RECOVERY" : "FAIL_FUNCTIONAL");
                }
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
                    {"timestamp_ms", sqlite3_column_int64(stmt, 12)}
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
    return out;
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

}  // namespace thesis
