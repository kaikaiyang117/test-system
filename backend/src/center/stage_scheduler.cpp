#include "center/stage_scheduler.hpp"
#include <future>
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
      ws_server_(ws_server) {}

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
    running_.store(true);
    step_ctrl_.resetForNewRun(single_step_mode, breakpoints);

    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_ = {
            {"run_id", run_id},
            {"case_name", case_name},
            {"running", true},
            {"current_stage", "环境准备"},
            {"current_step_id", ""},
            {"verdict", "RUNNING"},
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
    return {{"ok", true}, {"run_id", run_id}, {"case_name", case_name}};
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

bool StageScheduler::executeItemsRecursive(const std::string& run_id,
                                           const std::string& stage_name,
                                           const nlohmann::json& items,
                                           bool is_teardown,
                                           int& total_steps,
                                           int& passed_steps,
                                           int& total_assertions,
                                           int& passed_assertions,
                                           std::string& first_failure_msg) {
    bool block_ok = true;
    if (!items.is_array()) return true;

    for (const auto& item : items) {
        if (!is_teardown && cancel_flag_.load()) {
            block_ok = false;
            if (first_failure_msg.empty()) first_failure_msg = "用户主动取消测试执行";
            break;
        }

        const std::string sid = item.value("step_id", "S");
        const std::string sname = item.value("name", sid);
        const std::string itype = item.value("type", "step");

        if (!is_teardown) {
            if (!step_ctrl_.gateBeforeStep(run_id, stage_name, sid, sname)) {
                block_ok = false;
                if (first_failure_msg.empty()) first_failure_msg = "断点等待期间任务被取消";
                break;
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

            bool sub_ok = executeItemsRecursive(
                run_id, stage_name, chosen_items, is_teardown,
                total_steps, passed_steps, total_assertions, passed_assertions, first_failure_msg);

            updateStepState("JOIN_" + sid, sub_ok ? "passed" : "failed",
                            "分支汇合 (" + edge_label + ")");

            if (!sub_ok) {
                block_ok = false;
                if (stage_name == "环境准备") break;
            }
            continue;
        }

        if (itype == "parallel" && item.contains("branches") && item["branches"].is_array()) {
            const auto& branches = item["branches"];
            for (const auto& br : branches) {
                updateStepState(br.value("step_id", sid), "running");
            }

            std::vector<std::future<void>> workers;
            std::mutex par_mtx;
            for (const auto& br : branches) {
                workers.push_back(std::async(std::launch::async, [&, br]() {
                    const std::string bid = br.value("step_id", sid);
                    if (br.value("type", "step") == "assertion") {
                        auto ares = assertion_eval_.evaluate(run_id, stage_name, br, cancel_flag_);
                        store_.insertAssertionResult(ares);
                        ws_server_.broadcastEvent("assertion_result", ares);
                        bool ok = ares.value("passed", false);
                        updateStepState(bid, ok ? "passed" : "failed", ares.value("detail", ""));
                        std::lock_guard<std::mutex> lk(par_mtx);
                        ++total_assertions;
                        if (ok) ++passed_assertions;
                        else {
                            block_ok = false;
                            if (first_failure_msg.empty()) first_failure_msg = ares.value("detail", "断言未通过");
                        }
                    } else {
                        auto sres = dispatcher_.dispatchNodeStep(
                            run_id, stage_name, br.value("node_name", ""), br);
                        store_.insertStepLog(sres);
                        bool ok = sres.value("ok", false);
                        updateStepState(bid, ok ? "passed" : "failed", sres.value("message", ""));
                        std::lock_guard<std::mutex> lk(par_mtx);
                        ++total_steps;
                        if (ok) ++passed_steps;
                        else {
                            block_ok = false;
                            if (first_failure_msg.empty()) first_failure_msg = sres.value("message", "并发步骤失败");
                        }
                    }
                }));
            }
            for (auto& w : workers) w.get();
            if (!block_ok && stage_name == "环境准备") break;
            continue;
        }

        if (itype == "assertion") {
            updateStepState(sid, "running");
            ++total_assertions;
            auto ares = assertion_eval_.evaluate(run_id, stage_name, item, cancel_flag_);
            store_.insertAssertionResult(ares);
            ws_server_.broadcastEvent("assertion_result", ares);
            bool ok = ares.value("passed", false);
            if (ok) {
                ++passed_assertions;
                updateStepState(sid, "passed", ares.value("detail", ""));
            } else {
                block_ok = false;
                if (first_failure_msg.empty()) first_failure_msg = ares.value("detail", "断言失败");
                updateStepState(sid, "failed", ares.value("detail", ""));
                if (stage_name == "环境准备") break;
            }
            continue;
        }

        // Standard single-node step
        updateStepState(sid, "running");
        ++total_steps;
        auto sres = dispatcher_.dispatchNodeStep(run_id, stage_name, item.value("node_name", ""), item);
        store_.insertStepLog(sres);
        bool ok = sres.value("ok", false);
        if (ok) {
            ++passed_steps;
            updateStepState(sid, "passed", sres.value("message", ""));
        } else {
            block_ok = false;
            if (first_failure_msg.empty()) first_failure_msg = sres.value("message", "步骤执行失败");
            updateStepState(sid, "failed", sres.value("message", ""));
            if (stage_name == "环境准备") break;
        }
    }

    return block_ok;
}

bool StageScheduler::runStageItems(const std::string& run_id,
                                   const std::string& stage_name,
                                   const nlohmann::json& items,
                                   const nlohmann::json& sampling_rules,
                                   int& total_steps,
                                   int& passed_steps,
                                   int& total_assertions,
                                   int& passed_assertions,
                                   std::string& first_failure_msg) {
    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["current_stage"] = stage_name;
        active_state_["stage_statuses"][stage_name] = "running";
    }
    ws_server_.broadcastEvent("run_progress", activeRunSnapshot());
    LOG_INFO("StageScheduler", ">>> 进入阶段 [" + stage_name + "] (run=" + run_id + ")");

    // Apply stage-level periodic sampling rules
    std::unordered_map<std::string, std::pair<int, std::vector<std::string>>> per_node_samples;
    for (const auto& sr : sampling_rules) {
        if (sr.value("stage", "") != stage_name) continue;
        int iv = sr.value("interval_ms", 500);
        std::vector<std::string> all_paths;
        for (const auto& p : sr.value("paths", nlohmann::json::array())) {
            if (p.is_string()) all_paths.push_back(p.get<std::string>());
        }
        for (const auto& n : sr.value("nodes", nlohmann::json::array())) {
            if (!n.is_string()) continue;
            std::string node_name = n.get<std::string>();
            auto& bucket = per_node_samples[node_name];
            bucket.first = iv;
            for (const auto& p : all_paths) {
                std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(p);
                if (owner.empty() || owner == node_name) {
                    bucket.second.push_back(p);
                }
            }
        }
    }
    for (const auto& [node_name, spec_pair] : per_node_samples) {
        if (!spec_pair.second.empty()) {
            dispatcher_.configureNodeSampling(node_name, {
                {"enable", true},
                {"run_id", run_id},
                {"stage", stage_name},
                {"interval_ms", spec_pair.first},
                {"paths", spec_pair.second}
            });
        }
    }

    const bool is_teardown = (stage_name == "环境清理");
    bool stage_ok = executeItemsRecursive(
        run_id, stage_name, items, is_teardown,
        total_steps, passed_steps, total_assertions, passed_assertions, first_failure_msg);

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

    int total_steps = 0, passed_steps = 0;
    int total_assertions = 0, passed_assertions = 0;
    std::string failure_msg;
    std::string verdict = "PASS";

    // Stage 1: 环境准备
    bool setup_ok = runStageItems(
        run_id, "环境准备",
        stages.value("环境准备", nlohmann::json::array()),
        sampling_rules,
        total_steps, passed_steps, total_assertions, passed_assertions, failure_msg);

    if (!setup_ok) {
        verdict = cancel_flag_.load() ? "CANCELLED" : "ENV_ERROR";
        {
            std::lock_guard<std::mutex> lk(state_mtx_);
            active_state_["stage_statuses"]["测试执行"] = "skipped";
        }
        LOG_WARN("StageScheduler", "环境准备未通过，跳过测试执行阶段并直接进入环境清理: " + failure_msg);
    } else if (!cancel_flag_.load()) {
        // Stage 2: 测试执行
        bool exec_ok = runStageItems(
            run_id, "测试执行",
            stages.value("测试执行", nlohmann::json::array()),
            sampling_rules,
            total_steps, passed_steps, total_assertions, passed_assertions, failure_msg);
        if (!exec_ok) {
            verdict = cancel_flag_.load() ? "CANCELLED" : "FAIL";
        }
    } else {
        verdict = "CANCELLED";
    }

    // Stop sampling before teardown
    dispatcher_.stopAllNodesSampling();

    // Stage 3: 环境清理 (ALWAYS runs even on setup error, test failure, or cancellation!)
    std::string teardown_err;
    bool td_ok = runStageItems(
        run_id, "环境清理",
        stages.value("环境清理", nlohmann::json::array()),
        nlohmann::json::array(),
        total_steps, passed_steps, total_assertions, passed_assertions, teardown_err);

    if (!td_ok && verdict == "PASS") {
        verdict = "ENV_ERROR";
        failure_msg = "环境清理阶段出现异常: " + teardown_err;
    }

    sample_agg_.clearActiveRun();
    const nlohmann::json computed_metrics = MetricAnalyzer::analyzeAndPersist(run_id, store_);

    const int64_t end_epoch = nowEpochMs();
    const double duration_ms = static_cast<double>(nowSteadyUs() - start_steady) / 1000.0;
    std::string summary;
    if (verdict == "PASS") {
        summary = "测试通过 (步骤 " + std::to_string(passed_steps) + "/" + std::to_string(total_steps) +
                  ", 断言 " + std::to_string(passed_assertions) + "/" + std::to_string(total_assertions) + ")";
    } else if (verdict == "ENV_ERROR") {
        summary = "环境异常: " + failure_msg;
    } else if (verdict == "CANCELLED") {
        summary = "测试已取消: " + (failure_msg.empty() ? "用户手动终止" : failure_msg);
    } else {
        summary = "测试未通过: " + failure_msg;
    }

    store_.finishRun(run_id, verdict, summary, end_epoch, duration_ms,
                     total_steps, passed_steps, total_assertions, passed_assertions);

    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["running"] = false;
        active_state_["verdict"] = verdict;
        active_state_["summary"] = summary;
        active_state_["end_epoch_ms"] = end_epoch;
        active_state_["duration_ms"] = duration_ms;
        active_state_["total_steps"] = total_steps;
        active_state_["passed_steps"] = passed_steps;
        active_state_["total_assertions"] = total_assertions;
        active_state_["passed_assertions"] = passed_assertions;
        active_state_["computed_metrics"] = computed_metrics;
    }

    LOG_INFO("StageScheduler", "<<< 测试运行结束 [" + run_id + "] 结论=" + verdict + " | " + summary);
    ws_server_.broadcastEvent("run_finished", activeRunSnapshot());
    running_.store(false);
}

}  // namespace thesis
