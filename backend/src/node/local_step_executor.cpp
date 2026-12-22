#include "node/local_step_executor.hpp"
#include <cmath>
#include <sstream>
#include <thread>
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {

std::string toScalarStr(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
    }
    if (v.is_null()) return "";
    return v.dump();
}

bool tryToDouble(const nlohmann::json& v, double& out) {
    if (v.is_number()) {
        out = v.get<double>();
        return true;
    }
    if (v.is_boolean()) {
        out = v.get<bool>() ? 1.0 : 0.0;
        return true;
    }
    if (v.is_string()) {
        const std::string s = v.get<std::string>();
        if (s == "true") { out = 1.0; return true; }
        if (s == "false") { out = 0.0; return true; }
        try {
            std::size_t idx = 0;
            double d = std::stod(s, &idx);
            if (idx == s.size()) {
                out = d;
                return true;
            }
        } catch (...) {
        }
    }
    return false;
}

}  // namespace

LocalStepExecutor::LocalStepExecutor(const std::string& node_name,
                                     ResourceTree& tree,
                                     FaultRecoveryTimer& fault_timer)
    : node_name_(node_name), tree_(tree), fault_timer_(fault_timer) {}

void LocalStepExecutor::cancelActiveExecution(bool recover_faults) {
    cancel_requested_.store(true);
    if (recover_faults) {
        fault_timer_.recoverAllActiveFaults("收到取消任务指令");
    }
}

bool LocalStepExecutor::evaluateSimpleCondition(const ResourceTree& tree,
                                                const std::string& path,
                                                const std::string& op,
                                                const nlohmann::json& expected) {
    auto actual_opt = tree.readValueByQuery(path);
    if (!actual_opt.has_value()) return false;
    const auto& actual = *actual_opt;

    double a_num = 0.0, e_num = 0.0;
    bool both_num = tryToDouble(actual, a_num) && tryToDouble(expected, e_num);

    if (op == "==" || op == "=") {
        if (both_num) return std::fabs(a_num - e_num) < 1e-6;
        return toScalarStr(actual) == toScalarStr(expected);
    }
    if (op == "!=") {
        if (both_num) return std::fabs(a_num - e_num) >= 1e-6;
        return toScalarStr(actual) != toScalarStr(expected);
    }
    if (op == "contains") {
        return toScalarStr(actual).find(toScalarStr(expected)) != std::string::npos;
    }
    if (both_num) {
        if (op == ">")  return a_num > e_num;
        if (op == ">=") return a_num >= e_num;
        if (op == "<")  return a_num < e_num;
        if (op == "<=") return a_num <= e_num;
    }
    return false;
}

nlohmann::json LocalStepExecutor::executeStepsPayload(const nlohmann::json& payload) {
    cancel_requested_.store(false);
    const std::string run_id = payload.value("run_id", "");
    const std::string stage = payload.value("stage", "测试执行");

    if (payload.contains("step") && payload["step"].is_object()) {
        return executeSingleStep(payload["step"], run_id, stage);
    }

    nlohmann::json step_results = nlohmann::json::array();
    bool all_ok = true;
    std::string last_msg = "步骤组执行完成";
    const int64_t t0 = nowEpochMs();
    const int64_t s0 = nowSteadyUs();

    if (payload.contains("steps") && payload["steps"].is_array()) {
        for (const auto& st : payload["steps"]) {
            if (cancel_requested_.load()) {
                all_ok = false;
                last_msg = "节点步骤被取消";
                break;
            }
            auto r = executeSingleStep(st, run_id, stage);
            step_results.push_back(r);
            if (!r.value("ok", false)) {
                all_ok = false;
                last_msg = r.value("message", "步骤执行失败");
                if (st.value("abort_on_fail", true)) break;
            }
        }
    }

    return {
        {"run_id", run_id},
        {"stage", stage},
        {"node_name", node_name_},
        {"ok", all_ok},
        {"message", last_msg},
        {"start_epoch_ms", t0},
        {"end_epoch_ms", nowEpochMs()},
        {"duration_ms", static_cast<double>(nowSteadyUs() - s0) / 1000.0},
        {"step_results", std::move(step_results)}
    };
}

nlohmann::json LocalStepExecutor::executeSingleStep(const nlohmann::json& step,
                                                    const std::string& run_id,
                                                    const std::string& stage) {
    const std::string step_id = step.value("step_id", generateUniqueId("step"));
    const std::string action = step.value("action", "command");
    const std::string name = step.value("name", step_id);
    const int64_t t0 = nowEpochMs();
    const int64_t s0 = nowSteadyUs();

    if (cancel_requested_.load()) {
        return {
            {"step_id", step_id},
            {"name", name},
            {"run_id", run_id},
            {"stage", stage},
            {"node_name", node_name_},
            {"ok", false},
            {"message", "步骤在启动前已取消"},
            {"start_epoch_ms", t0},
            {"end_epoch_ms", nowEpochMs()},
            {"duration_ms", 0.0}
        };
    }

    if (action == "wait") {
        int64_t wait_ms = step.value("duration_ms", 1000);
        int64_t elapsed = 0;
        while (elapsed < wait_ms && !cancel_requested_.load()) {
            int64_t slice = std::min<int64_t>(100, wait_ms - elapsed);
            std::this_thread::sleep_for(std::chrono::milliseconds(slice));
            elapsed += slice;
        }
        bool ok = !cancel_requested_.load();
        return {
            {"step_id", step_id},
            {"name", name},
            {"run_id", run_id},
            {"stage", stage},
            {"node_name", node_name_},
            {"ok", ok},
            {"message", ok ? ("等待完成 (" + std::to_string(wait_ms) + " ms)") : "等待被取消"},
            {"start_epoch_ms", t0},
            {"end_epoch_ms", nowEpochMs()},
            {"duration_ms", static_cast<double>(nowSteadyUs() - s0) / 1000.0}
        };
    }

    if (action == "wait_until") {
        const std::string path = step.value("path", "");
        const std::string op = step.value("op", "==");
        const nlohmann::json expected = step.contains("expected") ? step["expected"] : nlohmann::json(true);
        const int64_t timeout_ms = step.value("timeout_ms", 10000);
        const int64_t poll_ms = step.value("poll_ms", 250);
        const int64_t deadline = nowSteadyMs() + timeout_ms;
        bool matched = false;

        while (nowSteadyMs() <= deadline && !cancel_requested_.load()) {
            if (refresh_hook_) refresh_hook_();
            tree_.refreshDynamicAttributes();
            if (evaluateSimpleCondition(tree_, path, op, expected)) {
                matched = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(poll_ms));
        }

        auto last_val = tree_.readValueByQuery(path);
        std::string last_str = last_val ? last_val->dump() : "null";
        return {
            {"step_id", step_id},
            {"name", name},
            {"run_id", run_id},
            {"stage", stage},
            {"node_name", node_name_},
            {"ok", matched},
            {"message", matched ? ("条件满足: " + path + " " + op + " " + expected.dump())
                                : ("等待条件超时, 当前值=" + last_str)},
            {"start_epoch_ms", t0},
            {"end_epoch_ms", nowEpochMs()},
            {"duration_ms", static_cast<double>(nowSteadyUs() - s0) / 1000.0},
            {"output", {{"actual", last_val ? *last_val : nlohmann::json(nullptr)}}}
        };
    }

    if (action == "branch") {
        if (refresh_hook_) refresh_hook_();
        tree_.refreshDynamicAttributes();
        const std::string path = step.value("path", "");
        const std::string op = step.value("op", "==");
        const nlohmann::json expected = step.contains("expected") ? step["expected"] : nlohmann::json(true);
        bool cond = evaluateSimpleCondition(tree_, path, op, expected);
        const nlohmann::json& sub_steps = cond
            ? (step.contains("then_steps") ? step["then_steps"] : nlohmann::json::array())
            : (step.contains("else_steps") ? step["else_steps"] : nlohmann::json::array());
        auto branch_res = executeStepsPayload({
            {"run_id", run_id},
            {"stage", stage},
            {"steps", sub_steps}
        });
        branch_res["step_id"] = step_id;
        branch_res["name"] = name;
        branch_res["branch_taken"] = cond ? "then" : "else";
        return branch_res;
    }

    // Default: invoke command on local ResourceTree
    const std::string cmd_path = step.value("path", "");
    const nlohmann::json args = step.value("args", nlohmann::json::object());
    CommandResult res = tree_.invokeCommand(cmd_path, args);
    if (refresh_hook_) refresh_hook_();
    tree_.refreshDynamicAttributes();

    return {
        {"step_id", step_id},
        {"name", name},
        {"run_id", run_id},
        {"stage", stage},
        {"node_name", node_name_},
        {"path", cmd_path},
        {"ok", res.ok},
        {"message", res.message},
        {"start_epoch_ms", res.start_epoch_ms > 0 ? res.start_epoch_ms : t0},
        {"end_epoch_ms", res.end_epoch_ms > 0 ? res.end_epoch_ms : nowEpochMs()},
        {"duration_ms", res.duration_ms},
        {"output", res.data}
    };
}

}  // namespace thesis
