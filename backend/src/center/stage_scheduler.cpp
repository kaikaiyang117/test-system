#include "center/stage_scheduler.hpp"
#include <future>
#include <set>
#include <unordered_map>
#include "center/metric_analyzer.hpp"
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace thesis {

StageScheduler::StageScheduler(TaskDispatcher& dispatcher,
                               StepController& step_ctrl,
                               AssertionEvaluator& assertion_eval,
                               SampleAggregator& sample_agg,
                               SqliteStore& store,
                               WsPushServer& ws_server)
    : dispatcher_(dispatcher),
      step_ctrl_(step_ctrl),
      assertion_eval_(assertion_eval),
      sample_agg_(sample_agg),
      store_(store),
      ws_server_(ws_server),
      event_watcher_(dispatcher, assertion_eval, store, ws_server, 200) {
    event_watcher_.setStepStateCallback([this](const std::string& sid,
                                               const std::string& status,
                                               const std::string& detail) {
        updateStepState(sid, status, detail);
    });
    event_watcher_.setTriggerRecordedCallback([this](const std::string& wid, int64_t steady_ms) {
        timeline_.recordStepCompleted(wid, steady_ms);
    });
    event_watcher_.setStepResultCallback([this](const nlohmann::json& step_spec,
                                                const nlohmann::json& step_res) {
        std::string stg = step_res.value("stage", "");
        if (stg.empty()) {
            std::lock_guard<std::mutex> lk(run_ctx_mtx_);
            stg = active_stage_for_watcher_;
        }
        recordStepOutcome(stg, step_spec, step_res);
    });
    event_watcher_.setAssertionResultCallback([this](const nlohmann::json& assert_spec,
                                                     const nlohmann::json& assert_res) {
        std::string stg = assert_res.value("stage", "");
        if (stg.empty()) {
            std::lock_guard<std::mutex> lk(run_ctx_mtx_);
            stg = active_stage_for_watcher_;
        }
        recordAssertionOutcome(stg, assert_spec, assert_res);
    });
}

StageScheduler::~StageScheduler() {
    cancelActiveRun();
    if (worker_.joinable()) worker_.join();
}

nlohmann::json StageScheduler::startRun(const nlohmann::json& spec,
                                        const std::string& dsl_source,
                                        bool single_step_mode,
                                        const std::set<std::string>& breakpoints) {
    if (running_.load()) {
        return {{"ok", false}, {"error", "当前已有正在执行的测试任务，请等待完成或先取消"}};
    }
    if (worker_.joinable()) worker_.join();

    const std::string run_id = generateUniqueId("run");
    const std::string case_name = spec.value("case_name", "未命名测试用例");
    cancel_flag_.store(false);
    timeline_conflict_.store(false);
    timeline_.resetForNewRun();
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        run_ctx_ = RunExecutionContext{};
        active_stage_for_watcher_.clear();
    }
    running_.store(true);
    step_ctrl_.resetForNewRun(single_step_mode, breakpoints);
    const uint64_t plan_rev = dispatcher_.bumpPlanRevision();

    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_ = {
            {"run_id", run_id},
            {"case_name", case_name},
            {"plan_revision", plan_rev},
            {"running", true},
            {"current_stage", "环境准备"},
            {"current_step_id", ""},
            {"verdict", "RUNNING"},
            {"verdict_category", "SUT_VERDICT"},
            {"verdict_code", "RUNNING"},
            {"start_epoch_ms", nowEpochMs()},
            {"step_statuses", nlohmann::json::object()},
            {"branch_decisions", nlohmann::json::object()},
            {"stage_statuses", {
                {"环境准备", "pending"},
                {"测试执行", "pending"},
                {"环境清理", "pending"}
            }}
        };
    }

    worker_ = std::thread(&StageScheduler::executeRunThread, this, run_id, spec, dsl_source);
    return {{"ok", true}, {"run_id", run_id}, {"case_name", case_name}, {"plan_revision", plan_rev}};
}

bool StageScheduler::cancelActiveRun() {
    if (!running_.load()) return false;
    cancel_flag_.store(true);
    step_ctrl_.abortWait();
    dispatcher_.cancelAllRunningTasks(true);
    return true;
}

nlohmann::json StageScheduler::activeRunSnapshot() const {
    std::lock_guard<std::mutex> lk(state_mtx_);
    nlohmann::json snap = active_state_;
    snap["plan_revision"] = dispatcher_.currentPlanRevision();
    snap["debug"] = step_ctrl_.statusJson();
    return snap;
}

void StageScheduler::updateStepState(const std::string& step_id,
                                     const std::string& status,
                                     const std::string& detail) {
    nlohmann::json push;
    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["current_step_id"] = (status == "running") ? step_id : "";
        active_state_["step_statuses"][step_id] = {
            {"status", status},
            {"detail", detail},
            {"updated_ms", nowEpochMs()}
        };
        push = active_state_;
    }
    ws_server_.broadcastEvent("run_progress", push);
}

void StageScheduler::setFailureMessageIfEmpty(const std::string& msg, bool overwrite) {
    if (msg.empty()) return;
    std::lock_guard<std::mutex> lk(run_ctx_mtx_);
    if (overwrite || run_ctx_.failure_msg.empty()) {
        run_ctx_.failure_msg = msg;
    }
}

bool StageScheduler::isStepNodeOffline(const std::string& node_name,
                                       const nlohmann::json& step_res) const {
    if (step_res.value("ok", false)) return false;
    const std::string msg = step_res.value("message", "");
    if (msg.find("受控节点离线") != std::string::npos) {
        return true;
    }
    if (!node_name.empty() &&
        assertion_eval_.globalTree().hasNodeConfigured(node_name) &&
        !assertion_eval_.globalTree().isNodeOnline(node_name)) {
        return true;
    }
    return false;
}

bool StageScheduler::isAssertionNodeOffline(const nlohmann::json& assert_spec,
                                            const nlohmann::json& assert_res) const {
    if (assert_res.value("passed", false)) return false;
    std::set<std::string> refs;
    AssertionEvaluator::collectReferencedNodes(assert_spec, refs);
    for (const auto& nn : refs) {
        if (!nn.empty() &&
            assertion_eval_.globalTree().hasNodeConfigured(nn) &&
            !assertion_eval_.globalTree().isNodeOnline(nn)) {
            return true;
        }
    }
    return false;
}

void StageScheduler::recordStepOutcome(const std::string& stage_name,
                                       const nlohmann::json& step_spec,
                                       const nlohmann::json& step_res) {
    const bool ok = step_res.value("ok", false);
    const std::string sid = step_spec.value("step_id", step_res.value("step_id", ""));
    const std::string node_name = step_spec.value("node_name", step_res.value("node_name", ""));

    if (ok && !sid.empty()) {
        timeline_.recordStepCompleted(sid);
    }

    const bool offline = !ok && isStepNodeOffline(node_name, step_res);
    std::lock_guard<std::mutex> lk(run_ctx_mtx_);
    ++run_ctx_.total_steps;
    if (ok) {
        ++run_ctx_.passed_steps;
        return;
    }

    if (stage_name == "环境准备") {
        ++run_ctx_.setup_failures;
    } else if (stage_name == "测试执行") {
        if (offline) {
            run_ctx_.exec_node_offline = true;
        } else {
            run_ctx_.exec_hard_step_failed = true;
        }
    }
    if (stage_name != "环境清理" && run_ctx_.failure_msg.empty()) {
        run_ctx_.failure_msg = step_res.value("message", "步骤执行失败");
    }
}

void StageScheduler::recordAssertionOutcome(const std::string& stage_name,
                                            const nlohmann::json& assert_spec,
                                            const nlohmann::json& assert_res) {
    const bool ok = assert_res.value("passed", false);
    const bool late_rec = assert_res.value("late_recovered", false);
    const std::string sid = assert_spec.value("step_id", assert_res.value("assertion_id", ""));

    if (ok && !sid.empty()) {
        timeline_.recordStepCompleted(sid);
    }

    const bool offline = !ok && isAssertionNodeOffline(assert_spec, assert_res);
    std::lock_guard<std::mutex> lk(run_ctx_mtx_);
    ++run_ctx_.total_assertions;
    if (ok) {
        ++run_ctx_.passed_assertions;
        return;
    }

    if (stage_name == "环境准备") {
        ++run_ctx_.setup_failures;
    } else if (stage_name == "测试执行") {
        if (offline) {
            run_ctx_.exec_node_offline = true;
        }
        ++run_ctx_.exec_failed_assertions;
        if (late_rec) {
            ++run_ctx_.exec_late_recovered_assertions;
        }
    }
    if (stage_name != "环境清理" && run_ctx_.failure_msg.empty()) {
        run_ctx_.failure_msg = assert_res.value("detail", "断言未通过");
    }
}

bool StageScheduler::checkAndRecordTimelineWindow(const std::string& run_id,
                                                  const std::string& stage_name,
                                                  const nlohmann::json& item,
                                                  bool& should_skip_optional) {
    should_skip_optional = false;
    if (!item.is_object() || !item.contains("time_window") || !item["time_window"].is_object()) {
        return true;
    }

    const std::string sid = item.value("step_id", "S");
    const std::string sname = item.value("name", sid);
    updateStepState(sid, "running", "检查相对时间窗口约束");

    const int64_t t0_epoch = nowEpochMs();
    auto tw_res = timeline_.awaitAndValidateWindow(item, cancel_flag_);
    if (tw_res.status == TimelineStatus::OK) {
        return true;
    }

    if (tw_res.status == TimelineStatus::CANCELLED) {
        setFailureMessageIfEmpty(tw_res.message);
        updateStepState(sid, "failed", tw_res.message);
        return false;
    }

    // TimelineStatus::MISSING_DEPENDENCY or TimelineStatus::EXCEEDED_UPPER
    store_.insertStepLog({
        {"run_id", run_id},
        {"stage", stage_name},
        {"step_id", sid},
        {"name", sname},
        {"node_name", item.value("node_name", "中心控制端")},
        {"action", "timeline_violation"},
        {"path", item.value("path", "")},
        {"ok", false},
        {"message", tw_res.message},
        {"start_epoch_ms", t0_epoch},
        {"end_epoch_ms", nowEpochMs()},
        {"duration_ms", static_cast<double>(tw_res.waited_ms)},
        {"output", {
            {"anchor_elapsed_ms", tw_res.anchor_elapsed_ms},
            {"at_least_ms", tw_res.at_least_ms},
            {"at_most_ms", tw_res.at_most_ms},
            {"after_step_id", tw_res.after_step_id}
        }}
    });
    updateStepState(sid, "failed", tw_res.message);

    const bool is_optional = item.value("optional", false);
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        ++run_ctx_.total_steps;
        if (!is_optional) {
            run_ctx_.timeline_conflict = true;
            run_ctx_.failure_msg = tw_res.message;
        }
    }

    if (is_optional) {
        should_skip_optional = true;
        LOG_WARN("StageScheduler", "可选步骤 [" + sid + "] 时序超界已跳过: " + tw_res.message);
        return true;
    }

    timeline_conflict_.store(true);
    LOG_WARN("StageScheduler",
             "必选步骤 [" + sid + "] 触发时序冲突终止，停止当前阶段后续写操作并转入环境清理: " +
             tw_res.message);
    return false;
}

bool StageScheduler::executeItemsRecursive(const std::string& run_id,
                                           const std::string& stage_name,
                                           const nlohmann::json& items,
                                           bool is_teardown) {
    bool block_ok = true;
    if (!items.is_array()) return true;

    for (const auto& item : items) {
        if (!is_teardown && cancel_flag_.load()) {
            block_ok = false;
            setFailureMessageIfEmpty("用户主动取消测试执行");
            break;
        }
        if (!is_teardown && timeline_conflict_.load()) {
            block_ok = false;
            break;
        }

        const std::string sid = item.value("step_id", "S");
        const std::string sname = item.value("name", sid);
        const std::string itype = item.value("type", "step");

        if (!is_teardown) {
            if (!step_ctrl_.gateBeforeStep(run_id, stage_name, sid, sname)) {
                block_ok = false;
                setFailureMessageIfEmpty("断点等待期间任务被取消");
                break;
            }

            bool skip_opt = false;
            if (!checkAndRecordTimelineWindow(run_id, stage_name, item, skip_opt)) {
                block_ok = false;
                break;
            }
            if (skip_opt) {
                continue;
            }
        }

        if (itype == "if_branch") {
            updateStepState(sid, "running", "正在刷新跨节点快照并求值分支条件");
            const int64_t t0 = nowEpochMs();
            const int64_t s0 = nowSteadyUs();

            // Refresh snapshots of all referenced nodes before evaluating condition
            std::string cond_detail;
            bool cond_met = assertion_eval_.evaluateConditionNow(item, cond_detail, true);
            const std::string branch_key = cond_met ? "then" : "else";
            const std::string edge_label = cond_met ? "满足" : "不满足";
            const double eval_ms = static_cast<double>(nowSteadyUs() - s0) / 1000.0;

            {
                std::lock_guard<std::mutex> lk(state_mtx_);
                active_state_["branch_decisions"][sid] = {
                    {"condition_met", cond_met},
                    {"branch", branch_key},
                    {"edge_label", edge_label},
                    {"detail", cond_detail}
                };
            }

            std::string decision_msg = std::string(cond_met ? "[条件满足 -> 真分支] " : "[条件不满足 -> 假分支] ") + cond_detail;
            store_.insertStepLog({
                {"run_id", run_id},
                {"stage", stage_name},
                {"step_id", sid},
                {"name", sname},
                {"node_name", item.value("node_name", "中心控制端")},
                {"action", "if_branch"},
                {"path", item.value("path", "")},
                {"ok", true},
                {"message", decision_msg},
                {"start_epoch_ms", t0},
                {"end_epoch_ms", nowEpochMs()},
                {"duration_ms", eval_ms}
            });

            updateStepState(sid, "passed", decision_msg);
            ws_server_.broadcastEvent("branch_selected", {
                {"run_id", run_id},
                {"stage", stage_name},
                {"step_id", sid},
                {"condition_met", cond_met},
                {"branch", branch_key},
                {"edge_label", edge_label},
                {"detail", cond_detail}
            });

            const auto& chosen_items = cond_met
                ? item.value("then_items", nlohmann::json::array())
                : item.value("else_items", nlohmann::json::array());

            bool sub_ok = executeItemsRecursive(run_id, stage_name, chosen_items, is_teardown);

            updateStepState("JOIN_" + sid, sub_ok ? "passed" : "failed",
                            "分支汇合 (" + edge_label + ")");

            if (sub_ok) {
                timeline_.recordStepCompleted(sid);
            } else {
                block_ok = false;
                if (stage_name == "环境准备" || (!is_teardown && timeline_conflict_.load())) break;
            }
            continue;
        }

        if (itype == "parallel" && item.contains("branches") && item["branches"].is_array()) {
            const auto& branches = item["branches"];
            for (const auto& br : branches) {
                updateStepState(br.value("step_id", sid), "running");
            }

            std::atomic<bool> par_ok{true};
            std::vector<std::future<void>> workers;
            for (const auto& br : branches) {
                workers.push_back(std::async(std::launch::async, [&, br]() {
                    const std::string bid = br.value("step_id", sid);
                    if (!is_teardown) {
                        bool skip_opt = false;
                        if (!checkAndRecordTimelineWindow(run_id, stage_name, br, skip_opt)) {
                            par_ok.store(false);
                            return;
                        }
                        if (skip_opt) {
                            return;
                        }
                    }

                    if (br.value("type", "step") == "assertion") {
                        auto ares = assertion_eval_.evaluate(run_id, stage_name, br, cancel_flag_);
                        store_.insertAssertionResult(ares);
                        ws_server_.broadcastEvent("assertion_result", ares);
                        bool ok = ares.value("passed", false);
                        updateStepState(bid, ok ? "passed" : "failed", ares.value("detail", ""));
                        recordAssertionOutcome(stage_name, br, ares);
                        if (!ok) par_ok.store(false);
                    } else {
                        auto sres = dispatcher_.dispatchNodeStep(
                            run_id, stage_name, br.value("node_name", ""), br);
                        store_.insertStepLog(sres);
                        bool ok = sres.value("ok", false);
                        updateStepState(bid, ok ? "passed" : "failed", sres.value("message", ""));
                        recordStepOutcome(stage_name, br, sres);
                        if (!ok) par_ok.store(false);
                    }
                }));
            }
            for (auto& w : workers) w.get();

            if (par_ok.load()) {
                timeline_.recordStepCompleted(sid);
            } else {
                block_ok = false;
                if (stage_name == "环境准备" || (!is_teardown && timeline_conflict_.load())) break;
            }
            continue;
        }

        if (itype == "assertion") {
            updateStepState(sid, "running");
            auto ares = assertion_eval_.evaluate(run_id, stage_name, item, cancel_flag_);
            store_.insertAssertionResult(ares);
            ws_server_.broadcastEvent("assertion_result", ares);
            bool ok = ares.value("passed", false);
            updateStepState(sid, ok ? "passed" : "failed", ares.value("detail", ""));
            recordAssertionOutcome(stage_name, item, ares);
            if (!ok) {
                block_ok = false;
                if (stage_name == "环境准备") break;
            }
            continue;
        }

        // Standard single-node step
        updateStepState(sid, "running");
        auto sres = dispatcher_.dispatchNodeStep(run_id, stage_name, item.value("node_name", ""), item);
        store_.insertStepLog(sres);
        bool ok = sres.value("ok", false);
        updateStepState(sid, ok ? "passed" : "failed", sres.value("message", ""));
        recordStepOutcome(stage_name, item, sres);
        if (!ok) {
            block_ok = false;
            if (stage_name == "环境准备") break;
        }
    }

    return block_ok;
}

bool StageScheduler::runStageItems(const std::string& run_id,
                                   const std::string& stage_name,
                                   const nlohmann::json& items,
                                   const nlohmann::json& sampling_rules,
                                   const nlohmann::json& event_watchers) {
    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["current_stage"] = stage_name;
        active_state_["stage_statuses"][stage_name] = "running";
    }
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        active_stage_for_watcher_ = stage_name;
    }
    timeline_.beginStage(stage_name);
    ws_server_.broadcastEvent("run_progress", activeRunSnapshot());
    LOG_INFO("StageScheduler", ">>> 进入阶段 [" + stage_name + "] (run=" + run_id + ")");

    // Apply stage-level periodic sampling rules
    struct NodeSampleSpec {
        int interval_ms = 500;
        int batch_size = 0;
        std::vector<std::string> paths;
    };
    std::unordered_map<std::string, NodeSampleSpec> per_node_samples;
    for (const auto& sr : sampling_rules) {
        if (sr.value("stage", "") != stage_name) continue;
        int iv = sr.value("interval_ms", 500);
        int bs = (sr.contains("batch_size") && sr["batch_size"].is_number_integer())
            ? sr["batch_size"].get<int>()
            : 0;
        std::vector<std::string> all_paths;
        for (const auto& p : sr.value("paths", nlohmann::json::array())) {
            if (p.is_string()) all_paths.push_back(p.get<std::string>());
        }
        for (const auto& n : sr.value("nodes", nlohmann::json::array())) {
            if (!n.is_string()) continue;
            std::string node_name = n.get<std::string>();
            auto& bucket = per_node_samples[node_name];
            bucket.interval_ms = iv;
            if (bs > 0) bucket.batch_size = bs;
            for (const auto& p : all_paths) {
                std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(p);
                if (owner.empty() || owner == node_name) {
                    bucket.paths.push_back(p);
                }
            }
        }
    }
    for (const auto& [node_name, spec_item] : per_node_samples) {
        if (!spec_item.paths.empty()) {
            nlohmann::json cfg = {
                {"enable", true},
                {"run_id", run_id},
                {"stage", stage_name},
                {"interval_ms", spec_item.interval_ms},
                {"paths", spec_item.paths}
            };
            if (spec_item.batch_size > 0) {
                cfg["batch_size"] = spec_item.batch_size;
            }
            dispatcher_.configureNodeSampling(node_name, cfg);
        }
    }

    const bool is_teardown = (stage_name == "环境清理");
    if (!is_teardown) {
        event_watcher_.startStageWatchers(run_id, stage_name, event_watchers, cancel_flag_);
    }

    bool stage_ok = executeItemsRecursive(run_id, stage_name, items, is_teardown);

    // Gracefully wait for already-triggered in-flight watcher actions and unregister stage watchers
    event_watcher_.stopStageWatchers();

    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        if (stage_name == "环境准备" && (run_ctx_.setup_failures > 0 || run_ctx_.timeline_conflict)) {
            stage_ok = false;
        } else if (stage_name == "测试执行" &&
                   (run_ctx_.exec_hard_step_failed || run_ctx_.exec_failed_assertions > 0 ||
                    run_ctx_.exec_node_offline || run_ctx_.timeline_conflict)) {
            stage_ok = false;
        }
    }

    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["stage_statuses"][stage_name] = stage_ok ? "passed" : "failed";
    }
    ws_server_.broadcastEvent("run_progress", activeRunSnapshot());
    return stage_ok;
}

void StageScheduler::executeRunThread(std::string run_id, nlohmann::json spec, std::string dsl_source) {
    const std::string case_name = spec.value("case_name", "未命名测试用例");
    const int64_t start_epoch = nowEpochMs();
    const int64_t start_steady = nowSteadyUs();

    store_.createRun(run_id, case_name, dsl_source, start_epoch);
    sample_agg_.bindActiveRun(run_id, start_epoch);

    const auto stages = spec.value("stages", nlohmann::json::object());
    const auto sampling_rules = spec.value("sampling_rules", nlohmann::json::array());
    const auto event_watchers = spec.value("event_watchers", nlohmann::json::array());

    // Stage 1: 环境准备
    bool setup_ok = runStageItems(
        run_id, "环境准备",
        stages.value("环境准备", nlohmann::json::array()),
        sampling_rules,
        event_watchers);

    bool exec_ok = true;
    if (!setup_ok) {
        {
            std::lock_guard<std::mutex> lk(state_mtx_);
            active_state_["stage_statuses"]["测试执行"] = "skipped";
        }
        std::string fmsg;
        {
            std::lock_guard<std::mutex> lk(run_ctx_mtx_);
            fmsg = run_ctx_.failure_msg;
        }
        LOG_WARN("StageScheduler", "环境准备未通过，跳过测试执行阶段并直接进入环境清理: " + fmsg);
    } else if (!cancel_flag_.load() && !timeline_conflict_.load()) {
        // Stage 2: 测试执行
        exec_ok = runStageItems(
            run_id, "测试执行",
            stages.value("测试执行", nlohmann::json::array()),
            sampling_rules,
            event_watchers);
    }

    // Synchronously stop & flush active stage sampling before teardown
    dispatcher_.stopAllNodesSampling();

    // Stage 3: 环境清理 (ALWAYS runs even on setup error, timeline conflict, test failure, or cancellation!)
    bool td_ok = runStageItems(
        run_id, "环境清理",
        stages.value("环境清理", nlohmann::json::array()),
        sampling_rules,
        nlohmann::json::array());

    // Ensure any sampling configured during teardown is also synchronously stopped & persisted before clearActiveRun
    dispatcher_.stopAllNodesSampling();
    sample_agg_.clearActiveRun();
    const nlohmann::json computed_metrics =
        MetricAnalyzer::analyzeAndPersist(run_id, store_, assertion_eval_.globalTree().getClusterConfigJson());

    RunExecutionContext ctx_snap;
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        ctx_snap = run_ctx_;
    }

    std::string verdict = "PASS";
    std::string verdict_category = "SUT_VERDICT";
    std::string verdict_code = "PASS_ON_TIME";
    std::string failure_msg = ctx_snap.failure_msg;

    if (cancel_flag_.load()) {
        verdict = "CANCELLED";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = "USER_CANCELLED";
    } else if (timeline_conflict_.load() || ctx_snap.timeline_conflict) {
        verdict = "FAIL";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = "TIMELINE_CONFLICT";
    } else if (!setup_ok) {
        verdict = "ENV_ERROR";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = "ENV_SETUP_FAILED";
    } else if (ctx_snap.exec_node_offline) {
        verdict = "FAIL";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = "NODE_OFFLINE";
    } else if (!exec_ok || ctx_snap.exec_hard_step_failed || ctx_snap.exec_failed_assertions > 0) {
        verdict = "FAIL";
        verdict_category = "SUT_VERDICT";
        if (!ctx_snap.exec_hard_step_failed &&
            ctx_snap.exec_failed_assertions > 0 &&
            ctx_snap.exec_late_recovered_assertions == ctx_snap.exec_failed_assertions) {
            verdict_code = "FAIL_TIMEOUT_LATE";
        } else {
            verdict_code = "FAIL_FUNCTIONAL";
        }
    } else if (!td_ok) {
        verdict = "ENV_ERROR";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = "ENV_SETUP_FAILED";
        if (failure_msg.empty()) failure_msg = "环境清理阶段出现异常";
    }

    const int64_t end_epoch = nowEpochMs();
    const double duration_ms = static_cast<double>(nowSteadyUs() - start_steady) / 1000.0;
    std::string summary;
    if (verdict_code == "PASS_ON_TIME") {
        summary = "测试通过 (" +
                  std::string("步骤 ") + std::to_string(ctx_snap.passed_steps) + "/" + std::to_string(ctx_snap.total_steps) +
                  ", 断言 " + std::to_string(ctx_snap.passed_assertions) + "/" + std::to_string(ctx_snap.total_assertions) + ")";
    } else if (verdict_code == "USER_CANCELLED") {
        summary = "测试已取消 [USER_CANCELLED]: " + (failure_msg.empty() ? "用户手动终止" : failure_msg);
    } else if (verdict_code == "TIMELINE_CONFLICT") {
        summary = "测试时序冲突 [TIMELINE_CONFLICT]: " + failure_msg;
    } else if (verdict_code == "ENV_SETUP_FAILED") {
        summary = "环境异常 [ENV_SETUP_FAILED]: " + failure_msg;
    } else if (verdict_code == "NODE_OFFLINE") {
        summary = "受控节点离线异常 [NODE_OFFLINE]: " + failure_msg;
    } else if (verdict_code == "FAIL_TIMEOUT_LATE") {
        summary = "业务超时后晚恢复 [FAIL_TIMEOUT_LATE]: " + failure_msg;
    } else {
        summary = "测试未通过 [FAIL_FUNCTIONAL]: " + failure_msg;
    }

    store_.finishRun(run_id, verdict, summary, end_epoch, duration_ms,
                     ctx_snap.total_steps, ctx_snap.passed_steps,
                     ctx_snap.total_assertions, ctx_snap.passed_assertions,
                     verdict_category, verdict_code);

    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["running"] = false;
        active_state_["verdict"] = verdict;
        active_state_["verdict_category"] = verdict_category;
        active_state_["verdict_code"] = verdict_code;
        active_state_["summary"] = summary;
        active_state_["end_epoch_ms"] = end_epoch;
        active_state_["duration_ms"] = duration_ms;
        active_state_["total_steps"] = ctx_snap.total_steps;
        active_state_["passed_steps"] = ctx_snap.passed_steps;
        active_state_["total_assertions"] = ctx_snap.total_assertions;
        active_state_["passed_assertions"] = ctx_snap.passed_assertions;
        active_state_["computed_metrics"] = computed_metrics;
    }

    LOG_INFO("StageScheduler",
             "<<< 测试运行结束 [" + run_id + "] 结论=" + verdict +
             " (" + verdict_category + "/" + verdict_code + ") | " + summary);
    ws_server_.broadcastEvent("run_finished", activeRunSnapshot());
    running_.store(false);
}

}  // namespace thesis
