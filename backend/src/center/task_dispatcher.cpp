#include "center/task_dispatcher.hpp"
#include <algorithm>
#include <future>
#include <sstream>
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
            {"parent_step_id", step.value("parent_step_id", "")},
            {"group_kind", step.value("group_kind", "")},
            {"optional_flag", step.value("optional", false)},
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
    for (const char* ok : {"local_ops", "operations"}) {
        if (clean_step.contains(ok) && clean_step[ok].is_array()) {
            for (auto& op : clean_step[ok]) {
                if (op.is_object() && op.contains("args") && op["args"].is_object() &&
                    op["args"].contains("_plan_revision_override")) {
                    const auto& ov = op["args"]["_plan_revision_override"];
                    if (ov.is_number_integer() || ov.is_number_unsigned()) {
                        int64_t r = ov.get<int64_t>();
                        rev = r > 0 ? static_cast<uint64_t>(r) : 0;
                    }
                    op["args"].erase("_plan_revision_override");
                }
            }
        }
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
            {"parent_step_id", step.value("parent_step_id", "")},
            {"group_kind", step.value("group_kind", "")},
            {"optional_flag", step.value("optional", false)},
            {"plan_revision", static_cast<int>(rev)},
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
    (*resp)["parent_step_id"] = step.value("parent_step_id", "");
    (*resp)["group_kind"] = step.value("group_kind", "");
    (*resp)["optional_flag"] = step.value("optional", false);
    (*resp)["plan_revision"] = static_cast<int>(rev);
    if (!resp->contains("path")) (*resp)["path"] = step_path;
    if ((*resp).contains("output") && (*resp)["output"].is_object()) {
        (*resp)["output"]["parent_step_id"] = step.value("parent_step_id", "");
        (*resp)["output"]["group_kind"] = step.value("group_kind", "");
        (*resp)["output"]["optional"] = step.value("optional", false);
        if (!(*resp)["output"].contains("plan_revision")) {
            (*resp)["output"]["plan_revision"] = static_cast<int>(rev);
        }
    }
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

nlohmann::json TaskDispatcher::loadNodeShards(const std::string& node_name,
                                              const nlohmann::json& payload,
                                              int timeout_ms) {
    if (!global_tree_.isNodeOnline(node_name)) {
        return {
            {"ok", false},
            {"node_name", node_name},
            {"message", "受控节点离线，无法预加载分片: " + node_name}
        };
    }
    auto resp = tcp_server_.sendRequestAndWait(node_name, proto::MSG_LOAD_SHARD, payload, timeout_ms);
    if (!resp.has_value()) {
        return {
            {"ok", false},
            {"node_name", node_name},
            {"message", "等待受控节点预加载分片确认超时: " + node_name}
        };
    }
    if (!resp->contains("node_name")) {
        (*resp)["node_name"] = node_name;
    }
    return *resp;
}

std::unordered_map<std::string, nlohmann::json> TaskDispatcher::loadShardsConcurrent(
    const std::unordered_map<std::string, nlohmann::json>& per_node_payloads,
    int timeout_ms) {
    std::vector<std::pair<std::string, std::future<nlohmann::json>>> futures;
    futures.reserve(per_node_payloads.size());
    for (const auto& [node_name, payload] : per_node_payloads) {
        const std::string target_node = node_name;
        const nlohmann::json pl = payload;
        futures.emplace_back(
            target_node,
            std::async(std::launch::async, [this, target_node, pl, timeout_ms]() {
                return loadNodeShards(target_node, pl, timeout_ms);
            }));
    }
    std::unordered_map<std::string, nlohmann::json> out;
    out.reserve(futures.size());
    for (auto& [node_name, fut] : futures) {
        out.emplace(node_name, fut.get());
    }
    return out;
}

void TaskDispatcher::broadcastStartRefTime(const std::vector<std::string>& nodes,
                                           const std::string& run_id,
                                           uint64_t plan_revision,
                                           int64_t ref_epoch_ms) {
    const nlohmann::json payload = {
        {"run_id", run_id},
        {"plan_revision", plan_revision},
        {"ref_epoch_ms", ref_epoch_ms},
        {"t_ref_epoch_ms", ref_epoch_ms}
    };
    std::vector<std::future<void>> futures;
    futures.reserve(nodes.size());
    for (const auto& node : nodes) {
        futures.push_back(std::async(std::launch::async, [this, node, payload]() {
            (void)tcp_server_.sendAsync(node, proto::MSG_START_REF_TIME, payload);
        }));
    }
    for (auto& f : futures) {
        f.get();
    }
}

nlohmann::json TaskDispatcher::cancelNodeShards(const std::string& node_name,
                                                const nlohmann::json& payload,
                                                int timeout_ms) {
    if (!global_tree_.isNodeOnline(node_name)) {
        return {
            {"ok", false},
            {"node_name", node_name},
            {"message", "受控节点离线，无法取消分片: " + node_name}
        };
    }
    auto resp = tcp_server_.sendRequestAndWait(node_name, proto::MSG_CANCEL_SHARD, payload, timeout_ms);
    if (!resp.has_value()) {
        return {
            {"ok", false},
            {"node_name", node_name},
            {"message", "等待受控节点取消分片确认超时: " + node_name}
        };
    }
    if (!resp->contains("node_name")) {
        (*resp)["node_name"] = node_name;
    }
    return *resp;
}

void TaskDispatcher::forwardEventReadyNotify(const std::vector<std::string>& target_nodes,
                                             const nlohmann::json& payload) {
    for (const auto& node : target_nodes) {
        if (global_tree_.isNodeOnline(node)) {
            (void)tcp_server_.sendAsync(node, proto::MSG_EVENT_READY_NOTIFY, payload);
        }
    }
}

nlohmann::json TaskDispatcher::controlNodeTableWindow(const std::string& node_name,
                                                      const nlohmann::json& payload,
                                                      int timeout_ms) {
    if (!global_tree_.isNodeOnline(node_name)) {
        return {
            {"ok", false},
            {"node_name", node_name},
            {"message", "受控节点离线，无法控制数据表订阅窗口: " + node_name}
        };
    }
    auto resp = tcp_server_.sendRequestAndWait(node_name, proto::MSG_TABLE_WINDOW_CTRL, payload, timeout_ms);
    if (!resp.has_value()) {
        return {
            {"ok", false},
            {"node_name", node_name},
            {"message", "控制数据表订阅窗口响应超时: " + node_name}
        };
    }
    if (!resp->contains("node_name")) {
        (*resp)["node_name"] = node_name;
    }
    return *resp;
}

nlohmann::json TaskDispatcher::queryNodeTableRows(const std::string& node_name,
                                                  const std::string& table_path,
                                                  int limit,
                                                  int64_t after_cursor,
                                                  int timeout_ms) {
    const int eff_limit = std::max(1, limit);
    const int64_t eff_after = std::max<int64_t>(0, after_cursor);

    if (global_tree_.isNodeOnline(node_name)) {
        auto resp = tcp_server_.sendRequestAndWait(
            node_name,
            proto::MSG_QUERY_TABLE_ROWS,
            {{"table_path", table_path}, {"limit", eff_limit}, {"after_cursor", eff_after}},
            timeout_ms);
        if (resp.has_value()) {
            nlohmann::json out = *resp;
            out["node_name"] = node_name;
            if (!out.contains("table_path")) {
                out["table_path"] = out.value("path", table_path);
            }
            if (!out.contains("path")) {
                out["path"] = out["table_path"];
            }
            if (!out.contains("columns")) out["columns"] = nlohmann::json::object();
            if (!out.contains("rows")) out["rows"] = nlohmann::json::array();
            if (!out.contains("rowCount")) out["rowCount"] = out["rows"].size();
            if (!out.contains("lastUpdatedMs")) out["lastUpdatedMs"] = int64_t{0};
            if (!out.contains("latestCursor")) out["latestCursor"] = uint64_t{0};
            return out;
        }
    }

    // Fallback to cached subtree in GlobalResourceTree when node is offline or unreachable
    const nlohmann::json subtree = global_tree_.getNodeTreeJson(node_name);
    std::vector<std::string> parts;
    std::stringstream ss(table_path);
    std::string seg;
    while (std::getline(ss, seg, '/')) {
        if (!seg.empty()) parts.push_back(seg);
    }

    const nlohmann::json* cur = &subtree;
    std::size_t start_idx = (!parts.empty() && parts[0] == "root") ? 1 : 0;
    bool found = true;
    for (std::size_t i = start_idx; i < parts.size(); ++i) {
        if (!cur->contains("children") || !(*cur)["children"].is_array()) {
            found = false;
            break;
        }
        const nlohmann::json* next = nullptr;
        for (const auto& ch : (*cur)["children"]) {
            if (ch.value("resourceName", "") == parts[i]) {
                next = &ch;
                break;
            }
        }
        if (!next) {
            found = false;
            break;
        }
        cur = next;
    }

    if (found && cur->value("resourceType", "") == "DataTable") {
        nlohmann::json rows = nlohmann::json::array();
        if (cur->contains("rows") && (*cur)["rows"].is_array()) {
            const auto& src_rows = (*cur)["rows"];
            const std::size_t total = src_rows.size();
            const std::size_t start =
                (total > static_cast<std::size_t>(eff_limit)) ? (total - static_cast<std::size_t>(eff_limit)) : 0;
            for (std::size_t i = start; i < total; ++i) {
                rows.push_back(src_rows[i]);
            }
        }
        return {
            {"ok", true},
            {"offline_cached", true},
            {"node_name", node_name},
            {"table_path", table_path},
            {"path", table_path},
            {"columns", cur->value("columns", nlohmann::json::object())},
            {"rowCount", cur->value("rowCount", rows.size())},
            {"lastUpdatedMs", cur->value("lastUpdatedMs", int64_t{0})},
            {"latestCursor", cur->value("latestCursor", uint64_t{0})},
            {"rows", std::move(rows)}
        };
    }

    return {
        {"ok", false},
        {"node_name", node_name},
        {"table_path", table_path},
        {"path", table_path},
        {"columns", nlohmann::json::object()},
        {"rowCount", 0},
        {"lastUpdatedMs", int64_t{0}},
        {"latestCursor", uint64_t{0}},
        {"rows", nlohmann::json::array()},
        {"error", "受控节点离线且本地未找到缓存数据表: " + table_path}
    };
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

bool TaskDispatcher::refreshNodeSnapshot(const std::string& node_name, int64_t* out_source_epoch_ms) {
    if (!global_tree_.isNodeOnline(node_name)) return false;
    // Execute a 0ms local wait step to trigger immediate driver pollRefresh + subtree sync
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
        int64_t src_ts = nowEpochMs();
        if (resp->contains("source_end_epoch_ms") && (*resp)["source_end_epoch_ms"].is_number_integer()) {
            src_ts = (*resp)["source_end_epoch_ms"].get<int64_t>();
        } else if (resp->contains("output") && (*resp)["output"].is_object() &&
                   (*resp)["output"].contains("source_end_epoch_ms") &&
                   (*resp)["output"]["source_end_epoch_ms"].is_number_integer()) {
            src_ts = (*resp)["output"]["source_end_epoch_ms"].get<int64_t>();
        } else if (resp->contains("end_epoch_ms") && (*resp)["end_epoch_ms"].is_number_integer()) {
            src_ts = (*resp)["end_epoch_ms"].get<int64_t>();
        } else if (resp->contains("timestamp_ms") && (*resp)["timestamp_ms"].is_number_integer()) {
            src_ts = (*resp)["timestamp_ms"].get<int64_t>();
        }
        global_tree_.onNodeHeartbeat(node_name, {
            {"tree", (*resp)["updated_subtree"]},
            {"timestamp_ms", src_ts}
        });
        if (out_source_epoch_ms) *out_source_epoch_ms = src_ts;
        return true;
    }
    return false;
}

}  // namespace thesis
