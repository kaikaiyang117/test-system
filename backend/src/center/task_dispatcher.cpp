#include "center/task_dispatcher.hpp"
#include <future>
#include "common/time_utils.hpp"
#include "protocol/mgmt_protocol.hpp"

namespace thesis {

TaskDispatcher::TaskDispatcher(CenterTcpServer& tcp_server,
                               GlobalResourceTree& global_tree,
                               WsPushServer& ws_server)
    : tcp_server_(tcp_server), global_tree_(global_tree), ws_server_(ws_server) {}

uint64_t TaskDispatcher::bumpPlanRevision() {
    return plan_revision_.fetch_add(1, std::memory_order_acq_rel) + 1;
}

uint64_t TaskDispatcher::currentPlanRevision() const {
    return plan_revision_.load(std::memory_order_acquire);
}

nlohmann::json TaskDispatcher::forwardManualCommand(const std::string& node_name,
                                                    const std::string& path,
                                                    const nlohmann::json& args,
                                                    int timeout_ms) {
    const int64_t t0 = nowEpochMs();
    if (!global_tree_.isNodeOnline(node_name)) {
        return {
            {"ok", false},
            {"node_name", node_name},
            {"path", path},
            {"message", "目标受控节点当前离线: " + node_name}
        };
    }

    auto resp = tcp_server_.sendRequestAndWait(
        node_name, proto::MSG_FORWARD_MANUAL,
        {{"path", path}, {"args", args}}, timeout_ms);

    if (!resp.has_value()) {
        return {
            {"ok", false},
            {"node_name", node_name},
            {"path", path},
            {"message", "等待受控节点响应超时: " + node_name}
        };
    }

    if (resp->contains("updated_subtree") && (*resp)["updated_subtree"].is_object()) {
        global_tree_.onNodeHeartbeat(node_name, {{"tree", (*resp)["updated_subtree"]}});
        resp->erase("updated_subtree");
    }

    CommandTraceRecord rec;
    rec.trace_id = generateUniqueId("mcmd");
    rec.node_name = node_name;
    rec.resource_path = path;
    auto slash = path.rfind('/');
    rec.command_name = (slash != std::string::npos) ? path.substr(slash + 1) : path;
    rec.params = args;
    rec.output = resp->value("data", nlohmann::json::object());
    rec.start_epoch_ms = resp->value("start_epoch_ms", t0);
    rec.end_epoch_ms = resp->value("end_epoch_ms", nowEpochMs());
    rec.duration_ms = resp->value("duration_ms", 0.0);
    rec.ok = resp->value("ok", false);
    rec.message = resp->value("message", "");
    global_tree_.recordCommandTrace(rec);

    ws_server_.broadcastEvent("manual_cmd_result", *resp);
    return *resp;
}

nlohmann::json TaskDispatcher::dispatchNodeStep(const std::string& run_id,
                                                const std::string& stage,
                                                const std::string& node_name,
                                                const nlohmann::json& step,
                                                int timeout_ms) {
    const int64_t t0 = nowEpochMs();
    const std::string step_id = step.value("step_id", "");
    const std::string name = step.value("name", step_id);

    const std::string step_path = step.value("path", "");
    const std::string eff_action =
        (step.value("category", "") == "fault") ? "fault" : step.value("action", "command");

    if (!global_tree_.isNodeOnline(node_name)) {
        return {
            {"step_id", step_id},
            {"name", name},
            {"run_id", run_id},
            {"stage", stage},
            {"node_name", node_name},
            {"action", eff_action},
            {"category", step.value("category", "command")},
            {"path", step_path},
            {"ok", false},
            {"message", "受控节点离线，无法下发步骤: " + node_name},
            {"start_epoch_ms", t0},
            {"end_epoch_ms", nowEpochMs()},
            {"duration_ms", 0.0}
        };
    }

    int meta_timeout = global_tree_.getCommandTimeoutMs(step_path).value_or(0);
    int effective_timeout = std::max(timeout_ms, meta_timeout);
    effective_timeout = std::max(effective_timeout, static_cast<int>(step.value("duration_ms", 0)) + 10000);
    effective_timeout = std::max(effective_timeout, static_cast<int>(step.value("timeout_ms", 0)) + 10000);

    nlohmann::json clean_step = step;
    uint64_t rev = currentPlanRevision();
    if (clean_step.contains("plan_revision") &&
        (clean_step["plan_revision"].is_number_integer() || clean_step["plan_revision"].is_number_unsigned())) {
        int64_t r = clean_step["plan_revision"].get<int64_t>();
        rev = r > 0 ? static_cast<uint64_t>(r) : 0;
    }
    if (clean_step.contains("args") && clean_step["args"].is_object() &&
        clean_step["args"].contains("_plan_revision_override")) {
        const auto& ov = clean_step["args"]["_plan_revision_override"];
        if (ov.is_number_integer() || ov.is_number_unsigned()) {
            int64_t r = ov.get<int64_t>();
            rev = r > 0 ? static_cast<uint64_t>(r) : 0;
        }
        clean_step["args"].erase("_plan_revision_override");
    }

    auto resp = tcp_server_.sendRequestAndWait(
        node_name, proto::MSG_EXEC_STEPS,
        {{"run_id", run_id}, {"stage", stage}, {"plan_revision", rev}, {"step", clean_step}},
        effective_timeout);

    if (!resp.has_value()) {
        return {
            {"step_id", step_id},
            {"name", name},
            {"run_id", run_id},
            {"stage", stage},
            {"node_name", node_name},
            {"action", eff_action},
            {"category", step.value("category", "command")},
            {"path", step_path},
            {"ok", false},
            {"message", "受控节点执行步骤响应超时: " + node_name},
            {"start_epoch_ms", t0},
            {"end_epoch_ms", nowEpochMs()},
            {"duration_ms", static_cast<double>(nowEpochMs() - t0)}
        };
    }

    if (resp->contains("updated_subtree") && (*resp)["updated_subtree"].is_object()) {
        global_tree_.onNodeHeartbeat(node_name, {{"tree", (*resp)["updated_subtree"]}});
        resp->erase("updated_subtree");
    }

    (*resp)["action"] = eff_action;
    (*resp)["category"] = step.value("category", "command");
    if (!resp->contains("path")) (*resp)["path"] = step_path;
    return *resp;
}

std::vector<nlohmann::json> TaskDispatcher::dispatchConcurrentSteps(
    const std::string& run_id,
    const std::string& stage,
    const std::vector<nlohmann::json>& steps,
    int timeout_ms) {
    std::vector<std::future<nlohmann::json>> futures;
    futures.reserve(steps.size());
    for (const auto& st : steps) {
        std::string target_node = st.value("node_name", "");
        futures.push_back(std::async(std::launch::async, [this, run_id, stage, target_node, st, timeout_ms]() {
            return dispatchNodeStep(run_id, stage, target_node, st, timeout_ms);
        }));
    }
    std::vector<nlohmann::json> results;
    results.reserve(steps.size());
    for (auto& f : futures) {
        results.push_back(f.get());
    }
    return results;
}

bool TaskDispatcher::configureNodeSampling(const std::string& node_name, const nlohmann::json& sampling_cfg) {
    if (!global_tree_.isNodeOnline(node_name)) return false;
    auto resp = tcp_server_.sendRequestAndWait(node_name, proto::MSG_CONFIG_SAMPLING, sampling_cfg, 5000);
    return resp.has_value() && resp->value("ok", false);
}

void TaskDispatcher::stopAllNodesSampling(int timeout_ms) {
    std::vector<std::string> online_nodes;
    for (const auto& node : global_tree_.listConfiguredNodeNames()) {
        if (global_tree_.isNodeOnline(node)) {
            online_nodes.push_back(node);
        }
    }
    std::vector<std::future<void>> futures;
    futures.reserve(online_nodes.size());
    for (const auto& node : online_nodes) {
        futures.push_back(std::async(std::launch::async, [this, node, timeout_ms]() {
            (void)tcp_server_.sendRequestAndWait(
                node, proto::MSG_CONFIG_SAMPLING, {{"enable", false}}, timeout_ms);
        }));
    }
    for (auto& f : futures) {
        f.get();
    }
}

void TaskDispatcher::cancelAllRunningTasks(bool recover_faults) {
    const uint64_t rev = bumpPlanRevision();
    for (const auto& node : global_tree_.listConfiguredNodeNames()) {
        if (global_tree_.isNodeOnline(node)) {
            tcp_server_.sendAsync(node, proto::MSG_CANCEL_TASK, {
                {"recover_faults", recover_faults},
                {"plan_revision", rev}
            });
        }
    }
}

void TaskDispatcher::refreshNodeSnapshot(const std::string& node_name) {
    if (!global_tree_.isNodeOnline(node_name)) return;
    // Execute a 0ms local wait step to trigger immediate driver pollRefresh + subtree sync!
    nlohmann::json sync_step = {
        {"step_id", "sync"},
        {"name", "状态刷新"},
        {"action", "wait"},
        {"duration_ms", 0}
    };
    auto resp = tcp_server_.sendRequestAndWait(
        node_name, proto::MSG_EXEC_STEPS,
        {{"run_id", ""}, {"stage", "sync"}, {"plan_revision", 0}, {"step", sync_step}}, 3000);
    if (resp && resp->contains("updated_subtree") && (*resp)["updated_subtree"].is_object()) {
        global_tree_.onNodeHeartbeat(node_name, {{"tree", (*resp)["updated_subtree"]}});
    }
}

}  // namespace thesis
