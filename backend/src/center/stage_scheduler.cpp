#include "center/stage_scheduler.hpp"
#include "common/resource_tree.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <future>
#include <optional>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include "center/layered_verdict_engine.hpp"
#include "center/metric_analyzer.hpp"
#include "common/logger.hpp"
#include "common/time_utils.hpp"
#include "compiler/stn_planner.hpp"

namespace thesis {

namespace {

bool isBusinessStage(const std::string& stage_name) {
    return !stage_name.empty() && stage_name != "环境准备" && stage_name != "环境清理";
}

std::vector<std::string> resolveRunPhaseOrder(const nlohmann::json& spec) {
    std::vector<std::string> order;
    if (spec.is_object() && spec.contains("phase_order") && spec["phase_order"].is_array()) {
        for (const auto& p : spec["phase_order"]) {
            if (p.is_string() && !p.get<std::string>().empty()) {
                if (std::find(order.begin(), order.end(), p.get<std::string>()) == order.end()) {
                    order.push_back(p.get<std::string>());
                }
            }
        }
    }
    if (!order.empty()) return order;
    return {"环境准备", "测试执行", "环境清理"};
}

std::string resolveStepNodeName(const nlohmann::json& item) {
    std::string nn = item.value("node_name", "");
    if (nn.empty()) {
        nn = AssertionEvaluator::extractOwnerNodeFromPath(item.value("path", ""));
    }
    return nn;
}

bool isPureNodeActionStep(const nlohmann::json& item) {
    if (!item.is_object()) return false;
    const std::string itype = item.value("type", "step");
    if (itype != "step" && itype != "task") return false;
    const std::string act = item.value("action", "command");
    if (act == "assert" || act == "branch" || act == "retrieve") return false;
    if ((act == "wait" || act == "wait_until") && resolveStepNodeName(item).empty()) {
        return false;
    }
    if (item.contains("args") && item["args"].is_object() &&
        item["args"].contains("_plan_revision_override")) {
        return false;
    }
    for (const char* ok : {"local_ops", "operations"}) {
        if (item.contains(ok) && item[ok].is_array()) {
            for (const auto& op : item[ok]) {
                if (op.is_object() && op.contains("args") && op["args"].is_object() &&
                    op["args"].contains("_plan_revision_override")) {
                    return false;
                }
            }
        }
    }
    return (act == "command" || act == "exec" || act == "fault" || act == "drms" ||
            act == "wait" || act == "wait_until");
}

std::string inferStepSideEffect(const nlohmann::json& step) {
    if (step.contains("side_effect") && step["side_effect"].is_string()) {
        std::string se = step["side_effect"].get<std::string>();
        if (!se.empty()) return se;
    }
    const std::string act = step.value("action", "command");
    if (act == "wait" || act == "wait_until" || act == "assert") {
        return "readonly";
    }
    if (step.value("category", "") == "fault" || act == "fault") {
        return "reversible_pair";
    }
    return "non_idempotent";
}

nlohmann::json extractStageTableSubscriptions(const nlohmann::json& spec,
                                              const std::string& stage_name) {
    nlohmann::json out = nlohmann::json::array();
    if (!spec.is_object() || !spec.contains("table_subscriptions")) {
        return out;
    }
    const auto& ts = spec["table_subscriptions"];
    if (ts.is_object() && ts.contains(stage_name) && ts[stage_name].is_array()) {
        return ts[stage_name];
    }
    if (ts.is_array()) {
        for (const auto& sub : ts) {
            if (sub.is_object() && sub.value("stage", "测试执行") == stage_name) {
                out.push_back(sub);
            }
        }
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> resolveSubscriptionTargets(const nlohmann::json& sub) {
    std::vector<std::pair<std::string, std::string>> targets;
    if (!sub.is_object()) return targets;

    const std::string base_path = sub.value("table_path", "");
    const std::string base_owner = AssertionEvaluator::extractOwnerNodeFromPath(base_path);

    auto adaptPathForNode = [&](const std::string& node_name, const std::string& raw_p) -> std::string {
        if (!base_owner.empty() && base_owner != node_name) {
            const std::string prefix = "/root/" + base_owner + "/";
            if (raw_p.rfind(prefix, 0) == 0) {
                return "/root/" + node_name + "/" + raw_p.substr(prefix.size());
            }
        }
        return raw_p;
    };

    if (sub.contains("per_node_paths") && sub["per_node_paths"].is_object() && !sub["per_node_paths"].empty()) {
        const auto& pmap = sub["per_node_paths"];
        if (sub.contains("nodes") && sub["nodes"].is_array() && !sub["nodes"].empty()) {
            for (const auto& n : sub["nodes"]) {
                if (!n.is_string()) continue;
                std::string nn = n.get<std::string>();
                std::string tp = pmap.contains(nn) && pmap[nn].is_string()
                    ? pmap[nn].get<std::string>()
                    : adaptPathForNode(nn, base_path);
                if (!nn.empty() && !tp.empty()) targets.emplace_back(nn, tp);
            }
        } else {
            for (auto it = pmap.begin(); it != pmap.end(); ++it) {
                if (it.value().is_string() && !it.key().empty()) {
                    targets.emplace_back(it.key(), it.value().get<std::string>());
                }
            }
        }
        return targets;
    }

    if (sub.contains("nodes") && sub["nodes"].is_array() && !sub["nodes"].empty()) {
        for (const auto& n : sub["nodes"]) {
            if (!n.is_string()) continue;
            std::string nn = n.get<std::string>();
            std::string tp = adaptPathForNode(nn, base_path);
            if (!nn.empty() && !tp.empty()) {
                targets.emplace_back(nn, tp);
            }
        }
        return targets;
    }

    std::string single_node = sub.value("node_name", base_owner);
    if (!single_node.empty() && !base_path.empty()) {
        targets.emplace_back(single_node, adaptPathForNode(single_node, base_path));
    }
    return targets;
}

std::optional<int64_t> extractNumericPlanValue(const nlohmann::json& v) {
    if (v.is_number_integer() || v.is_number_unsigned()) {
        return v.get<int64_t>();
    }
    if (v.is_number_float()) {
        return static_cast<int64_t>(std::llround(v.get<double>()));
    }
    if (v.is_object()) {
        for (const char* k : {"target_ref_ms", "t_plan_ms", "plan_ms", "earliest_ms", "min_ms", "t_min_ms"}) {
            if (v.contains(k) && v[k].is_number()) {
                return static_cast<int64_t>(std::llround(v[k].get<double>()));
            }
        }
    }
    return std::nullopt;
}

std::unordered_map<std::string, int64_t> extractStnPlannedStartMap(
    const nlohmann::json& spec,
    const std::string& stage_name) {
    std::unordered_map<std::string, int64_t> out;
    if (!spec.is_object() || !spec.contains("stn_plan") || !spec["stn_plan"].is_object()) {
        return out;
    }
    const auto& stn = spec["stn_plan"];

    auto absorbIdAndVal = [&](const std::string& raw_id, const nlohmann::json& val_node) {
        if (raw_id.empty()) return;
        const std::string end_suf = ".end";
        const std::string rdy_suf = ".ready";
        const std::string stp_suf = ".stop";
        if ((raw_id.size() > end_suf.size() && raw_id.compare(raw_id.size() - end_suf.size(), end_suf.size(), end_suf) == 0) ||
            (raw_id.size() > rdy_suf.size() && raw_id.compare(raw_id.size() - rdy_suf.size(), rdy_suf.size(), rdy_suf) == 0) ||
            (raw_id.size() > stp_suf.size() && raw_id.compare(raw_id.size() - stp_suf.size(), stp_suf.size(), stp_suf) == 0)) {
            return;
        }
        auto val = extractNumericPlanValue(val_node);
        if (!val.has_value()) return;
        std::string key = raw_id;
        const std::string start_suf = ".start";
        if (key.size() > start_suf.size() &&
            key.compare(key.size() - start_suf.size(), start_suf.size(), start_suf) == 0) {
            key = key.substr(0, key.size() - start_suf.size());
        }
        out[key] = std::max<int64_t>(0, *val);
    };

    auto scanContainer = [&](const nlohmann::json& container) {
        if (!container.is_object()) return;
        if (container.contains("shards") && container["shards"].is_array()) {
            for (const auto& sh : container["shards"]) {
                if (!sh.is_object()) continue;
                std::string id = sh.value("shard_id", sh.value("step_id", sh.value("id", "")));
                absorbIdAndVal(id, sh);
            }
        }
        if (container.contains("schedule") && container["schedule"].is_object()) {
            for (auto it = container["schedule"].begin(); it != container["schedule"].end(); ++it) {
                absorbIdAndVal(it.key(), it.value());
            }
        }
        if (container.contains("vertices")) {
            const auto& verts = container["vertices"];
            if (verts.is_array()) {
                for (const auto& v : verts) {
                    if (v.is_object()) {
                        absorbIdAndVal(v.value("id", ""), v);
                    }
                }
            } else if (verts.is_object()) {
                for (auto it = verts.begin(); it != verts.end(); ++it) {
                    absorbIdAndVal(it.key(), it.value());
                }
            }
        }
    };

    if (stn.contains("stages") && stn["stages"].is_object() && stn["stages"].contains(stage_name)) {
        scanContainer(stn["stages"][stage_name]);
    }
    if (out.empty()) {
        scanContainer(stn);
    }
    return out;
}

std::unordered_map<std::string, int64_t> computeFallbackStageSchedule(
    const nlohmann::json& items,
    const nlohmann::json& stage_table_subs) {
    // Lower-bound edge u -> v with minimum delay d (t[v] >= t[u] + d)
    struct LbEdge {
        std::string from;
        std::string to;
        int64_t min_delay = 0;
    };
    std::set<std::string> verts = {"X0"};
    std::vector<LbEdge> edges;

    auto addLb = [&](const std::string& from, const std::string& to, int64_t d) {
        verts.insert(from);
        verts.insert(to);
        edges.push_back({from, to, d});
    };

    auto estDur = [](const nlohmann::json& st) -> int64_t {
        if (st.contains("est_duration_ms") && st["est_duration_ms"].is_number()) {
            return std::max<int64_t>(0, st["est_duration_ms"].get<int64_t>());
        }
        if (st.value("action", "") == "wait") {
            return std::max<int64_t>(0, st.value("duration_ms", int64_t{0}));
        }
        if (st.contains("operations") && st["operations"].is_array()) {
            int64_t sum = 0;
            for (const auto& op : st["operations"]) {
                if (!op.is_object()) continue;
                if (op.value("action", "exec") == "wait") {
                    sum += std::max<int64_t>(0, op.value("duration_ms", int64_t{0}));
                } else if (op.contains("est_duration_ms") && op["est_duration_ms"].is_number()) {
                    sum += std::max<int64_t>(0, op["est_duration_ms"].get<int64_t>());
                }
            }
            return sum;
        }
        return 0;
    };

    auto applyTw = [&](const nlohmann::json& st, const std::string& start_v) {
        if (!st.contains("time_window") || !st["time_window"].is_object()) return;
        const auto& tw = st["time_window"];
        const int64_t lo = std::max<int64_t>(0, tw.value("at_least_ms", tw.value("min_ms", int64_t{0})));
        const std::string ref = tw.value("after_step_id", tw.value("after_step", std::string{}));
        if (ref.empty() || ref == "STAGE_START" || ref == "X0") {
            addLb("X0", start_v, lo);
        } else if (ref.find('.') != std::string::npos) {
            addLb(ref, start_v, lo);
        } else {
            addLb(ref + ".end", start_v, lo);
        }
    };

    auto itemHasUpperTw = [](const nlohmann::json& obj) -> bool {
        if (!obj.is_object()) return false;
        auto hasHi = [](const nlohmann::json& x) {
            return x.contains("time_window") && x["time_window"].is_object() &&
                   x["time_window"].value("at_most_ms", x["time_window"].value("max_ms", int64_t{0})) > 0;
        };
        if (hasHi(obj)) return true;
        if (obj.value("type", "") == "parallel" && obj.contains("branches") && obj["branches"].is_array()) {
            for (const auto& br : obj["branches"]) {
                if (br.is_object() && hasHi(br)) return true;
            }
        }
        return false;
    };

    std::string prev_end = "X0";
    if (items.is_array()) {
        for (std::size_t idx = 0; idx < items.size(); ++idx) {
            const auto& item = items[idx];
            if (!item.is_object()) continue;
            const std::string sid = item.value("step_id", "");
            if (sid.empty()) continue;
            const std::string itype = item.value("type", "step");
            if (itype == "parallel" && item.contains("branches") && item["branches"].is_array()) {
                const std::string p_start = sid + ".start";
                const std::string p_end = sid + ".end";
                int64_t sync_barrier_cushion_ms = 0;
                if (prev_end != "X0" && item.contains("sync_tolerance_ms")) {
                    bool any_downstream_hi = false;
                    for (std::size_t j = idx; j < items.size(); ++j) {
                        if (itemHasUpperTw(items[j])) {
                            any_downstream_hi = true;
                            break;
                        }
                    }
                    if (!any_downstream_hi) {
                        sync_barrier_cushion_ms = 50;
                    }
                }
                addLb(prev_end, p_start, sync_barrier_cushion_ms);
                applyTw(item, p_start);
                addLb(p_start, p_end, 0);
                for (const auto& br : item["branches"]) {
                    if (!br.is_object()) continue;
                    const std::string bid = br.value("step_id", "");
                    if (bid.empty()) continue;
                    const std::string b_start = bid + ".start";
                    const std::string b_end = bid + ".end";
                    addLb(p_start, b_start, 0);
                    applyTw(br, b_start);
                    addLb(b_start, b_end, estDur(br));
                    addLb(b_end, p_end, 0);
                }
                prev_end = p_end;
            } else {
                const std::string s_start = sid + ".start";
                const std::string s_end = sid + ".end";
                addLb(prev_end, s_start, 0);
                applyTw(item, s_start);
                addLb(s_start, s_end, estDur(item));
                prev_end = s_end;
            }
        }
    }

    if (stage_table_subs.is_array()) {
        for (const auto& sub : stage_table_subs) {
            if (!sub.is_object()) continue;
            const std::string sub_id = sub.value("sub_id", "");
            const std::string anchor = sub.value("anchor_step_id", "");
            const int64_t lead = std::max<int64_t>(0, sub.value("lead_ms", int64_t{0}));
            if (!sub_id.empty()) {
                const std::string rdy_v = sub_id + ".ready";
                addLb("X0", rdy_v, 0);
                applyTw(sub, rdy_v);
                if (!anchor.empty() && lead > 0) {
                    addLb(rdy_v, anchor + ".start", lead);
                }
            }
        }
    }

    std::unordered_map<std::string, int64_t> dist;
    for (const auto& v : verts) dist[v] = 0;
    const std::size_t n = verts.size();
    for (std::size_t iter = 0; iter < n; ++iter) {
        bool changed = false;
        for (const auto& e : edges) {
            const int64_t cand = dist[e.from] + e.min_delay;
            if (cand > dist[e.to]) {
                dist[e.to] = cand;
                changed = true;
            }
        }
        if (!changed) break;
    }

    // Propagate parallel parent start lower bound down to branches if anchor constrained P.start
    for (const auto& e : edges) {
        const int64_t cand = dist[e.from] + e.min_delay;
        if (cand > dist[e.to]) dist[e.to] = cand;
    }

    std::unordered_map<std::string, int64_t> out;
    const std::string start_suf = ".start";
    for (const auto& [k, val] : dist) {
        if (k.size() > start_suf.size() &&
            k.compare(k.size() - start_suf.size(), start_suf.size(), start_suf) == 0) {
            out[k.substr(0, k.size() - start_suf.size())] = std::max<int64_t>(0, val);
        }
    }
    return out;
}

void preserveGatekeeperFlagsInOutput(nlohmann::json& step_res) {
    if (!step_res.is_object()) return;
    if (!step_res.contains("output") || !step_res["output"].is_object()) {
        nlohmann::json prev_out = step_res.contains("output") ? step_res["output"] : nlohmann::json(nullptr);
        step_res["output"] = nlohmann::json::object();
        if (!prev_out.is_null()) {
            step_res["output"]["raw"] = std::move(prev_out);
        }
    }
    auto& out_obj = step_res["output"];
    for (const char* k : {"expired", "lock_conflict", "lease_frozen", "frozen_by_lease",
                          "precondition_failed", "dep_failed", "plan_revision",
                          "min_accepted_revision"}) {
        if (step_res.contains(k) && !out_obj.contains(k)) {
            out_obj[k] = step_res[k];
        } else if (step_res.contains("data") && step_res["data"].is_object() &&
                   step_res["data"].contains(k) && !out_obj.contains(k)) {
            out_obj[k] = step_res["data"][k];
        }
    }
}

bool isNodeGatekeeperRejected(const nlohmann::json& step_res) {
    return LayeredVerdictEngine::isNodeGatekeeperRejected(step_res);
}

std::string trimWhitespace(std::string s) {
    std::size_t first = 0;
    while (first < s.size() && std::isspace(static_cast<unsigned char>(s[first]))) {
        ++first;
    }
    std::size_t last = s.size();
    while (last > first && std::isspace(static_cast<unsigned char>(s[last - 1]))) {
        --last;
    }
    return s.substr(first, last - first);
}

std::string jsonScalarToPlainStrLocal(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer() || v.is_number_unsigned()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
    }
    if (v.is_null()) return "";
    return v.dump();
}

std::string expandParamPlaceholdersLocal(std::string text, const nlohmann::json& params) {
    if (text.empty() || !params.is_object() || text.find("${") == std::string::npos) {
        return text;
    }
    for (auto it = params.begin(); it != params.end(); ++it) {
        const std::string token = "${" + it.key() + "}";
        const std::string repl = jsonScalarToPlainStrLocal(it.value());
        std::size_t pos = 0;
        while ((pos = text.find(token, pos)) != std::string::npos) {
            text.replace(pos, token.size(), repl);
            pos += repl.size();
        }
    }
    return text;
}

nlohmann::json expandJsonStringsLocal(const nlohmann::json& val, const nlohmann::json& params) {
    if (val.is_string()) {
        return expandParamPlaceholdersLocal(val.get<std::string>(), params);
    }
    if (val.is_array()) {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& el : val) {
            arr.push_back(expandJsonStringsLocal(el, params));
        }
        return arr;
    }
    if (val.is_object()) {
        nlohmann::json obj = nlohmann::json::object();
        for (auto it = val.begin(); it != val.end(); ++it) {
            obj[it.key()] = expandJsonStringsLocal(it.value(), params);
        }
        return obj;
    }
    return val;
}

void collectPlaceholderTokensInJson(const nlohmann::json& val, std::set<std::string>& out_params) {
    if (val.is_string()) {
        const std::string& s = val.get_ref<const std::string&>();
        std::size_t pos = 0;
        while ((pos = s.find("${", pos)) != std::string::npos) {
            const std::size_t end = s.find('}', pos + 2);
            if (end == std::string::npos) break;
            if (end > pos + 2) {
                out_params.insert(s.substr(pos + 2, end - (pos + 2)));
            }
            pos = end + 1;
        }
        return;
    }
    if (val.is_array()) {
        for (const auto& el : val) {
            collectPlaceholderTokensInJson(el, out_params);
        }
        return;
    }
    if (val.is_object()) {
        for (auto it = val.begin(); it != val.end(); ++it) {
            collectPlaceholderTokensInJson(it.value(), out_params);
        }
    }
}

void collectDirectItemBoundParams(const nlohmann::json& item, std::set<std::string>& out_params) {
    if (!item.is_object()) return;
    if (item.contains("_bound_rebind_params") && item["_bound_rebind_params"].is_array()) {
        for (const auto& p : item["_bound_rebind_params"]) {
            if (p.is_string() && !p.get<std::string>().empty()) {
                out_params.insert(p.get<std::string>());
            }
        }
    }
    for (const char* k : {"_raw_node_ref", "_raw_path", "_raw_args", "_raw_expected",
                          "_raw_drms_statement", "_raw_condition_tree", "_raw_condition_text",
                          "_raw_gate_condition_tree", "_raw_gate_condition_text",
                          "_raw_stop_condition_tree", "_raw_stop_condition_text",
                          "_raw_nodes", "_raw_paths", "raw_nodes", "raw_table_path",
                          "operations"}) {
        if (item.contains(k)) {
            collectPlaceholderTokensInJson(item[k], out_params);
        }
    }
}

void collectRecursiveItemBoundParams(const nlohmann::json& item, std::set<std::string>& out_params) {
    if (!item.is_object()) return;
    collectDirectItemBoundParams(item, out_params);
    if (item.contains("branches") && item["branches"].is_array()) {
        for (const auto& br : item["branches"]) {
            collectRecursiveItemBoundParams(br, out_params);
        }
    }
    if (item.contains("then_items") && item["then_items"].is_array()) {
        for (const auto& sub : item["then_items"]) {
            collectRecursiveItemBoundParams(sub, out_params);
        }
    }
    if (item.contains("else_items") && item["else_items"].is_array()) {
        for (const auto& sub : item["else_items"]) {
            collectRecursiveItemBoundParams(sub, out_params);
        }
    }
}

nlohmann::json extractFirstCompareLeafLocal(const nlohmann::json& ctree) {
    if (!ctree.is_object() || ctree.empty()) return nlohmann::json::object();
    if (ctree.value("kind", "compare") == "logic") {
        if (ctree.contains("left")) {
            auto l = extractFirstCompareLeafLocal(ctree["left"]);
            if (!l.empty()) return l;
        }
        if (ctree.contains("right")) {
            return extractFirstCompareLeafLocal(ctree["right"]);
        }
        return nlohmann::json::object();
    }
    return ctree;
}

nlohmann::json extractStageRebindRules(const nlohmann::json& spec,
                                       const std::string& stage_name) {
    nlohmann::json out = nlohmann::json::array();
    if (!spec.is_object() || !spec.contains("rebind_rules") || !spec["rebind_rules"].is_array()) {
        return out;
    }
    for (const auto& rb : spec["rebind_rules"]) {
        if (rb.is_object() && rb.value("stage", "测试执行") == stage_name) {
            out.push_back(rb);
        }
    }
    return out;
}

int64_t computeControllableDurationMsLocal(const nlohmann::json& item) {
    if (!item.is_object()) return 0;
    if (item.contains("est_duration_ms") && item["est_duration_ms"].is_number()) {
        return std::max<int64_t>(0, item["est_duration_ms"].get<int64_t>());
    }
    if (item.contains("exec_budget_ms") && item["exec_budget_ms"].is_number()) {
        return std::max<int64_t>(0, item["exec_budget_ms"].get<int64_t>());
    }
    const std::string itype = item.value("type", "step");
    const std::string action = item.value("action", "command");
    if (itype == "assertion" || action == "assert") {
        const std::string mode = item.value("mode", "immediate");
        if (mode == "hold" || mode == "within_hold") {
            return std::max<int64_t>(0, item.value("hold_ms", int64_t{0}));
        }
        return 0;
    }
    if (action == "wait" || (itype == "wait" && action != "wait_until")) {
        return std::max<int64_t>(0, item.value("duration_ms", int64_t{0}));
    }
    auto estReplayOp = [](const nlohmann::json& obj) -> int64_t {
        const std::string p = obj.value("path", "");
        if (p.find("/加载并同步回放本地数据包") != std::string::npos &&
            obj.contains("args") && obj["args"].is_object()) {
            const auto& a = obj["args"];
            if (a.contains("max_frames") && a["max_frames"].is_number() &&
                a.contains("interval_ms") && a["interval_ms"].is_number()) {
                const int64_t mf = a["max_frames"].get<int64_t>();
                const int64_t iv = a["interval_ms"].get<int64_t>();
                if (mf > 1 && iv > 0) return (mf - 1) * iv;
            }
        }
        return 0;
    };
    if (item.contains("operations") && item["operations"].is_array()) {
        int64_t sum = 0;
        for (const auto& op : item["operations"]) {
            if (!op.is_object()) continue;
            if (op.value("action", "exec") == "wait") {
                sum += std::max<int64_t>(0, op.value("duration_ms", int64_t{0}));
            } else if (op.contains("est_duration_ms") && op["est_duration_ms"].is_number()) {
                sum += std::max<int64_t>(0, op["est_duration_ms"].get<int64_t>());
            } else {
                sum += estReplayOp(op);
            }
        }
        return sum;
    }
    return estReplayOp(item);
}

nlohmann::json normalizePredispatchStepLog(const std::string& run_id,
                                           const std::string& stage,
                                           const std::string& shard_id,
                                           const std::string& node_name,
                                           const nlohmann::json& step_spec,
                                           const nlohmann::json& raw_payload) {
    nlohmann::json out = raw_payload.is_object() ? raw_payload : nlohmann::json::object();
    const std::string eff_action =
        (step_spec.value("category", "") == "fault") ? "fault" : step_spec.value("action", "command");

    out["run_id"] = out.value("run_id", run_id);
    if (out["run_id"].get<std::string>().empty()) out["run_id"] = run_id;
    out["stage"] = out.value("stage", stage);
    if (out["stage"].get<std::string>().empty()) out["stage"] = stage;
    out["step_id"] = shard_id;
    out["name"] = out.value("name", step_spec.value("name", shard_id));
    out["node_name"] = out.value("node_name", node_name);
    if (out["node_name"].get<std::string>().empty()) out["node_name"] = node_name;
    out["action"] = eff_action;
    out["category"] = step_spec.value("category", eff_action);
    out["parent_step_id"] = step_spec.value("parent_step_id", "");
    out["group_kind"] = step_spec.value("group_kind", "");
    out["optional_flag"] = step_spec.value("optional", false);
    if (!out.contains("path") || !out["path"].is_string() || out["path"].get<std::string>().empty()) {
        out["path"] = step_spec.value("path", "");
    }

    preserveGatekeeperFlagsInOutput(out);

    for (const char* k : {"source_start_epoch_ms", "source_end_epoch_ms", "target_epoch_ms",
                          "wakeup_error_ms", "from_predispatch", "exec_status", "skipped",
                          "gate_blocked", "frozen_by_lease", "lease_frozen", "dep_failed",
                          "lock_conflict", "expired", "precondition_failed",
                          "plan_revision", "min_accepted_revision", "shard_id"}) {
        if (raw_payload.contains(k) && !out["output"].contains(k)) {
            out["output"][k] = raw_payload[k];
        }
    }
    out["output"]["from_predispatch"] = out["output"].value("from_predispatch", true);
    out["output"]["parent_step_id"] = step_spec.value("parent_step_id", "");
    out["output"]["group_kind"] = step_spec.value("group_kind", "");
    out["output"]["optional"] = step_spec.value("optional", false);

    if (out["output"].contains("source_start_epoch_ms") &&
        out["output"]["source_start_epoch_ms"].is_number_integer()) {
        const int64_t src_t0 = out["output"]["source_start_epoch_ms"].get<int64_t>();
        if (src_t0 > 0 && out.value("start_epoch_ms", int64_t{0}) <= 0) {
            out["start_epoch_ms"] = src_t0;
        }
    }
    if (out["output"].contains("source_end_epoch_ms") &&
        out["output"]["source_end_epoch_ms"].is_number_integer()) {
        const int64_t src_t1 = out["output"]["source_end_epoch_ms"].get<int64_t>();
        if (src_t1 > 0 && out.value("end_epoch_ms", int64_t{0}) <= 0) {
            out["end_epoch_ms"] = src_t1;
        }
    }
    if (!out.contains("start_epoch_ms")) out["start_epoch_ms"] = nowEpochMs();
    if (!out.contains("end_epoch_ms")) out["end_epoch_ms"] = nowEpochMs();
    if (!out.contains("duration_ms")) {
        out["duration_ms"] = static_cast<double>(
            std::max<int64_t>(0, out.value("end_epoch_ms", int64_t{0}) - out.value("start_epoch_ms", int64_t{0})));
    }
    return out;
}

bool itemsArrayHasTestItemTags(const nlohmann::json& items) {
    if (!items.is_array()) return false;
    for (const auto& item : items) {
        if (!item.is_object()) continue;
        if (item.contains("test_item") && item["test_item"].is_string() &&
            !item["test_item"].get<std::string>().empty()) {
            return true;
        }
        if (item.contains("branches") && itemsArrayHasTestItemTags(item["branches"])) {
            return true;
        }
        if (item.contains("then_items") && itemsArrayHasTestItemTags(item["then_items"])) {
            return true;
        }
        if (item.contains("else_items") && itemsArrayHasTestItemTags(item["else_items"])) {
            return true;
        }
    }
    return false;
}

bool specHasExplicitTestItemTags(const nlohmann::json& spec) {
    if (!spec.is_object()) return false;
    if (spec.contains("test_items") && spec["test_items"].is_array() && !spec["test_items"].empty()) {
        return true;
    }
    if (spec.contains("stages") && spec["stages"].is_object()) {
        for (auto it = spec["stages"].begin(); it != spec["stages"].end(); ++it) {
            if (itemsArrayHasTestItemTags(it.value())) {
                return true;
            }
        }
    }
    if (spec.contains("event_watchers") && spec["event_watchers"].is_array()) {
        for (const auto& ew : spec["event_watchers"]) {
            if (ew.is_object() && ew.contains("actions") && itemsArrayHasTestItemTags(ew["actions"])) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace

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
      event_watcher_(dispatcher, assertion_eval, store, ws_server, 200),
      dynamic_coord_(dispatcher, assertion_eval, dispatcher.globalTree(), store, ws_server) {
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
    event_watcher_.setCustomItemCallback([this](const std::string& rid,
                                                const std::string& stg,
                                                const nlohmann::json& act) -> bool {
        return executeRetrieveAssignItem(rid, stg, act, false);
    });
    assertion_eval_.setStore(&store_);
}

StageScheduler::~StageScheduler() {
    cancelActiveRun();
    stopStageRebindMonitor();
    if (worker_.joinable()) worker_.join();
    stopStageRebindMonitor();
    awaitAndStopStageTableSubscriptions(false, true);
}

nlohmann::json StageScheduler::startRun(const nlohmann::json& spec,
                                        const std::string& dsl_source,
                                        bool single_step_mode,
                                        const std::set<std::string>& breakpoints) {
    if (running_.load()) {
        bool state_running = true;
        {
            std::lock_guard<std::mutex> lk(state_mtx_);
            state_running = active_state_.value("running", false);
        }
        if (state_running) {
            return {{"ok", false}, {"error", "当前已有正在执行的测试任务，请等待完成或先取消"}};
        }
    }
    if (worker_.joinable()) worker_.join();
    stopStageRebindMonitor();
    awaitAndStopStageTableSubscriptions(false, true);

    const std::string run_id = generateUniqueId("run");
    const std::string case_name = spec.value("case_name", "未命名测试用例");
    const std::string dispatch_mode =
        (spec.value("dispatch_mode", "predispatch") == "central_rpc") ? "central_rpc" : "predispatch";

    cancel_flag_.store(false);
    timeline_conflict_.store(false);
    current_snapshot_seq_.store(1);
    timeline_.resetForNewRun();

    const nlohmann::json init_params = DynamicPlanCoordinator::normalizeParametersMap(
        spec.contains("parameters") ? spec["parameters"] : nlohmann::json::object());

    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        runtime_params_ = init_params;
        adjusted_rebind_params_.clear();
        adjusted_executed_step_ids_.clear();
        pruned_rebind_pairs_.clear();
        pruned_rebind_steps_.clear();
        pruned_rebind_items_.clear();
        skipped_optional_items_.clear();
        started_or_completed_steps_.clear();
        stage_items_spec_ = nlohmann::json::array();
        stage_table_subs_specs_ = nlohmann::json::array();
        stage_sampling_rules_ = nlohmann::json::array();
        active_rebind_rules_.clear();
    }

    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        run_ctx_ = RunExecutionContext{};
        step_anchors_.clear();
        task_groups_.clear();
        child_to_parent_group_.clear();
        preset_item_outcomes_.clear();
        active_run_id_ = run_id;
        run_dispatch_mode_ = dispatch_mode;
        active_spec_ = spec;
        active_stage_for_watcher_.clear();

        std::function<void(const nlohmann::json&, bool)> indexGroupsFromItems =
            [&](const nlohmann::json& arr, bool inherited_opt) {
                if (!arr.is_array()) return;
                for (const auto& it : arr) {
                    if (!it.is_object()) continue;
                    const std::string itype = it.value("type", "step");
                    const std::string sid = it.value("step_id", "");
                    const bool is_opt = inherited_opt || it.value("optional", false);
                    if (itype == "parallel" && !sid.empty() &&
                        it.contains("branches") && it["branches"].is_array()) {
                        TaskGroupRuntimeMeta gm;
                        gm.group_id = sid;
                        gm.group_kind = it.value("expanded_from_list", false)
                            ? "multi_host_task"
                            : "parallel_group";
                        for (const auto& br : it["branches"]) {
                            if (!br.is_object()) continue;
                            const std::string bid = br.value("step_id", "");
                            if (bid.empty()) continue;
                            const std::string btype = br.value("type", "step");
                            const std::string bact = br.value("action", "command");
                            if (btype == "assertion" || bact == "assert") continue;
                            const bool br_opt = is_opt || br.value("optional", false);
                            if (br_opt) gm.optional_children.push_back(bid);
                            else gm.mandatory_children.push_back(bid);
                            child_to_parent_group_[bid] = sid;
                        }
                        task_groups_[sid] = std::move(gm);
                        indexGroupsFromItems(it["branches"], is_opt);
                    } else if (itype == "if_branch") {
                        if (it.contains("then_items")) indexGroupsFromItems(it["then_items"], is_opt);
                        if (it.contains("else_items")) indexGroupsFromItems(it["else_items"], is_opt);
                    }
                }
            };
        if (spec.contains("stages") && spec["stages"].is_object()) {
            for (auto sit = spec["stages"].begin(); sit != spec["stages"].end(); ++sit) {
                indexGroupsFromItems(sit.value(), false);
            }
        }
    }
    {
        std::lock_guard<std::mutex> lk(predispatch_mtx_);
        expected_shards_.clear();
        predispatch_results_.clear();
    }
    {
        std::lock_guard<std::mutex> lk(event_mtx_);
        ready_events_.clear();
        ready_events_by_node_.clear();
        expected_event_nodes_.clear();
        event_subscribers_.clear();
    }

    running_.store(true);
    step_ctrl_.resetForNewRun(single_step_mode, breakpoints);
    const uint64_t plan_rev = dispatcher_.bumpPlanRevision();
    const int64_t start_epoch_ms = nowEpochMs();
    run_start_epoch_ms_.store(start_epoch_ms);
    stage_start_epoch_ms_.store(start_epoch_ms);
    dynamic_coord_.resetForRun(run_id, start_epoch_ms, plan_rev, init_params);

    {
        const auto p_order = resolveRunPhaseOrder(spec);
        nlohmann::json stg_statuses = nlohmann::json::object();
        for (const auto& ph : p_order) {
            stg_statuses[ph] = "pending";
        }
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_ = {
            {"run_id", run_id},
            {"case_name", case_name},
            {"dispatch_mode", dispatch_mode},
            {"plan_revision", plan_rev},
            {"snapshot_seq", 1},
            {"running", true},
            {"phase_order", p_order},
            {"current_stage", p_order.empty() ? "环境准备" : p_order.front()},
            {"current_step_id", ""},
            {"verdict", "RUNNING"},
            {"verdict_category", "SUT_VERDICT"},
            {"verdict_code", "RUNNING"},
            {"start_epoch_ms", start_epoch_ms},
            {"step_statuses", nlohmann::json::object()},
            {"branch_decisions", nlohmann::json::object()},
            {"stage_statuses", std::move(stg_statuses)}
        };
    }

    worker_ = std::thread(&StageScheduler::executeRunThread, this, run_id, spec, dsl_source);
    return {
        {"ok", true},
        {"run_id", run_id},
        {"case_name", case_name},
        {"plan_revision", plan_rev},
        {"dispatch_mode", dispatch_mode}
    };
}

bool StageScheduler::cancelActiveRun() {
    if (!running_.load()) return false;
    cancel_flag_.store(true);
    rebind_monitor_stop_.store(true);
    rebind_monitor_cv_.notify_all();
    step_ctrl_.abortWait();
    predispatch_cv_.notify_all();
    event_cv_.notify_all();
    dispatcher_.cancelAllRunningTasks(true);
    return true;
}

nlohmann::json StageScheduler::activeRunSnapshot() const {
    std::lock_guard<std::mutex> lk(state_mtx_);
    nlohmann::json snap = active_state_;
    snap["plan_revision"] = dispatcher_.currentPlanRevision();
    snap["snapshot_seq"] = std::max(current_snapshot_seq_.load(), dynamic_coord_.currentSnapshotSeq());
    snap["debug"] = step_ctrl_.statusJson();
    return snap;
}

void StageScheduler::onTableDeltaBatch(const std::string& node_name, const nlohmann::json& payload) {
    if (!payload.is_object() || !payload.contains("rows") || !payload["rows"].is_array()) {
        return;
    }
    const auto& raw_rows = payload["rows"];
    if (raw_rows.empty()) return;

    const int64_t recv_ms = nowEpochMs();
    std::string run_id = payload.value("run_id", "");
    if (run_id.empty()) {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        run_id = active_run_id_;
    }
    if (run_id.empty()) return;

    const int snap_seq = payload.value(
        "snapshot_seq",
        std::max(current_snapshot_seq_.load(), dynamic_coord_.currentSnapshotSeq()));
    const std::string sub_id = payload.value("sub_id", "");
    const std::string eff_node = payload.value("node_name", node_name);
    const std::string table_path = payload.value("table_path", "");

    std::vector<nlohmann::json> records;
    records.reserve(raw_rows.size());
    for (const auto& r : raw_rows) {
        if (!r.is_object()) continue;
        const int64_t row_cursor = r.value("cursor", r.value("row_cursor", int64_t{0}));
        const int64_t collect_ts = r.value("collect_timestamp_ms", recv_ms);
        const int64_t source_ts = r.value("source_timestamp_ms", collect_ts);
        nlohmann::json row_obj = r.contains("row") ? r["row"] : r;
        records.push_back({
            {"run_id", run_id},
            {"snapshot_seq", snap_seq},
            {"sub_id", sub_id},
            {"node_name", eff_node},
            {"table_path", table_path},
            {"row_cursor", row_cursor},
            {"source_timestamp_ms", source_ts},
            {"collect_timestamp_ms", collect_ts},
            {"center_recv_ms", recv_ms},
            {"row", std::move(row_obj)}
        });
    }
    if (records.empty()) return;

    store_.insertTableWindowRows(records);
    ws_server_.broadcastEvent("table_delta_batch", {
        {"run_id", run_id},
        {"sub_id", sub_id},
        {"snapshot_seq", snap_seq},
        {"node_name", eff_node},
        {"table_path", table_path},
        {"row_count", records.size()},
        {"center_recv_ms", recv_ms}
    });
}

void StageScheduler::onEventReadyNotify(const std::string& node_name, const nlohmann::json& payload) {
    if (!payload.is_object()) return;
    const std::string event_id = payload.value("event_id", "");
    if (event_id.empty()) return;

    const std::string payload_run_id = payload.value("run_id", "");
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        if (!payload_run_id.empty() && !active_run_id_.empty() && payload_run_id != active_run_id_) {
            return;
        }
    }

    const std::string eff_node = payload.value("node_name", node_name);
    EventReadyRecord rec;
    rec.ok = payload.value("ok", true);
    rec.source_epoch_ms = payload.value("source_epoch_ms", nowEpochMs());
    rec.detail = payload.value("detail", "");
    rec.payload = payload;
    if (!rec.payload.contains("node_name")) {
        rec.payload["node_name"] = eff_node;
    }

    std::vector<std::string> forward_targets;
    bool should_forward = false;
    nlohmann::json forward_payload = rec.payload;

    {
        std::lock_guard<std::mutex> lk(event_mtx_);
        ready_events_by_node_[event_id][eff_node] = rec;

        bool aggregate_ready = true;
        bool aggregate_ok = rec.ok;
        auto exp_it = expected_event_nodes_.find(event_id);
        if (exp_it != expected_event_nodes_.end() && !exp_it->second.empty()) {
            if (!rec.ok) {
                aggregate_ready = true;
                aggregate_ok = false;
            } else {
                const auto& by_node = ready_events_by_node_[event_id];
                for (const auto& req_node : exp_it->second) {
                    auto nit = by_node.find(req_node);
                    if (nit == by_node.end()) {
                        aggregate_ready = false;
                        break;
                    }
                    if (!nit->second.ok) {
                        aggregate_ok = false;
                        aggregate_ready = true;
                        break;
                    }
                }
            }
        }

        if (aggregate_ready) {
            EventReadyRecord agg = rec;
            agg.ok = aggregate_ok;
            agg.payload["ok"] = aggregate_ok;
            ready_events_[event_id] = agg;
            forward_payload = agg.payload;

            auto sub_it = event_subscribers_.find(event_id);
            if (sub_it != event_subscribers_.end()) {
                for (const auto& target : sub_it->second) {
                    if (!target.empty() && (exp_it != expected_event_nodes_.end() || target != eff_node)) {
                        forward_targets.push_back(target);
                    }
                }
                should_forward = !forward_targets.empty();
            }
        }
    }

    event_cv_.notify_all();
    if (should_forward) {
        dispatcher_.forwardEventReadyNotify(forward_targets, forward_payload);
    }
}

void StageScheduler::onPredispatchStepResult(const std::string& node_name, const nlohmann::json& payload) {
    if (!payload.is_object()) return;

    std::string active_rid;
    std::string fallback_stage;
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        if (!running_.load()) return;
        active_rid = active_run_id_;
        fallback_stage = active_stage_for_watcher_;
    }

    const std::string payload_rid = payload.value("run_id", "");
    if (!payload_rid.empty() && !active_rid.empty() && payload_rid != active_rid) {
        return;
    }

    const std::string shard_id = payload.value("shard_id", payload.value("step_id", ""));
    if (shard_id.empty()) return;

    nlohmann::json step_spec = nlohmann::json::object();
    std::string stage_name = payload.value("stage", fallback_stage);
    std::string eff_node = payload.value("node_name", node_name);
    nlohmann::json norm_res;
    bool need_log = false;

    {
        std::lock_guard<std::mutex> lk(predispatch_mtx_);
        auto it = expected_shards_.find(shard_id);
        if (it != expected_shards_.end()) {
            if (it->second.logged) {
                return;
            }
            it->second.logged = true;
            step_spec = it->second.step_spec;
            if (!it->second.stage.empty()) stage_name = it->second.stage;
            if (eff_node.empty()) eff_node = it->second.node_name;
            norm_res = normalizePredispatchStepLog(
                it->second.run_id, stage_name, shard_id, eff_node, step_spec, payload);
            predispatch_results_[shard_id] = norm_res;
            need_log = true;
        } else {
            if (predispatch_results_.count(shard_id) > 0) {
                return;
            }
            norm_res = normalizePredispatchStepLog(
                active_rid, stage_name, shard_id, eff_node, step_spec, payload);
            predispatch_results_[shard_id] = norm_res;
            need_log = true;
        }
    }

    if (need_log) {
        const bool skipped = payload.value("skipped", false) ||
                             norm_res["output"].value("skipped", false);
        const bool gate_blocked = payload.value("gate_blocked", false) ||
                                  norm_res["output"].value("gate_blocked", false);
        const std::string exec_status = payload.value(
            "exec_status", norm_res["output"].value("exec_status", ""));
        const bool is_precond_skip =
            (skipped || gate_blocked) && (exec_status == "CANCELLED_PRECOND_UNMET" || gate_blocked);

        if (!is_precond_skip && norm_res.value("ok", false) &&
            step_spec.value("_adjusted_by_rebind", false)) {
            norm_res["output"]["adjusted_by_rebind"] = true;
            norm_res["output"]["exec_status"] = "EXECUTED_AFTER_ADJUST";
            std::lock_guard<std::mutex> lk(predispatch_mtx_);
            predispatch_results_[shard_id] = norm_res;
        }
        store_.insertStepLog(norm_res);

        if (is_precond_skip) {
            const bool is_opt_step = step_spec.value("optional", false);
            std::string item_name = step_spec.value("test_item", "");
            if (item_name.empty()) item_name = payload.value("test_item", "");
            if (item_name.empty()) item_name = shard_id;
            if (is_opt_step) {
                recordGateSkippedOptionalItem(step_spec);
            }
            nlohmann::json precond_outcome = {
                {"run_id", norm_res.value("run_id", active_rid)},
                {"item_id", shard_id},
                {"item_name", item_name},
                {"optional_flag", is_opt_step},
                {"exec_status", "CANCELLED_PRECOND_UNMET"},
                {"stimulus_valid", false},
                {"functional_pass", false},
                {"timing_outcome", "ITEM_NOT_EXECUTED"},
                {"t_in_src_ms", norm_res["output"].value("source_start_epoch_ms", int64_t{0})},
                {"t_out_src_ms", norm_res["output"].value("source_end_epoch_ms", int64_t{0})},
                {"detail", norm_res.value("message", "前置门控条件未满足")}
            };
            recordPresetItemOutcome(precond_outcome, true);
            store_.insertTestItemOutcome(precond_outcome);
            updateStepState(shard_id, is_opt_step ? "skipped" : "failed",
                            norm_res.value("message", "前置门控条件未满足"));
            nlohmann::json rec_res = norm_res;
            if (is_opt_step) {
                rec_res["ok"] = true;
            } else {
                rec_res["ok"] = false;
                rec_res["precondition_failed"] = true;
            }
            recordStepOutcome(stage_name, step_spec, rec_res);
        } else {
            const bool ok = norm_res.value("ok", false);
            if (ok && step_spec.value("_adjusted_by_rebind", false)) {
                const std::string t_item = step_spec.value("test_item", "");
                if (isBusinessStage(stage_name) && !t_item.empty()) {
                    recordPresetItemOutcome({
                        {"run_id", norm_res.value("run_id", active_rid)},
                        {"item_id", t_item},
                        {"item_name", t_item},
                        {"optional_flag", step_spec.value("optional", false)},
                        {"exec_status", "EXECUTED_AFTER_ADJUST"}
                    }, false);
                }
            }
            updateStepState(shard_id, ok ? "passed" : "failed", norm_res.value("message", ""));
            recordStepOutcome(stage_name, step_spec, norm_res);
        }
    }

    predispatch_cv_.notify_all();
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

void StageScheduler::recordPresetItemOutcome(const nlohmann::json& outcome,
                                             bool allow_overwrite_adjusted) {
    if (!outcome.is_object()) return;
    const std::string iid = outcome.value("item_id", "");
    const std::string iname = outcome.value("item_name", iid);
    const std::string next_st = outcome.value("exec_status", "");

    auto isTerminalNonOk = [](const std::string& st) {
        return st == "CANCELLED_WINDOW_INSUFFICIENT" ||
               st == "CANCELLED_PRECOND_UNMET" ||
               st == "EXECUTION_UNKNOWN" ||
               st == "STIMULUS_FAILED";
    };

    std::lock_guard<std::mutex> lk(run_ctx_mtx_);
    for (auto& existing : preset_item_outcomes_) {
        if (!existing.is_object()) continue;
        const std::string eid = existing.value("item_id", "");
        const std::string ename = existing.value("item_name", eid);
        const bool same_key = (!iid.empty() && (iid == eid || iid == ename)) ||
                              (!iname.empty() && (iname == eid || iname == ename));
        if (!same_key) continue;

        const std::string prev_st = existing.value("exec_status", "");
        if (isTerminalNonOk(prev_st)) {
            if (!isTerminalNonOk(next_st)) {
                return;
            }
        }
        if (allow_overwrite_adjusted) {
            existing = outcome;
        }
        return;
    }
    preset_item_outcomes_.push_back(outcome);
}

void StageScheduler::recordGateSkippedOptionalItem(const nlohmann::json& item) {
    if (!item.is_object() || !item.value("optional", false)) return;
    const std::string test_item = item.value("test_item", "");
    if (test_item.empty()) return;
    std::lock_guard<std::mutex> lk(rebind_state_mtx_);
    skipped_optional_items_.insert(test_item);
}

bool StageScheduler::isItemPrunedByRebind(const nlohmann::json& item) const {
    if (!item.is_object()) return false;
    const std::string sid = item.value("step_id", item.value("assertion_id", ""));
    const std::string pair_id = item.value("pair_id", "");
    const std::string test_item = item.value("test_item", "");
    const bool is_opt = item.value("optional", false);

    std::lock_guard<std::mutex> lk(rebind_state_mtx_);
    if (!pair_id.empty() && pruned_rebind_pairs_.count(pair_id) > 0) {
        return true;
    }
    if (!sid.empty() && pruned_rebind_steps_.count(sid) > 0) {
        return true;
    }
    if (is_opt && !test_item.empty() && pruned_rebind_items_.count(test_item) > 0) {
        return true;
    }
    return false;
}

bool StageScheduler::isCompanionOptionalSkipped(const nlohmann::json& item) const {
    if (!item.is_object() || !item.value("optional", false)) return false;
    const std::string test_item = item.value("test_item", "");
    if (test_item.empty()) return false;
    std::lock_guard<std::mutex> lk(rebind_state_mtx_);
    return skipped_optional_items_.count(test_item) > 0;
}

nlohmann::json StageScheduler::materializeItemWithRuntimeParams(const nlohmann::json& orig_item,
                                                                bool& was_adjusted) const {
    was_adjusted = false;
    if (!orig_item.is_object()) return orig_item;

    nlohmann::json cur_params;
    std::set<std::string> adjusted_params;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        if (adjusted_rebind_params_.empty()) {
            return orig_item;
        }
        cur_params = runtime_params_;
        adjusted_params = adjusted_rebind_params_;
    }

    if (orig_item.value("type", "step") == "parallel" &&
        orig_item.contains("branches") && orig_item["branches"].is_array()) {
        nlohmann::json out_par = orig_item;
        nlohmann::json new_branches = nlohmann::json::array();
        bool any_br_adj = false;
        for (const auto& br : orig_item["branches"]) {
            bool br_adj = false;
            new_branches.push_back(materializeItemWithRuntimeParams(br, br_adj));
            if (br_adj) any_br_adj = true;
        }
        out_par["branches"] = std::move(new_branches);
        if (any_br_adj) {
            out_par["_adjusted_by_rebind"] = true;
            was_adjusted = true;
        }
        return out_par;
    }

    std::set<std::string> direct_bound;
    collectDirectItemBoundParams(orig_item, direct_bound);
    bool binds_adjusted = false;
    for (const auto& p : direct_bound) {
        if (adjusted_params.count(p) > 0) {
            binds_adjusted = true;
            break;
        }
    }
    if (!binds_adjusted) {
        return orig_item;
    }

    was_adjusted = true;
    nlohmann::json out = orig_item;
    nlohmann::json eff_params = cur_params;

    if (out.contains("_raw_node_ref") && out["_raw_node_ref"].is_string()) {
        const std::string new_node =
            expandParamPlaceholdersLocal(out["_raw_node_ref"].get<std::string>(), eff_params);
        out["node_name"] = new_node;
        if (!new_node.empty()) {
            eff_params["SELF_NODE"] = new_node;
        }
    } else if (out.contains("node_name") && out["node_name"].is_string() &&
               !out["node_name"].get<std::string>().empty()) {
        eff_params["SELF_NODE"] = out["node_name"].get<std::string>();
    }

    if (out.contains("_raw_path") && out["_raw_path"].is_string()) {
        const std::string new_path =
            expandParamPlaceholdersLocal(out["_raw_path"].get<std::string>(), eff_params);
        out["path"] = new_path;
        if (!out.contains("_raw_node_ref") || out.value("node_name", "").empty()) {
            const std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(new_path);
            if (!owner.empty()) {
                out["node_name"] = owner;
                eff_params["SELF_NODE"] = owner;
            }
        }
    }

    if (out.contains("_raw_args")) {
        out["args"] = expandJsonStringsLocal(out["_raw_args"], eff_params);
    }
    if (out.contains("_raw_expected")) {
        out["expected"] = expandJsonStringsLocal(out["_raw_expected"], eff_params);
    }
    if (out.contains("_raw_drms_statement") && out["_raw_drms_statement"].is_string()) {
        const std::string new_stmt =
            expandParamPlaceholdersLocal(out["_raw_drms_statement"].get<std::string>(), eff_params);
        out["drms_statement"] = new_stmt;
        if (!out.contains("args") || !out["args"].is_object()) {
            out["args"] = nlohmann::json::object();
        }
        out["args"]["sql_cmd"] = new_stmt;
        if (!out.contains("_raw_path") && !out.value("node_name", "").empty()) {
            out["path"] = dispatcher_.globalTree().resolveNativeCommandPath(
                out["node_name"].get<std::string>());
        }
    }

    if (out.contains("_raw_condition_tree") && out["_raw_condition_tree"].is_object() &&
        !out["_raw_condition_tree"].empty()) {
        nlohmann::json new_ctree = expandJsonStringsLocal(out["_raw_condition_tree"], eff_params);
        out["condition_tree"] = new_ctree;
        if (out.contains("_raw_condition_text") && out["_raw_condition_text"].is_string()) {
            out["condition_text"] =
                expandParamPlaceholdersLocal(out["_raw_condition_text"].get<std::string>(), eff_params);
        } else if (out.contains("condition_text") && out["condition_text"].is_string()) {
            out["condition_text"] =
                expandParamPlaceholdersLocal(out["condition_text"].get<std::string>(), eff_params);
        }

        const nlohmann::json first_leaf = extractFirstCompareLeafLocal(new_ctree);
        if (!first_leaf.empty()) {
            if (first_leaf.contains("path") && first_leaf["path"].is_string()) {
                out["path"] = first_leaf["path"];
            }
            if (first_leaf.contains("op") && first_leaf["op"].is_string()) {
                out["op"] = first_leaf["op"];
            }
            if (first_leaf.contains("expected")) {
                out["expected"] = first_leaf["expected"];
            }
            if (!out.contains("_raw_node_ref")) {
                const std::string owner =
                    AssertionEvaluator::extractOwnerNodeFromPath(out.value("path", ""));
                if (!owner.empty()) {
                    out["node_name"] = owner;
                }
            }
        }
        if (out.value("name", "").rfind("断言 ", 0) == 0 &&
            out.contains("condition_text") && out["condition_text"].is_string() &&
            !out["condition_text"].get<std::string>().empty()) {
            out["name"] = "断言 " + out["condition_text"].get<std::string>();
        }
    }

    if (out.contains("_raw_gate_condition_tree") && out["_raw_gate_condition_tree"].is_object() &&
        !out["_raw_gate_condition_tree"].empty()) {
        out["gate_condition_tree"] = expandJsonStringsLocal(out["_raw_gate_condition_tree"], eff_params);
    }
    if (out.contains("_raw_gate_condition_text") && out["_raw_gate_condition_text"].is_string()) {
        out["gate_condition_text"] =
            expandParamPlaceholdersLocal(out["_raw_gate_condition_text"].get<std::string>(), eff_params);
    }

    if (out.contains("operations") && out["operations"].is_array()) {
        for (auto& op : out["operations"]) {
            if (!op.is_object()) continue;
            if (op.contains("_raw_path") && op["_raw_path"].is_string()) {
                op["path"] = expandParamPlaceholdersLocal(op["_raw_path"].get<std::string>(), eff_params);
            } else if (!orig_item.value("node_name", "").empty() &&
                       out.value("node_name", "") != orig_item.value("node_name", "") &&
                       op.contains("path") && op["path"].is_string()) {
                const std::string old_pfx = "/root/" + orig_item.value("node_name", "") + "/";
                const std::string cur_p = op["path"].get<std::string>();
                if (cur_p.rfind(old_pfx, 0) == 0) {
                    op["path"] = "/root/" + out.value("node_name", "") + "/" + cur_p.substr(old_pfx.size());
                }
            }
            if (op.contains("_raw_args")) {
                op["args"] = expandJsonStringsLocal(op["_raw_args"], eff_params);
            }
            if (op.contains("_raw_guard_condition_tree") && op["_raw_guard_condition_tree"].is_object() &&
                !op["_raw_guard_condition_tree"].empty()) {
                op["guard_condition_tree"] = expandJsonStringsLocal(op["_raw_guard_condition_tree"], eff_params);
            }
        }
        if (out["operations"].size() == 1 && out["operations"][0].is_object()) {
            const auto& op0 = out["operations"][0];
            if (op0.contains("path")) out["path"] = op0["path"];
            if (op0.contains("args")) out["args"] = op0["args"];
            if (op0.contains("guard_condition_tree")) out["gate_condition_tree"] = op0["guard_condition_tree"];
        }
    }

    out["_adjusted_by_rebind"] = true;
    return out;
}

nlohmann::json StageScheduler::materializeTableSubscriptionsWithRuntimeParams(
    const nlohmann::json& stage_table_subs) const {
    if (!stage_table_subs.is_array() || stage_table_subs.empty()) {
        return stage_table_subs;
    }
    nlohmann::json cur_params;
    std::set<std::string> adjusted_params;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        if (adjusted_rebind_params_.empty()) {
            return stage_table_subs;
        }
        cur_params = runtime_params_;
        adjusted_params = adjusted_rebind_params_;
    }

    nlohmann::json out = nlohmann::json::array();
    for (const auto& sub : stage_table_subs) {
        if (!sub.is_object()) {
            out.push_back(sub);
            continue;
        }
        std::set<std::string> bound;
        collectDirectItemBoundParams(sub, bound);
        bool hit = false;
        for (const auto& p : bound) {
            if (adjusted_params.count(p) > 0) {
                hit = true;
                break;
            }
        }
        if (!hit) {
            out.push_back(sub);
            continue;
        }

        nlohmann::json msub = sub;
        if (sub.contains("raw_nodes") && sub["raw_nodes"].is_array() && !sub["raw_nodes"].empty()) {
            nlohmann::json new_nodes = nlohmann::json::array();
            for (const auto& rn : sub["raw_nodes"]) {
                if (rn.is_string()) {
                    const std::string expanded = expandParamPlaceholdersLocal(rn.get<std::string>(), cur_params);
                    if (!expanded.empty()) new_nodes.push_back(expanded);
                }
            }
            if (!new_nodes.empty()) {
                msub["nodes"] = new_nodes;
            }
        }
        const std::string raw_tp = sub.value("raw_table_path", "");
        if (!raw_tp.empty() && msub.contains("nodes") && msub["nodes"].is_array() && !msub["nodes"].empty()) {
            nlohmann::json pmap = nlohmann::json::object();
            std::string first_tp;
            for (const auto& n : msub["nodes"]) {
                if (!n.is_string()) continue;
                const std::string nn = n.get<std::string>();
                nlohmann::json np = cur_params;
                np["SELF_NODE"] = nn;
                const std::string rpath = expandParamPlaceholdersLocal(raw_tp, np);
                pmap[nn] = rpath;
                if (first_tp.empty()) first_tp = rpath;
            }
            if (!first_tp.empty()) msub["table_path"] = first_tp;
            if (!pmap.empty()) msub["per_node_paths"] = std::move(pmap);
        } else if (!raw_tp.empty()) {
            msub["table_path"] = expandParamPlaceholdersLocal(raw_tp, cur_params);
        }
        if (sub.contains("_raw_stop_condition_tree") && sub["_raw_stop_condition_tree"].is_object() &&
            !sub["_raw_stop_condition_tree"].empty()) {
            msub["stop_condition_tree"] = expandJsonStringsLocal(sub["_raw_stop_condition_tree"], cur_params);
        }
        out.push_back(std::move(msub));
    }
    return out;
}

nlohmann::json StageScheduler::materializeSpecForVerdict(const nlohmann::json& spec) const {
    if (!spec.is_object()) return spec;
    std::set<std::string> adj_step_ids;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        if (adjusted_rebind_params_.empty() || adjusted_executed_step_ids_.empty()) {
            return spec;
        }
        adj_step_ids = adjusted_executed_step_ids_;
    }

    std::function<nlohmann::json(const nlohmann::json&)> rewriteItems =
        [&](const nlohmann::json& arr) -> nlohmann::json {
            if (!arr.is_array()) return arr;
            nlohmann::json out_arr = nlohmann::json::array();
            for (const auto& it : arr) {
                if (!it.is_object()) {
                    out_arr.push_back(it);
                    continue;
                }
                const std::string itype = it.value("type", "step");
                if (itype == "if_branch") {
                    nlohmann::json cp = it;
                    if (cp.contains("then_items")) cp["then_items"] = rewriteItems(cp["then_items"]);
                    if (cp.contains("else_items")) cp["else_items"] = rewriteItems(cp["else_items"]);
                    out_arr.push_back(std::move(cp));
                    continue;
                }
                if (itype == "parallel" && it.contains("branches") && it["branches"].is_array()) {
                    nlohmann::json cp = it;
                    cp["branches"] = rewriteItems(cp["branches"]);
                    out_arr.push_back(std::move(cp));
                    continue;
                }
                const std::string sid = it.value("step_id", it.value("assertion_id", ""));
                if (!sid.empty() && adj_step_ids.count(sid) > 0) {
                    bool dummy = false;
                    out_arr.push_back(materializeItemWithRuntimeParams(it, dummy));
                } else {
                    out_arr.push_back(it);
                }
            }
            return out_arr;
        };

    nlohmann::json out_spec = spec;
    if (out_spec.contains("stages") && out_spec["stages"].is_object()) {
        for (const auto& ph : resolveRunPhaseOrder(out_spec)) {
            if (isBusinessStage(ph) && out_spec["stages"].contains(ph)) {
                out_spec["stages"][ph] = rewriteItems(out_spec["stages"][ph]);
            }
        }
    }
    return out_spec;
}

void StageScheduler::reconfigureStageSamplingForRebind(const std::string& run_id,
                                                       const std::string& stage_name,
                                                       const std::string& target_param,
                                                       const std::string& old_node,
                                                       const std::string& takeover_node) {
    nlohmann::json sampling_rules;
    nlohmann::json cur_params;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        sampling_rules = stage_sampling_rules_;
        cur_params = runtime_params_;
    }
    if (!sampling_rules.is_array() || sampling_rules.empty()) return;

    bool any_rule_bound = false;
    struct NodeSampleBucket {
        int interval_ms = 500;
        int batch_size = 0;
        std::vector<std::string> paths;
    };
    std::unordered_map<std::string, NodeSampleBucket> per_node_samples;

    for (const auto& sr : sampling_rules) {
        if (!sr.is_object()) continue;
        const std::string sr_stg = sr.value("stage", "");
        if (sr_stg != stage_name && !(isBusinessStage(stage_name) && sr_stg == "*")) continue;
        std::set<std::string> sr_bound;
        collectDirectItemBoundParams(sr, sr_bound);
        if (sr_bound.count(target_param) > 0) {
            any_rule_bound = true;
        }
        const int iv = sr.value("interval_ms", 500);
        const int bs = (sr.contains("batch_size") && sr["batch_size"].is_number_integer())
            ? sr["batch_size"].get<int>()
            : 0;
        const nlohmann::json src_nodes =
            (sr.contains("_raw_nodes") && sr["_raw_nodes"].is_array() && !sr["_raw_nodes"].empty())
                ? expandJsonStringsLocal(sr["_raw_nodes"], cur_params)
                : sr.value("nodes", nlohmann::json::array());
        const nlohmann::json src_paths =
            (sr.contains("_raw_paths") && sr["_raw_paths"].is_array() && !sr["_raw_paths"].empty())
                ? expandJsonStringsLocal(sr["_raw_paths"], cur_params)
                : sr.value("paths", nlohmann::json::array());

        std::vector<std::string> all_paths;
        if (src_paths.is_array()) {
            for (const auto& p : src_paths) {
                if (p.is_string()) all_paths.push_back(p.get<std::string>());
            }
        }
        if (src_nodes.is_array()) {
            for (const auto& n : src_nodes) {
                if (!n.is_string()) continue;
                const std::string nn = n.get<std::string>();
                if (nn.empty()) continue;
                auto& bucket = per_node_samples[nn];
                bucket.interval_ms = iv;
                if (bs > 0) bucket.batch_size = bs;
                for (const auto& p : all_paths) {
                    const std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(p);
                    if (owner.empty() || owner == nn) {
                        bucket.paths.push_back(p);
                    }
                }
            }
        }
    }

    if (!any_rule_bound) return;

    if (!takeover_node.empty() && per_node_samples.count(takeover_node) > 0 &&
        !per_node_samples[takeover_node].paths.empty()) {
        const auto& spec_item = per_node_samples[takeover_node];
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
        dispatcher_.configureNodeSampling(takeover_node, cfg);
    }
    if (!old_node.empty() && old_node != takeover_node) {
        auto oit = per_node_samples.find(old_node);
        if (oit == per_node_samples.end() || oit->second.paths.empty()) {
            dispatcher_.configureNodeSampling(old_node, {{"enable", false}});
        } else {
            nlohmann::json cfg = {
                {"enable", true},
                {"run_id", run_id},
                {"stage", stage_name},
                {"interval_ms", oit->second.interval_ms},
                {"paths", oit->second.paths}
            };
            if (oit->second.batch_size > 0) {
                cfg["batch_size"] = oit->second.batch_size;
            }
            dispatcher_.configureNodeSampling(old_node, cfg);
        }
    }
}

nlohmann::json StageScheduler::buildRemainingStageSubgraph(const std::string& stage_name,
                                                           int64_t stage_start_epoch_ms) const {
    nlohmann::json stage_items;
    std::set<std::string> started_steps;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        stage_items = stage_items_spec_;
        started_steps = started_or_completed_steps_;
    }

    nlohmann::json spec_copy;
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        spec_copy = active_spec_;
    }

    const int64_t eff_ref_ms =
        (stage_start_epoch_ms > 0) ? stage_start_epoch_ms : run_start_epoch_ms_.load();
    const int64_t n_est_ms = std::max<int64_t>(0, nowEpochMs() - eff_ref_ms);
    const int64_t stg_start_steady = timeline_.stageStartSteadyMs();

    nlohmann::json anchored_events = nlohmann::json::object();
    nlohmann::json vertices = nlohmann::json::array();
    nlohmann::json constraints = nlohmann::json::array();
    std::unordered_map<std::string, std::string> remaining_end_vid;
    std::vector<std::string> optional_vids;

    std::string prev_end_vid;
    std::string prev_mand_end_vid;
    int64_t mandatory_tail_span_ms = 0;

    auto addItemToSubgraph = [&](const nlohmann::json& st, bool sequential) {
        if (!st.is_object()) return;
        const std::string sid = st.value("step_id", "");
        if (sid.empty() || started_steps.count(sid) > 0) return;

        const bool opt = st.value("optional", false);
        const std::string pair_id = st.value("pair_id", "");
        const std::string test_item = st.value("test_item", "");
        const int64_t dur = computeControllableDurationMsLocal(st);

        vertices.push_back({
            {"id", sid},
            {"optional", opt},
            {"pair_id", pair_id},
            {"test_item", test_item}
        });
        if (opt) optional_vids.push_back(sid);

        std::string end_vid = sid;
        if (dur > 0) {
            end_vid = sid + ".end";
            vertices.push_back({
                {"id", end_vid},
                {"optional", opt},
                {"pair_id", pair_id},
                {"test_item", test_item}
            });
            if (opt) optional_vids.push_back(end_vid);
            constraints.push_back({
                {"from", sid},
                {"to", end_vid},
                {"min_ms", dur},
                {"max_ms", dur},
                {"label", "步骤执行时长预算"}
            });
        }
        remaining_end_vid[sid] = end_vid;

        constraints.push_back({
            {"from", "N"},
            {"to", sid},
            {"min_ms", 0},
            {"label", "重绑定就绪后触发"}
        });

        if (sequential) {
            if (!prev_end_vid.empty()) {
                constraints.push_back({
                    {"from", prev_end_vid},
                    {"to", sid},
                    {"min_ms", 0},
                    {"label", "顺序前置约束"}
                });
            }
            if (!opt && !prev_mand_end_vid.empty() && prev_mand_end_vid != prev_end_vid) {
                constraints.push_back({
                    {"from", prev_mand_end_vid},
                    {"to", sid},
                    {"min_ms", 0},
                    {"label", "必选主干顺序约束"}
                });
            }
            prev_end_vid = end_vid;
            if (!opt) {
                prev_mand_end_vid = end_vid;
                mandatory_tail_span_ms += dur;
            }
        }

        if (st.contains("time_window") && st["time_window"].is_object()) {
            const auto& tw = st["time_window"];
            const int64_t lo = std::max<int64_t>(0, tw.value("at_least_ms", tw.value("min_ms", int64_t{0})));
            const int64_t hi = tw.value("at_most_ms", tw.value("max_ms", int64_t{0}));
            const std::string ref_id = tw.value("after_step_id", tw.value("after_step", std::string{}));

            std::string from_v = "X0";
            int64_t anchor_known_ms = 0;
            bool anchor_is_fixed = true;
            if (!ref_id.empty() && ref_id != "X0" && ref_id != "STAGE_START") {
                auto rit = remaining_end_vid.find(ref_id);
                if (rit != remaining_end_vid.end()) {
                    from_v = rit->second;
                    anchor_is_fixed = false;
                } else {
                    auto end_opt = timeline_.getStepEndSteadyMs(ref_id);
                    if (end_opt.has_value()) {
                        const int64_t rel_ms = std::min<int64_t>(
                            n_est_ms, std::max<int64_t>(0, *end_opt - stg_start_steady));
                        anchored_events[ref_id] = rel_ms;
                        from_v = ref_id;
                        anchor_known_ms = rel_ms;
                    } else {
                        from_v = "N";
                        anchor_known_ms = n_est_ms;
                    }
                }
            }

            if (lo > 0 || from_v != "X0") {
                constraints.push_back({
                    {"from", from_v},
                    {"to", sid},
                    {"min_ms", lo},
                    {"label", "相对时间窗口下界"}
                });
                if (!opt && !anchor_is_fixed) {
                    mandatory_tail_span_ms += lo;
                }
            }
            if (hi > 0 && hi >= lo) {
                if (opt || !anchor_is_fixed || (anchor_known_ms + hi >= n_est_ms + 300)) {
                    constraints.push_back({
                        {"from", from_v},
                        {"to", sid},
                        {"max_ms", hi},
                        {"label", "相对时间窗口上界"}
                    });
                }
            }
        }
    };

    if (stage_items.is_array()) {
        for (const auto& item : stage_items) {
            if (!item.is_object()) continue;
            const std::string sid = item.value("step_id", "");
            if (!sid.empty() && started_steps.count(sid) > 0) continue;

            if (item.value("type", "step") == "parallel" &&
                item.contains("branches") && item["branches"].is_array()) {
                for (const auto& br : item["branches"]) {
                    addItemToSubgraph(br, false);
                }
            } else {
                addItemToSubgraph(item, true);
            }
        }
    }

    nlohmann::json subgraph = {
        {"anchored_events", std::move(anchored_events)},
        {"vertices", std::move(vertices)},
        {"constraints", std::move(constraints)},
        {"auto_prune_optional_pairs", true}
    };

    if (spec_copy.contains("stage_budgets") && spec_copy["stage_budgets"].is_object() &&
        spec_copy["stage_budgets"].contains(stage_name) &&
        spec_copy["stage_budgets"][stage_name].is_number()) {
        const int64_t stage_budget_ms = spec_copy["stage_budgets"][stage_name].get<int64_t>();
        if (stage_budget_ms > 0) {
            if (stage_budget_ms >= n_est_ms + mandatory_tail_span_ms + 800) {
                subgraph["total_budget_ms"] = stage_budget_ms;
            } else if (stage_budget_ms < n_est_ms + mandatory_tail_span_ms && !optional_vids.empty()) {
                const int64_t opt_cap_ms = std::min<int64_t>(stage_budget_ms, std::max<int64_t>(0, n_est_ms - 1));
                for (const auto& ov : optional_vids) {
                    subgraph["constraints"].push_back({
                        {"from", "X0"},
                        {"to", ov},
                        {"max_ms", opt_cap_ms},
                        {"label", "阶段剩余窗口不足裁剪约束"}
                    });
                }
            }
        }
    }

    return subgraph;
}

bool StageScheduler::evaluatePendingRebindRulesLocked(const std::string& run_id,
                                                      const std::string& stage_name) {
    std::size_t rule_count = 0;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        rule_count = active_rebind_rules_.size();
    }
    if (rule_count == 0) return false;

    for (std::size_t ri = 0; ri < rule_count; ++ri) {
        if (cancel_flag_.load() || rebind_monitor_stop_.load()) {
            break;
        }

        ActiveRebindRuleState rule;
        nlohmann::json cur_params;
        nlohmann::json subs_specs;
        {
            std::lock_guard<std::mutex> lk(rebind_state_mtx_);
            if (ri >= active_rebind_rules_.size() || active_rebind_rules_[ri].triggered) {
                continue;
            }
            rule = active_rebind_rules_[ri];
            cur_params = runtime_params_;
            subs_specs = stage_table_subs_specs_;
        }

        if (rule.target_param.empty() || rule.source_query.empty()) {
            continue;
        }

        // 1) Refresh snapshots for trigger_condition_tree + source_query owner node
        std::set<std::string> ref_nodes;
        if (rule.trigger_condition_tree.is_object() && !rule.trigger_condition_tree.empty()) {
            AssertionEvaluator::collectReferencedNodes(rule.trigger_condition_tree, ref_nodes);
        }
        const std::string src_owner = AssertionEvaluator::extractOwnerNodeFromPath(rule.source_query);
        if (!src_owner.empty()) {
            ref_nodes.insert(src_owner);
        }
        for (const auto& nn : ref_nodes) {
            if (!nn.empty() && dispatcher_.globalTree().isNodeOnline(nn)) {
                dispatcher_.refreshNodeSnapshot(nn);
            }
        }

        if (rule.trigger_condition_tree.is_object() && !rule.trigger_condition_tree.empty()) {
            std::string cond_detail;
            if (!assertion_eval_.evaluateConditionNow(
                    {{"condition_tree", rule.trigger_condition_tree}}, cond_detail, false)) {
                continue;
            }
        }

        // 2) Read live value of rule.source_query and compare against current old_node
        auto src_val_opt = assertion_eval_.globalTree().readGlobalValue(rule.source_query);
        if (!src_val_opt.has_value() || src_val_opt->is_null()) {
            continue;
        }
        const std::string takeover_node = trimWhitespace(jsonScalarToPlainStrLocal(*src_val_opt));
        const std::string old_node = cur_params.contains(rule.target_param)
            ? trimWhitespace(jsonScalarToPlainStrLocal(cur_params[rule.target_param]))
            : "";
        if (takeover_node.empty() || takeover_node == "null" || takeover_node == old_node) {
            continue;
        }

        // 3) Substitute ${target_param} -> takeover_node across readiness_checks
        nlohmann::json cand_params = cur_params;
        cand_params[rule.target_param] = takeover_node;
        nlohmann::json subst_readiness = expandJsonStringsLocal(rule.readiness_checks, cand_params);

        // 4) Collect any unlogged pending predispatch shards on old_node
        nlohmann::json old_node_shards = nlohmann::json::array();
        if (!old_node.empty()) {
            std::lock_guard<std::mutex> lk(predispatch_mtx_);
            for (const auto& [sid, info] : expected_shards_) {
                if (info.run_id == run_id && !info.logged && info.node_name == old_node) {
                    old_node_shards.push_back({
                        {"shard_id", sid},
                        {"step_id", sid},
                        {"node_name", old_node},
                        {"optional", info.step_spec.value("optional", false)},
                        {"pair_id", info.step_spec.value("pair_id", "")},
                        {"test_item", info.step_spec.value("test_item", "")},
                        {"side_effect", inferStepSideEffect(info.step_spec)},
                        {"guard_window_ms", info.step_spec.value("guard_window_ms", 80)}
                    });
                }
            }
        }

        // Build dynamic table subscription switches (stop_old_subscriptions & new_subscriptions)
        struct PendingSubSwitch {
            std::string sub_id;
            std::string old_node;
            std::string old_tpath;
            std::string new_node;
            std::string new_tpath;
            bool switch_target = false;
            bool update_stop_cond = false;
            nlohmann::json new_stop_ctree = nlohmann::json::object();
        };
        std::vector<PendingSubSwitch> pending_sub_switches;
        nlohmann::json stop_old_subs = nlohmann::json::array();
        nlohmann::json new_subs = nlohmann::json::array();

        std::vector<ActiveTableSubState> active_subs_snap;
        {
            std::lock_guard<std::mutex> lk(table_sub_mtx_);
            active_subs_snap = active_table_subs_;
        }

        const std::string param_tok = "${" + rule.target_param + "}";
        if (subs_specs.is_array()) {
            for (const auto& sspec : subs_specs) {
                if (!sspec.is_object()) continue;
                const std::string sub_id = sspec.value("sub_id", "");
                if (sub_id.empty()) continue;

                const ActiveTableSubState* matched_act = nullptr;
                for (const auto& as : active_subs_snap) {
                    if (!as.stopped && as.sub_id == sub_id) {
                        matched_act = &as;
                        break;
                    }
                }
                if (matched_act == nullptr) continue;

                bool param_in_bound = false;
                if (sspec.contains("_bound_rebind_params") && sspec["_bound_rebind_params"].is_array()) {
                    for (const auto& bp : sspec["_bound_rebind_params"]) {
                        if (bp.is_string() && bp.get<std::string>() == rule.target_param) {
                            param_in_bound = true;
                            break;
                        }
                    }
                }

                const std::string raw_tpath = sspec.value("raw_table_path", "");
                bool target_uses_param = (raw_tpath.find(param_tok) != std::string::npos);
                if (!target_uses_param && sspec.contains("raw_nodes") && sspec["raw_nodes"].is_array()) {
                    for (const auto& rn : sspec["raw_nodes"]) {
                        if (rn.is_string() && rn.get<std::string>().find(param_tok) != std::string::npos) {
                            target_uses_param = true;
                            break;
                        }
                    }
                }
                if (!target_uses_param && param_in_bound && !old_node.empty()) {
                    for (const auto& [tn, _] : matched_act->targets) {
                        if (tn == old_node) {
                            target_uses_param = true;
                            break;
                        }
                    }
                }

                PendingSubSwitch psw;
                psw.sub_id = sub_id;

                if (target_uses_param) {
                    std::string old_tpath;
                    for (const auto& [tn, tp] : matched_act->targets) {
                        if (tn == old_node) {
                            old_tpath = tp;
                            break;
                        }
                    }
                    if (old_tpath.empty() && !matched_act->targets.empty()) {
                        old_tpath = matched_act->targets.front().second;
                    }
                    if (old_tpath.empty()) {
                        old_tpath = sspec.value("table_path", "");
                    }

                    nlohmann::json sub_params = cand_params;
                    sub_params["SELF_NODE"] = takeover_node;
                    std::string new_tpath;
                    if (!raw_tpath.empty() && raw_tpath.find("${") != std::string::npos) {
                        new_tpath = expandParamPlaceholdersLocal(raw_tpath, sub_params);
                    } else if (!old_node.empty() &&
                               old_tpath.rfind("/root/" + old_node + "/", 0) == 0) {
                        new_tpath = "/root/" + takeover_node + "/" +
                                    old_tpath.substr(("/root/" + old_node + "/").size());
                    } else {
                        new_tpath = old_tpath;
                    }

                    if (!old_node.empty() && !old_tpath.empty()) {
                        stop_old_subs.push_back({
                            {"sub_id", sub_id},
                            {"node_name", old_node},
                            {"table_path", old_tpath},
                            {"snapshot_seq", matched_act->snapshot_seq}
                        });
                    }
                    if (!new_tpath.empty()) {
                        new_subs.push_back({
                            {"sub_id", sub_id},
                            {"node_name", takeover_node},
                            {"table_path", new_tpath},
                            {"from_cursor", -1},
                            {"poll_interval_ms", matched_act->poll_interval_ms}
                        });
                    }
                    psw.switch_target = true;
                    psw.old_node = old_node;
                    psw.old_tpath = old_tpath;
                    psw.new_node = takeover_node;
                    psw.new_tpath = new_tpath;
                }

                if (sspec.contains("_raw_stop_condition_tree") &&
                    sspec["_raw_stop_condition_tree"].is_object() &&
                    !sspec["_raw_stop_condition_tree"].empty()) {
                    std::set<std::string> stop_params;
                    collectPlaceholderTokensInJson(sspec["_raw_stop_condition_tree"], stop_params);
                    if (stop_params.count(rule.target_param) > 0) {
                        psw.update_stop_cond = true;
                        psw.new_stop_ctree =
                            expandJsonStringsLocal(sspec["_raw_stop_condition_tree"], cand_params);
                    }
                }

                if (psw.switch_target || psw.update_stop_cond) {
                    pending_sub_switches.push_back(std::move(psw));
                }
            }
        }

        const int64_t stg_ref_ms = stage_start_epoch_ms_.load();
        nlohmann::json subgraph = buildRemainingStageSubgraph(stage_name, stg_ref_ms);

        nlohmann::json replan_req = {
            {"run_id", run_id},
            {"stage", stage_name},
            {"ref_epoch_ms", stg_ref_ms > 0 ? stg_ref_ms : run_start_epoch_ms_.load()},
            {"execute_dispatch", true},
            {"fault_node", old_node},
            {"takeover_node", takeover_node},
            {"target_param", rule.target_param},
            {"revoke_old_node_pending", true},
            {"readiness_checks", std::move(subst_readiness)},
            {"readiness_timeout_ms", 3000},
            {"stop_old_subscriptions", std::move(stop_old_subs)},
            {"new_subscriptions", std::move(new_subs)},
            {"subgraph", std::move(subgraph)}
        };
        if (!old_node_shards.empty()) {
            replan_req["old_node_shards"] = std::move(old_node_shards);
        }

        // 5) Execute atomic dynamic takeover & online STN check
        const int64_t rb_t0 = nowEpochMs();
        const int64_t rb_s0 = nowSteadyUs();
        auto takeover_res = dynamic_coord_.applyDynamicTakeover(replan_req);
        if (!takeover_res.value("ok", false)) {
            LOG_WARN("StageScheduler",
                     "动态重绑定规则 [" + rule.rule_id + "] 候选接替节点 [" + takeover_node +
                     "] 就绪核查或在线STN重解未通过 (" + takeover_res.value("stage", "failed") +
                     ")，等待下一轮重试");
            continue;
        }

        const int new_snap = takeover_res.value("snapshot_seq", dynamic_coord_.currentSnapshotSeq());
        current_snapshot_seq_.store(new_snap);
        {
            std::lock_guard<std::mutex> lk(state_mtx_);
            active_state_["snapshot_seq"] = new_snap;
            active_state_["plan_revision"] = dispatcher_.currentPlanRevision();
        }

        {
            std::lock_guard<std::mutex> lk(rebind_state_mtx_);
            if (ri < active_rebind_rules_.size()) {
                active_rebind_rules_[ri].triggered = true;
            }
            runtime_params_[rule.target_param] = takeover_node;
            adjusted_rebind_params_.insert(rule.target_param);

            auto absorbPrunedVertexId = [&](const std::string& raw_vid) {
                if (raw_vid.empty()) return;
                pruned_rebind_steps_.insert(raw_vid);
                const std::string start_suf = ".start";
                const std::string end_suf = ".end";
                if (raw_vid.size() > start_suf.size() &&
                    raw_vid.compare(raw_vid.size() - start_suf.size(), start_suf.size(), start_suf) == 0) {
                    pruned_rebind_steps_.insert(raw_vid.substr(0, raw_vid.size() - start_suf.size()));
                } else if (raw_vid.size() > end_suf.size() &&
                           raw_vid.compare(raw_vid.size() - end_suf.size(), end_suf.size(), end_suf) == 0) {
                    pruned_rebind_steps_.insert(raw_vid.substr(0, raw_vid.size() - end_suf.size()));
                }
            };

            if (takeover_res.contains("pruned_optional_groups") &&
                takeover_res["pruned_optional_groups"].is_array()) {
                for (const auto& grp : takeover_res["pruned_optional_groups"]) {
                    if (!grp.is_object()) continue;
                    const std::string pid = grp.value("pair_id", "");
                    const std::string titem = grp.value("test_item", "");
                    if (!pid.empty()) pruned_rebind_pairs_.insert(pid);
                    if (!titem.empty()) pruned_rebind_items_.insert(titem);
                    if (grp.contains("vertex_ids") && grp["vertex_ids"].is_array()) {
                        for (const auto& v : grp["vertex_ids"]) {
                            if (v.is_string()) absorbPrunedVertexId(v.get<std::string>());
                        }
                    }
                }
            }
            if (takeover_res.contains("stn_plan") && takeover_res["stn_plan"].is_object() &&
                takeover_res["stn_plan"].contains("pruned_vertex_ids") &&
                takeover_res["stn_plan"]["pruned_vertex_ids"].is_array()) {
                for (const auto& v : takeover_res["stn_plan"]["pruned_vertex_ids"]) {
                    if (v.is_string()) absorbPrunedVertexId(v.get<std::string>());
                }
            }
        }

        if (!pending_sub_switches.empty()) {
            std::lock_guard<std::mutex> lk(table_sub_mtx_);
            for (const auto& psw : pending_sub_switches) {
                for (auto& act_sub : active_table_subs_) {
                    if (act_sub.stopped || act_sub.sub_id != psw.sub_id) continue;
                    if (psw.switch_target) {
                        bool replaced = false;
                        for (auto& [tn, tp] : act_sub.targets) {
                            if (tn == psw.old_node) {
                                tn = psw.new_node;
                                tp = psw.new_tpath;
                                replaced = true;
                                break;
                            }
                        }
                        if (!replaced && !psw.new_node.empty() && !psw.new_tpath.empty()) {
                            act_sub.targets.emplace_back(psw.new_node, psw.new_tpath);
                        }
                        act_sub.snapshot_seq = new_snap;
                    }
                    if (psw.update_stop_cond) {
                        act_sub.stop_condition_tree = psw.new_stop_ctree;
                    }
                }
            }
        }

        reconfigureStageSamplingForRebind(
            run_id, stage_name, rule.target_param, old_node, takeover_node);

        if (!rule.rule_id.empty()) {
            timeline_.recordStepCompleted(rule.rule_id);
        }

        const int64_t rb_t1 = nowEpochMs();
        const double rb_dur_ms =
            static_cast<double>(std::max<int64_t>(0, nowSteadyUs() - rb_s0)) / 1000.0;
        const std::string rb_msg =
            "动态参数 " + rule.target_param + " 已重绑定: " + old_node + " -> " +
            takeover_node + " (snapshot_seq=" + std::to_string(new_snap) + ")";

        store_.insertStepLog({
            {"run_id", run_id},
            {"stage", stage_name},
            {"step_id", rule.rule_id},
            {"name", "动态重绑定 " + rule.rule_id},
            {"node_name", takeover_node},
            {"action", "rebind"},
            {"path", rule.source_query},
            {"ok", true},
            {"message", rb_msg},
            {"start_epoch_ms", rb_t0},
            {"end_epoch_ms", rb_t1},
            {"duration_ms", rb_dur_ms},
            {"output", takeover_res}
        });

        ws_server_.broadcastEvent("rebind_triggered", {
            {"run_id", run_id},
            {"stage", stage_name},
            {"rule_id", rule.rule_id},
            {"target_param", rule.target_param},
            {"old_node", old_node},
            {"takeover_node", takeover_node},
            {"snapshot_seq", new_snap},
            {"plan_revision", takeover_res.value("plan_revision", dispatcher_.currentPlanRevision())},
            {"pruned_optional_groups", takeover_res.value("pruned_optional_groups", nlohmann::json::array())}
        });
        LOG_INFO("StageScheduler", rb_msg);
    }

    std::lock_guard<std::mutex> lk(rebind_state_mtx_);
    for (const auto& r : active_rebind_rules_) {
        if (!r.triggered) return true;
    }
    return false;
}

void StageScheduler::syncRebindBeforeItem(const std::string& run_id,
                                          const std::string& stage_name,
                                          const nlohmann::json& item) {
    if (!item.is_object() || cancel_flag_.load()) return;

    std::set<std::string> item_params;
    collectRecursiveItemBoundParams(item, item_params);
    const bool is_opt_or_paired =
        item.value("optional", false) || !item.value("pair_id", "").empty();

    bool has_stage_rules = false;
    bool has_matching_untriggered = false;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        has_stage_rules = !active_rebind_rules_.empty();
        for (const auto& r : active_rebind_rules_) {
            if (!r.triggered &&
                (item_params.count(r.target_param) > 0 || is_opt_or_paired)) {
                has_matching_untriggered = true;
                break;
            }
        }
    }

    if (!has_stage_rules) return;
    if (!has_matching_untriggered && item_params.empty() && !is_opt_or_paired) {
        return;
    }

    // Serialize with background rebind_monitor_thread_ so an in-flight takeover always completes
    // before this item materializes runtime_params_ or checks STN pruning.
    std::lock_guard<std::mutex> eval_lk(rebind_eval_mtx_);
    bool need_eval_now = false;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        for (const auto& r : active_rebind_rules_) {
            if (!r.triggered && item_params.count(r.target_param) > 0) {
                need_eval_now = true;
                break;
            }
        }
    }
    if (need_eval_now && !cancel_flag_.load() && !rebind_monitor_stop_.load()) {
        (void)evaluatePendingRebindRulesLocked(run_id, stage_name);
    }
}

void StageScheduler::startStageRebindMonitor(const std::string& run_id,
                                             const std::string& stage_name) {
    stopStageRebindMonitor();
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        if (active_rebind_rules_.empty()) return;
    }
    rebind_monitor_stop_.store(false);
    rebind_monitor_thread_ = std::thread([this, run_id, stage_name]() {
        while (!rebind_monitor_stop_.load() && !cancel_flag_.load()) {
            bool any_untriggered = false;
            {
                std::lock_guard<std::mutex> eval_lk(rebind_eval_mtx_);
                if (!rebind_monitor_stop_.load() && !cancel_flag_.load()) {
                    any_untriggered = evaluatePendingRebindRulesLocked(run_id, stage_name);
                }
            }
            if (!any_untriggered || rebind_monitor_stop_.load() || cancel_flag_.load()) {
                break;
            }
            std::unique_lock<std::mutex> cv_lk(rebind_cv_mtx_);
            rebind_monitor_cv_.wait_for(cv_lk, std::chrono::milliseconds(100), [this]() {
                return rebind_monitor_stop_.load() || cancel_flag_.load();
            });
        }
    });
}

void StageScheduler::stopStageRebindMonitor() {
    rebind_monitor_stop_.store(true);
    rebind_monitor_cv_.notify_all();
    if (rebind_monitor_thread_.joinable()) {
        rebind_monitor_thread_.join();
    }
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

AssertionReferenceAnchor StageScheduler::resolveAssertionAnchor(
    const nlohmann::json& assert_spec) const {
    AssertionReferenceAnchor out;
    const std::string ref_id = assert_spec.value("after_step_id", "");
    if (ref_id.empty()) return out;
    out.has_explicit_after = true;
    out.after_step_id = ref_id;
    std::lock_guard<std::mutex> lk(run_ctx_mtx_);

    auto git = task_groups_.find(ref_id);
    if (git != task_groups_.end()) {
        const TaskGroupRuntimeMeta& gm = git->second;
        out.step_found = true;
        bool all_mand_ok = true;
        for (const auto& cid : gm.mandatory_children) {
            auto cit = step_anchors_.find(cid);
            if (cit == step_anchors_.end() || !cit->second.step_found || !cit->second.step_ok) {
                all_mand_ok = false;
                break;
            }
        }
        if (!all_mand_ok) {
            out.step_ok = false;
            return out;
        }
        const std::vector<std::string>& pool = !gm.mandatory_children.empty()
            ? gm.mandatory_children
            : gm.optional_children;
        bool any_exec_ok = false;
        AssertionReferenceAnchor latest_anc;
        for (const auto& cid : pool) {
            auto cit = step_anchors_.find(cid);
            if (cit == step_anchors_.end() || !cit->second.step_ok) continue;
            if (!any_exec_ok ||
                cit->second.stimulus_effective_cal_ms > latest_anc.stimulus_effective_cal_ms) {
                latest_anc = cit->second;
                any_exec_ok = true;
            }
        }
        if (!any_exec_ok) {
            out.step_ok = false;
            return out;
        }
        out = latest_anc;
        out.has_explicit_after = true;
        out.after_step_id = ref_id;
        out.step_found = true;
        out.step_ok = true;
        return out;
    }

    auto it = step_anchors_.find(ref_id);
    if (it != step_anchors_.end()) {
        out = it->second;
        out.has_explicit_after = true;
        out.after_step_id = ref_id;
    }
    return out;
}

void StageScheduler::recordStepOutcome(const std::string& stage_name,
                                       const nlohmann::json& step_spec,
                                       const nlohmann::json& step_res) {
    const bool ok = step_res.value("ok", false);
    const std::string sid = step_spec.value("step_id", step_res.value("step_id", ""));
    const std::string node_name = step_spec.value("node_name", step_res.value("node_name", ""));

    if (!sid.empty()) {
        if (ok) timeline_.recordStepCompleted(sid);
    }

    const int64_t rec_steady_ms = nowSteadyMs();
    const int64_t rec_epoch_ms = nowEpochMs();
    const nlohmann::json out_obj =
        (step_res.contains("output") && step_res["output"].is_object())
            ? step_res["output"]
            : nlohmann::json::object();
    const bool is_skipped = out_obj.value("skipped", false) || out_obj.value("gate_blocked", false);
    const bool gk_rej = isNodeGatekeeperRejected(step_res);

    int64_t planned_ep = out_obj.value("target_epoch_ms", step_res.value("target_epoch_ms", int64_t{0}));
    int64_t start_ep = out_obj.value("source_start_epoch_ms", step_res.value("start_epoch_ms", int64_t{0}));
    int64_t eff_src_ep = 0;
    std::string approx_mode = "node_local_end_bounded";
    for (const char* drv_key : {"stimulus_effective_epoch_ms", "effect_epoch_ms",
                                "fault_applied_epoch_ms", "sim_effect_epoch_ms"}) {
        if (out_obj.contains(drv_key) && out_obj[drv_key].is_number_integer() &&
            out_obj[drv_key].get<int64_t>() > 0) {
            eff_src_ep = out_obj[drv_key].get<int64_t>();
            approx_mode = "driver_effect_ts";
            break;
        }
    }
    if (eff_src_ep <= 0) {
        if (out_obj.contains("source_end_epoch_ms") && out_obj["source_end_epoch_ms"].is_number_integer() &&
            out_obj["source_end_epoch_ms"].get<int64_t>() > 0) {
            eff_src_ep = out_obj["source_end_epoch_ms"].get<int64_t>();
            approx_mode = "node_local_end_bounded";
        } else if (step_res.contains("source_end_epoch_ms") && step_res["source_end_epoch_ms"].is_number_integer() &&
                   step_res["source_end_epoch_ms"].get<int64_t>() > 0) {
            eff_src_ep = step_res["source_end_epoch_ms"].get<int64_t>();
            approx_mode = "node_local_end_bounded";
        } else {
            eff_src_ep = step_res.value("end_epoch_ms", rec_epoch_ms);
            approx_mode = "center_rpc_interval_bounded";
        }
    }
    const double node_off = !node_name.empty()
        ? dispatcher_.globalTree().getNodeClockOffsetMs(node_name)
        : 0.0;
    const int64_t cal_center_ep = (approx_mode == "center_rpc_interval_bounded")
        ? eff_src_ep
        : (eff_src_ep - static_cast<int64_t>(std::llround(node_off)));
    const int64_t lag_from_now = std::max<int64_t>(0, rec_epoch_ms - cal_center_ep);
    const int64_t eff_steady_ms = rec_steady_ms - lag_from_now;

    const bool offline = !ok && isStepNodeOffline(node_name, step_res);
    std::lock_guard<std::mutex> lk(run_ctx_mtx_);
    if (!sid.empty()) {
        // Preserve original stimulus timestamp across runtime dynamic replans once effective
        auto existing = step_anchors_.find(sid);
        if (existing == step_anchors_.end() || !existing->second.step_ok) {
            AssertionReferenceAnchor anc;
            anc.step_found = true;
            anc.step_ok = ok && !is_skipped && !gk_rej;
            anc.node_name = node_name;
            anc.planned_trigger_epoch_ms = planned_ep;
            anc.exec_start_epoch_ms = start_ep;
            anc.stimulus_effective_src_ms = anc.step_ok ? eff_src_ep : 0;
            anc.stimulus_effective_cal_ms = anc.step_ok ? cal_center_ep : 0;
            anc.stimulus_steady_ms = anc.step_ok ? eff_steady_ms : 0;
            anc.approx_mode = approx_mode;
            step_anchors_[sid] = anc;
        }

        std::string parent_gid = step_spec.value("parent_step_id", "");
        if (parent_gid.empty()) {
            auto pit = child_to_parent_group_.find(sid);
            if (pit != child_to_parent_group_.end()) parent_gid = pit->second;
        }
        bool parent_all_done = false;
        if (!parent_gid.empty()) {
            auto git = task_groups_.find(parent_gid);
            if (git != task_groups_.end()) {
                parent_all_done = true;
                for (const auto& cid : git->second.mandatory_children) {
                    if (step_anchors_.find(cid) == step_anchors_.end()) {
                        parent_all_done = false;
                        break;
                    }
                }
            }
        }
        {
            std::lock_guard<std::mutex> tlk(table_sub_mtx_);
            for (auto& ts : active_table_subs_) {
                if (ts.anchor_step_id == sid ||
                    (!parent_gid.empty() && parent_all_done && ts.anchor_step_id == parent_gid)) {
                    ts.anchor_completed = true;
                }
            }
        }
    }
    ++run_ctx_.total_steps;
    if (ok) {
        ++run_ctx_.passed_steps;
        return;
    }

    if (stage_name == "环境准备") {
        ++run_ctx_.setup_failures;
    } else if (isBusinessStage(stage_name)) {
        if (offline) {
            run_ctx_.exec_node_offline = true;
        } else if (isNodeGatekeeperRejected(step_res)) {
            run_ctx_.exec_gatekeeper_rejected = true;
        } else if (step_spec.value("type", "") == "wait" ||
                   step_spec.value("action", "") == "wait" ||
                   step_spec.value("action", "") == "wait_until" ||
                   step_res.value("action", "") == "wait" ||
                   step_res.value("action", "") == "wait_until") {
            run_ctx_.exec_wait_or_env_failed = true;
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
    if (!sid.empty()) {
        std::lock_guard<std::mutex> tlk(table_sub_mtx_);
        for (auto& ts : active_table_subs_) {
            ts.dependent_assertion_ids.erase(sid);
        }
    }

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

    const std::string aoutc = assert_res.value("outcome", "");
    if (stage_name == "环境准备") {
        ++run_ctx_.setup_failures;
    } else if (isBusinessStage(stage_name)) {
        if (offline) {
            run_ctx_.exec_node_offline = true;
        }
        ++run_ctx_.exec_failed_assertions;
        if (late_rec || aoutc == "FAIL_TIMEOUT_LATE") {
            ++run_ctx_.exec_late_recovered_assertions;
        } else if (aoutc == "INSUFFICIENT_OBSERVATION") {
            ++run_ctx_.exec_insufficient_obs_assertions;
        } else if (aoutc == "STIMULUS_NOT_EFFECTIVE") {
            ++run_ctx_.exec_stimulus_not_effective_assertions;
        }
    }
    if (stage_name != "环境清理" && run_ctx_.failure_msg.empty()) {
        run_ctx_.failure_msg = assert_res.value("detail", "断言未通过");
    }
}

bool StageScheduler::canUsePredispatchNow(bool is_teardown) const {
    if (is_teardown || cancel_flag_.load()) return false;
    std::string mode;
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        mode = run_dispatch_mode_;
    }
    if (mode != "predispatch") return false;

    const nlohmann::json dbg = step_ctrl_.statusJson();
    if (dbg.value("step_mode", false) ||
        dbg.value("pause_requested", false) ||
        dbg.value("is_paused", false)) {
        return false;
    }
    if (dbg.contains("breakpoints") && dbg["breakpoints"].is_array() && !dbg["breakpoints"].empty()) {
        return false;
    }
    return true;
}

bool StageScheduler::canPredispatchEntireStage(const std::string& stage_name,
                                               const nlohmann::json& items,
                                               const nlohmann::json& stage_table_subs,
                                               const nlohmann::json& event_watchers,
                                               bool is_teardown) const {
    if (!canUsePredispatchNow(is_teardown)) return false;
    if (!items.is_array() || items.empty()) return false;

    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        if (!extractStageRebindRules(active_spec_, stage_name).empty()) {
            return false;
        }
    }
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        if (!active_rebind_rules_.empty()) {
            return false;
        }
    }

    if (event_watchers.is_array()) {
        for (const auto& ew : event_watchers) {
            if (ew.is_object() && ew.value("stage", "") == stage_name) {
                return false;
            }
        }
    }

    bool has_temporal_or_shard_feature = (stage_table_subs.is_array() && !stage_table_subs.empty());
    if (items.size() == 1 && items[0].is_object() && items[0].value("type", "") == "parallel") {
        has_temporal_or_shard_feature = true;
    }

    auto inspectStepFeatures = [&](const nlohmann::json& st) {
        if ((st.contains("time_window") && st["time_window"].is_object()) ||
            (st.contains("gate_condition_tree") && st["gate_condition_tree"].is_object() && !st["gate_condition_tree"].empty()) ||
            st.value("optional", false) ||
            !st.value("test_item", "").empty() ||
            !st.value("side_effect", "").empty() ||
            !st.value("pair_id", "").empty()) {
            has_temporal_or_shard_feature = true;
        }
    };

    for (const auto& item : items) {
        if (!item.is_object()) return false;
        const std::string itype = item.value("type", "step");
        if (itype == "parallel") {
            if (!item.contains("branches") || !item["branches"].is_array() || item["branches"].empty()) {
                return false;
            }
            if (item.contains("sync_tolerance_ms") || (item.contains("time_window") && item["time_window"].is_object())) {
                has_temporal_or_shard_feature = true;
            }
            for (const auto& br : item["branches"]) {
                if (!isPureNodeActionStep(br) || resolveStepNodeName(br).empty()) {
                    return false;
                }
                inspectStepFeatures(br);
            }
        } else if (isPureNodeActionStep(item)) {
            if (resolveStepNodeName(item).empty()) return false;
            if (item.contains("time_window") && item["time_window"].is_object()) {
                std::string after_step = item["time_window"].value("after_step_id", "");
                if (after_step.empty()) {
                    after_step = item["time_window"].value("after_step", "");
                }
                if (!after_step.empty() && after_step != "X0" && after_step != "STAGE_START") {
                    return false;
                }
            }
            inspectStepFeatures(item);
        } else {
            return false;
        }
    }

    return has_temporal_or_shard_feature;
}

void StageScheduler::ensureTableSubMonitorRunning() {
    if (table_sub_monitor_thread_.joinable()) {
        if (!table_sub_monitor_stop_.load()) {
            return;
        }
        table_sub_monitor_thread_.join();
    }
    table_sub_monitor_stop_.store(false);
    table_sub_monitor_thread_ = std::thread([this]() {
        while (!table_sub_monitor_stop_.load() && !cancel_flag_.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            if (table_sub_monitor_stop_.load() || cancel_flag_.load()) break;

            struct PendingStop {
                std::size_t idx = 0;
                ActiveTableSubState copy;
            };
            std::vector<PendingStop> candidates;
            {
                std::lock_guard<std::mutex> lk(table_sub_mtx_);
                for (std::size_t i = 0; i < active_table_subs_.size(); ++i) {
                    const auto& s = active_table_subs_[i];
                    if (!s.stopped && s.anchor_started) {
                        candidates.push_back({i, s});
                    }
                }
            }

            const int64_t now_ms = nowSteadyMs();
            for (const auto& cand : candidates) {
                bool should_stop = false;
                if (cand.copy.cover_ms > 0 && now_ms >= cand.copy.anchor_steady_ms + cand.copy.cover_ms) {
                    should_stop = true;
                } else if (cand.copy.stop_condition_tree.is_object() &&
                           !cand.copy.stop_condition_tree.empty() &&
                           now_ms >= cand.copy.anchor_steady_ms &&
                           cand.copy.anchor_completed &&
                           cand.copy.dependent_assertion_ids.empty()) {
                    std::string det;
                    if (assertion_eval_.evaluateConditionNow(
                            {{"condition_tree", cand.copy.stop_condition_tree}}, det, true)) {
                        should_stop = true;
                    }
                }

                if (should_stop) {
                    bool do_rpc = false;
                    {
                        std::lock_guard<std::mutex> lk(table_sub_mtx_);
                        if (cand.idx < active_table_subs_.size() && !active_table_subs_[cand.idx].stopped) {
                            active_table_subs_[cand.idx].stopped = true;
                            do_rpc = true;
                        }
                    }
                    if (do_rpc) {
                        for (const auto& [nn, tpath] : cand.copy.targets) {
                            (void)dispatcher_.controlNodeTableWindow(nn, {
                                {"run_id", cand.copy.run_id},
                                {"sub_id", cand.copy.sub_id},
                                {"snapshot_seq", cand.copy.snapshot_seq},
                                {"table_path", tpath},
                                {"enable", false}
                            });
                        }
                    }
                }
            }
        }
    });
}

bool StageScheduler::startStageTableSubscriptions(const std::string& run_id,
                                                  const std::string& stage_name,
                                                  const nlohmann::json& stage_table_subs,
                                                  bool defer_unanchored_lead,
                                                  bool is_cross_phase) {
    if (!is_cross_phase) {
        awaitAndStopStageTableSubscriptions(false, false);
    }
    if (!stage_table_subs.is_array() || stage_table_subs.empty()) {
        return true;
    }

    const int snap_seq = current_snapshot_seq_.load();
    std::vector<ActiveTableSubState> started_subs;

    for (const auto& sub : stage_table_subs) {
        if (!sub.is_object()) continue;
        const std::string sub_id = sub.value("sub_id", generateUniqueId("sub"));
        const std::string ready_evt_id = sub_id + ".ready";
        auto targets = resolveSubscriptionTargets(sub);
        if (targets.empty()) continue;

        {
            std::lock_guard<std::mutex> lk(event_mtx_);
            std::set<std::string> target_nodes;
            for (const auto& [nn, _] : targets) target_nodes.insert(nn);
            expected_event_nodes_[ready_evt_id] = std::move(target_nodes);
            ready_events_.erase(ready_evt_id);
            ready_events_by_node_.erase(ready_evt_id);
        }

        ActiveTableSubState st;
        st.run_id = run_id;
        st.stage = stage_name;
        st.sub_id = sub_id;
        st.snapshot_seq = snap_seq;
        st.targets = targets;
        st.anchor_step_id = sub.value("anchor_step_id", "");
        st.lead_ms = std::max<int64_t>(0, sub.value("lead_ms", int64_t{0}));
        st.cover_ms = std::max<int64_t>(0, sub.value("cover_ms", int64_t{0}));
        st.poll_interval_ms = std::max(20, sub.value("poll_interval_ms", 100));
        st.is_cross_phase = is_cross_phase || sub.value("cross_phase", false) || (stage_name == "*");
        st.anchor_completed = st.anchor_step_id.empty();
        if (sub.contains("stop_condition_tree") && sub["stop_condition_tree"].is_object()) {
            st.stop_condition_tree = sub["stop_condition_tree"];
        }
        std::set<std::string> history_queries;
        // Populate dependent evidence assertion IDs so `until` never stops before dependent assertions complete
        {
            std::set<std::string> sub_tpaths;
            for (const auto& [_, tp] : targets) sub_tpaths.insert(ResourceTree::canonicalizeGlobalPath(tp));
            nlohmann::json spec_snap;
            {
                std::lock_guard<std::mutex> lk(run_ctx_mtx_);
                spec_snap = active_spec_;
            }
            std::function<void(const nlohmann::json&)> scanItems = [&](const nlohmann::json& arr) {
                if (!arr.is_array()) return;
                for (const auto& itm : arr) {
                    if (!itm.is_object()) continue;
                    const std::string it = itm.value("type", "step");
                    if (it == "parallel" && itm.contains("branches")) scanItems(itm["branches"]);
                    else if (it == "if_branch") {
                        if (itm.contains("then_items")) scanItems(itm["then_items"]);
                        if (itm.contains("else_items")) scanItems(itm["else_items"]);
                    } else if (it == "assertion") {
                        if (!itm.value("after_step_id", "").empty()) {
                            AssertionEvaluator::collectReferencedPaths(itm, history_queries);
                        }
                        const std::string aid = itm.value("step_id", itm.value("assertion_id", ""));
                        const std::string ctext = itm.dump();
                        for (const auto& stp : sub_tpaths) {
                            const std::string short_p = (stp.rfind("/root/", 0) == 0) ? stp.substr(5) : stp;
                            if ((!stp.empty() && ctext.find(stp) != std::string::npos) ||
                                (!short_p.empty() && ctext.find(short_p) != std::string::npos)) {
                                if (!aid.empty()) st.dependent_assertion_ids.insert(aid);
                                break;
                            }
                        }
                    }
                }
            };
            if (spec_snap.is_object() && spec_snap.contains("stages") && spec_snap["stages"].is_object()) {
                if (st.is_cross_phase) {
                    for (auto sit = spec_snap["stages"].begin(); sit != spec_snap["stages"].end(); ++sit) {
                        if (sit.key() != "环境准备" && sit.key() != "环境清理") scanItems(sit.value());
                    }
                } else if (spec_snap["stages"].contains(stage_name)) {
                    scanItems(spec_snap["stages"][stage_name]);
                }
            }
        }

        bool ctrl_ok = true;
        std::string err_msg;
        bool node_offline = false;

        for (const auto& [nn, tpath] : targets) {
            const auto base = ResourceTree::canonicalizeGlobalPath(tpath);
            std::vector<std::string> queries;
            for (const auto& q : history_queries) {
                if (q == base + ".#rowCount" || q.rfind(base + "[", 0) == 0) queries.push_back(q);
            }
            auto ack = dispatcher_.controlNodeTableWindow(nn, {
                {"run_id", run_id},
                {"sub_id", sub_id},
                {"snapshot_seq", snap_seq},
                {"stage", stage_name},
                {"queries", queries},
                {"table_path", tpath},
                {"enable", true},
                {"from_cursor", sub.value("from_cursor", int64_t{-1})},
                {"poll_interval_ms", st.poll_interval_ms}
            });
            if (!ack.value("ok", false)) {
                ctrl_ok = false;
                err_msg = ack.value("message", "启动数据表窗口订阅失败: " + sub_id + " (" + nn + ")");
                node_offline = isStepNodeOffline(nn, ack);
                break;
            }
        }

        if (ctrl_ok) {
            const int64_t wait_budget_ms =
                std::max<int64_t>(2000, sub.value("setup_budget_ms", int64_t{2000}));
            std::unique_lock<std::mutex> lk(event_mtx_);
            const bool got_ready = event_cv_.wait_for(
                lk, std::chrono::milliseconds(wait_budget_ms), [&]() {
                    return cancel_flag_.load() || (ready_events_.find(ready_evt_id) != ready_events_.end());
                });
            if (cancel_flag_.load()) {
                ctrl_ok = false;
                err_msg = "等待数据表订阅就绪期间任务已取消";
            } else if (got_ready) {
                const auto& r = ready_events_[ready_evt_id];
                if (!r.ok) {
                    ctrl_ok = false;
                    err_msg = r.detail.empty() ? ("数据表订阅未就绪: " + sub_id) : r.detail;
                }
            }
        }

        if (!ctrl_ok) {
            for (const auto& [nn, tpath] : targets) {
                (void)dispatcher_.controlNodeTableWindow(nn, {
                    {"run_id", run_id},
                    {"sub_id", sub_id},
                    {"snapshot_seq", snap_seq},
                    {"table_path", tpath},
                    {"enable", false}
                });
            }
            for (const auto& prev_st : started_subs) {
                for (const auto& [nn, tpath] : prev_st.targets) {
                    (void)dispatcher_.controlNodeTableWindow(nn, {
                        {"run_id", run_id},
                        {"sub_id", prev_st.sub_id},
                        {"snapshot_seq", prev_st.snapshot_seq},
                        {"table_path", tpath},
                        {"enable", false}
                    });
                }
            }
            {
                std::lock_guard<std::mutex> lk(run_ctx_mtx_);
                if (stage_name == "环境准备") {
                    ++run_ctx_.setup_failures;
                } else if (stage_name != "环境清理") {
                    if (node_offline) run_ctx_.exec_node_offline = true;
                    else run_ctx_.exec_hard_step_failed = true;
                }
                if (run_ctx_.failure_msg.empty()) {
                    run_ctx_.failure_msg = err_msg;
                }
            }
            return false;
        }

        st.ready_steady_ms = nowSteadyMs();
        if (st.anchor_step_id.empty()) {
            if (!defer_unanchored_lead && st.lead_ms > 0) {
                int64_t waited = 0;
                while (waited < st.lead_ms && !cancel_flag_.load()) {
                    const int64_t slice = std::min<int64_t>(20, st.lead_ms - waited);
                    std::this_thread::sleep_for(std::chrono::milliseconds(slice));
                    waited += slice;
                }
            }
            st.anchor_started = true;
            st.anchor_steady_ms = nowSteadyMs();
        }
        started_subs.push_back(std::move(st));
    }

    if (started_subs.empty()) return true;

    {
        std::lock_guard<std::mutex> lk(table_sub_mtx_);
        for (auto& s : started_subs) {
            active_table_subs_.push_back(std::move(s));
        }
    }
    ensureTableSubMonitorRunning();
    return true;
}

void StageScheduler::beforeAnchorStepInWalker(const std::string& step_id,
                                              const std::vector<std::string>& branch_ids) {
    if (step_id.empty() && branch_ids.empty()) return;

    int64_t max_wait_needed_ms = 0;
    {
        std::lock_guard<std::mutex> lk(table_sub_mtx_);
        const int64_t now_ms = nowSteadyMs();
        for (const auto& s : active_table_subs_) {
            if (s.stopped || s.anchor_started || s.anchor_step_id.empty()) continue;
            bool matched = (s.anchor_step_id == step_id);
            if (!matched) {
                for (const auto& bid : branch_ids) {
                    if (s.anchor_step_id == bid) {
                        matched = true;
                        break;
                    }
                }
            }
            if (matched && s.lead_ms > 0) {
                const int64_t elapsed = std::max<int64_t>(0, now_ms - s.ready_steady_ms);
                if (s.lead_ms > elapsed) {
                    max_wait_needed_ms = std::max(max_wait_needed_ms, s.lead_ms - elapsed);
                }
            }
        }
    }

    if (max_wait_needed_ms > 0) {
        int64_t waited = 0;
        while (waited < max_wait_needed_ms && !cancel_flag_.load()) {
            const int64_t slice = std::min<int64_t>(20, max_wait_needed_ms - waited);
            std::this_thread::sleep_for(std::chrono::milliseconds(slice));
            waited += slice;
        }
    }

    {
        std::lock_guard<std::mutex> lk(table_sub_mtx_);
        const int64_t anchor_now = nowSteadyMs();
        for (auto& s : active_table_subs_) {
            if (s.stopped || s.anchor_started || s.anchor_step_id.empty()) continue;
            bool matched = (s.anchor_step_id == step_id);
            if (!matched) {
                for (const auto& bid : branch_ids) {
                    if (s.anchor_step_id == bid) {
                        matched = true;
                        break;
                    }
                }
            }
            if (matched) {
                s.anchor_started = true;
                s.anchor_steady_ms = anchor_now;
            }
        }
    }
}

void StageScheduler::bindPredispatchSubscriptionAnchors(
    int64_t ref_steady_ms,
    const std::unordered_map<std::string, int64_t>& planned_start_ms) {
    std::lock_guard<std::mutex> lk(table_sub_mtx_);
    for (auto& s : active_table_subs_) {
        if (s.stopped) continue;
        if (s.anchor_step_id.empty()) {
            if (!s.anchor_started) {
                s.anchor_started = true;
                s.anchor_steady_ms = ref_steady_ms;
            }
            continue;
        }
        auto it = planned_start_ms.find(s.anchor_step_id);
        if (it != planned_start_ms.end()) {
            s.anchor_started = true;
            s.anchor_steady_ms = ref_steady_ms + std::max<int64_t>(0, it->second);
        }
    }
}

void StageScheduler::awaitAndStopStageTableSubscriptions(bool wait_for_coverage,
                                                         bool include_cross_phase) {
    if (wait_for_coverage && !cancel_flag_.load() && !timeline_conflict_.load()) {
        while (!cancel_flag_.load() && !timeline_conflict_.load()) {
            bool any_remaining_window = false;
            {
                std::lock_guard<std::mutex> lk(table_sub_mtx_);
                const int64_t now_ms = nowSteadyMs();
                for (const auto& s : active_table_subs_) {
                    if (!include_cross_phase && s.is_cross_phase) continue;
                    if (!s.stopped && s.anchor_started && s.cover_ms > 0 &&
                        now_ms < s.anchor_steady_ms + s.cover_ms) {
                        any_remaining_window = true;
                        break;
                    }
                }
            }
            if (!any_remaining_window) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    std::vector<ActiveTableSubState> to_flush;
    bool all_empty_after = false;
    {
        std::lock_guard<std::mutex> lk(table_sub_mtx_);
        std::vector<ActiveTableSubState> kept;
        for (auto& s : active_table_subs_) {
            if (!include_cross_phase && s.is_cross_phase) {
                kept.push_back(std::move(s));
            } else {
                if (!s.stopped) {
                    s.stopped = true;
                    to_flush.push_back(s);
                }
            }
        }
        active_table_subs_ = std::move(kept);
        all_empty_after = active_table_subs_.empty();
    }

    if (all_empty_after || include_cross_phase) {
        table_sub_monitor_stop_.store(true);
        if (table_sub_monitor_thread_.joinable()) {
            table_sub_monitor_thread_.join();
        }
    }

    for (const auto& s : to_flush) {
        for (const auto& [nn, tpath] : s.targets) {
            (void)dispatcher_.controlNodeTableWindow(nn, {
                {"run_id", s.run_id},
                {"sub_id", s.sub_id},
                {"snapshot_seq", s.snapshot_seq},
                {"table_path", tpath},
                {"enable", false}
            });
        }
    }
}

bool StageScheduler::dispatchAndAwaitShardBatch(const std::string& run_id,
                                                const std::string& stage_name,
                                                uint64_t plan_rev,
                                                const std::vector<nlohmann::json>& shard_descriptors,
                                                int64_t* out_lead_ms) {
    if (shard_descriptors.empty()) return true;

    nlohmann::json spec_copy;
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        spec_copy = active_spec_;
    }

    std::unordered_map<std::string, nlohmann::json> per_node_shards;
    std::vector<std::string> batch_shard_ids;
    std::vector<std::string> participating_nodes;
    std::set<std::string> node_set;
    std::unordered_map<std::string, int64_t> batch_planned_starts;

    int64_t max_expected_span_ms = 30000;

    for (const auto& desc : shard_descriptors) {
        const std::string shard_id = desc.value("shard_id", "");
        const std::string node_name = desc.value("node_name", "");
        const int64_t target_ref_ms = std::max<int64_t>(0, desc.value("target_ref_ms", int64_t{0}));
        const nlohmann::json step_spec = desc.value("step", nlohmann::json::object());
        if (shard_id.empty() || node_name.empty()) continue;

        batch_shard_ids.push_back(shard_id);
        batch_planned_starts[shard_id] = target_ref_ms;
        if (desc.contains("parent_parallel_id") && desc["parent_parallel_id"].is_string()) {
            const std::string pid = desc["parent_parallel_id"].get<std::string>();
            if (!pid.empty()) {
                auto pit = batch_planned_starts.find(pid);
                if (pit == batch_planned_starts.end()) {
                    batch_planned_starts[pid] = target_ref_ms;
                } else {
                    pit->second = std::min(pit->second, target_ref_ms);
                }
            }
        }
        if (node_set.insert(node_name).second) {
            participating_nodes.push_back(node_name);
        }

        if (!per_node_shards.count(node_name)) {
            per_node_shards[node_name] = nlohmann::json::array();
        }
        per_node_shards[node_name].push_back(desc);

        updateStepState(shard_id, "running", "已预加载至节点单调时钟队列");

        {
            std::lock_guard<std::mutex> lk(predispatch_mtx_);
            expected_shards_[shard_id] = ExpectedShardInfo{
                run_id, stage_name, shard_id, node_name, step_spec, false
            };
            predispatch_results_.erase(shard_id);
        }

        if (desc.contains("wait_deps") && desc["wait_deps"].is_array()) {
            std::lock_guard<std::mutex> lk(event_mtx_);
            for (const auto& dep : desc["wait_deps"]) {
                if (dep.is_string() && !dep.get<std::string>().empty()) {
                    event_subscribers_[dep.get<std::string>()].insert(node_name);
                }
            }
        }

        int64_t cmd_tmo = dispatcher_.globalTree().getCommandTimeoutMs(step_spec.value("path", "")).value_or(30000);
        cmd_tmo = std::max<int64_t>(cmd_tmo, step_spec.value("duration_ms", int64_t{0}) + 15000);
        cmd_tmo = std::max<int64_t>(cmd_tmo, step_spec.value("timeout_ms", int64_t{0}) + 15000);
        if (step_spec.contains("args") && step_spec["args"].is_object()) {
            cmd_tmo = std::max<int64_t>(cmd_tmo, step_spec["args"].value("wait_timeout_ms", int64_t{0}) + 15000);
            cmd_tmo = std::max<int64_t>(cmd_tmo, step_spec["args"].value("timeout_ms", int64_t{0}) + 15000);
            cmd_tmo = std::max<int64_t>(cmd_tmo, step_spec["args"].value("duration_ms", int64_t{0}) + 15000);
        }
        max_expected_span_ms = std::max<int64_t>(max_expected_span_ms + std::min<int64_t>(cmd_tmo, int64_t{45000}),
                                                 target_ref_ms + cmd_tmo);
    }

    if (spec_copy.contains("stage_budgets") && spec_copy["stage_budgets"].is_object() &&
        spec_copy["stage_budgets"].contains(stage_name) &&
        spec_copy["stage_budgets"][stage_name].is_number_integer()) {
        max_expected_span_ms = std::max<int64_t>(
            max_expected_span_ms,
            spec_copy["stage_budgets"][stage_name].get<int64_t>() + 15000);
    }

    const int64_t batch_dep_wait_tmo_ms = std::max<int64_t>(30000, max_expected_span_ms);
    std::unordered_map<std::string, nlohmann::json> per_node_payloads;
    for (auto& [node_name, shard_arr] : per_node_shards) {
        if (shard_arr.is_array()) {
            for (auto& sh_desc : shard_arr) {
                if (sh_desc.is_object() && !sh_desc.contains("dep_wait_timeout_ms")) {
                    sh_desc["dep_wait_timeout_ms"] = batch_dep_wait_tmo_ms;
                }
            }
        }
        per_node_payloads[node_name] = {
            {"run_id", run_id},
            {"stage", stage_name},
            {"plan_revision", plan_rev},
            {"await_start_ref_time", true},
            {"shards", std::move(shard_arr)}
        };
    }

    auto load_acks = dispatcher_.loadShardsConcurrent(per_node_payloads);
    bool all_loaded = true;
    std::string failed_load_node;
    nlohmann::json failed_load_ack;
    for (const auto& nn : participating_nodes) {
        auto it = load_acks.find(nn);
        if (it == load_acks.end() || !it->second.value("ok", false)) {
            all_loaded = false;
            failed_load_node = nn;
            failed_load_ack = (it != load_acks.end())
                ? it->second
                : nlohmann::json{{"ok", false}, {"message", "预加载分片未收到节点确认: " + nn}};
            break;
        }
    }

    if (!all_loaded) {
        const uint64_t cancel_rev = dispatcher_.bumpPlanRevision();
        for (const auto& nn : participating_nodes) {
            if (nn != failed_load_node && dispatcher_.globalTree().isNodeOnline(nn)) {
                (void)dispatcher_.cancelNodeShards(nn, {
                    {"run_id", run_id},
                    {"new_plan_revision", cancel_rev},
                    {"cancel_all_pending", true}
                });
            }
        }
        for (const auto& sid : batch_shard_ids) {
            ExpectedShardInfo info_copy;
            bool should_log_fail = false;
            {
                std::lock_guard<std::mutex> lk(predispatch_mtx_);
                auto it = expected_shards_.find(sid);
                if (it != expected_shards_.end() && !it->second.logged) {
                    info_copy = it->second;
                    if (info_copy.node_name == failed_load_node ||
                        !load_acks[info_copy.node_name].value("ok", false)) {
                        it->second.logged = true;
                        should_log_fail = true;
                    } else {
                        it->second.logged = true;
                    }
                }
            }
            if (should_log_fail) {
                const auto& nack = load_acks.count(info_copy.node_name)
                    ? load_acks[info_copy.node_name]
                    : failed_load_ack;
                nlohmann::json fail_log = normalizePredispatchStepLog(
                    run_id, stage_name, sid, info_copy.node_name, info_copy.step_spec, {
                        {"ok", false},
                        {"message", nack.value("message", "节点预加载分片失败: " + info_copy.node_name)}
                    });
                store_.insertStepLog(fail_log);
                updateStepState(sid, "failed", fail_log.value("message", ""));
                recordStepOutcome(stage_name, info_copy.step_spec, fail_log);
            } else {
                updateStepState(sid, "skipped", "因同批次节点预加载失败已中止下发");
            }
        }
        return false;
    }

    // Replay any already-satisfied ready_events_ (e.g., <sub_id>.ready) to waiting nodes before T_ref
    {
        std::vector<std::pair<std::vector<std::string>, nlohmann::json>> replays;
        {
            std::lock_guard<std::mutex> lk(event_mtx_);
            for (const auto& [ev_id, ev_rec] : ready_events_) {
                auto sub_it = event_subscribers_.find(ev_id);
                if (sub_it != event_subscribers_.end() && !sub_it->second.empty()) {
                    std::vector<std::string> targets(sub_it->second.begin(), sub_it->second.end());
                    replays.emplace_back(std::move(targets), ev_rec.payload);
                }
            }
        }
        for (const auto& [targets, pl] : replays) {
            dispatcher_.forwardEventReadyNotify(targets, pl);
        }
    }

    int64_t lead_ms = spec_copy.value("predispatch_lead_ms", int64_t{250});
    lead_ms = std::max<int64_t>(lead_ms, static_cast<int64_t>(dispatcher_.simulatedJitterMaxMs()) + 120);
    lead_ms = std::max<int64_t>(lead_ms, int64_t{50});
    if (out_lead_ms) *out_lead_ms = lead_ms;

    const int64_t ref_epoch_ms = nowEpochMs() + lead_ms;
    const int64_t ref_steady_ms = nowSteadyMs() + lead_ms;
    bindPredispatchSubscriptionAnchors(ref_steady_ms, batch_planned_starts);

    dispatcher_.broadcastStartRefTime(participating_nodes, run_id, plan_rev, ref_epoch_ms);

    const int64_t wait_deadline_steady = nowSteadyMs() + lead_ms + max_expected_span_ms;
    while (true) {
        bool all_done = true;
        std::vector<std::string> disconnected_sids;
        {
            std::unique_lock<std::mutex> lk(predispatch_mtx_);
            predispatch_cv_.wait_for(lk, std::chrono::milliseconds(100), [&]() {
                if (cancel_flag_.load()) return true;
                for (const auto& sid : batch_shard_ids) {
                    if (predispatch_results_.find(sid) == predispatch_results_.end()) {
                        return false;
                    }
                }
                return true;
            });

            if (cancel_flag_.load()) {
                all_done = false;
                break;
            }

            for (const auto& sid : batch_shard_ids) {
                if (predispatch_results_.find(sid) == predispatch_results_.end()) {
                    all_done = false;
                    auto eit = expected_shards_.find(sid);
                    if (eit != expected_shards_.end() &&
                        !dispatcher_.globalTree().isNodeOnline(eit->second.node_name)) {
                        disconnected_sids.push_back(sid);
                    }
                }
            }
        }

        if (all_done) {
            break;
        }

        if (!disconnected_sids.empty()) {
            for (const auto& sid : disconnected_sids) {
                ExpectedShardInfo info_copy;
                bool do_log = false;
                {
                    std::lock_guard<std::mutex> lk(predispatch_mtx_);
                    auto eit = expected_shards_.find(sid);
                    if (eit != expected_shards_.end() && !eit->second.logged) {
                        eit->second.logged = true;
                        info_copy = eit->second;
                        do_log = true;
                    }
                }
                if (do_log) {
                    nlohmann::json off_res = normalizePredispatchStepLog(
                        run_id, stage_name, sid, info_copy.node_name, info_copy.step_spec, {
                            {"ok", false},
                            {"message", "受控节点离线，预分发分片执行中断: " + info_copy.node_name}
                        });
                    {
                        std::lock_guard<std::mutex> lk(predispatch_mtx_);
                        predispatch_results_[sid] = off_res;
                    }
                    store_.insertStepLog(off_res);
                    updateStepState(sid, "failed", off_res.value("message", ""));
                    recordStepOutcome(stage_name, info_copy.step_spec, off_res);
                }
            }
            continue;
        }

        if (nowSteadyMs() >= wait_deadline_steady) {
            for (const auto& sid : batch_shard_ids) {
                ExpectedShardInfo info_copy;
                bool do_log = false;
                {
                    std::lock_guard<std::mutex> lk(predispatch_mtx_);
                    auto eit = expected_shards_.find(sid);
                    if (eit != expected_shards_.end() && !eit->second.logged) {
                        eit->second.logged = true;
                        info_copy = eit->second;
                        do_log = true;
                    }
                }
                if (do_log) {
                    nlohmann::json tmo_res = normalizePredispatchStepLog(
                        run_id, stage_name, sid, info_copy.node_name, info_copy.step_spec, {
                            {"ok", false},
                            {"message", "等待受控节点预分发分片回执超时: " + info_copy.node_name}
                        });
                    {
                        std::lock_guard<std::mutex> lk(predispatch_mtx_);
                        predispatch_results_[sid] = tmo_res;
                    }
                    store_.insertStepLog(tmo_res);
                    updateStepState(sid, "failed", tmo_res.value("message", ""));
                    recordStepOutcome(stage_name, info_copy.step_spec, tmo_res);
                }
            }
            break;
        }
    }

    if (cancel_flag_.load()) {
        setFailureMessageIfEmpty("用户主动取消测试执行");
        return false;
    }

    bool batch_ok = true;
    {
        std::lock_guard<std::mutex> lk(predispatch_mtx_);
        for (const auto& sid : batch_shard_ids) {
            auto rit = predispatch_results_.find(sid);
            if (rit == predispatch_results_.end()) {
                batch_ok = false;
                continue;
            }
            const auto& r = rit->second;
            const bool skipped_precond =
                r["output"].value("skipped", false) &&
                r["output"].value("exec_status", "") == "CANCELLED_PRECOND_UNMET";
            if (!r.value("ok", false) && !skipped_precond) {
                batch_ok = false;
            }
        }
    }
    return batch_ok;
}

bool StageScheduler::executeParallelBlockPredispatch(const std::string& run_id,
                                                     const std::string& stage_name,
                                                     const nlohmann::json& parallel_item) {
    const std::string pid = parallel_item.value("step_id", "P");
    const auto& branches = parallel_item["branches"];

    std::vector<std::string> branch_ids;
    branch_ids.reserve(branches.size());
    for (const auto& br : branches) {
        if (br.is_object()) {
            branch_ids.push_back(br.value("step_id", ""));
        }
    }
    beforeAnchorStepInWalker(pid, branch_ids);

    nlohmann::json spec_copy;
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        spec_copy = active_spec_;
    }
    const auto stn_starts = extractStnPlannedStartMap(spec_copy, stage_name);
    int64_t p_base_stn_ms = 0;
    bool has_p_base = false;
    if (stn_starts.count(pid)) {
        p_base_stn_ms = stn_starts.at(pid);
        has_p_base = true;
    } else {
        for (const auto& bid : branch_ids) {
            auto bit = stn_starts.find(bid);
            if (bit != stn_starts.end()) {
                p_base_stn_ms = has_p_base ? std::min(p_base_stn_ms, bit->second) : bit->second;
                has_p_base = true;
            }
        }
    }

    std::vector<std::string> sub_ready_for_parallel;
    {
        std::lock_guard<std::mutex> lk(table_sub_mtx_);
        for (const auto& s : active_table_subs_) {
            if (!s.stopped && s.anchor_step_id == pid) {
                sub_ready_for_parallel.push_back(s.sub_id + ".ready");
            }
        }
    }

    std::vector<nlohmann::json> descriptors;
    descriptors.reserve(branches.size());
    for (const auto& br : branches) {
        if (!br.is_object()) continue;
        const std::string bid = br.value("step_id", generateUniqueId("br"));
        const std::string node_name = resolveStepNodeName(br);

        int64_t rel_target_ms = 0;
        if (br.contains("time_window") && br["time_window"].is_object()) {
            const auto& tw = br["time_window"];
            const std::string ref_id = tw.value("after_step_id", tw.value("after_step", std::string{}));
            if (!ref_id.empty()) {
                bool skip_opt = false;
                if (!checkAndRecordTimelineWindow(run_id, stage_name, br, skip_opt)) {
                    return false;
                }
                if (skip_opt) continue;
            } else if (has_p_base && stn_starts.count(bid)) {
                rel_target_ms = std::max<int64_t>(0, stn_starts.at(bid) - p_base_stn_ms);
            } else {
                const int64_t lo = std::max<int64_t>(0, tw.value("at_least_ms", tw.value("min_ms", int64_t{0})));
                const int64_t stage_elapsed = std::max<int64_t>(0, nowSteadyMs() - timeline_.stageStartSteadyMs());
                rel_target_ms = std::max<int64_t>(0, lo - stage_elapsed);
            }
        } else if (has_p_base && stn_starts.count(bid)) {
            rel_target_ms = std::max<int64_t>(0, stn_starts.at(bid) - p_base_stn_ms);
        }

        std::vector<std::string> deps = sub_ready_for_parallel;
        if (br.contains("wait_deps") && br["wait_deps"].is_array()) {
            for (const auto& d : br["wait_deps"]) {
                if (d.is_string() && !d.get<std::string>().empty()) {
                    deps.push_back(d.get<std::string>());
                }
            }
        }
        {
            std::lock_guard<std::mutex> lk(table_sub_mtx_);
            for (const auto& s : active_table_subs_) {
                if (!s.stopped && s.anchor_step_id == bid) {
                    deps.push_back(s.sub_id + ".ready");
                }
            }
        }

        const uint64_t rev = dispatcher_.currentPlanRevision();
        descriptors.push_back({
            {"shard_id", bid},
            {"step_id", bid},
            {"parent_parallel_id", pid},
            {"run_id", run_id},
            {"stage", stage_name},
            {"node_name", node_name},
            {"plan_revision", rev},
            {"target_ref_ms", rel_target_ms},
            {"t_plan_ms", rel_target_ms},
            {"guard_window_ms", br.value("guard_window_ms", spec_copy.value("guard_window_ms", 80))},
            {"lease_freeze_ms", br.value("lease_freeze_ms", spec_copy.value("lease_freeze_ms", 10000))},
            {"optional", br.value("optional", false)},
            {"pair_id", br.value("pair_id", "")},
            {"test_item", br.value("test_item", "")},
            {"side_effect", inferStepSideEffect(br)},
            {"gate_condition_tree", br.value("gate_condition_tree", nlohmann::json::object())},
            {"wait_deps", std::move(deps)},
            {"step", br}
        });
    }

    const uint64_t rev = dispatcher_.bumpPlanRevision();
    for (auto& d : descriptors) {
        d["plan_revision"] = rev;
    }

    const bool ok = dispatchAndAwaitShardBatch(run_id, stage_name, rev, descriptors);
    if (ok) {
        timeline_.recordStepCompleted(pid);
    }
    return ok;
}

bool StageScheduler::executeFullStagePredispatch(const std::string& run_id,
                                                 const std::string& stage_name,
                                                 const nlohmann::json& items,
                                                 const nlohmann::json& stage_table_subs) {
    nlohmann::json spec_copy;
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        spec_copy = active_spec_;
    }

    auto stn_starts = extractStnPlannedStartMap(spec_copy, stage_name);
    const auto fallback_starts = computeFallbackStageSchedule(items, stage_table_subs);
    const bool has_stage_budget = spec_copy.contains("stage_budgets") &&
                                  spec_copy["stage_budgets"].is_object() &&
                                  spec_copy["stage_budgets"].value(stage_name, int64_t{0}) > 0;
    for (const auto& [k, v] : fallback_starts) {
        auto it = stn_starts.find(k);
        if (it == stn_starts.end()) {
            stn_starts[k] = v;
        } else if (!has_stage_budget && v > it->second) {
            it->second = v;
        }
    }

    // Map parallel item_id -> list of branch step_ids for dependency expansion
    std::unordered_map<std::string, std::vector<std::string>> parallel_branch_map;
    for (const auto& item : items) {
        if (item.is_object() && item.value("type", "") == "parallel" &&
            item.contains("branches") && item["branches"].is_array()) {
            std::string pid = item.value("step_id", "");
            if (!pid.empty()) {
                for (const auto& br : item["branches"]) {
                    if (br.is_object() && !br.value("step_id", "").empty()) {
                        parallel_branch_map[pid].push_back(br["step_id"].get<std::string>());
                    }
                }
            }
        }
    }

    auto appendDoneDepsForId = [&](const std::string& ref_id, std::vector<std::string>& deps_out) {
        if (ref_id.empty()) return;
        auto pit = parallel_branch_map.find(ref_id);
        if (pit != parallel_branch_map.end()) {
            for (const auto& bid : pit->second) {
                deps_out.push_back(bid + ".done");
            }
        } else {
            deps_out.push_back(ref_id + ".done");
        }
    };

    auto appendSubReadyDeps = [&](const std::string& item_id,
                                  const std::string& parent_pid,
                                  std::vector<std::string>& deps_out) {
        if (!stage_table_subs.is_array()) return;
        for (const auto& sub : stage_table_subs) {
            if (!sub.is_object()) continue;
            const std::string sub_id = sub.value("sub_id", "");
            const std::string anchor = sub.value("anchor_step_id", "");
            if (!sub_id.empty() && !anchor.empty() &&
                (anchor == item_id || (!parent_pid.empty() && anchor == parent_pid))) {
                deps_out.push_back(sub_id + ".ready");
            }
        }
    };

    const uint64_t rev = dispatcher_.bumpPlanRevision();
    std::vector<nlohmann::json> descriptors;
    std::string prev_top_item_id;

    auto buildSingleDescriptor = [&](const nlohmann::json& st,
                                     const std::string& parent_pid,
                                     const nlohmann::json* parent_parallel_obj) {
        const std::string sid = st.value("step_id", generateUniqueId("shard"));
        const std::string node_name = resolveStepNodeName(st);
        int64_t target_ms = 0;
        if (stn_starts.count(sid)) {
            target_ms = stn_starts.at(sid);
        } else if (!parent_pid.empty() && stn_starts.count(parent_pid)) {
            target_ms = stn_starts.at(parent_pid);
        }

        std::vector<std::string> deps;
        if (st.contains("wait_deps") && st["wait_deps"].is_array()) {
            for (const auto& d : st["wait_deps"]) {
                if (d.is_string() && !d.get<std::string>().empty()) {
                    deps.push_back(d.get<std::string>());
                }
            }
        }
        appendSubReadyDeps(sid, parent_pid, deps);

        const bool has_self_tw = st.contains("time_window") && st["time_window"].is_object();
        const bool has_parent_tw = parent_parallel_obj != nullptr &&
                                   parent_parallel_obj->contains("time_window") &&
                                   (*parent_parallel_obj)["time_window"].is_object();

        if (has_self_tw) {
            const auto& tw = st["time_window"];
            const std::string ref_id = tw.value("after_step_id", tw.value("after_step", std::string{}));
            if (!ref_id.empty() && ref_id != "STAGE_START" && ref_id != "X0") {
                appendDoneDepsForId(ref_id, deps);
            }
        } else if (has_parent_tw) {
            const auto& tw = (*parent_parallel_obj)["time_window"];
            const std::string ref_id = tw.value("after_step_id", tw.value("after_step", std::string{}));
            if (!ref_id.empty() && ref_id != "STAGE_START" && ref_id != "X0") {
                appendDoneDepsForId(ref_id, deps);
            }
        } else if (!prev_top_item_id.empty()) {
            appendDoneDepsForId(prev_top_item_id, deps);
        }

        // Deduplicate wait_deps
        std::vector<std::string> uniq_deps;
        std::set<std::string> seen;
        for (const auto& d : deps) {
            if (!d.empty() && seen.insert(d).second) {
                uniq_deps.push_back(d);
            }
        }

        nlohmann::json desc = {
            {"shard_id", sid},
            {"step_id", sid},
            {"run_id", run_id},
            {"stage", stage_name},
            {"node_name", node_name},
            {"plan_revision", rev},
            {"target_ref_ms", target_ms},
            {"t_plan_ms", target_ms},
            {"guard_window_ms", st.value("guard_window_ms", spec_copy.value("guard_window_ms", 80))},
            {"lease_freeze_ms", st.value("lease_freeze_ms", spec_copy.value("lease_freeze_ms", 10000))},
            {"optional", st.value("optional", false)},
            {"pair_id", st.value("pair_id", "")},
            {"test_item", st.value("test_item", "")},
            {"side_effect", inferStepSideEffect(st)},
            {"gate_condition_tree", st.value("gate_condition_tree", nlohmann::json::object())},
            {"wait_deps", std::move(uniq_deps)},
            {"step", st}
        };
        if (!parent_pid.empty()) {
            desc["parent_parallel_id"] = parent_pid;
        }
        descriptors.push_back(std::move(desc));
    };

    for (const auto& item : items) {
        if (!item.is_object()) continue;
        const std::string sid = item.value("step_id", "");
        if (item.value("type", "step") == "parallel") {
            for (const auto& br : item["branches"]) {
                if (br.is_object()) {
                    buildSingleDescriptor(br, sid, &item);
                }
            }
        } else {
            buildSingleDescriptor(item, "", nullptr);
        }
        if (!sid.empty()) {
            prev_top_item_id = sid;
        }
    }

    return dispatchAndAwaitShardBatch(run_id, stage_name, rev, descriptors);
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

bool StageScheduler::executeRetrieveAssignItem(const std::string& run_id,
                                               const std::string& stage_name,
                                               const nlohmann::json& raw_item,
                                               bool is_teardown) {
    bool dummy_adj = false;
    nlohmann::json item = materializeItemWithRuntimeParams(raw_item, dummy_adj);
    const std::string sid = item.value("step_id", generateUniqueId("ret"));
    const std::string tvar = item.value("target_var", "");
    const std::string spath = item.value("path", "");
    const bool is_role = item.value("is_role", false);
    const std::string target_mode = item.value("target_mode", "role");

    if (!is_role) {
        const std::string emsg = "retrieve 运行期拒绝覆盖非角色静态参数 [" + tvar + "]";
        nlohmann::json flog = {
            {"run_id", run_id}, {"stage", stage_name}, {"step_id", sid},
            {"name", item.value("name", sid)}, {"node_name", "中心控制端"},
            {"action", "retrieve"}, {"path", spath}, {"ok", false}, {"message", emsg},
            {"start_epoch_ms", nowEpochMs()}, {"end_epoch_ms", nowEpochMs()}, {"duration_ms", 0.0}
        };
        store_.insertStepLog(flog);
        updateStepState(sid, "failed", emsg);
        recordStepOutcome(stage_name, item, flog);
        return false;
    }

    updateStepState(sid, "running", "正在读取实时资源路径并更新变量/角色绑定");
    const int64_t t0 = nowEpochMs();
    const int64_t s0 = nowSteadyUs();

    const std::string src_owner = AssertionEvaluator::extractOwnerNodeFromPath(spath);
    if (!src_owner.empty() && dispatcher_.globalTree().isNodeOnline(src_owner)) {
        dispatcher_.refreshNodeSnapshot(src_owner);
    }

    auto val_opt = assertion_eval_.globalTree().readGlobalValue(spath);
    if (!val_opt.has_value() || val_opt->is_null()) {
        const std::string emsg = "retrieve 读取路径无有效返回值: " + spath;
        nlohmann::json flog = {
            {"run_id", run_id},
            {"stage", stage_name},
            {"step_id", sid},
            {"name", item.value("name", sid)},
            {"node_name", src_owner.empty() ? "中心控制端" : src_owner},
            {"action", "retrieve"},
            {"path", spath},
            {"ok", false},
            {"message", emsg},
            {"start_epoch_ms", t0},
            {"end_epoch_ms", nowEpochMs()},
            {"duration_ms", static_cast<double>(nowSteadyUs() - s0) / 1000.0}
        };
        store_.insertStepLog(flog);
        updateStepState(sid, "failed", emsg);
        recordStepOutcome(stage_name, item, flog);
        return false;
    }

    const nlohmann::json live_val = *val_opt;
    const std::string new_val_str = trimWhitespace(jsonScalarToPlainStrLocal(live_val));
    std::string old_val_str;
    nlohmann::json subs_specs;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        if (runtime_params_.contains(tvar)) {
            old_val_str = trimWhitespace(jsonScalarToPlainStrLocal(runtime_params_[tvar]));
        }
        subs_specs = stage_table_subs_specs_;
    }

    nlohmann::json takeover_out = nlohmann::json::object();
    if (!is_teardown && is_role && target_mode != "host") {
        if (new_val_str.empty() || !dispatcher_.globalTree().hasNodeConfigured(new_val_str) ||
            !dispatcher_.globalTree().isNodeOnline(new_val_str)) {
            const std::string emsg =
                "retrieve 角色 [" + tvar + "] 接替节点 [" + new_val_str + "] 未在集群配置或当前离线";
            nlohmann::json flog = {
                {"run_id", run_id},
                {"stage", stage_name},
                {"step_id", sid},
                {"name", item.value("name", sid)},
                {"node_name", new_val_str.empty() ? "中心控制端" : new_val_str},
                {"action", "retrieve"},
                {"path", spath},
                {"ok", false},
                {"message", emsg},
                {"start_epoch_ms", t0},
                {"end_epoch_ms", nowEpochMs()},
                {"duration_ms", static_cast<double>(nowSteadyUs() - s0) / 1000.0}
            };
            store_.insertStepLog(flog);
            updateStepState(sid, "failed", emsg);
            recordStepOutcome(stage_name, item, flog);
            return false;
        }

        dispatcher_.refreshNodeSnapshot(new_val_str);
        const nlohmann::json new_tree = dispatcher_.globalTree().getNodeTreeJson(new_val_str);
        const nlohmann::json* node_root = &new_tree;
        if (new_tree.value("path", "") == "/root" &&
            new_tree.contains("children") && new_tree["children"].is_array() &&
            !new_tree["children"].empty()) {
            for (const auto& rch : new_tree["children"]) {
                const std::string rname = rch.value("resourceName", rch.value("name", ""));
                if (rname == new_val_str) {
                    node_root = &rch;
                    break;
                }
            }
            if (node_root == &new_tree) {
                node_root = &new_tree["children"][0];
            }
        }
        bool has_sut_dir = false;
        bool has_station_dir = false;
        if (node_root->contains("children") && (*node_root)["children"].is_array()) {
            for (const auto& ch : (*node_root)["children"]) {
                const std::string rn = ch.value("resourceName", ch.value("name", ""));
                if (rn == "被测软件") has_sut_dir = true;
                if (rn == "测试站组件") has_station_dir = true;
            }
        }
        if (!has_sut_dir || !has_station_dir) {
            const std::string emsg =
                "retrieve 接替节点 [" + new_val_str + "] 同构双一级目录 (/被测软件, /测试站组件) 未就绪";
            nlohmann::json flog = {
                {"run_id", run_id},
                {"stage", stage_name},
                {"step_id", sid},
                {"name", item.value("name", sid)},
                {"node_name", new_val_str},
                {"action", "retrieve"},
                {"path", spath},
                {"ok", false},
                {"message", emsg},
                {"start_epoch_ms", t0},
                {"end_epoch_ms", nowEpochMs()},
                {"duration_ms", static_cast<double>(nowSteadyUs() - s0) / 1000.0}
            };
            store_.insertStepLog(flog);
            updateStepState(sid, "failed", emsg);
            recordStepOutcome(stage_name, item, flog);
            return false;
        }

        if (new_val_str != old_val_str) {
            std::lock_guard<std::mutex> eval_lk(rebind_eval_mtx_);
            nlohmann::json old_node_shards = nlohmann::json::array();
            if (!old_val_str.empty()) {
                std::lock_guard<std::mutex> lk(predispatch_mtx_);
                for (const auto& [sh_id, info] : expected_shards_) {
                    if (info.run_id == run_id && !info.logged && info.node_name == old_val_str) {
                        old_node_shards.push_back({
                            {"shard_id", sh_id},
                            {"step_id", sh_id},
                            {"node_name", old_val_str},
                            {"optional", info.step_spec.value("optional", false)},
                            {"pair_id", info.step_spec.value("pair_id", "")},
                            {"test_item", info.step_spec.value("test_item", "")},
                            {"side_effect", inferStepSideEffect(info.step_spec)},
                            {"guard_window_ms", info.step_spec.value("guard_window_ms", 80)}
                        });
                    }
                }
            }

            const int64_t stg_ref_ms = stage_start_epoch_ms_.load();
            nlohmann::json subgraph = buildRemainingStageSubgraph(stage_name, stg_ref_ms);
            nlohmann::json replan_req = {
                {"run_id", run_id},
                {"stage", stage_name},
                {"ref_epoch_ms", stg_ref_ms > 0 ? stg_ref_ms : run_start_epoch_ms_.load()},
                {"execute_dispatch", true},
                {"fault_node", old_val_str},
                {"takeover_node", new_val_str},
                {"target_param", tvar},
                {"revoke_old_node_pending", true},
                {"readiness_checks", nlohmann::json::array()},
                {"subgraph", std::move(subgraph)}
            };
            if (!old_node_shards.empty()) {
                replan_req["old_node_shards"] = std::move(old_node_shards);
            }

            takeover_out = dynamic_coord_.applyDynamicTakeover(replan_req);
            if (!takeover_out.value("ok", false)) {
                const std::string emsg = "retrieve 动态角色切换在线STN重解失败: " +
                                         takeover_out.value("stage", "replan_failed");
                nlohmann::json flog = {
                    {"run_id", run_id},
                    {"stage", stage_name},
                    {"step_id", sid},
                    {"name", item.value("name", sid)},
                    {"node_name", new_val_str},
                    {"action", "retrieve"},
                    {"path", spath},
                    {"ok", false},
                    {"message", emsg},
                    {"start_epoch_ms", t0},
                    {"end_epoch_ms", nowEpochMs()},
                    {"duration_ms", static_cast<double>(nowSteadyUs() - s0) / 1000.0},
                    {"output", takeover_out}
                };
                store_.insertStepLog(flog);
                updateStepState(sid, "failed", emsg);
                recordStepOutcome(stage_name, item, flog);
                return false;
            }

            const int new_snap = takeover_out.value("snapshot_seq", dynamic_coord_.currentSnapshotSeq());
            current_snapshot_seq_.store(new_snap);
            {
                std::lock_guard<std::mutex> lk(state_mtx_);
                active_state_["snapshot_seq"] = new_snap;
                active_state_["plan_revision"] = dispatcher_.currentPlanRevision();
            }
            {
                std::lock_guard<std::mutex> lk(rebind_state_mtx_);
                runtime_params_[tvar] = live_val;
                adjusted_rebind_params_.insert(tvar);
                auto absorbPrunedVertexId = [&](const std::string& raw_vid) {
                    if (raw_vid.empty()) return;
                    pruned_rebind_steps_.insert(raw_vid);
                    const std::string start_suf = ".start";
                    const std::string end_suf = ".end";
                    if (raw_vid.size() > start_suf.size() &&
                        raw_vid.compare(raw_vid.size() - start_suf.size(), start_suf.size(), start_suf) == 0) {
                        pruned_rebind_steps_.insert(raw_vid.substr(0, raw_vid.size() - start_suf.size()));
                    } else if (raw_vid.size() > end_suf.size() &&
                               raw_vid.compare(raw_vid.size() - end_suf.size(), end_suf.size(), end_suf) == 0) {
                        pruned_rebind_steps_.insert(raw_vid.substr(0, raw_vid.size() - end_suf.size()));
                    }
                };
                if (takeover_out.contains("pruned_optional_groups") &&
                    takeover_out["pruned_optional_groups"].is_array()) {
                    for (const auto& grp : takeover_out["pruned_optional_groups"]) {
                        if (!grp.is_object()) continue;
                        const std::string pid = grp.value("pair_id", "");
                        const std::string titem = grp.value("test_item", "");
                        if (!pid.empty()) pruned_rebind_pairs_.insert(pid);
                        if (!titem.empty()) pruned_rebind_items_.insert(titem);
                        if (grp.contains("vertex_ids") && grp["vertex_ids"].is_array()) {
                            for (const auto& v : grp["vertex_ids"]) {
                                if (v.is_string()) absorbPrunedVertexId(v.get<std::string>());
                            }
                        }
                    }
                }
                if (takeover_out.contains("stn_plan") && takeover_out["stn_plan"].is_object() &&
                    takeover_out["stn_plan"].contains("pruned_vertex_ids") &&
                    takeover_out["stn_plan"]["pruned_vertex_ids"].is_array()) {
                    for (const auto& v : takeover_out["stn_plan"]["pruned_vertex_ids"]) {
                        if (v.is_string()) absorbPrunedVertexId(v.get<std::string>());
                    }
                }
            }

            reconfigureStageSamplingForRebind(run_id, stage_name, tvar, old_val_str, new_val_str);
            ws_server_.broadcastEvent("rebind_triggered", {
                {"run_id", run_id},
                {"stage", stage_name},
                {"rule_id", sid},
                {"target_param", tvar},
                {"old_node", old_val_str},
                {"takeover_node", new_val_str},
                {"snapshot_seq", new_snap},
                {"plan_revision", takeover_out.value("plan_revision", dispatcher_.currentPlanRevision())},
                {"pruned_optional_groups", takeover_out.value("pruned_optional_groups", nlohmann::json::array())}
            });
        }
    }

    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        runtime_params_[tvar] = live_val;
        if (new_val_str != old_val_str || !old_val_str.empty()) {
            adjusted_rebind_params_.insert(tvar);
        }
    }

    const int cur_snap = current_snapshot_seq_.load();
    std::string ok_msg = is_role && new_val_str != old_val_str
        ? ("角色 " + tvar + " 已通过 retrieve 切换: " + old_val_str + " -> " + new_val_str +
           " (snapshot_seq=" + std::to_string(cur_snap) + ")")
        : ("retrieve 读取 " + tvar + " = " + new_val_str);

    nlohmann::json rlog = {
        {"run_id", run_id},
        {"stage", stage_name},
        {"step_id", sid},
        {"name", item.value("name", sid)},
        {"node_name", is_role && !new_val_str.empty() ? new_val_str : (src_owner.empty() ? "中心控制端" : src_owner)},
        {"action", "retrieve"},
        {"path", spath},
        {"ok", true},
        {"message", ok_msg},
        {"start_epoch_ms", t0},
        {"end_epoch_ms", nowEpochMs()},
        {"duration_ms", static_cast<double>(nowSteadyUs() - s0) / 1000.0},
        {"output", takeover_out.empty() ? nlohmann::json{{"value", live_val}} : takeover_out}
    };
    store_.insertStepLog(rlog);
    updateStepState(sid, "passed", ok_msg);
    recordStepOutcome(stage_name, item, rlog);
    return true;
}

bool StageScheduler::executeControllableSegmentPredispatch(
    const std::string& run_id,
    const std::string& stage_name,
    const std::vector<nlohmann::json>& raw_seg_items) {
    if (raw_seg_items.empty()) return true;

    nlohmann::json spec_copy;
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        spec_copy = active_spec_;
    }

    int64_t est_lead_ms = spec_copy.value("predispatch_lead_ms", int64_t{250});
    est_lead_ms = std::max<int64_t>(est_lead_ms, static_cast<int64_t>(dispatcher_.simulatedJitterMaxMs()) + 120);
    est_lead_ms = std::max<int64_t>(est_lead_ms, int64_t{50});

    // Materialize items and validate any external anchors already completed before this segment
    std::vector<nlohmann::json> seg_items;
    seg_items.reserve(raw_seg_items.size());
    std::unordered_set<std::string> seg_defined_ids;

    for (const auto& raw_it : raw_seg_items) {
        bool was_adj = false;
        nlohmann::json mat_it = materializeItemWithRuntimeParams(raw_it, was_adj);
        if (was_adj) {
            std::lock_guard<std::mutex> lk(rebind_state_mtx_);
            const std::string sid = mat_it.value("step_id", "");
            if (!sid.empty()) adjusted_executed_step_ids_.insert(sid);
            if (mat_it.value("type", "") == "parallel" && mat_it.contains("branches") && mat_it["branches"].is_array()) {
                for (const auto& br : mat_it["branches"]) {
                    if (br.is_object() && br.value("_adjusted_by_rebind", false) && !br.value("step_id", "").empty()) {
                        adjusted_executed_step_ids_.insert(br.value("step_id", ""));
                    }
                }
            }
        }
        const std::string sid = mat_it.value("step_id", "");
        if (!sid.empty()) seg_defined_ids.insert(sid);
        if (mat_it.value("type", "") == "parallel" && mat_it.contains("branches") && mat_it["branches"].is_array()) {
            for (const auto& br : mat_it["branches"]) {
                if (br.is_object() && !br.value("step_id", "").empty()) {
                    seg_defined_ids.insert(br.value("step_id", ""));
                }
            }
        }
        seg_items.push_back(std::move(mat_it));
    }

    // Honor any active table subscription lead_ms anchored to an item inside this segment
    for (const auto& it : seg_items) {
        std::vector<std::string> bids;
        if (it.value("type", "") == "parallel" && it.contains("branches") && it["branches"].is_array()) {
            for (const auto& br : it["branches"]) {
                if (br.is_object()) bids.push_back(br.value("step_id", ""));
            }
        }
        beforeAnchorStepInWalker(it.value("step_id", ""), bids);
    }

    // Build segment-local lower-bound graph rooted at segment T_ref ("SEG_0")
    struct SegLbEdge {
        std::string from;
        std::string to;
        int64_t min_delay = 0;
    };
    std::set<std::string> verts = {"SEG_0"};
    std::vector<SegLbEdge> edges;
    auto addLb = [&](const std::string& u, const std::string& v, int64_t d) {
        verts.insert(u);
        verts.insert(v);
        edges.push_back({u, v, d});
    };

    const int64_t est_tref_steady = nowSteadyMs() + est_lead_ms;

    // Validate external time windows (anchored to steps completed prior to this segment)
    std::vector<nlohmann::json> filtered_seg_items;
    filtered_seg_items.reserve(seg_items.size());

    auto resolveExternalTwLowerBound = [&](const nlohmann::json& st,
                                           int64_t& out_lb_from_tref,
                                           bool& out_skip_opt,
                                           bool& out_hard_fail) {
        out_lb_from_tref = 0;
        out_skip_opt = false;
        out_hard_fail = false;
        if (!st.contains("time_window") || !st["time_window"].is_object()) return;
        const auto& tw = st["time_window"];
        const std::string ref_id = tw.value("after_step_id", tw.value("after_step", std::string{}));
        if (!ref_id.empty() && seg_defined_ids.count(ref_id) > 0) {
            return;  // Intra-segment anchor handled by STN edge below
        }
        const int64_t lo = std::max<int64_t>(0, tw.value("at_least_ms", tw.value("min_ms", int64_t{0})));
        const int64_t hi = tw.value("at_most_ms", tw.value("max_ms", int64_t{0}));
        int64_t anchor_steady = timeline_.stageStartSteadyMs();
        if (!ref_id.empty() && ref_id != "X0" && ref_id != "STAGE_START") {
            auto end_opt = timeline_.getStepEndSteadyMs(ref_id);
            if (!end_opt.has_value()) {
                if (!checkAndRecordTimelineWindow(run_id, stage_name, st, out_skip_opt)) {
                    out_hard_fail = true;
                }
                return;
            }
            anchor_steady = *end_opt;
        }
        const int64_t now_elapsed = std::max<int64_t>(0, nowSteadyMs() - anchor_steady);
        const int64_t elapsed_at_tref = std::max<int64_t>(0, est_tref_steady - anchor_steady);
        if (hi > 0 && hi >= lo && (now_elapsed > hi || elapsed_at_tref > hi)) {
            if (!checkAndRecordTimelineWindow(run_id, stage_name, st, out_skip_opt)) {
                out_hard_fail = true;
            }
            return;
        }
        out_lb_from_tref = std::max<int64_t>(0, lo - elapsed_at_tref);
    };

    std::unordered_map<std::string, int64_t> ext_lb_by_id;
    for (const auto& it : seg_items) {
        int64_t lb = 0;
        bool skip_opt = false;
        bool hard_fail = false;
        resolveExternalTwLowerBound(it, lb, skip_opt, hard_fail);
        if (hard_fail) return false;
        if (skip_opt) continue;
        ext_lb_by_id[it.value("step_id", "")] = lb;
        filtered_seg_items.push_back(it);
    }

    if (filtered_seg_items.empty()) return true;

    std::unordered_map<std::string, std::vector<std::string>> parallel_branch_map;
    std::string prev_end_v = "SEG_0";

    const auto stn_starts = extractStnPlannedStartMap(spec_copy, stage_name);
    int64_t seg_stn_base = std::numeric_limits<int64_t>::max();
    for (const auto& it : filtered_seg_items) {
        const std::string sid = it.value("step_id", "");
        if (!sid.empty() && stn_starts.count(sid)) {
            seg_stn_base = std::min(seg_stn_base, stn_starts.at(sid));
        }
        if (it.value("type", "") == "parallel" && it.contains("branches") && it["branches"].is_array()) {
            for (const auto& br : it["branches"]) {
                if (!br.is_object()) continue;
                const std::string bid = br.value("step_id", "");
                if (!bid.empty() && stn_starts.count(bid)) {
                    seg_stn_base = std::min(seg_stn_base, stn_starts.at(bid));
                }
            }
        }
    }
    const bool has_seg_stn_base = (seg_stn_base != std::numeric_limits<int64_t>::max());

    auto segItemHasUpperTw = [](const nlohmann::json& obj) -> bool {
        if (!obj.is_object()) return false;
        auto hasHi = [](const nlohmann::json& x) {
            return x.contains("time_window") && x["time_window"].is_object() &&
                   x["time_window"].value("at_most_ms", x["time_window"].value("max_ms", int64_t{0})) > 0;
        };
        if (hasHi(obj)) return true;
        if (obj.value("type", "") == "parallel" && obj.contains("branches") && obj["branches"].is_array()) {
            for (const auto& br : obj["branches"]) {
                if (br.is_object() && hasHi(br)) return true;
            }
        }
        return false;
    };
    const bool has_seg_stage_budget = spec_copy.contains("stage_budgets") &&
                                      spec_copy["stage_budgets"].is_object() &&
                                      spec_copy["stage_budgets"].value(stage_name, int64_t{0}) > 0;

    for (std::size_t sidx = 0; sidx < filtered_seg_items.size(); ++sidx) {
        const auto& it = filtered_seg_items[sidx];
        const std::string sid = it.value("step_id", "");
        if (sid.empty()) continue;
        if (it.value("type", "") == "parallel" && it.contains("branches") && it["branches"].is_array()) {
            const std::string ps = sid + ".start";
            const std::string pe = sid + ".end";
            int64_t sync_cushion_ms = 0;
            if (!has_seg_stage_budget && prev_end_v != "SEG_0" && it.contains("sync_tolerance_ms")) {
                bool any_hi = false;
                for (std::size_t j = sidx; j < filtered_seg_items.size(); ++j) {
                    if (segItemHasUpperTw(filtered_seg_items[j])) {
                        any_hi = true;
                        break;
                    }
                }
                if (!any_hi) sync_cushion_ms = 50;
            }
            addLb(prev_end_v, ps, sync_cushion_ms);
            addLb("SEG_0", ps, ext_lb_by_id[sid]);
            if (has_seg_stn_base && stn_starts.count(sid)) {
                addLb("SEG_0", ps, std::max<int64_t>(0, stn_starts.at(sid) - seg_stn_base));
            }
            if (it.contains("time_window") && it["time_window"].is_object()) {
                const std::string ref = it["time_window"].value("after_step_id", "");
                if (!ref.empty() && seg_defined_ids.count(ref) > 0) {
                    addLb(ref + ".end", ps, std::max<int64_t>(0, it["time_window"].value("at_least_ms", int64_t{0})));
                }
            }
            addLb(ps, pe, 0);
            for (const auto& br : it["branches"]) {
                if (!br.is_object()) continue;
                const std::string bid = br.value("step_id", "");
                if (bid.empty()) continue;
                parallel_branch_map[sid].push_back(bid);
                const std::string bs = bid + ".start";
                const std::string be = bid + ".end";
                addLb(ps, bs, 0);
                if (has_seg_stn_base && stn_starts.count(bid)) {
                    addLb("SEG_0", bs, std::max<int64_t>(0, stn_starts.at(bid) - seg_stn_base));
                }
                if (br.contains("time_window") && br["time_window"].is_object()) {
                    const std::string ref = br["time_window"].value("after_step_id", "");
                    const int64_t lo = std::max<int64_t>(0, br["time_window"].value("at_least_ms", int64_t{0}));
                    if (!ref.empty() && seg_defined_ids.count(ref) > 0) {
                        addLb(ref + ".end", bs, lo);
                    }
                }
                addLb(bs, be, computeControllableDurationMsLocal(br));
                addLb(be, pe, 0);
            }
            prev_end_v = pe;
        } else {
            const std::string ss = sid + ".start";
            const std::string se = sid + ".end";
            addLb(prev_end_v, ss, 0);
            addLb("SEG_0", ss, ext_lb_by_id[sid]);
            if (has_seg_stn_base && stn_starts.count(sid)) {
                addLb("SEG_0", ss, std::max<int64_t>(0, stn_starts.at(sid) - seg_stn_base));
            }
            if (it.contains("time_window") && it["time_window"].is_object()) {
                const std::string ref = it["time_window"].value("after_step_id", "");
                if (!ref.empty() && seg_defined_ids.count(ref) > 0) {
                    addLb(ref + ".end", ss, std::max<int64_t>(0, it["time_window"].value("at_least_ms", int64_t{0})));
                }
            }
            addLb(ss, se, computeControllableDurationMsLocal(it));
            prev_end_v = se;
        }
    }

    std::unordered_map<std::string, int64_t> seg_dist;
    for (const auto& v : verts) seg_dist[v] = 0;
    for (std::size_t iter = 0; iter < verts.size(); ++iter) {
        bool changed = false;
        for (const auto& e : edges) {
            if (seg_dist[e.from] + e.min_delay > seg_dist[e.to]) {
                seg_dist[e.to] = seg_dist[e.from] + e.min_delay;
                changed = true;
            }
        }
        if (!changed) break;
    }

    auto appendDoneDeps = [&](const std::string& ref_id, std::vector<std::string>& deps_out) {
        if (ref_id.empty()) return;
        auto pit = parallel_branch_map.find(ref_id);
        if (pit != parallel_branch_map.end()) {
            for (const auto& bid : pit->second) deps_out.push_back(bid + ".done");
        } else {
            deps_out.push_back(ref_id + ".done");
        }
    };

    const uint64_t rev = dispatcher_.bumpPlanRevision();
    std::vector<nlohmann::json> descriptors;
    std::string prev_seg_item_id;

    auto buildSegDescriptor = [&](const nlohmann::json& st,
                                  const std::string& parent_pid,
                                  const nlohmann::json* parent_par_obj) {
        const std::string sid = st.value("step_id", generateUniqueId("shard"));
        const std::string node_name = resolveStepNodeName(st);
        const int64_t target_ms = seg_dist.count(sid + ".start")
            ? seg_dist[sid + ".start"]
            : ((!parent_pid.empty() && seg_dist.count(parent_pid + ".start")) ? seg_dist[parent_pid + ".start"] : 0);

        std::vector<std::string> deps;
        if (st.contains("wait_deps") && st["wait_deps"].is_array()) {
            for (const auto& d : st["wait_deps"]) {
                if (d.is_string() && !d.get<std::string>().empty()) deps.push_back(d.get<std::string>());
            }
        }
        {
            std::lock_guard<std::mutex> lk(table_sub_mtx_);
            for (const auto& s : active_table_subs_) {
                if (!s.stopped && !s.anchor_step_id.empty() &&
                    (s.anchor_step_id == sid || (!parent_pid.empty() && s.anchor_step_id == parent_pid))) {
                    deps.push_back(s.sub_id + ".ready");
                }
            }
        }

        std::string intra_ref;
        if (st.contains("time_window") && st["time_window"].is_object()) {
            const std::string r = st["time_window"].value("after_step_id", "");
            if (!r.empty() && seg_defined_ids.count(r) > 0) intra_ref = r;
        }
        if (intra_ref.empty() && parent_par_obj != nullptr &&
            parent_par_obj->contains("time_window") && (*parent_par_obj)["time_window"].is_object()) {
            const std::string r = (*parent_par_obj)["time_window"].value("after_step_id", "");
            if (!r.empty() && seg_defined_ids.count(r) > 0) intra_ref = r;
        }
        if (!intra_ref.empty()) {
            appendDoneDeps(intra_ref, deps);
        } else if (!prev_seg_item_id.empty()) {
            appendDoneDeps(prev_seg_item_id, deps);
        }

        std::vector<std::string> uniq_deps;
        std::set<std::string> seen_deps;
        for (const auto& d : deps) {
            if (!d.empty() && seen_deps.insert(d).second) uniq_deps.push_back(d);
        }

        std::vector<std::string> lock_prefixes;
        std::string resolved_se = st.value("side_effect", "");
        auto absorbCmdMeta = [&](const std::string& p) {
            if (p.empty()) return;
            auto meta = dispatcher_.globalTree().getCommandMetadata(p);
            if (!meta.empty()) {
                if (resolved_se.empty() && !meta.value("sideEffect", "").empty()) {
                    resolved_se = meta.value("sideEffect", "");
                }
                if (meta.contains("lockPrefixes") && meta["lockPrefixes"].is_array()) {
                    for (const auto& lp : meta["lockPrefixes"]) {
                        if (lp.is_string() && !lp.get<std::string>().empty() &&
                            std::find(lock_prefixes.begin(), lock_prefixes.end(), lp.get<std::string>()) == lock_prefixes.end()) {
                            lock_prefixes.push_back(lp.get<std::string>());
                        }
                    }
                }
            }
        };
        if (st.contains("operations") && st["operations"].is_array() && !st["operations"].empty()) {
            for (const auto& op : st["operations"]) {
                if (op.is_object() && op.value("action", "exec") != "wait") {
                    absorbCmdMeta(op.value("path", ""));
                }
            }
        } else {
            absorbCmdMeta(st.value("path", ""));
        }
        if (resolved_se.empty()) resolved_se = inferStepSideEffect(st);

        nlohmann::json desc = {
            {"shard_id", sid},
            {"step_id", sid},
            {"run_id", run_id},
            {"stage", stage_name},
            {"node_name", node_name},
            {"plan_revision", rev},
            {"target_ref_ms", target_ms},
            {"t_plan_ms", target_ms},
            {"guard_window_ms", st.value("guard_window_ms", spec_copy.value("guard_window_ms", 80))},
            {"lease_freeze_ms", st.value("lease_freeze_ms", spec_copy.value("lease_freeze_ms", 10000))},
            {"optional", st.value("optional", false)},
            {"pair_id", st.value("pair_id", "")},
            {"test_item", st.value("test_item", "")},
            {"side_effect", resolved_se},
            {"lock_prefixes", std::move(lock_prefixes)},
            {"gate_condition_tree", st.value("gate_condition_tree", nlohmann::json::object())},
            {"wait_deps", std::move(uniq_deps)},
            {"step", st}
        };
        if (!parent_pid.empty()) {
            desc["parent_parallel_id"] = parent_pid;
        }
        descriptors.push_back(std::move(desc));
    };

    for (const auto& it : filtered_seg_items) {
        const std::string sid = it.value("step_id", "");
        if (it.value("type", "") == "parallel" && it.contains("branches") && it["branches"].is_array()) {
            for (const auto& br : it["branches"]) {
                if (br.is_object()) buildSegDescriptor(br, sid, &it);
            }
        } else {
            buildSegDescriptor(it, "", nullptr);
        }
        if (!sid.empty()) prev_seg_item_id = sid;
    }

    const bool ok = dispatchAndAwaitShardBatch(run_id, stage_name, rev, descriptors);
    if (ok) {
        for (const auto& it : filtered_seg_items) {
            if (it.value("type", "") == "parallel" && !it.value("step_id", "").empty()) {
                timeline_.recordStepCompleted(it.value("step_id", ""));
            }
        }
    }
    return ok;
}

bool StageScheduler::executeItemsRecursive(const std::string& run_id,
                                           const std::string& stage_name,
                                           const nlohmann::json& items,
                                           bool is_teardown) {
    bool block_ok = true;
    if (!items.is_array()) return true;

    auto markItemStarted = [&](const nlohmann::json& it) {
        if (!it.is_object()) return;
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        const std::string s = it.value("step_id", it.value("assertion_id", ""));
        if (!s.empty()) started_or_completed_steps_.insert(s);
        if (it.value("type", "step") == "parallel" &&
            it.contains("branches") && it["branches"].is_array()) {
            for (const auto& br : it["branches"]) {
                if (br.is_object()) {
                    const std::string bs = br.value("step_id", "");
                    if (!bs.empty()) started_or_completed_steps_.insert(bs);
                }
            }
        }
    };

    auto logSkippedDynamicItem = [&](const nlohmann::json& raw_it,
                                     const std::string& skip_exec_status,
                                     const std::string& skip_msg,
                                     bool is_stn_pruned) {
        bool dummy_adj = false;
        nlohmann::json mat_it = materializeItemWithRuntimeParams(raw_it, dummy_adj);
        const std::string it_sid = mat_it.value("step_id", "S");
        const std::string it_name = mat_it.value("name", it_sid);
        const std::string it_type = mat_it.value("type", "step");
        const std::string eff_act =
            (it_type == "assertion") ? "skip_assert" : mat_it.value("action", "command");

        nlohmann::json skip_log = {
            {"run_id", run_id},
            {"stage", stage_name},
            {"step_id", it_sid},
            {"name", it_name},
            {"node_name", resolveStepNodeName(mat_it)},
            {"action", eff_act},
            {"path", mat_it.value("path", "")},
            {"ok", true},
            {"message", skip_msg},
            {"start_epoch_ms", nowEpochMs()},
            {"end_epoch_ms", nowEpochMs()},
            {"duration_ms", 0.0},
            {"output", {
                {"skipped", true},
                {"pruned_by_stn", is_stn_pruned},
                {"gate_blocked", !is_stn_pruned},
                {"exec_status", skip_exec_status}
            }}
        };
        store_.insertStepLog(skip_log);
        updateStepState(it_sid, "skipped", skip_msg);
        if (it_type == "assertion") {
            timeline_.recordStepCompleted(it_sid);
        } else {
            recordStepOutcome(stage_name, mat_it, skip_log);
        }
    };

    auto isSegmentPredispatchCandidate = [&](const nlohmann::json& cand_raw) -> bool {
        if (!cand_raw.is_object()) return false;
        if (isItemPrunedByRebind(cand_raw) || isCompanionOptionalSkipped(cand_raw)) return false;

        // Do not predispatch across an active background legacy rebind_rule targeting this item
        {
            std::set<std::string> item_params;
            collectRecursiveItemBoundParams(cand_raw, item_params);
            std::lock_guard<std::mutex> lk(rebind_state_mtx_);
            for (const auto& r : active_rebind_rules_) {
                if (!r.triggered && item_params.count(r.target_param) > 0) {
                    return false;
                }
            }
        }

        bool dummy_adj = false;
        nlohmann::json mat = materializeItemWithRuntimeParams(cand_raw, dummy_adj);
        const std::string t = mat.value("type", "step");
        if (t == "parallel") {
            if (!mat.contains("branches") || !mat["branches"].is_array() || mat["branches"].empty()) {
                return false;
            }
            for (const auto& br : mat["branches"]) {
                if (!isPureNodeActionStep(br) || resolveStepNodeName(br).empty()) {
                    return false;
                }
            }
            return true;
        }
        return isPureNodeActionStep(mat) && !resolveStepNodeName(mat).empty();
    };

    auto hasRelativeUpperBoundWindow = [](const nlohmann::json& it) -> bool {
        if (!it.is_object() || !it.contains("time_window") || !it["time_window"].is_object()) {
            return false;
        }
        const auto& tw = it["time_window"];
        const std::string ref_id = tw.value("after_step_id", tw.value("after_step", std::string{}));
        const int64_t hi = tw.value("at_most_ms", tw.value("max_ms", int64_t{0}));
        return !ref_id.empty() && ref_id != "X0" && ref_id != "STAGE_START" && hi > 0;
    };

    auto fitsPredispatchLeadBeforeUpperBound = [&](const nlohmann::json& raw_it) -> bool {
        if (!hasRelativeUpperBoundWindow(raw_it)) return true;
        bool dummy_adj = false;
        nlohmann::json mat = materializeItemWithRuntimeParams(raw_it, dummy_adj);
        const auto& tw = mat["time_window"];
        const std::string ref_id = tw.value("after_step_id", tw.value("after_step", std::string{}));
        const int64_t hi = tw.value("at_most_ms", tw.value("max_ms", int64_t{0}));
        auto end_opt = timeline_.getStepEndSteadyMs(ref_id);
        if (!end_opt.has_value()) return true;  // Missing anchor handled by timeline violation path
        const int64_t now_elapsed = std::max<int64_t>(0, nowSteadyMs() - *end_opt);
        if (now_elapsed > hi) return true;  // Already exceeded -> let resolveExternalTwLowerBound record violation
        nlohmann::json spec_copy;
        {
            std::lock_guard<std::mutex> lk(run_ctx_mtx_);
            spec_copy = active_spec_;
        }
        int64_t est_lead = spec_copy.value("predispatch_lead_ms", int64_t{250});
        est_lead = std::max<int64_t>(est_lead, static_cast<int64_t>(dispatcher_.simulatedJitterMaxMs()) + 120);
        est_lead = std::max<int64_t>(est_lead, int64_t{50});
        return (now_elapsed + est_lead + 25) <= hi;
    };

    for (std::size_t idx = 0; idx < items.size(); ++idx) {
        const auto& raw_item = items[idx];
        if (!raw_item.is_object()) continue;
        if (!is_teardown && cancel_flag_.load()) {
            block_ok = false;
            setFailureMessageIfEmpty("用户主动取消测试执行");
            break;
        }
        if (!is_teardown && timeline_conflict_.load()) {
            block_ok = false;
            break;
        }

        // Segment-level monotonic-clock predispatch for contiguous controllable tasks & parallel blocks
        if (canUsePredispatchNow(is_teardown)) {
            syncRebindBeforeItem(run_id, stage_name, raw_item);
            if (isSegmentPredispatchCandidate(raw_item) && fitsPredispatchLeadBeforeUpperBound(raw_item)) {
                std::vector<nlohmann::json> seg_batch;
                std::size_t end_idx = idx;
                const bool head_has_rel_upper = hasRelativeUpperBoundWindow(raw_item);
                while (end_idx < items.size()) {
                    const auto& next_raw = items[end_idx];
                    if (end_idx > idx && (head_has_rel_upper || hasRelativeUpperBoundWindow(next_raw))) {
                        break;
                    }
                    syncRebindBeforeItem(run_id, stage_name, next_raw);
                    if (!isSegmentPredispatchCandidate(next_raw)) break;
                    markItemStarted(next_raw);
                    seg_batch.push_back(next_raw);
                    ++end_idx;
                }
                const bool seg_ok = executeControllableSegmentPredispatch(run_id, stage_name, seg_batch);
                idx = end_idx - 1;
                if (!seg_ok) {
                    block_ok = false;
                    if (stage_name == "环境准备" || !is_teardown) break;
                }
                continue;
            }
        }

        const std::string sid = raw_item.value("step_id", "S");
        const std::string raw_sname = raw_item.value("name", sid);
        const std::string itype = raw_item.value("type", "step");

        if (!is_teardown) {
            if (!step_ctrl_.gateBeforeStep(run_id, stage_name, sid, raw_sname)) {
                block_ok = false;
                setFailureMessageIfEmpty("断点等待期间任务被取消");
                break;
            }

            // Pre-Item Sync Check before time_window wait / pruning check
            syncRebindBeforeItem(run_id, stage_name, raw_item);

            if (isItemPrunedByRebind(raw_item)) {
                markItemStarted(raw_item);
                logSkippedDynamicItem(
                    raw_item,
                    "CANCELLED_WINDOW_INSUFFICIENT",
                    "在线STN重规划检出剩余时间窗口不足，可选测试子项已成对裁剪跳过",
                    true);
                continue;
            }
            if (isCompanionOptionalSkipped(raw_item)) {
                markItemStarted(raw_item);
                logSkippedDynamicItem(
                    raw_item,
                    "CANCELLED_PRECOND_UNMET",
                    "同测试子项前置门控条件未满足已跳过，关联可选步骤/断言同步跳过",
                    false);
                continue;
            }

            bool preview_adj = false;
            nlohmann::json preview_item = materializeItemWithRuntimeParams(raw_item, preview_adj);
            bool skip_opt = false;
            if (!checkAndRecordTimelineWindow(run_id, stage_name, preview_item, skip_opt)) {
                block_ok = false;
                break;
            }
            if (skip_opt) {
                markItemStarted(raw_item);
                continue;
            }

            // Re-sync in case a rebind rule became ready while awaiting time_window
            if (raw_item.contains("time_window") && raw_item["time_window"].is_object()) {
                syncRebindBeforeItem(run_id, stage_name, raw_item);
                if (isItemPrunedByRebind(raw_item)) {
                    markItemStarted(raw_item);
                    logSkippedDynamicItem(
                        raw_item,
                        "CANCELLED_WINDOW_INSUFFICIENT",
                        "在线STN重规划检出剩余时间窗口不足，可选测试子项已成对裁剪跳过",
                        true);
                    continue;
                }
                if (isCompanionOptionalSkipped(raw_item)) {
                    markItemStarted(raw_item);
                    logSkippedDynamicItem(
                        raw_item,
                        "CANCELLED_PRECOND_UNMET",
                        "同测试子项前置门控条件未满足已跳过，关联可选步骤/断言同步跳过",
                        false);
                    continue;
                }
            }
        }

        markItemStarted(raw_item);

        bool was_adjusted_by_rebind = false;
        nlohmann::json item = materializeItemWithRuntimeParams(raw_item, was_adjusted_by_rebind);
        const std::string sname = item.value("name", sid);

        if (itype == "if_branch") {
            if (!is_teardown && was_adjusted_by_rebind) {
                std::lock_guard<std::mutex> lk(rebind_state_mtx_);
                adjusted_executed_step_ids_.insert(sid);
            }
            beforeAnchorStepInWalker(sid);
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
            nlohmann::json branch_log = {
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
            };
            if (!is_teardown && was_adjusted_by_rebind) {
                branch_log["output"] = {
                    {"adjusted_by_rebind", true},
                    {"exec_status", "EXECUTED_AFTER_ADJUST"}
                };
            }
            store_.insertStepLog(branch_log);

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

            bool par_has_active_rebind = was_adjusted_by_rebind;
            if (!par_has_active_rebind && !is_teardown) {
                std::set<std::string> par_params;
                collectRecursiveItemBoundParams(raw_item, par_params);
                std::lock_guard<std::mutex> lk(rebind_state_mtx_);
                for (const auto& r : active_rebind_rules_) {
                    if (!r.triggered && par_params.count(r.target_param) > 0) {
                        par_has_active_rebind = true;
                        break;
                    }
                }
            }

            // Case A: Predispatch monotonic clock triggering for parallel node-action blocks
            bool eligible_for_predispatch =
                canUsePredispatchNow(is_teardown) && !branches.empty() && !par_has_active_rebind;
            if (eligible_for_predispatch) {
                for (const auto& br : branches) {
                    if (!isPureNodeActionStep(br) || resolveStepNodeName(br).empty()) {
                        eligible_for_predispatch = false;
                        break;
                    }
                }
            }

            if (eligible_for_predispatch) {
                bool par_ok = executeParallelBlockPredispatch(run_id, stage_name, item);
                if (!par_ok) {
                    block_ok = false;
                    if (stage_name == "环境准备" || (!is_teardown && timeline_conflict_.load())) break;
                }
                continue;
            }

            std::vector<std::string> branch_ids;
            for (const auto& br : branches) {
                std::string bid = br.value("step_id", sid);
                branch_ids.push_back(bid);
                updateStepState(bid, "running");
            }
            beforeAnchorStepInWalker(sid, branch_ids);

            std::atomic<bool> par_ok{true};
            std::vector<std::future<void>> workers;
            for (const auto& br : branches) {
                workers.push_back(std::async(std::launch::async, [&, br]() {
                    const std::string bid = br.value("step_id", sid);
                    const bool br_adjusted = br.value("_adjusted_by_rebind", false);
                    if (!is_teardown) {
                        if (isItemPrunedByRebind(br)) {
                            logSkippedDynamicItem(
                                br,
                                "CANCELLED_WINDOW_INSUFFICIENT",
                                "在线STN重规划检出剩余时间窗口不足，可选测试子项已成对裁剪跳过",
                                true);
                            return;
                        }
                        if (isCompanionOptionalSkipped(br)) {
                            logSkippedDynamicItem(
                                br,
                                "CANCELLED_PRECOND_UNMET",
                                "同测试子项前置门控条件未满足已跳过，关联可选步骤/断言同步跳过",
                                false);
                            return;
                        }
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
                        if (!is_teardown && br_adjusted) {
                            std::lock_guard<std::mutex> lk(rebind_state_mtx_);
                            adjusted_executed_step_ids_.insert(bid);
                        }
                        const auto br_anc = resolveAssertionAnchor(br);
                        auto ares = assertion_eval_.evaluate(
                            run_id, stage_name, br, cancel_flag_,
                            br_anc.has_explicit_after ? &br_anc : nullptr);
                        store_.insertAssertionResult(ares);
                        ws_server_.broadcastEvent("assertion_result", ares);
                        if (!is_teardown && br_adjusted && stage_name == "测试执行") {
                            const std::string t_item = br.value("test_item", "");
                            const std::string preset_key = !t_item.empty() ? t_item : bid;
                            recordPresetItemOutcome({
                                {"run_id", run_id},
                                {"item_id", preset_key},
                                {"item_name", !t_item.empty() ? t_item : br.value("name", bid)},
                                {"optional_flag", br.value("optional", false)},
                                {"exec_status", "EXECUTED_AFTER_ADJUST"}
                            }, false);
                        }
                        bool ok = ares.value("passed", false);
                        updateStepState(bid, ok ? "passed" : "failed", ares.value("detail", ""));
                        recordAssertionOutcome(stage_name, br, ares);
                        if (!ok) par_ok.store(false);
                    } else {
                        if (!is_teardown && br.contains("gate_condition_tree") &&
                            br["gate_condition_tree"].is_object() && !br["gate_condition_tree"].empty()) {
                            std::string gate_detail;
                            bool gate_ok = assertion_eval_.evaluateConditionNow(
                                {{"condition_tree", br["gate_condition_tree"]}}, gate_detail, true);
                            if (!gate_ok) {
                                nlohmann::json skip_log = {
                                    {"run_id", run_id},
                                    {"stage", stage_name},
                                    {"step_id", bid},
                                    {"name", br.value("name", bid)},
                                    {"node_name", resolveStepNodeName(br)},
                                    {"action", br.value("action", "command")},
                                    {"path", br.value("path", "")},
                                    {"ok", true},
                                    {"message", "触发前实时门控拦截: " + gate_detail},
                                    {"start_epoch_ms", nowEpochMs()},
                                    {"end_epoch_ms", nowEpochMs()},
                                    {"duration_ms", 0.0},
                                    {"output", {
                                        {"skipped", true},
                                        {"gate_blocked", true},
                                        {"exec_status", "CANCELLED_PRECOND_UNMET"}
                                    }}
                                };
                                store_.insertStepLog(skip_log);
                                recordGateSkippedOptionalItem(br);
                                std::string item_name = br.value("test_item", "");
                                if (item_name.empty()) item_name = bid;
                                nlohmann::json precond_outcome = {
                                    {"run_id", run_id},
                                    {"item_id", bid},
                                    {"item_name", item_name},
                                    {"optional_flag", br.value("optional", false)},
                                    {"exec_status", "CANCELLED_PRECOND_UNMET"},
                                    {"stimulus_valid", false},
                                    {"functional_pass", false},
                                    {"timing_outcome", "ITEM_NOT_EXECUTED"},
                                    {"detail", skip_log.value("message", "")}
                                };
                                recordPresetItemOutcome(precond_outcome, true);
                                store_.insertTestItemOutcome(precond_outcome);
                                updateStepState(bid, "skipped", skip_log.value("message", ""));
                                recordStepOutcome(stage_name, br, skip_log);
                                return;
                            }
                        }

                        if (!is_teardown && br_adjusted) {
                            std::lock_guard<std::mutex> lk(rebind_state_mtx_);
                            adjusted_executed_step_ids_.insert(bid);
                        }
                        auto sres = dispatcher_.dispatchNodeStep(
                            run_id, stage_name, resolveStepNodeName(br), br);
                        preserveGatekeeperFlagsInOutput(sres);
                        bool ok = sres.value("ok", false);
                        if (!is_teardown && br_adjusted && ok &&
                            !sres["output"].value("skipped", false)) {
                            sres["output"]["adjusted_by_rebind"] = true;
                            sres["output"]["exec_status"] = "EXECUTED_AFTER_ADJUST";
                            const std::string t_item = br.value("test_item", "");
                            if (isBusinessStage(stage_name) && !t_item.empty()) {
                                recordPresetItemOutcome({
                                    {"run_id", run_id},
                                    {"item_id", t_item},
                                    {"item_name", t_item},
                                    {"optional_flag", br.value("optional", false)},
                                    {"exec_status", "EXECUTED_AFTER_ADJUST"}
                                }, false);
                            }
                        }
                        store_.insertStepLog(sres);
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

        beforeAnchorStepInWalker(sid);

        if (itype == "retrieve_assign") {
            bool rok = executeRetrieveAssignItem(run_id, stage_name, raw_item, is_teardown);
            if (!rok) {
                block_ok = false;
                if (stage_name == "环境准备") break;
            }
            continue;
        }

        // Center wait / wait_until synchronization barrier (non-scoring)
        if (itype == "wait" ||
            (resolveStepNodeName(item).empty() &&
             (item.value("action", "") == "wait" || item.value("action", "") == "wait_until"))) {
            updateStepState(sid, "running", "中心控制端同步等待中");
            const int64_t wt0 = nowEpochMs();
            const int64_t ws0 = nowSteadyUs();
            bool wok = true;
            std::string wmsg;
            if (item.value("action", "wait") == "wait_until") {
                const int64_t tmo = std::max<int64_t>(100, item.value("timeout_ms", int64_t{30000}));
                const int64_t poll_ms = std::max<int64_t>(80, item.value("poll_ms", int64_t{200}));
                const int64_t dl = nowSteadyMs() + tmo;
                wok = false;
                while (!cancel_flag_.load()) {
                    if (assertion_eval_.evaluateConditionNow(item, wmsg, true)) {
                        wok = true;
                        wmsg = "同步等待条件满足: " + wmsg;
                        break;
                    }
                    const int64_t cur = nowSteadyMs();
                    if (cur >= dl) break;
                    const int64_t sl = std::min<int64_t>(poll_ms, dl - cur);
                    int64_t waited = 0;
                    while (waited < sl && !cancel_flag_.load()) {
                        const int64_t chunk = std::min<int64_t>(25, sl - waited);
                        std::this_thread::sleep_for(std::chrono::milliseconds(chunk));
                        waited += chunk;
                    }
                }
                if (!wok) {
                    wmsg = cancel_flag_.load() ? "同步等待被取消" : ("同步等待条件超时 (" + std::to_string(tmo) + "ms): " + wmsg);
                }
            } else {
                const int64_t dur = std::max<int64_t>(0, item.value("duration_ms", int64_t{0}));
                int64_t waited = 0;
                while (waited < dur && !(cancel_flag_.load() && !is_teardown)) {
                    const int64_t chunk = std::min<int64_t>(25, dur - waited);
                    std::this_thread::sleep_for(std::chrono::milliseconds(chunk));
                    waited += chunk;
                }
                wok = is_teardown || !cancel_flag_.load();
                wmsg = wok ? ("固定等待完成 (" + std::to_string(dur) + "ms)") : "固定等待被取消";
            }

            nlohmann::json wres = {
                {"run_id", run_id},
                {"stage", stage_name},
                {"step_id", sid},
                {"name", sname},
                {"node_name", "中心控制端"},
                {"action", item.value("action", "wait")},
                {"path", item.value("path", "")},
                {"ok", wok},
                {"message", wmsg},
                {"start_epoch_ms", wt0},
                {"end_epoch_ms", nowEpochMs()},
                {"duration_ms", static_cast<double>(nowSteadyUs() - ws0) / 1000.0}
            };
            store_.insertStepLog(wres);
            updateStepState(sid, wok ? "passed" : "failed", wmsg);
            recordStepOutcome(stage_name, item, wres);
            if (!wok) {
                block_ok = false;
                if (!is_teardown) break;
            }
            continue;
        }

        if (itype == "assertion") {
            if (!is_teardown && was_adjusted_by_rebind) {
                std::lock_guard<std::mutex> lk(rebind_state_mtx_);
                adjusted_executed_step_ids_.insert(sid);
            }
            updateStepState(sid, "running");
            nlohmann::json eval_item = item;
            if (!eval_item.contains("expected_sample_period_ms")) {
                std::set<std::string> apaths;
                AssertionEvaluator::collectReferencedPaths(eval_item, apaths);
                int64_t max_sub_iv = 0;
                nlohmann::json srules_snap;
                {
                    std::lock_guard<std::mutex> rlk(rebind_state_mtx_);
                    srules_snap = stage_sampling_rules_;
                }
                if (srules_snap.is_array()) {
                    for (const auto& sr : srules_snap) {
                        if (!sr.is_object()) continue;
                        const std::string srstg = sr.value("stage", "");
                        if (srstg != stage_name && srstg != "*") continue;
                        const int64_t iv = sr.value("interval_ms", int64_t{0});
                        for (const auto& p : sr.value("paths", nlohmann::json::array())) {
                            if (p.is_string() && apaths.count(ResourceTree::canonicalizeGlobalPath(p.get<std::string>())) > 0) {
                                max_sub_iv = std::max(max_sub_iv, iv);
                            }
                        }
                    }
                }
                if (max_sub_iv > 0) eval_item["expected_sample_period_ms"] = max_sub_iv;
            }
            const auto item_anc = resolveAssertionAnchor(eval_item);
            auto ares = assertion_eval_.evaluate(
                run_id, stage_name, eval_item, cancel_flag_,
                item_anc.has_explicit_after ? &item_anc : nullptr);
            store_.insertAssertionResult(ares);
            ws_server_.broadcastEvent("assertion_result", ares);
            if (!is_teardown && was_adjusted_by_rebind && isBusinessStage(stage_name)) {
                const std::string t_item = item.value("test_item", "");
                const std::string preset_key = !t_item.empty() ? t_item : sid;
                recordPresetItemOutcome({
                    {"run_id", run_id},
                    {"item_id", preset_key},
                    {"item_name", !t_item.empty() ? t_item : sname},
                    {"optional_flag", item.value("optional", false)},
                    {"exec_status", "EXECUTED_AFTER_ADJUST"}
                }, false);
            }
            bool ok = ares.value("passed", false);
            updateStepState(sid, ok ? "passed" : "failed", ares.value("detail", ""));
            recordAssertionOutcome(stage_name, item, ares);
            if (!ok) {
                block_ok = false;
                if (stage_name == "环境准备") break;
            }
            continue;
        }

        // Standard single-node step (central_rpc or sequential walker)
        if (!is_teardown && item.contains("gate_condition_tree") &&
            item["gate_condition_tree"].is_object() && !item["gate_condition_tree"].empty()) {
            std::string gate_detail;
            bool gate_ok = assertion_eval_.evaluateConditionNow(
                {{"condition_tree", item["gate_condition_tree"]}}, gate_detail, true);
            if (!gate_ok) {
                nlohmann::json skip_log = {
                    {"run_id", run_id},
                    {"stage", stage_name},
                    {"step_id", sid},
                    {"name", sname},
                    {"node_name", resolveStepNodeName(item)},
                    {"action", item.value("action", "command")},
                    {"path", item.value("path", "")},
                    {"ok", true},
                    {"message", "触发前实时门控拦截: " + gate_detail},
                    {"start_epoch_ms", nowEpochMs()},
                    {"end_epoch_ms", nowEpochMs()},
                    {"duration_ms", 0.0},
                    {"output", {
                        {"skipped", true},
                        {"gate_blocked", true},
                        {"exec_status", "CANCELLED_PRECOND_UNMET"}
                    }}
                };
                store_.insertStepLog(skip_log);
                recordGateSkippedOptionalItem(item);
                std::string item_name = item.value("test_item", "");
                if (item_name.empty()) {
                    item_name = sid;
                }
                nlohmann::json precond_outcome = {
                    {"run_id", run_id},
                    {"item_id", sid},
                    {"item_name", item_name},
                    {"optional_flag", item.value("optional", false)},
                    {"exec_status", "CANCELLED_PRECOND_UNMET"},
                    {"stimulus_valid", false},
                    {"functional_pass", false},
                    {"timing_outcome", "ITEM_NOT_EXECUTED"},
                    {"detail", skip_log.value("message", "")}
                };
                recordPresetItemOutcome(precond_outcome, true);
                store_.insertTestItemOutcome(precond_outcome);
                updateStepState(sid, "skipped", skip_log.value("message", ""));
                recordStepOutcome(stage_name, item, skip_log);
                continue;
            }
        }

        if (!is_teardown && was_adjusted_by_rebind) {
            std::lock_guard<std::mutex> lk(rebind_state_mtx_);
            adjusted_executed_step_ids_.insert(sid);
        }

        updateStepState(sid, "running");
        auto sres = dispatcher_.dispatchNodeStep(run_id, stage_name, resolveStepNodeName(item), item);
        preserveGatekeeperFlagsInOutput(sres);
        const bool local_guard_skipped =
            sres.value("gate_blocked", false) ||
            (sres.contains("output") && sres["output"].is_object() && sres["output"].value("gate_blocked", false));
        if (local_guard_skipped) {
            const bool is_opt_item = item.value("optional", false);
            if (!is_opt_item) {
                sres["ok"] = false;
                sres["precondition_failed"] = true;
                sres["output"]["precondition_failed"] = true;
            }
            store_.insertStepLog(sres);
            if (is_opt_item) {
                recordGateSkippedOptionalItem(item);
            }
            std::string item_name = item.value("test_item", "");
            if (item_name.empty()) item_name = sid;
            nlohmann::json precond_outcome = {
                {"run_id", run_id},
                {"item_id", sid},
                {"item_name", item_name},
                {"optional_flag", is_opt_item},
                {"exec_status", "CANCELLED_PRECOND_UNMET"},
                {"stimulus_valid", false},
                {"functional_pass", false},
                {"timing_outcome", "ITEM_NOT_EXECUTED"},
                {"detail", sres.value("message", "节点本地 guard 门控未满足")}
            };
            recordPresetItemOutcome(precond_outcome, true);
            store_.insertTestItemOutcome(precond_outcome);
            updateStepState(sid, is_opt_item ? "skipped" : "failed", sres.value("message", ""));
            recordStepOutcome(stage_name, item, sres);
            if (!is_opt_item) {
                block_ok = false;
                if (stage_name == "环境准备") break;
            }
            continue;
        }
        bool ok = sres.value("ok", false);
        if (!is_teardown && was_adjusted_by_rebind && ok &&
            !sres["output"].value("skipped", false)) {
            sres["output"]["adjusted_by_rebind"] = true;
            sres["output"]["exec_status"] = "EXECUTED_AFTER_ADJUST";
            const std::string t_item = item.value("test_item", "");
            if (isBusinessStage(stage_name) && !t_item.empty()) {
                recordPresetItemOutcome({
                    {"run_id", run_id},
                    {"item_id", t_item},
                    {"item_name", t_item},
                    {"optional_flag", item.value("optional", false)},
                    {"exec_status", "EXECUTED_AFTER_ADJUST"}
                }, false);
            }
        }
        store_.insertStepLog(sres);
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
                                   const nlohmann::json& event_watchers,
                                   const nlohmann::json& stage_table_subs,
                                   const nlohmann::json& stage_rebind_rules) {
    stopStageRebindMonitor();

    const bool is_teardown = (stage_name == "环境清理");

    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["current_stage"] = stage_name;
        active_state_["stage_statuses"][stage_name] = "running";
    }
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        active_stage_for_watcher_ = stage_name;
    }
    stage_start_epoch_ms_.store(nowEpochMs());
    timeline_.beginStage(stage_name);

    nlohmann::json cur_params;
    std::set<std::string> already_adjusted_params;
    {
        std::lock_guard<std::mutex> lk(rebind_state_mtx_);
        started_or_completed_steps_.clear();
        stage_items_spec_ = items.is_array() ? items : nlohmann::json::array();
        stage_table_subs_specs_ = stage_table_subs.is_array() ? stage_table_subs : nlohmann::json::array();
        stage_sampling_rules_ = sampling_rules.is_array() ? sampling_rules : nlohmann::json::array();
        active_rebind_rules_.clear();
        if (!is_teardown && stage_rebind_rules.is_array()) {
            for (const auto& rb : stage_rebind_rules) {
                if (!rb.is_object()) continue;
                ActiveRebindRuleState st;
                st.rule_id = rb.value("rule_id", generateUniqueId("rebind"));
                st.stage = rb.value("stage", stage_name);
                if (rb.contains("trigger_condition_tree") && rb["trigger_condition_tree"].is_object()) {
                    st.trigger_condition_tree = rb["trigger_condition_tree"];
                }
                st.trigger_condition_text = rb.value("trigger_condition_text", "");
                st.target_param = rb.value("target_param", "");
                st.source_query = rb.value("source_query", "");
                if (rb.contains("readiness_checks") && rb["readiness_checks"].is_array()) {
                    st.readiness_checks = rb["readiness_checks"];
                }
                st.triggered = false;
                if (!st.target_param.empty() && !st.source_query.empty()) {
                    active_rebind_rules_.push_back(std::move(st));
                }
            }
        }
        cur_params = runtime_params_;
        already_adjusted_params = adjusted_rebind_params_;
    }

    ws_server_.broadcastEvent("run_progress", activeRunSnapshot());
    LOG_INFO("StageScheduler", ">>> 进入阶段 [" + stage_name + "] (run=" + run_id + ")");

    // Apply stage-level periodic sampling rules (materializing any already-rebound parameters)
    struct NodeSampleSpec {
        int interval_ms = 500;
        int batch_size = 0;
        std::vector<std::string> paths;
    };
    std::unordered_map<std::string, NodeSampleSpec> per_node_samples;
    for (const auto& sr : sampling_rules) {
        if (!sr.is_object()) continue;
        const std::string sr_stg = sr.value("stage", "");
        if (sr_stg != stage_name && !(isBusinessStage(stage_name) && sr_stg == "*")) continue;
        int iv = sr.value("interval_ms", 500);
        int bs = (sr.contains("batch_size") && sr["batch_size"].is_number_integer())
            ? sr["batch_size"].get<int>()
            : 0;

        bool sr_needs_expand = false;
        if (!already_adjusted_params.empty()) {
            std::set<std::string> sr_bound;
            collectDirectItemBoundParams(sr, sr_bound);
            for (const auto& p : sr_bound) {
                if (already_adjusted_params.count(p) > 0) {
                    sr_needs_expand = true;
                    break;
                }
            }
        }

        const nlohmann::json eff_paths =
            (sr_needs_expand && sr.contains("_raw_paths") && sr["_raw_paths"].is_array() &&
             !sr["_raw_paths"].empty())
                ? expandJsonStringsLocal(sr["_raw_paths"], cur_params)
                : sr.value("paths", nlohmann::json::array());
        const nlohmann::json eff_nodes =
            (sr_needs_expand && sr.contains("_raw_nodes") && sr["_raw_nodes"].is_array() &&
             !sr["_raw_nodes"].empty())
                ? expandJsonStringsLocal(sr["_raw_nodes"], cur_params)
                : sr.value("nodes", nlohmann::json::array());

        std::vector<std::string> all_paths;
        for (const auto& p : eff_paths) {
            if (p.is_string()) all_paths.push_back(p.get<std::string>());
        }
        for (const auto& n : eff_nodes) {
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

    const nlohmann::json eff_stage_table_subs =
        materializeTableSubscriptionsWithRuntimeParams(stage_table_subs);
    const bool use_full_stage_predispatch =
        canPredispatchEntireStage(stage_name, items, eff_stage_table_subs, event_watchers, is_teardown);

    if (!startStageTableSubscriptions(run_id, stage_name, eff_stage_table_subs, use_full_stage_predispatch)) {
        {
            std::lock_guard<std::mutex> lk(state_mtx_);
            active_state_["stage_statuses"][stage_name] = "failed";
        }
        ws_server_.broadcastEvent("run_progress", activeRunSnapshot());
        return false;
    }

    if (!is_teardown) {
        event_watcher_.startStageWatchers(run_id, stage_name, event_watchers, cancel_flag_);
        startStageRebindMonitor(run_id, stage_name);
    }

    bool stage_ok = true;
    if (use_full_stage_predispatch) {
        stage_ok = executeFullStagePredispatch(run_id, stage_name, items, eff_stage_table_subs);
    } else {
        stage_ok = executeItemsRecursive(run_id, stage_name, items, is_teardown);
    }

    stopStageRebindMonitor();

    // Gracefully wait for already-triggered in-flight watcher actions and unregister stage watchers
    event_watcher_.stopStageWatchers();

    // Wait out remaining phase-scoped table coverage window (leaving cross-phase "*" subscriptions active)
    awaitAndStopStageTableSubscriptions(stage_ok && !is_teardown, false);

    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        if (stage_name == "环境准备" && (run_ctx_.setup_failures > 0 || run_ctx_.timeline_conflict)) {
            stage_ok = false;
        } else if (isBusinessStage(stage_name) && !stage_ok) {
            stage_ok = false;
        } else if (isBusinessStage(stage_name) && run_ctx_.timeline_conflict) {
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
    const std::string dispatch_mode =
        (spec.value("dispatch_mode", "predispatch") == "central_rpc") ? "central_rpc" : "predispatch";
    const int64_t start_epoch = nowEpochMs();
    const int64_t start_steady = nowSteadyUs();

    dispatcher_.globalTree().resetRunClockStats();

    if (!spec.contains("stn_plan") || !spec["stn_plan"].is_object() || spec["stn_plan"].empty()) {
        auto stn_res = StnPlanner::solveSpec(spec, &dispatcher_.globalTree());
        spec["stn_plan"] = stn_res.plan_json;
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        active_spec_ = spec;
    }

    const std::string profile_id = spec.value("profile_id", dispatcher_.globalTree().activeProfileId());
    store_.createRun(run_id, case_name, dsl_source, start_epoch, dispatch_mode, profile_id);
    sample_agg_.bindActiveRun(run_id, start_epoch);

    const auto stages = spec.value("stages", nlohmann::json::object());
    const auto sampling_rules = spec.value("sampling_rules", nlohmann::json::array());
    const auto event_watchers = spec.value("event_watchers", nlohmann::json::array());
    const auto phase_order = resolveRunPhaseOrder(spec);

    bool has_setup = false;
    bool has_cleanup = false;
    std::vector<std::string> business_phases;
    for (const auto& ph : phase_order) {
        if (ph == "环境准备") has_setup = true;
        else if (ph == "环境清理") has_cleanup = true;
        else business_phases.push_back(ph);
    }

    bool setup_ok = true;
    if (has_setup) {
        setup_ok = runStageItems(
            run_id, "环境准备",
            stages.value("环境准备", nlohmann::json::array()),
            sampling_rules,
            event_watchers,
            extractStageTableSubscriptions(spec, "环境准备"),
            extractStageRebindRules(spec, "环境准备"));
    }

    bool exec_ok = true;
    if (!setup_ok) {
        {
            std::lock_guard<std::mutex> lk(state_mtx_);
            for (const auto& bph : business_phases) {
                active_state_["stage_statuses"][bph] = "skipped";
            }
        }
        std::string fmsg;
        {
            std::lock_guard<std::mutex> lk(run_ctx_mtx_);
            fmsg = run_ctx_.failure_msg;
        }
        LOG_WARN("StageScheduler", "环境准备未通过，跳过全部业务阶段并直接进入环境清理: " + fmsg);
    } else if (!cancel_flag_.load() && !timeline_conflict_.load()) {
        // Start top-level cross-phase ("*") DataTable subscriptions before the first business phase
        const nlohmann::json cross_subs =
            materializeTableSubscriptionsWithRuntimeParams(extractStageTableSubscriptions(spec, "*"));
        if (!cross_subs.empty()) {
            const std::string anchor_phase = business_phases.empty() ? "测试执行" : business_phases.front();
            if (!startStageTableSubscriptions(run_id, anchor_phase, cross_subs, false, true)) {
                exec_ok = false;
            }
        }

        if (exec_ok) {
            for (std::size_t pi = 0; pi < business_phases.size(); ++pi) {
                const std::string& bph = business_phases[pi];
                if (cancel_flag_.load() || timeline_conflict_.load()) {
                    exec_ok = false;
                }
                if (!exec_ok) {
                    std::lock_guard<std::mutex> lk(state_mtx_);
                    active_state_["stage_statuses"][bph] = "skipped";
                    continue;
                }
                const bool ph_ok = runStageItems(
                    run_id, bph,
                    stages.value(bph, nlohmann::json::array()),
                    sampling_rules,
                    event_watchers,
                    extractStageTableSubscriptions(spec, bph),
                    extractStageRebindRules(spec, bph));
                if (!ph_ok) {
                    exec_ok = false;
                }
            }
        }

        // Wait out remaining coverage on cross-phase ("*") subscriptions and close them before cleanup
        awaitAndStopStageTableSubscriptions(exec_ok && !cancel_flag_.load() && !timeline_conflict_.load(), true);
    }

    // Synchronously stop & flush active stage sampling before teardown
    dispatcher_.stopAllNodesSampling();

    // Teardown / cleanup phase (ALWAYS runs even on setup error, timeline conflict, test failure, or cancellation!)
    bool td_ok = true;
    if (has_cleanup || stages.contains("环境清理")) {
        td_ok = runStageItems(
            run_id, "环境清理",
            stages.value("环境清理", nlohmann::json::array()),
            sampling_rules,
            nlohmann::json::array(),
            extractStageTableSubscriptions(spec, "环境清理"),
            nlohmann::json::array());
        awaitAndStopStageTableSubscriptions(false, true);
    }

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
    } else if (!exec_ok || ctx_snap.exec_hard_step_failed || ctx_snap.exec_wait_or_env_failed ||
               ctx_snap.exec_gatekeeper_rejected || ctx_snap.exec_failed_assertions > 0) {
        verdict = "FAIL";
        if (!ctx_snap.exec_hard_step_failed &&
            ctx_snap.exec_failed_assertions == 0 &&
            ctx_snap.exec_wait_or_env_failed) {
            verdict = "ENV_ERROR";
            verdict_category = "TEST_SYSTEM_EXCEPTION";
            verdict_code = "ENV_SETUP_FAILED";
        } else if (!ctx_snap.exec_hard_step_failed &&
            ctx_snap.exec_failed_assertions == 0 &&
            ctx_snap.exec_gatekeeper_rejected) {
            verdict_category = "TEST_SYSTEM_EXCEPTION";
            verdict_code = "STIMULUS_NOT_EFFECTIVE";
        } else if (!ctx_snap.exec_hard_step_failed &&
                   ctx_snap.exec_failed_assertions > 0 &&
                   ctx_snap.exec_stimulus_not_effective_assertions == ctx_snap.exec_failed_assertions) {
            verdict = "ENV_ERROR";
            verdict_category = "TEST_SYSTEM_EXCEPTION";
            verdict_code = "STIMULUS_NOT_EFFECTIVE";
        } else if (!ctx_snap.exec_hard_step_failed &&
                   ctx_snap.exec_failed_assertions > 0 &&
                   ctx_snap.exec_insufficient_obs_assertions == ctx_snap.exec_failed_assertions) {
            verdict = "ENV_ERROR";
            verdict_category = "TEST_SYSTEM_EXCEPTION";
            verdict_code = "INSUFFICIENT_OBSERVATION";
        } else {
            verdict_category = "SUT_VERDICT";
            if (!ctx_snap.exec_hard_step_failed &&
                ctx_snap.exec_failed_assertions > 0 &&
                ctx_snap.exec_late_recovered_assertions == ctx_snap.exec_failed_assertions) {
                verdict_code = "FAIL_TIMEOUT_LATE";
            } else {
                verdict_code = "FAIL_FUNCTIONAL";
            }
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
    } else if (verdict_code == "STIMULUS_NOT_EFFECTIVE") {
        summary = "测试激励未成功生效 [STIMULUS_NOT_EFFECTIVE]: " + failure_msg;
    } else if (verdict_code == "INSUFFICIENT_OBSERVATION") {
        summary = "测试观测证据不足 [INSUFFICIENT_OBSERVATION]: " + failure_msg;
    } else if (verdict_code == "FAIL_TIMEOUT_LATE") {
        summary = "业务超时后晚恢复 [FAIL_TIMEOUT_LATE]: " + failure_msg;
    } else {
        summary = "测试未通过 [FAIL_FUNCTIONAL]: " + failure_msg;
    }

    const double max_clock_skew_ms = dispatcher_.globalTree().getMaxAbsClockSkewMs();
    const bool sim_sync_ok = dispatcher_.globalTree().isSimStepSyncOk();
    const bool clock_drift_exceeded = dispatcher_.globalTree().isClockDriftExceeded(
        spec.value("clock_skew_tolerance_ms", 50.0));
    const int final_snap_seq = std::max(current_snapshot_seq_.load(), dynamic_coord_.currentSnapshotSeq());

    const auto dyn_outcomes = dynamic_coord_.collectedDynamicItemOutcomes();
    std::vector<nlohmann::json> merged_preset_outcomes = dyn_outcomes;
    {
        std::unordered_set<std::string> seen_preset_ids;
        for (const auto& o : merged_preset_outcomes) {
            if (o.is_object()) {
                const std::string iid = o.value("item_id", "");
                if (!iid.empty()) seen_preset_ids.insert(iid);
                const std::string iname = o.value("item_name", "");
                if (!iname.empty()) seen_preset_ids.insert(iname);
            }
        }
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        for (const auto& o : preset_item_outcomes_) {
            if (!o.is_object()) continue;
            const std::string iid = o.value("item_id", "");
            const std::string iname = o.value("item_name", "");
            const bool is_only_adj = (o.value("exec_status", "") == "EXECUTED_AFTER_ADJUST");
            if (is_only_adj &&
                ((!iid.empty() && seen_preset_ids.count(iid) > 0) ||
                 (!iname.empty() && seen_preset_ids.count(iname) > 0))) {
                continue;
            }
            if (iid.empty() || seen_preset_ids.insert(iid).second) {
                merged_preset_outcomes.push_back(o);
                if (!iname.empty()) seen_preset_ids.insert(iname);
            }
        }
    }

    const nlohmann::json effective_verdict_spec = materializeSpecForVerdict(spec);
    const nlohmann::json layered_res = LayeredVerdictEngine::finalizeRunOutcomes(
        run_id,
        effective_verdict_spec,
        merged_preset_outcomes,
        clock_drift_exceeded,
        sim_sync_ok,
        store_,
        dispatcher_.globalTree());

    const bool has_explicit_test_items = specHasExplicitTestItemTags(spec) || !dyn_outcomes.empty();
    const bool use_layered_mode = (spec.value("verdict_mode", "") == "layered_3d");
    const bool enforce_temporal = spec.value("enforce_temporal_verdict", false);

    if (!cancel_flag_.load() &&
        !timeline_conflict_.load() && !ctx_snap.timeline_conflict &&
        setup_ok &&
        (has_explicit_test_items || use_layered_mode ||
         (enforce_temporal && (clock_drift_exceeded || !sim_sync_ok)))) {
        const std::string lv_verdict =
            layered_res.value("overall_verdict", layered_res.value("verdict", ""));
        const std::string lv_cat = layered_res.value("verdict_category", "");
        const std::string lv_code = layered_res.value("verdict_code", "");
        const std::string lv_sum = layered_res.value("summary", "");

        const bool untagged_hard_fail =
            (!use_layered_mode) &&
            (!exec_ok || ctx_snap.exec_hard_step_failed || ctx_snap.exec_gatekeeper_rejected ||
             ctx_snap.exec_failed_assertions > 0) &&
            (lv_verdict == "PASS");
        if (!lv_verdict.empty() && !untagged_hard_fail) {
            verdict = lv_verdict;
            if (!lv_cat.empty()) verdict_category = lv_cat;
            if (!lv_code.empty()) verdict_code = lv_code;
            if (!lv_sum.empty()) summary = lv_sum;
        }
    }

    store_.finishRun(run_id, verdict, summary, end_epoch, duration_ms,
                     ctx_snap.total_steps, ctx_snap.passed_steps,
                     ctx_snap.total_assertions, ctx_snap.passed_assertions,
                     verdict_category, verdict_code);
    store_.updateRunTemporalMetadata(
        run_id, dispatch_mode, max_clock_skew_ms, clock_drift_exceeded, sim_sync_ok, final_snap_seq);

    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["running"] = false;
        active_state_["dispatch_mode"] = dispatch_mode;
        active_state_["max_clock_skew_ms"] = max_clock_skew_ms;
        active_state_["clock_drift_exceeded"] = clock_drift_exceeded;
        active_state_["sim_step_sync_ok"] = sim_sync_ok;
        active_state_["final_snapshot_seq"] = final_snap_seq;
        active_state_["snapshot_seq"] = final_snap_seq;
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
