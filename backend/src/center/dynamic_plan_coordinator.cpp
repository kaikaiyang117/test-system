#include "center/dynamic_plan_coordinator.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {

std::string jsonScalarToStr(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer() || v.is_number_unsigned()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
    }
    if (v.is_null()) return "null";
    return v.dump();
}

bool tryParseNumeric(const nlohmann::json& v, double& out) {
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
        if (s == "true") {
            out = 1.0;
            return true;
        }
        if (s == "false") {
            out = 0.0;
            return true;
        }
        try {
            std::size_t idx = 0;
            const double d = std::stod(s, &idx);
            if (idx == s.size()) {
                out = d;
                return true;
            }
        } catch (...) {
        }
    }
    return false;
}

bool evalDirectComparison(const GlobalResourceTree& global_tree,
                          const nlohmann::json& chk,
                          nlohmann::json& actual_out,
                          std::string& detail_out) {
    const std::string path = chk.value("path", "");
    const std::string op = chk.value("op", "==");
    const nlohmann::json expected = chk.contains("expected") ? chk["expected"] : nlohmann::json(true);

    auto actual_opt = global_tree.readGlobalValue(path);
    if (!actual_opt.has_value()) {
        actual_out = nullptr;
        detail_out = "资源路径无返回值: " + path;
        return false;
    }

    actual_out = *actual_opt;
    const std::string actual_str = jsonScalarToStr(*actual_opt);

    if (op == "abs_diff_le" || (expected.is_object() && expected.contains("ref_path"))) {
        const std::string ref_path = expected.value("ref_path", "");
        const double tol = expected.value("tolerance", 25.0);
        auto ref_opt = global_tree.readGlobalValue(ref_path);
        if (!ref_opt.has_value()) {
            detail_out = "参考路径无返回值: " + ref_path;
            return false;
        }
        double a = 0.0;
        double b = 0.0;
        if (!tryParseNumeric(*actual_opt, a) || !tryParseNumeric(*ref_opt, b)) {
            detail_out = "跨节点对比值不是数值";
            return false;
        }
        const double diff = std::fabs(a - b);
        const bool ok = (diff <= tol);
        detail_out = ok ? "偏差在允许阈值范围内" : "偏差超出允许阈值";
        return ok;
    }

    const std::string expected_str = jsonScalarToStr(expected);
    double a_num = 0.0;
    double e_num = 0.0;
    const bool both_num = tryParseNumeric(*actual_opt, a_num) && tryParseNumeric(expected, e_num);

    bool ok = false;
    if (op == "==" || op == "=") {
        ok = both_num ? (std::fabs(a_num - e_num) < 1e-6) : (actual_str == expected_str);
    } else if (op == "!=") {
        ok = both_num ? (std::fabs(a_num - e_num) >= 1e-6) : (actual_str != expected_str);
    } else if (op == "contains") {
        ok = (actual_str.find(expected_str) != std::string::npos);
    } else if (both_num) {
        if (op == ">") ok = (a_num > e_num);
        else if (op == ">=") ok = (a_num >= e_num);
        else if (op == "<") ok = (a_num < e_num);
        else if (op == "<=") ok = (a_num <= e_num);
    }

    detail_out = ok ? ("就绪条件满足 (" + actual_str + " " + op + " " + expected_str + ")")
                    : ("就绪条件未满足 (实测=" + actual_str + ", 期望 " + op + " " + expected_str + ")");
    return ok;
}

std::string expandParamPlaceholders(std::string text, const nlohmann::json& params) {
    if (text.empty() || !params.is_object() || text.find("${") == std::string::npos) {
        return text;
    }
    for (auto it = params.begin(); it != params.end(); ++it) {
        const std::string token = "${" + it.key() + "}";
        const std::string repl = jsonScalarToStr(it.value());
        std::size_t pos = 0;
        while ((pos = text.find(token, pos)) != std::string::npos) {
            text.replace(pos, token.size(), repl);
            pos += repl.size();
        }
    }
    return text;
}

nlohmann::json expandJsonStrings(const nlohmann::json& val, const nlohmann::json& params) {
    if (val.is_string()) {
        return expandParamPlaceholders(val.get<std::string>(), params);
    }
    if (val.is_array()) {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& el : val) {
            arr.push_back(expandJsonStrings(el, params));
        }
        return arr;
    }
    if (val.is_object()) {
        nlohmann::json obj = nlohmann::json::object();
        for (auto it = val.begin(); it != val.end(); ++it) {
            obj[it.key()] = expandJsonStrings(it.value(), params);
        }
        return obj;
    }
    return val;
}

bool jsonArrayContainsStr(const nlohmann::json& arr, const std::string& target) {
    if (!arr.is_array() || target.empty()) return false;
    for (const auto& item : arr) {
        if (item.is_string() && item.get<std::string>() == target) {
            return true;
        }
    }
    return false;
}

}  // namespace

DynamicPlanCoordinator::DynamicPlanCoordinator(TaskDispatcher& dispatcher,
                                               AssertionEvaluator& assertion_eval,
                                               GlobalResourceTree& global_tree,
                                               SqliteStore& store,
                                               WsPushServer& ws_server)
    : dispatcher_(dispatcher),
      assertion_eval_(assertion_eval),
      global_tree_(global_tree),
      store_(store),
      ws_server_(ws_server) {}

nlohmann::json DynamicPlanCoordinator::normalizeParametersMap(const nlohmann::json& raw_params) {
    if (raw_params.is_object()) {
        return raw_params;
    }
    nlohmann::json out = nlohmann::json::object();
    if (raw_params.is_array()) {
        for (const auto& entry : raw_params) {
            if (!entry.is_object()) continue;
            const std::string name = entry.value("name", "");
            if (!name.empty() && entry.contains("value")) {
                out[name] = entry["value"];
            }
        }
    }
    return out;
}

void DynamicPlanCoordinator::resetForRun(const std::string& run_id,
                                         int64_t ref_epoch_ms,
                                         uint64_t initial_plan_revision,
                                         const nlohmann::json& initial_params) {
    std::lock_guard<std::mutex> lk(mtx_);
    run_id_ = run_id;
    ref_epoch_ms_ = (ref_epoch_ms > 0) ? ref_epoch_ms : nowEpochMs();
    snapshot_seq_.store(1, std::memory_order_release);
    plan_revision_.store(initial_plan_revision > 0 ? initial_plan_revision : 1, std::memory_order_release);
    params_ = normalizeParametersMap(initial_params);
    dynamic_item_outcomes_.clear();
    revision_history_.clear();
    unknown_non_idempotent_items_.clear();
}

nlohmann::json DynamicPlanCoordinator::currentParameters() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return params_;
}

std::vector<nlohmann::json> DynamicPlanCoordinator::collectedDynamicItemOutcomes() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return dynamic_item_outcomes_;
}

std::vector<nlohmann::json> DynamicPlanCoordinator::revisionHistory() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return revision_history_;
}

nlohmann::json DynamicPlanCoordinator::verifyTakeoverReadiness(const std::string& takeover_node,
                                                               const nlohmann::json& readiness_checks,
                                                               int timeout_ms) {
    const int eff_timeout_ms = std::max(200, timeout_ms);
    std::set<std::string> refreshed_nodes;
    if (!takeover_node.empty()) {
        dispatcher_.refreshNodeSnapshot(takeover_node);
        refreshed_nodes.insert(takeover_node);
    }

    if (readiness_checks.is_array()) {
        std::set<std::string> referenced;
        for (const auto& chk : readiness_checks) {
            if (!chk.is_object()) continue;
            AssertionEvaluator::collectReferencedNodes(chk, referenced);
        }
        for (const auto& nn : referenced) {
            if (!nn.empty() && refreshed_nodes.insert(nn).second) {
                dispatcher_.refreshNodeSnapshot(nn);
            }
        }
    }

    bool all_passed = true;
    nlohmann::json per_check_results = nlohmann::json::array();

    if (readiness_checks.is_array()) {
        for (std::size_t i = 0; i < readiness_checks.size(); ++i) {
            const auto& chk = readiness_checks[i];
            if (!chk.is_object()) continue;

            if (chk.contains("table_freshness_path") && chk["table_freshness_path"].is_string()) {
                const std::string tpath = chk["table_freshness_path"].get<std::string>();
                std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(tpath);
                if (owner.empty()) owner = takeover_node;
                const int64_t min_rows = std::max<int64_t>(0, chk.value("min_rows", int64_t{1}));
                const uint64_t min_cursor =
                    static_cast<uint64_t>(std::max<int64_t>(0, chk.value("min_cursor", int64_t{0})));
                const int64_t min_updated_ms = chk.value("min_updated_ms", int64_t{0});
                const int query_limit =
                    static_cast<int>(std::max<int64_t>(20, std::min<int64_t>(200, min_rows > 0 ? min_rows : 20)));

                auto tbl = dispatcher_.queryNodeTableRows(owner, tpath, query_limit, 0, eff_timeout_ms);
                const bool tbl_ok = tbl.value("ok", false);
                const int64_t row_count = tbl.value("rowCount", int64_t{0});
                const uint64_t latest_cursor = tbl.value("latestCursor", uint64_t{0});
                const int64_t last_updated_ms = tbl.value("lastUpdatedMs", int64_t{0});

                const bool passed = tbl_ok &&
                                    (row_count >= min_rows) &&
                                    (latest_cursor >= min_cursor) &&
                                    (last_updated_ms >= min_updated_ms);
                if (!passed) all_passed = false;

                std::ostringstream det;
                det << (passed ? "数据表推进新鲜度满足" : "数据表推进新鲜度未满足")
                    << " (path=" << tpath
                    << ", rowCount=" << row_count << "/" << min_rows
                    << ", latestCursor=" << latest_cursor << "/" << min_cursor << ")";

                per_check_results.push_back({
                    {"index", i},
                    {"kind", "table_freshness"},
                    {"node_name", owner},
                    {"table_freshness_path", tpath},
                    {"min_rows", min_rows},
                    {"min_cursor", min_cursor},
                    {"rowCount", row_count},
                    {"latestCursor", latest_cursor},
                    {"lastUpdatedMs", last_updated_ms},
                    {"passed", passed},
                    {"detail", det.str()}
                });
                continue;
            }

            if (chk.contains("condition_tree") && chk["condition_tree"].is_object() &&
                !chk["condition_tree"].empty()) {
                std::string detail;
                const bool passed = assertion_eval_.evaluateConditionNow(
                    {{"condition_tree", chk["condition_tree"]}}, detail, false);
                if (!passed) all_passed = false;
                per_check_results.push_back({
                    {"index", i},
                    {"kind", "condition_tree"},
                    {"passed", passed},
                    {"detail", detail}
                });
                continue;
            }

            if (chk.contains("path") && chk["path"].is_string()) {
                nlohmann::json actual_val = nullptr;
                std::string detail;
                const bool passed = evalDirectComparison(global_tree_, chk, actual_val, detail);
                if (!passed) all_passed = false;
                per_check_results.push_back({
                    {"index", i},
                    {"kind", "attribute_compare"},
                    {"path", chk["path"]},
                    {"op", chk.value("op", "==")},
                    {"expected", chk.contains("expected") ? chk["expected"] : nlohmann::json(true)},
                    {"actual", actual_val},
                    {"passed", passed},
                    {"detail", detail}
                });
                continue;
            }
        }
    }

    return {
        {"ok", all_passed},
        {"takeover_node", takeover_node},
        {"checked_at_epoch_ms", nowEpochMs()},
        {"checks", std::move(per_check_results)}
    };
}

nlohmann::json DynamicPlanCoordinator::applyDynamicTakeover(const nlohmann::json& req) {
    const int64_t replan_start_us = nowSteadyUs();
    if (!req.is_object()) {
        return {{"ok", false}, {"error", "重规划请求须为 JSON 对象"}};
    }

    std::string run_id;
    int64_t base_ref_epoch_ms = 0;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (req.value("reset_state", false) || req.value("reset_coordinator", false)) {
            const std::string req_rid = req.value("run_id", "");
            run_id_ = req_rid;
            ref_epoch_ms_ = req.value("ref_epoch_ms", nowEpochMs());
            snapshot_seq_.store(req.value("initial_snapshot_seq", 1), std::memory_order_release);
            dynamic_item_outcomes_.clear();
            revision_history_.clear();
            unknown_non_idempotent_items_.clear();
        } else if (req.contains("run_id") && req["run_id"].is_string()) {
            const std::string req_rid = req["run_id"].get<std::string>();
            if (!req_rid.empty() && req_rid != run_id_) {
                run_id_ = req_rid;
                if (req.contains("ref_epoch_ms") && req["ref_epoch_ms"].is_number()) {
                    ref_epoch_ms_ = req["ref_epoch_ms"].get<int64_t>();
                } else if (ref_epoch_ms_ <= 0) {
                    ref_epoch_ms_ = nowEpochMs();
                }
                snapshot_seq_.store(req.value("initial_snapshot_seq", 1), std::memory_order_release);
                dynamic_item_outcomes_.clear();
                unknown_non_idempotent_items_.clear();
            }
        }
        if (req.contains("initial_snapshot_seq") && req["initial_snapshot_seq"].is_number_integer()) {
            snapshot_seq_.store(std::max(1, req["initial_snapshot_seq"].get<int>()), std::memory_order_release);
        }
        run_id = req.value("run_id", run_id_);
        base_ref_epoch_ms = req.value("ref_epoch_ms", ref_epoch_ms_);
        if (base_ref_epoch_ms <= 0) {
            base_ref_epoch_ms = nowEpochMs();
        }
    }

    const std::string fault_node = req.value("fault_node", "");
    const std::string takeover_node = req.value("takeover_node", "");
    const std::string target_param = req.value("target_param", "ACTIVE_ROLE_NODE");

    const bool has_live_dispatch_targets =
        (req.contains("new_shards") && req["new_shards"].is_array() && !req["new_shards"].empty()) ||
        (req.contains("new_subscriptions") && req["new_subscriptions"].is_array() && !req["new_subscriptions"].empty());
    const bool execute_dispatch =
        (req.contains("execute_dispatch") && req["execute_dispatch"].is_boolean())
            ? req["execute_dispatch"].get<bool>()
            : has_live_dispatch_targets;

    // Resolve decision_rel_ms (relative time when dynamic replan decision reaches execution control)
    int64_t decision_rel_ms = 0;
    if (req.contains("decision_rel_ms") && req["decision_rel_ms"].is_number()) {
        decision_rel_ms = static_cast<int64_t>(std::llround(req["decision_rel_ms"].get<double>()));
    } else if (req.contains("t_evt_ms") && req["t_evt_ms"].is_number()) {
        const double sum = req["t_evt_ms"].get<double>() +
                           req.value("delta_det_ms", 0.0) +
                           req.value("delta_solve_ms", 0.0) +
                           req.value("delta_disp_ms", 0.0);
        decision_rel_ms = static_cast<int64_t>(std::llround(sum));
    } else if (req.contains("N_rel_ms") && req["N_rel_ms"].is_number()) {
        decision_rel_ms = static_cast<int64_t>(std::llround(req["N_rel_ms"].get<double>()));
    } else if (req.contains("subgraph") && req["subgraph"].is_object() &&
               req["subgraph"].contains("anchored_events") &&
               req["subgraph"]["anchored_events"].is_object() &&
               req["subgraph"]["anchored_events"].contains("N") &&
               req["subgraph"]["anchored_events"]["N"].is_number()) {
        decision_rel_ms = static_cast<int64_t>(
            std::llround(req["subgraph"]["anchored_events"]["N"].get<double>()));
    } else {
        decision_rel_ms = std::max<int64_t>(0, nowEpochMs() - base_ref_epoch_ms);
    }

    // 1. Verify takeover readiness FIRST if readiness_checks are specified
    nlohmann::json readiness_res = {{"ok", true}, {"skipped", true}};
    if (req.contains("readiness_checks") && req["readiness_checks"].is_array() &&
        !req["readiness_checks"].empty() && !takeover_node.empty()) {
        const int r_tmo = req.value("readiness_timeout_ms", 3000);
        readiness_res = verifyTakeoverReadiness(takeover_node, req["readiness_checks"], r_tmo);
        if (!readiness_res.value("ok", false)) {
            return {
                {"ok", false},
                {"stage", "readiness_failed"},
                {"run_id", run_id},
                {"fault_node", fault_node},
                {"takeover_node", takeover_node},
                {"readiness", readiness_res}
            };
        }
    }

    // Determine Decision Readiness Time N_rel_ms
    int64_t N_rel_ms = decision_rel_ms;
    if (req.contains("N_rel_ms") && req["N_rel_ms"].is_number()) {
        N_rel_ms = static_cast<int64_t>(std::llround(req["N_rel_ms"].get<double>()));
    } else if (!req.contains("decision_rel_ms") && !req.contains("t_evt_ms")) {
        N_rel_ms = std::max<int64_t>(0, nowEpochMs() - base_ref_epoch_ms);
        decision_rel_ms = N_rel_ms;
    }

    // 2. Increment snapshot_seq (sealing snapshot_seq < new_snap untouched!) & bump plan_revision
    const int prev_snap = snapshot_seq_.load(std::memory_order_acquire);
    const uint64_t prev_rev = plan_revision_.load(std::memory_order_acquire);
    const int new_snap = snapshot_seq_.fetch_add(1, std::memory_order_acq_rel) + 1;
    const uint64_t next_rev = dispatcher_.bumpPlanRevision();
    plan_revision_.store(next_rev, std::memory_order_release);

    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (!target_param.empty() && !takeover_node.empty()) {
            params_[target_param] = takeover_node;
        }
        if (req.contains("rebind_params")) {
            nlohmann::json extra_params = normalizeParametersMap(req["rebind_params"]);
            for (auto it = extra_params.begin(); it != extra_params.end(); ++it) {
                params_[it.key()] = it.value();
            }
        }
    }

    // 3. Old shards & 3 Side-Effect Safety Rules
    std::vector<nlohmann::json> normalized_old_shards;
    std::unordered_set<std::string> seen_old_ids;
    if (req.contains("old_node_shards") && req["old_node_shards"].is_array()) {
        for (const auto& item : req["old_node_shards"]) {
            if (!item.is_object()) continue;
            const std::string sid = item.value("shard_id", item.value("step_id", ""));
            if (!sid.empty()) seen_old_ids.insert(sid);
            normalized_old_shards.push_back(item);
        }
    }
    if (req.contains("cancel_shard_ids") && req["cancel_shard_ids"].is_array()) {
        for (const auto& cid : req["cancel_shard_ids"]) {
            if (!cid.is_string()) continue;
            const std::string sid = cid.get<std::string>();
            if (!sid.empty() && seen_old_ids.insert(sid).second) {
                normalized_old_shards.push_back({
                    {"shard_id", sid},
                    {"node_name", fault_node}
                });
            }
        }
    }

    auto resolveOldShardOffline = [&](const nlohmann::json& sh, const std::string& shard_node) -> bool {
        if (sh.contains("node_offline") && sh["node_offline"].is_boolean()) {
            return sh["node_offline"].get<bool>();
        }
        if (req.contains("fault_node_offline") && req["fault_node_offline"].is_boolean() &&
            shard_node == fault_node) {
            return req["fault_node_offline"].get<bool>();
        }
        if (!shard_node.empty() && global_tree_.hasNodeConfigured(shard_node)) {
            return !global_tree_.isNodeOnline(shard_node);
        }
        return false;
    };

    // Group online cancellable shards per node when execute_dispatch == true
    std::unordered_map<std::string, nlohmann::json> live_cancel_acks;
    bool used_revoke_all_pending = false;
    if (execute_dispatch && !normalized_old_shards.empty()) {
        std::unordered_map<std::string, std::vector<std::string>> per_node_cancel_ids;
        for (const auto& sh : normalized_old_shards) {
            const std::string sid = sh.value("shard_id", sh.value("step_id", ""));
            const std::string snode = sh.value("node_name", fault_node);
            const bool active_rev_fault = sh.value("already_effective_reversible_fault", false);
            if (sid.empty() || snode.empty() || active_rev_fault) continue;
            if (!resolveOldShardOffline(sh, snode) && global_tree_.isNodeOnline(snode)) {
                per_node_cancel_ids[snode].push_back(sid);
            }
        }
        for (const auto& [snode, ids] : per_node_cancel_ids) {
            if (ids.empty()) continue;
            live_cancel_acks[snode] = dispatcher_.cancelNodeShards(snode, {
                {"run_id", run_id},
                {"new_plan_revision", next_rev},
                {"shard_ids", ids},
                {"reason", "动态接替重规划"}
            });
        }
    } else if (execute_dispatch && normalized_old_shards.empty() &&
               req.value("revoke_old_node_pending", false) &&
               !fault_node.empty() && global_tree_.isNodeOnline(fault_node)) {
        used_revoke_all_pending = true;
        live_cancel_acks[fault_node] = dispatcher_.cancelNodeShards(fault_node, {
            {"run_id", run_id},
            {"new_plan_revision", next_rev},
            {"cancel_all_pending", true},
            {"reason", "动态重绑定撤销原节点待执行分片"}
        });
    }

    nlohmann::json cancelled_shards = nlohmann::json::array();
    nlohmann::json locked_shards = nlohmann::json::array();
    if (used_revoke_all_pending) {
        auto ack_it = live_cancel_acks.find(fault_node);
        if (ack_it != live_cancel_acks.end() && ack_it->second.value("ok", false)) {
            const auto& ack = ack_it->second;
            if (ack.contains("cancelled_shards") && ack["cancelled_shards"].is_array()) {
                for (const auto& cid : ack["cancelled_shards"]) {
                    if (cid.is_string()) cancelled_shards.push_back(cid);
                }
            }
            if (ack.contains("locked_or_executing_shards") &&
                ack["locked_or_executing_shards"].is_array()) {
                for (const auto& lid : ack["locked_or_executing_shards"]) {
                    if (lid.is_string()) locked_shards.push_back(lid);
                }
            }
        }
    }
    nlohmann::json offline_frozen_shards = nlohmann::json::array();
    nlohmann::json host_locked_reversible_faults = nlohmann::json::array();
    nlohmann::json old_shard_actions = nlohmann::json::array();
    nlohmann::json safety_outcomes = nlohmann::json::array();

    for (const auto& sh : normalized_old_shards) {
        const std::string sid = sh.value("shard_id", sh.value("step_id", ""));
        const std::string snode = sh.value("node_name", fault_node);
        const int64_t plan_ms = sh.value("plan_ms", sh.value("target_ref_ms", sh.value("t_plan_ms", int64_t{-1})));
        const int64_t guard_ms = std::max<int64_t>(0, sh.value("guard_window_ms", req.value("guard_window_ms", int64_t{80})));
        const std::string side_effect = sh.value("side_effect", "non_idempotent");
        const bool is_offline = resolveOldShardOffline(sh, snode);
        const bool terminal_known = sh.value("terminal_state_known", true);
        const std::string item_id = sh.value("item_id", sid);
        const std::string test_item = sh.value("test_item", sh.value("item_name", item_id));
        const bool already_rev_fault =
            sh.value("already_effective_reversible_fault", false) ||
            (side_effect == "reversible_pair" &&
             (sh.value("already_started", false) || sh.value("is_active", false)));

        nlohmann::json act = {
            {"shard_id", sid},
            {"node_name", snode},
            {"side_effect", side_effect},
            {"node_offline", is_offline},
            {"terminal_state_known", terminal_known},
            {"plan_ms", plan_ms},
            {"guard_window_ms", guard_ms},
            {"decision_rel_ms", decision_rel_ms}
        };

        // Rule 3: Active reversible perturbation physical host lock
        if (already_rev_fault) {
            const std::string locked_host = snode.empty() ? fault_node : snode;
            act["rule"] = "RULE3_REVERSIBLE_HOST_LOCK";
            act["recovery_locked_to_host"] = locked_host;
            act["transferred_to_takeover_node"] = false;
            locked_shards.push_back(sid);
            host_locked_reversible_faults.push_back({
                {"shard_id", sid},
                {"recovery_locked_to_host", locked_host},
                {"transferred_to_takeover_node", false}
            });
            old_shard_actions.push_back(std::move(act));
            continue;
        }

        // Offline node handling (local asymmetric lease freeze < 15000ms + Rule 2 zero-retransmit)
        if (is_offline) {
            const int64_t raw_lease_ms = sh.value("lease_freeze_ms", req.value("lease_freeze_ms", int64_t{10000}));
            const int64_t await_lease_ms = std::min<int64_t>(14999, std::max<int64_t>(500, raw_lease_ms));
            act["await_local_lease_freeze_ms"] = await_lease_ms;
            act["lease_freeze_under_15s"] = (await_lease_ms < 15000);
            offline_frozen_shards.push_back({
                {"shard_id", sid},
                {"node_name", snode},
                {"await_local_lease_freeze_ms", await_lease_ms},
                {"lease_freeze_under_15s", await_lease_ms < 15000}
            });

            // Rule 2: Offline unknown terminal state + non_idempotent -> EXECUTION_UNKNOWN & zero retransmit
            if (!terminal_known && side_effect == "non_idempotent") {
                act["rule"] = "RULE2_UNKNOWN_NON_IDEMPOTENT_NO_RETRANSMIT";
                act["exec_status"] = "EXECUTION_UNKNOWN";
                act["retransmit_blocked"] = true;
                act["retransmitted"] = false;

                nlohmann::json unk_outcome = {
                    {"run_id", run_id},
                    {"item_id", item_id.empty() ? "UNKNOWN_ITEM" : item_id},
                    {"item_name", test_item.empty() ? item_id : test_item},
                    {"optional_flag", sh.value("optional", false)},
                    {"exec_status", "EXECUTION_UNKNOWN"},
                    {"stimulus_valid", false},
                    {"functional_pass", false},
                    {"timing_outcome", "ITEM_NOT_EXECUTED"},
                    {"retransmit_blocked", true},
                    {"retransmitted", false},
                    {"detail", "原执行节点离线且非幂等动作终态未知，禁止向接替节点补发并标记 EXECUTION_UNKNOWN"}
                };
                {
                    std::lock_guard<std::mutex> lk(mtx_);
                    if (!item_id.empty()) unknown_non_idempotent_items_.insert(item_id);
                    if (!sid.empty()) unknown_non_idempotent_items_.insert(sid);
                    if (!test_item.empty()) unknown_non_idempotent_items_.insert(test_item);
                    dynamic_item_outcomes_.push_back(unk_outcome);
                }
                if (!run_id.empty()) {
                    store_.insertTestItemOutcome(unk_outcome);
                }
                safety_outcomes.push_back(std::move(unk_outcome));
            } else {
                act["rule"] = "RULE1_OFFLINE_LEASE_FREEZE";
            }

            old_shard_actions.push_back(std::move(act));
            continue;
        }

        // Rule 1: Online guard-window cancellation
        bool live_handled = false;
        bool is_cancelled = false;
        auto ack_it = live_cancel_acks.find(snode);
        if (ack_it != live_cancel_acks.end() && ack_it->second.value("ok", false)) {
            const auto& ack = ack_it->second;
            if (jsonArrayContainsStr(ack.value("locked_or_executing_shards", nlohmann::json::array()), sid)) {
                live_handled = true;
                is_cancelled = false;
            } else if (jsonArrayContainsStr(ack.value("cancelled_shards", nlohmann::json::array()), sid)) {
                live_handled = true;
                is_cancelled = (plan_ms >= 0) ? (decision_rel_ms < (plan_ms - guard_ms)) : true;
            }
        }

        if (!live_handled) {
            if (plan_ms >= 0) {
                is_cancelled = (decision_rel_ms < (plan_ms - guard_ms));
            } else {
                is_cancelled = true;
            }
        }

        if (is_cancelled) {
            cancelled_shards.push_back(sid);
            act["rule"] = "RULE1_CANCELLED_OUTSIDE_GUARD_WINDOW";
            act["cancelled"] = true;
            act["locked"] = false;
        } else {
            locked_shards.push_back(sid);
            act["rule"] = "RULE1_REJECTED_INSIDE_GUARD_WINDOW";
            act["cancelled"] = false;
            act["locked"] = true;
            act["forcibly_withdrawn"] = false;
        }
        old_shard_actions.push_back(std::move(act));
    }

    // Optional stopping of old node table window subscriptions (leaving snapshot_seq=1 rows in SQLite untouched!)
    if (execute_dispatch && req.contains("stop_old_subscriptions") && req["stop_old_subscriptions"].is_array()) {
        for (const auto& osub : req["stop_old_subscriptions"]) {
            if (!osub.is_object()) continue;
            const std::string onode = osub.value("node_name", fault_node);
            const std::string osub_id = osub.value("sub_id", "");
            const std::string otpath = osub.value("table_path", "");
            const int osnap = osub.value("snapshot_seq", prev_snap);
            if (!onode.empty() && !osub_id.empty() && global_tree_.isNodeOnline(onode)) {
                (void)dispatcher_.controlNodeTableWindow(onode, {
                    {"run_id", run_id},
                    {"sub_id", osub_id},
                    {"snapshot_seq", osnap},
                    {"table_path", otpath},
                    {"enable", false}
                });
            }
        }
    }

    // 4. Active Subgraph Online STN Recomputation & Optional Pair Pruning
    nlohmann::json subgraph_req =
        (req.contains("subgraph") && req["subgraph"].is_object())
            ? req["subgraph"]
            : nlohmann::json::object();

    if (!subgraph_req.contains("anchored_events") || !subgraph_req["anchored_events"].is_object()) {
        subgraph_req["anchored_events"] =
            (req.contains("anchored_events") && req["anchored_events"].is_object())
                ? req["anchored_events"]
                : nlohmann::json::object();
    }
    if (!subgraph_req.contains("vertices") || !subgraph_req["vertices"].is_array()) {
        subgraph_req["vertices"] =
            (req.contains("vertices") && req["vertices"].is_array())
                ? req["vertices"]
                : nlohmann::json::array();
    }
    if (!subgraph_req.contains("constraints") || !subgraph_req["constraints"].is_array()) {
        subgraph_req["constraints"] =
            (req.contains("constraints") && req["constraints"].is_array())
                ? req["constraints"]
                : nlohmann::json::array();
    }
    if (!subgraph_req.contains("auto_prune_optional_pairs")) {
        subgraph_req["auto_prune_optional_pairs"] = req.value("auto_prune_optional_pairs", true);
    }

    // If new_shards are provided without explicit vertices/constraints, synthesize minimal active vertices
    if (subgraph_req["vertices"].empty() && subgraph_req["constraints"].empty() &&
        req.contains("new_shards") && req["new_shards"].is_array() && !req["new_shards"].empty()) {
        subgraph_req["anchored_events"]["N"] = N_rel_ms;
        for (const auto& ns : req["new_shards"]) {
            if (!ns.is_object()) continue;
            const std::string sid = ns.value("shard_id", ns.value("step_id", ""));
            if (sid.empty()) continue;
            subgraph_req["vertices"].push_back({
                {"id", sid},
                {"optional", ns.value("optional", false)},
                {"pair_id", ns.value("pair_id", "")},
                {"test_item", ns.value("test_item", "")}
            });
            const int64_t offset_from_n = ns.value("offset_from_N_ms", int64_t{0});
            if (ns.contains("target_ref_ms") && ns["target_ref_ms"].is_number()) {
                subgraph_req["constraints"].push_back({
                    {"from", "X0"},
                    {"to", sid},
                    {"min_ms", std::max<int64_t>(N_rel_ms, ns["target_ref_ms"].get<int64_t>())},
                    {"label", "接替分片计划触发时刻"}
                });
            } else {
                subgraph_req["constraints"].push_back({
                    {"from", "N"},
                    {"to", sid},
                    {"min_ms", std::max<int64_t>(0, offset_from_n)},
                    {"label", "接替就绪后触发"}
                });
            }
        }
    }

    // Collect all referenced vertex IDs in subgraph_req
    std::vector<std::string> all_sub_verts;
    std::unordered_set<std::string> sub_vert_set;
    auto recordSubVert = [&](const std::string& vid) {
        if (!vid.empty() && vid != "X0" && sub_vert_set.insert(vid).second) {
            all_sub_verts.push_back(vid);
        }
    };
    for (auto it = subgraph_req["anchored_events"].begin(); it != subgraph_req["anchored_events"].end(); ++it) {
        recordSubVert(it.key());
    }
    for (const auto& v : subgraph_req["vertices"]) {
        if (v.is_object()) recordSubVert(v.value("id", ""));
    }
    for (const auto& c : subgraph_req["constraints"]) {
        if (c.is_object()) {
            recordSubVert(c.value("from", ""));
            recordSubVert(c.value("to", ""));
        }
    }

    if (sub_vert_set.count("N") > 0 && !subgraph_req["anchored_events"].contains("N")) {
        subgraph_req["anchored_events"]["N"] = N_rel_ms;
    }
    if (sub_vert_set.count("F") > 0 && !subgraph_req["anchored_events"].contains("F") &&
        (req.contains("F_rel_ms") || req.contains("t_evt_ms"))) {
        const int64_t f_ms = req.contains("F_rel_ms")
            ? static_cast<int64_t>(std::llround(req["F_rel_ms"].get<double>()))
            : static_cast<int64_t>(std::llround(req["t_evt_ms"].get<double>()));
        subgraph_req["anchored_events"]["F"] = f_ms;
    }

    // Optional total_budget_ms upper bound (X0 -> v <= total_budget_ms)
    int64_t total_budget_ms = -1;
    if (subgraph_req.contains("total_budget_ms") && subgraph_req["total_budget_ms"].is_number()) {
        total_budget_ms = subgraph_req["total_budget_ms"].get<int64_t>();
    } else if (req.contains("total_budget_ms") && req["total_budget_ms"].is_number()) {
        total_budget_ms = req["total_budget_ms"].get<int64_t>();
    }
    if (total_budget_ms >= 0) {
        for (const auto& vid : all_sub_verts) {
            subgraph_req["constraints"].push_back({
                {"from", "X0"},
                {"to", vid},
                {"max_ms", total_budget_ms},
                {"label", "总测试窗口预算上限"}
            });
        }
    }

    auto stn_res = StnPlanner::solveSubgraph(subgraph_req);

    // Record CANCELLED_WINDOW_INSUFFICIENT outcomes for every pruned optional pair
    nlohmann::json pruned_outcomes = nlohmann::json::array();
    std::unordered_set<std::string> pruned_pair_ids;
    std::unordered_set<std::string> pruned_vertex_ids;

    if (stn_res.plan_json.contains("pruned_vertex_ids") &&
        stn_res.plan_json["pruned_vertex_ids"].is_array()) {
        for (const auto& pv : stn_res.plan_json["pruned_vertex_ids"]) {
            if (!pv.is_string()) continue;
            const std::string raw_vid = pv.get<std::string>();
            pruned_vertex_ids.insert(raw_vid);
            const std::string start_suf = ".start";
            const std::string end_suf = ".end";
            if (raw_vid.size() > start_suf.size() &&
                raw_vid.compare(raw_vid.size() - start_suf.size(), start_suf.size(), start_suf) == 0) {
                pruned_vertex_ids.insert(raw_vid.substr(0, raw_vid.size() - start_suf.size()));
            } else if (raw_vid.size() > end_suf.size() &&
                       raw_vid.compare(raw_vid.size() - end_suf.size(), end_suf.size(), end_suf) == 0) {
                pruned_vertex_ids.insert(raw_vid.substr(0, raw_vid.size() - end_suf.size()));
            }
        }
    }

    if (stn_res.plan_json.contains("pruned_optional_groups") &&
        stn_res.plan_json["pruned_optional_groups"].is_array()) {
        for (const auto& grp : stn_res.plan_json["pruned_optional_groups"]) {
            if (!grp.is_object()) continue;
            std::string pair_id = grp.value("pair_id", "");
            if (!pair_id.empty()) {
                pruned_pair_ids.insert(pair_id);
            } else if (grp.contains("vertex_ids") && grp["vertex_ids"].is_array() &&
                       !grp["vertex_ids"].empty() && grp["vertex_ids"][0].is_string()) {
                pair_id = grp["vertex_ids"][0].get<std::string>();
            } else {
                pair_id = "OPT_PAIR";
            }

            std::string item_name = grp.value("test_item", "");
            if (item_name.empty()) {
                item_name = grp.value("pair_id", pair_id);
            }

            nlohmann::json outcome = {
                {"run_id", run_id},
                {"item_id", pair_id},
                {"item_name", item_name},
                {"optional_flag", true},
                {"exec_status", "CANCELLED_WINDOW_INSUFFICIENT"},
                {"stimulus_valid", true},
                {"functional_pass", false},
                {"timing_outcome", "ITEM_NOT_EXECUTED"},
                {"detail", "在线STN重算检出负权有向环，成对裁撤可选可逆扰动子任务"}
            };
            {
                std::lock_guard<std::mutex> lk(mtx_);
                dynamic_item_outcomes_.push_back(outcome);
            }
            if (!run_id.empty()) {
                store_.insertTestItemOutcome(outcome);
            }
            pruned_outcomes.push_back(std::move(outcome));
        }
    }

    // 5. Filter surviving shards & execute live incremental dispatch when execute_dispatch == true
    const nlohmann::json cur_params = currentParameters();
    std::unordered_set<std::string> blocked_items_copy;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        blocked_items_copy = unknown_non_idempotent_items_;
    }

    nlohmann::json subscription_acks = nlohmann::json::array();
    if (execute_dispatch && stn_res.feasible &&
        req.contains("new_subscriptions") && req["new_subscriptions"].is_array()) {
        for (const auto& raw_sub : req["new_subscriptions"]) {
            if (!raw_sub.is_object()) continue;
            nlohmann::json sub = expandJsonStrings(raw_sub, cur_params);
            std::string sub_node = sub.value("node_name", takeover_node);
            std::string table_path = sub.value("table_path", "");
            if (sub_node.empty() && !table_path.empty()) {
                sub_node = AssertionEvaluator::extractOwnerNodeFromPath(table_path);
            }
            const std::string sub_id = sub.value("sub_id", generateUniqueId("sub_dyn"));
            if (sub_node.empty() || table_path.empty()) continue;

            auto ack = dispatcher_.controlNodeTableWindow(sub_node, {
                {"run_id", run_id},
                {"sub_id", sub_id},
                {"snapshot_seq", new_snap},
                {"table_path", table_path},
                {"enable", true},
                {"from_cursor", sub.value("from_cursor", int64_t{-1})},
                {"poll_interval_ms", sub.value("poll_interval_ms", 50)}
            });
            subscription_acks.push_back(std::move(ack));
        }
    }

    nlohmann::json surviving_shards = nlohmann::json::array();
    nlohmann::json filtered_out_shards = nlohmann::json::array();
    std::unordered_map<std::string, nlohmann::json> per_node_new_shards;

    if (req.contains("new_shards") && req["new_shards"].is_array()) {
        const nlohmann::json& sched =
            (stn_res.plan_json.contains("schedule") && stn_res.plan_json["schedule"].is_object())
                ? stn_res.plan_json["schedule"]
                : nlohmann::json::object();

        for (const auto& raw_sh : req["new_shards"]) {
            if (!raw_sh.is_object()) continue;
            nlohmann::json sh = expandJsonStrings(raw_sh, cur_params);
            const std::string sid = sh.value("shard_id", sh.value("step_id", generateUniqueId("dyn_shard")));
            const std::string pair_id = sh.value("pair_id", "");
            const std::string item_id = sh.value("item_id", sid);
            const std::string test_item = sh.value("test_item", "");

            const bool is_pruned =
                (!pair_id.empty() && pruned_pair_ids.count(pair_id) > 0) ||
                pruned_vertex_ids.count(sid) > 0 ||
                pruned_vertex_ids.count(sid + ".start") > 0;
            const bool is_blocked_non_idemp =
                (!item_id.empty() && blocked_items_copy.count(item_id) > 0) ||
                (!sid.empty() && blocked_items_copy.count(sid) > 0) ||
                (!test_item.empty() && blocked_items_copy.count(test_item) > 0);

            if (is_pruned || is_blocked_non_idemp) {
                filtered_out_shards.push_back({
                    {"shard_id", sid},
                    {"item_id", item_id},
                    {"pair_id", pair_id},
                    {"reason", is_pruned ? "PRUNED_OPTIONAL_PAIR" : "BLOCKED_UNKNOWN_NON_IDEMPOTENT"}
                });
                continue;
            }

            std::string target_node = sh.value("node_name", "");
            if (target_node.empty() && sh.contains("step") && sh["step"].is_object()) {
                target_node = sh["step"].value("node_name", "");
                if (target_node.empty()) {
                    target_node = AssertionEvaluator::extractOwnerNodeFromPath(sh["step"].value("path", ""));
                }
            }
            if (target_node.empty()) {
                target_node = AssertionEvaluator::extractOwnerNodeFromPath(sh.value("path", ""));
            }
            if (target_node.empty()) {
                target_node = takeover_node;
            }

            int64_t target_ref_ms = N_rel_ms;
            if (sched.contains(sid) && sched[sid].is_number()) {
                target_ref_ms = static_cast<int64_t>(std::llround(sched[sid].get<double>()));
            } else if (sched.contains(sid + ".start") && sched[sid + ".start"].is_number()) {
                target_ref_ms = static_cast<int64_t>(std::llround(sched[sid + ".start"].get<double>()));
            } else if (sh.contains("target_ref_ms") && sh["target_ref_ms"].is_number()) {
                target_ref_ms = static_cast<int64_t>(std::llround(sh["target_ref_ms"].get<double>()));
            } else if (sh.contains("plan_ms") && sh["plan_ms"].is_number()) {
                target_ref_ms = static_cast<int64_t>(std::llround(sh["plan_ms"].get<double>()));
            }

            nlohmann::json desc = sh;
            desc["shard_id"] = sid;
            desc["step_id"] = sh.value("step_id", sid);
            desc["run_id"] = run_id;
            desc["stage"] = sh.value("stage", "测试执行");
            desc["node_name"] = target_node;
            desc["plan_revision"] = next_rev;
            desc["snapshot_seq"] = new_snap;
            desc["target_ref_ms"] = target_ref_ms;
            desc["t_plan_ms"] = target_ref_ms;
            if (!desc.contains("step") || !desc["step"].is_object()) {
                nlohmann::json step_obj = sh;
                step_obj["step_id"] = sid;
                step_obj["node_name"] = target_node;
                desc["step"] = std::move(step_obj);
            } else {
                desc["step"]["step_id"] = desc["step"].value("step_id", sid);
                desc["step"]["node_name"] = target_node;
            }

            surviving_shards.push_back(desc);
            if (!target_node.empty()) {
                if (!per_node_new_shards.count(target_node)) {
                    per_node_new_shards[target_node] = nlohmann::json::array();
                }
                per_node_new_shards[target_node].push_back(std::move(desc));
            }
        }
    }

    nlohmann::json load_acks = nlohmann::json::object();
    if (execute_dispatch && stn_res.feasible && !per_node_new_shards.empty()) {
        std::vector<std::string> target_nodes;
        for (auto& [target_node, shard_arr] : per_node_new_shards) {
            auto ack = dispatcher_.loadNodeShards(target_node, {
                {"run_id", run_id},
                {"stage", req.value("stage", "测试执行")},
                {"plan_revision", next_rev},
                {"snapshot_seq", new_snap},
                {"shards", shard_arr}
            });
            if (ack.value("ok", false)) {
                target_nodes.push_back(target_node);
            }
            load_acks[target_node] = std::move(ack);
        }

        // Broadcast START_REF_TIME so newly participating takeover nodes arm LOADED shards to T_ref
        if (!target_nodes.empty() && (req.contains("ref_epoch_ms") || base_ref_epoch_ms > 0)) {
            dispatcher_.broadcastStartRefTime(target_nodes, run_id, next_rev, base_ref_epoch_ms);
        }
    }

    const double replan_total_ms =
        static_cast<double>(std::max<int64_t>(0, nowSteadyUs() - replan_start_us)) / 1000.0;

    std::vector<std::string> blocked_vec(blocked_items_copy.begin(), blocked_items_copy.end());
    std::sort(blocked_vec.begin(), blocked_vec.end());

    const nlohmann::json pruned_groups_top =
        stn_res.plan_json.value("pruned_optional_groups", nlohmann::json::array());

    nlohmann::json rev_summary = {
        {"run_id", run_id},
        {"fault_node", fault_node},
        {"takeover_node", takeover_node},
        {"target_param", target_param},
        {"previous_snapshot_seq", prev_snap},
        {"snapshot_seq", new_snap},
        {"previous_plan_revision", prev_rev},
        {"plan_revision", next_rev},
        {"decision_rel_ms", decision_rel_ms},
        {"N_rel_ms", N_rel_ms},
        {"feasible", stn_res.feasible},
        {"solve_time_ms", stn_res.solve_time_ms},
        {"replan_total_ms", replan_total_ms},
        {"cancelled_shards", cancelled_shards},
        {"locked_shards", locked_shards},
        {"pruned_optional_groups", pruned_groups_top},
        {"updated_at_epoch_ms", nowEpochMs()}
    };

    {
        std::lock_guard<std::mutex> lk(mtx_);
        revision_history_.push_back(rev_summary);
    }

    ws_server_.broadcastEvent("plan_revision_updated", rev_summary);

    return {
        {"ok", stn_res.feasible},
        {"feasible", stn_res.feasible},
        {"run_id", run_id},
        {"fault_node", fault_node},
        {"takeover_node", takeover_node},
        {"target_param", target_param},
        {"parameters", cur_params},
        {"previous_snapshot_seq", prev_snap},
        {"snapshot_seq", new_snap},
        {"previous_plan_revision", prev_rev},
        {"plan_revision", next_rev},
        {"decision_rel_ms", decision_rel_ms},
        {"N_rel_ms", N_rel_ms},
        {"execute_dispatch", execute_dispatch},
        {"readiness", std::move(readiness_res)},
        {"cancelled_shards", std::move(cancelled_shards)},
        {"locked_shards", std::move(locked_shards)},
        {"offline_frozen_shards", std::move(offline_frozen_shards)},
        {"unknown_non_idempotent_items", std::move(blocked_vec)},
        {"host_locked_reversible_faults", std::move(host_locked_reversible_faults)},
        {"old_shard_actions", std::move(old_shard_actions)},
        {"safety_outcomes", std::move(safety_outcomes)},
        {"stn_plan", std::move(stn_res.plan_json)},
        {"diagnostics", std::move(stn_res.diagnostics)},
        {"solve_time_ms", stn_res.solve_time_ms},
        {"replan_total_ms", replan_total_ms},
        {"pruned_optional_groups", pruned_groups_top},
        {"pruned_outcomes", std::move(pruned_outcomes)},
        {"dynamic_item_outcomes", collectedDynamicItemOutcomes()},
        {"surviving_shards", std::move(surviving_shards)},
        {"filtered_out_shards", std::move(filtered_out_shards)},
        {"subscription_acks", std::move(subscription_acks)},
        {"load_acks", std::move(load_acks)}
    };
}

}  // namespace thesis
