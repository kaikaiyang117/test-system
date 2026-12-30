#include "center/assertion_evaluator.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <vector>

#include "common/resource_tree.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {

std::string jsonToDisplayStr(const nlohmann::json& v) {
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

bool toDoubleVal(const nlohmann::json& v, double& out) {
    if (v.is_number()) { out = v.get<double>(); return true; }
    if (v.is_boolean()) { out = v.get<bool>() ? 1.0 : 0.0; return true; }
    if (v.is_string()) {
        const std::string s = v.get<std::string>();
        if (s == "true")  { out = 1.0; return true; }
        if (s == "false") { out = 0.0; return true; }
        try {
            std::size_t idx = 0;
            double d = std::stod(s, &idx);
            if (idx == s.size()) { out = d; return true; }
        } catch (...) {
        }
    }
    return false;
}

bool isTableQuery(const std::string& path) {
    return path.find('[') != std::string::npos || path.find(".#rowCount") != std::string::npos;
}

}  // namespace

AssertionEvaluator::AssertionEvaluator(GlobalResourceTree& global_tree, TaskDispatcher& dispatcher)
    : global_tree_(global_tree), dispatcher_(dispatcher) {}

std::string AssertionEvaluator::extractOwnerNodeFromPath(const std::string& path) {
    if (path.empty()) return "";
    const std::string canon = ResourceTree::canonicalizeGlobalPath(path);
    if (canon.rfind("/root/", 0) == 0) {
        std::string rest = canon.substr(6);
        auto slash = rest.find('/');
        std::string seg = (slash == std::string::npos) ? rest : rest.substr(0, slash);
        auto dot = seg.find('.');
        auto brk = seg.find('[');
        std::size_t cut = std::min(dot, brk);
        if (cut != std::string::npos) seg = seg.substr(0, cut);
        return seg;
    }
    return "";
}

void AssertionEvaluator::collectReferencedPaths(const nlohmann::json& spec_or_tree,
                                                std::set<std::string>& paths_out) {
    if (!spec_or_tree.is_object()) return;
    if (spec_or_tree.contains("condition_tree") && spec_or_tree["condition_tree"].is_object() &&
        !spec_or_tree["condition_tree"].empty()) {
        collectReferencedPaths(spec_or_tree["condition_tree"], paths_out);
        return;
    }
    const std::string kind = spec_or_tree.value("kind", "compare");
    if (kind == "logic") {
        if (spec_or_tree.contains("left")) collectReferencedPaths(spec_or_tree["left"], paths_out);
        if (spec_or_tree.contains("right")) collectReferencedPaths(spec_or_tree["right"], paths_out);
        return;
    }
    const std::string p1 = spec_or_tree.value("path", "");
    if (!p1.empty()) paths_out.insert(ResourceTree::canonicalizeGlobalPath(p1));
    if (spec_or_tree.contains("expected") && spec_or_tree["expected"].is_object() &&
        spec_or_tree["expected"].contains("ref_path")) {
        const std::string p2 = spec_or_tree["expected"].value("ref_path", "");
        if (!p2.empty()) paths_out.insert(ResourceTree::canonicalizeGlobalPath(p2));
    }
}

void AssertionEvaluator::collectReferencedNodes(const nlohmann::json& spec_or_tree,
                                                std::set<std::string>& nodes_out) {
    std::set<std::string> paths;
    collectReferencedPaths(spec_or_tree, paths);
    for (const auto& p : paths) {
        const std::string nn = extractOwnerNodeFromPath(p);
        if (!nn.empty()) nodes_out.insert(nn);
    }
}

bool AssertionEvaluator::evalConditionNodeWithReader(const nlohmann::json& cnode,
                                                     const PathValueReader& reader,
                                                     std::string& actual_str,
                                                     std::string& expected_str,
                                                     std::string& reason) {
    const std::string kind = cnode.value("kind", "compare");
    if (kind == "logic") {
        const std::string lop = cnode.value("logic_op", "&&");
        std::string la, le, lr;
        bool lok = evalConditionNodeWithReader(cnode.value("left", nlohmann::json::object()), reader, la, le, lr);
        if (lop == "&&" && !lok) {
            actual_str = la;
            expected_str = le;
            reason = lr;
            return false;
        }
        if (lop == "||" && lok) {
            actual_str = la;
            expected_str = le;
            reason = lr;
            return true;
        }
        std::string ra, re, rr;
        bool rok = evalConditionNodeWithReader(cnode.value("right", nlohmann::json::object()), reader, ra, re, rr);
        actual_str = la + " " + lop + " " + ra;
        expected_str = le + " " + lop + " " + re;
        if (lop == "&&") {
            reason = (lok && rok) ? ("复合条件满足: (" + lr + ") && (" + rr + ")") : rr;
            return lok && rok;
        }
        reason = (lok || rok) ? ("复合条件满足: " + (lok ? lr : rr))
                              : ("复合或条件均未满足: (" + lr + ") || (" + rr + ")");
        return lok || rok;
    }

    const std::string path = ResourceTree::canonicalizeGlobalPath(cnode.value("path", ""));
    const std::string op = cnode.value("op", "==");
    const nlohmann::json expected = cnode.contains("expected") ? cnode["expected"] : nlohmann::json(true);

    auto actual_opt = reader(path);
    if (!actual_opt.has_value()) {
        actual_str = "<未找到路径值>";
        expected_str = jsonToDisplayStr(expected);
        reason = "资源路径无有效采样值: " + path;
        return false;
    }

    actual_str = jsonToDisplayStr(*actual_opt);

    if (op == "abs_diff_le" || (expected.is_object() && expected.contains("ref_path"))) {
        const std::string ref_path = ResourceTree::canonicalizeGlobalPath(expected.value("ref_path", ""));
        double tol = 25.0;
        if (expected.contains("tolerance")) toDoubleVal(expected["tolerance"], tol);
        auto ref_opt = reader(ref_path);
        if (!ref_opt.has_value()) {
            expected_str = ref_path + " (±" + std::to_string(tol) + ")";
            reason = "参考对比路径无有效采样值: " + ref_path;
            return false;
        }
        double a = 0.0, b = 0.0;
        if (!toDoubleVal(*actual_opt, a) || !toDoubleVal(*ref_opt, b)) {
            expected_str = jsonToDisplayStr(*ref_opt);
            reason = "跨路径对比值不是数值";
            return false;
        }
        const double diff = std::fabs(a - b);
        std::ostringstream exp_oss;
        exp_oss << b << " (允许误差 <= " << tol << ", 实测偏差=" << std::round(diff * 100.0) / 100.0 << ")";
        expected_str = exp_oss.str();
        const bool ok = (diff <= tol);
        reason = ok ? "跨节点偏差在阈值范围内" : "跨节点偏差超出允许阈值";
        return ok;
    }

    if (op == "abs_diff_scalar_le" || (expected.is_object() && expected.contains("ref_value"))) {
        const nlohmann::json ref_v = expected.value("ref_value", nlohmann::json(0.0));
        double tol = 5.0;
        if (expected.contains("tolerance")) toDoubleVal(expected["tolerance"], tol);
        double a = 0.0, b = 0.0;
        if (!toDoubleVal(*actual_opt, a) || !toDoubleVal(ref_v, b)) {
            expected_str = jsonToDisplayStr(ref_v);
            reason = "数值偏差对比目标不是数值";
            return false;
        }
        const double diff = std::fabs(a - b);
        std::ostringstream exp_oss;
        exp_oss << b << " (允许误差 <= " << tol << ", 实测偏差=" << std::round(diff * 100.0) / 100.0 << ")";
        expected_str = exp_oss.str();
        const bool ok = (diff <= tol);
        reason = ok
            ? ("数值偏差在阈值范围内 (|" + actual_str + " - " + jsonToDisplayStr(ref_v) + "| <= " + jsonToDisplayStr(tol) + ")")
            : ("数值偏差超出允许阈值 (实测偏差=" + jsonToDisplayStr(std::round(diff * 100.0) / 100.0) + " > " + jsonToDisplayStr(tol) + ")");
        return ok;
    }

    expected_str = jsonToDisplayStr(expected);
    double a_num = 0.0, e_num = 0.0;
    const bool both_num = toDoubleVal(*actual_opt, a_num) && toDoubleVal(expected, e_num);

    bool ok = false;
    if (op == "==" || op == "=") {
        ok = both_num ? (std::fabs(a_num - e_num) < 1e-6) : (actual_str == expected_str);
    } else if (op == "!=") {
        ok = both_num ? (std::fabs(a_num - e_num) >= 1e-6) : (actual_str != expected_str);
    } else if (op == "contains") {
        ok = (actual_str.find(expected_str) != std::string::npos);
    } else if (both_num) {
        if (op == ">")       ok = (a_num > e_num);
        else if (op == ">=") ok = (a_num >= e_num);
        else if (op == "<")  ok = (a_num < e_num);
        else if (op == "<=") ok = (a_num <= e_num);
    }

    reason = ok ? ("条件满足 (" + actual_str + " " + op + " " + expected_str + ")")
                : ("条件未满足 (实测=" + actual_str + ", 期望 " + op + " " + expected_str + ")");
    return ok;
}

bool AssertionEvaluator::evalConditionNode(const nlohmann::json& cnode,
                                           std::string& actual_str,
                                           std::string& expected_str,
                                           std::string& reason) {
    return evalConditionNodeWithReader(
        cnode,
        [this](const std::string& canon_path) -> std::optional<nlohmann::json> {
            return global_tree_.readGlobalValue(canon_path);
        },
        actual_str,
        expected_str,
        reason);
}

bool AssertionEvaluator::checkOnce(const nlohmann::json& spec,
                                   std::string& actual_str,
                                   std::string& expected_str,
                                   std::string& reason,
                                   bool refresh_snapshots,
                                   SamplePollMeta* out_meta) {
    SamplePollMeta meta;
    meta.sample_src_epoch_ms = nowEpochMs();

    std::set<std::string> nodes_to_refresh;
    collectReferencedNodes(spec, nodes_to_refresh);

    int64_t min_cal_ms = 0;
    int64_t max_cal_ms = 0;
    bool any_node_ts = false;

    if (refresh_snapshots) {
        for (const auto& nn : nodes_to_refresh) {
            int64_t node_src_ms = 0;
            if (!dispatcher_.refreshNodeSnapshot(nn, &node_src_ms)) {
                meta.all_fresh = false;
                if (meta.stale_reason.empty()) {
                    meta.stale_reason = "受控节点 [" + nn + "] 实时状态采样刷新失败或已离线";
                }
            } else if (node_src_ms > 0) {
                const int64_t cal_ms = node_src_ms -
                    static_cast<int64_t>(std::llround(global_tree_.getNodeClockOffsetMs(nn)));
                meta.per_node_cal_ms[nn] = cal_ms;
                if (!any_node_ts) {
                    min_cal_ms = max_cal_ms = cal_ms;
                    meta.sample_src_epoch_ms = cal_ms;
                    any_node_ts = true;
                } else {
                    if (cal_ms < min_cal_ms) min_cal_ms = cal_ms;
                    if (cal_ms > max_cal_ms) max_cal_ms = cal_ms;
                    if (cal_ms > meta.sample_src_epoch_ms) meta.sample_src_epoch_ms = cal_ms;
                }
            }
        }
    } else {
        const int64_t now_ep = nowEpochMs();
        for (const auto& nn : nodes_to_refresh) {
            if (!global_tree_.isNodeOnline(nn)) {
                meta.all_fresh = false;
                if (meta.stale_reason.empty()) {
                    meta.stale_reason = "受控节点 [" + nn + "] 处于离线状态";
                }
                continue;
            }
            const int64_t last_upd = global_tree_.getNodeLastTreeUpdateEpochMs(nn);
            const int64_t node_src_ms = global_tree_.getNodeLastTreeSourceEpochMs(nn);
            if (last_upd <= 0 || (now_ep - last_upd) > 5000) {
                meta.all_fresh = false;
                if (meta.stale_reason.empty()) {
                    meta.stale_reason = "受控节点 [" + nn + "] 缓存快照已陈旧超过 5000ms";
                }
            } else if (node_src_ms > 0) {
                const int64_t cal_ms = node_src_ms -
                    static_cast<int64_t>(std::llround(global_tree_.getNodeClockOffsetMs(nn)));
                meta.per_node_cal_ms[nn] = cal_ms;
                if (!any_node_ts) {
                    min_cal_ms = max_cal_ms = cal_ms;
                    meta.sample_src_epoch_ms = cal_ms;
                    any_node_ts = true;
                } else {
                    if (cal_ms < min_cal_ms) min_cal_ms = cal_ms;
                    if (cal_ms > max_cal_ms) max_cal_ms = cal_ms;
                    if (cal_ms > meta.sample_src_epoch_ms) meta.sample_src_epoch_ms = cal_ms;
                }
            }
        }
    }

    if (any_node_ts) {
        meta.min_cal_epoch_ms = min_cal_ms;
        meta.max_cal_epoch_ms = max_cal_ms;
        meta.max_cross_node_skew_ms = std::max<int64_t>(0, max_cal_ms - min_cal_ms);
    }
    if (out_meta) *out_meta = meta;

    if (!meta.all_fresh) {
        reason = meta.stale_reason;
        return false;
    }

    if (spec.contains("condition_tree") && spec["condition_tree"].is_object() &&
        !spec["condition_tree"].empty()) {
        return evalConditionNode(spec["condition_tree"], actual_str, expected_str, reason);
    }
    return evalConditionNode(spec, actual_str, expected_str, reason);
}

bool AssertionEvaluator::evaluateConditionNow(const nlohmann::json& cond_spec,
                                              std::string& detail_out,
                                              bool refresh_snapshots) {
    std::string actual_str, expected_str;
    return checkOnce(cond_spec, actual_str, expected_str, detail_out, refresh_snapshots, nullptr);
}

nlohmann::json AssertionEvaluator::evaluate(const std::string& run_id,
                                            const std::string& stage,
                                            const nlohmann::json& spec,
                                            const std::atomic<bool>& cancel_flag,
                                            const AssertionReferenceAnchor* ref_anchor) {
    const std::string aid = spec.value("assertion_id", spec.value("step_id", generateUniqueId("assert")));
    const std::string name = spec.value("name", aid);
    const std::string mode = spec.value("mode", "immediate");
    const std::string path = spec.value("path", "");
    const std::string op = spec.value("op", "==");
    const std::string after_step_id = spec.value("after_step_id", "");
    const int64_t poll_ms = std::max<int64_t>(80, spec.value("poll_ms", 200));
    const int64_t ext_obs_ms = std::max<int64_t>(0, spec.value("extended_observe_ms", int64_t{0}));
    const int64_t within_cfg_ms = std::max<int64_t>(0, spec.value("within_ms", int64_t{5000}));
    const int64_t hold_cfg_ms = std::max<int64_t>(0, spec.value("hold_ms", int64_t{0}));
    const int64_t expected_period_ms = std::max<int64_t>(
        poll_ms, spec.value("expected_sample_period_ms", poll_ms));

    // Honor explicit user-configured stricter max_allowed_gap_ms when > 0;
    // otherwise adaptively scale default gap tolerance to actual subscription period.
    const int64_t user_max_gap_ms = spec.value("max_allowed_gap_ms", int64_t{0});
    const int64_t max_allowed_gap_ms = (user_max_gap_ms > 0)
        ? user_max_gap_ms
        : std::max<int64_t>(1800, std::max<int64_t>(expected_period_ms * 3 + 250, poll_ms * 6));

    const int64_t user_align_skew_ms = spec.value("max_align_skew_ms", int64_t{0});
    const int64_t max_align_skew_ms = (user_align_skew_ms > 0)
        ? user_align_skew_ms
        : std::min<int64_t>(max_allowed_gap_ms, std::max<int64_t>(600, expected_period_ms * 2 + 250));

    std::string expr = spec.value("condition_text", "");
    if (expr.empty()) {
        expr = path + " " + op + " " + (spec.contains("expected") ? spec["expected"].dump() : "true");
    }
    if (mode == "within_hold") {
        expr += " [";
        if (!after_step_id.empty()) expr += "after " + after_step_id + ", ";
        expr += "within " + std::to_string(within_cfg_ms) + "ms, hold " + std::to_string(hold_cfg_ms) + "ms";
        if (ext_obs_ms > 0) expr += ", observe " + std::to_string(ext_obs_ms) + "ms";
        expr += "]";
    } else if (mode == "within") {
        expr += " [";
        if (!after_step_id.empty()) expr += "after " + after_step_id + ", ";
        expr += "within " + std::to_string(within_cfg_ms) + "ms";
        if (ext_obs_ms > 0) expr += ", observe " + std::to_string(ext_obs_ms) + "ms";
        expr += "]";
    } else if (mode == "hold") {
        expr += " [hold " + std::to_string(std::max<int64_t>(1, hold_cfg_ms)) + "ms]";
    }

    const int64_t eval_enter_steady_us = nowSteadyUs();
    const int64_t eval_enter_steady_ms = eval_enter_steady_us / 1000;
    const int64_t eval_enter_epoch_ms = nowEpochMs();

    std::string actual_str, expected_str, detail;
    bool passed = false;
    bool functional_pass = false;
    bool late_recovered = false;
    std::string outcome = "FAIL_FUNCTIONAL";
    double hold_required_ms =
        (mode == "hold" || mode == "within_hold") ? static_cast<double>(std::max<int64_t>(1, hold_cfg_ms)) : 0.0;
    double hold_achieved_ms = 0.0;
    double biz_deadline_ms =
        (mode == "within" || mode == "within_hold") ? static_cast<double>(within_cfg_ms) : 0.0;

    int64_t t_base_steady_ms = eval_enter_steady_ms;
    int64_t t_in_src_ms = eval_enter_epoch_ms;
    int64_t t_in_cal_ms = eval_enter_epoch_ms;
    std::string t_in_approx_mode = "assert_entry";
    int64_t first_onset_src_ms = 0;
    int64_t hold_confirmed_src_ms = 0;
    int64_t center_recv_ms = 0;

    bool stimulus_not_effective = false;
    if (!after_step_id.empty()) {
        if (ref_anchor == nullptr || !ref_anchor->step_found || !ref_anchor->step_ok ||
            ref_anchor->stimulus_effective_src_ms <= 0) {
            stimulus_not_effective = true;
            passed = false;
            functional_pass = false;
            outcome = "STIMULUS_NOT_EFFECTIVE";
            detail = "时间参考激励步骤 [" + after_step_id + "] 未成功生效，无法开展业务响应时间核验";
        } else {
            t_in_src_ms = ref_anchor->stimulus_effective_src_ms;
            t_in_cal_ms = (ref_anchor->stimulus_effective_cal_ms > 0)
                ? ref_anchor->stimulus_effective_cal_ms
                : t_in_src_ms;
            t_in_approx_mode = ref_anchor->approx_mode.empty()
                ? "node_local_end_bounded"
                : ref_anchor->approx_mode;
            if (ref_anchor->stimulus_steady_ms > 0 && ref_anchor->stimulus_steady_ms <= eval_enter_steady_ms) {
                t_base_steady_ms = ref_anchor->stimulus_steady_ms;
            } else {
                const int64_t approx_elapsed = std::max<int64_t>(0, eval_enter_epoch_ms - t_in_cal_ms);
                t_base_steady_ms = eval_enter_steady_ms - approx_elapsed;
            }
        }
    }

    auto interruptibleSleepMs = [&](int64_t total_ms) {
        int64_t waited = 0;
        while (waited < total_ms && !cancel_flag.load()) {
            const int64_t slice = std::min<int64_t>(25, total_ms - waited);
            std::this_thread::sleep_for(std::chrono::milliseconds(slice));
            waited += slice;
        }
    };

    const nlohmann::json root_ctree =
        (spec.contains("condition_tree") && spec["condition_tree"].is_object() && !spec["condition_tree"].empty())
            ? spec["condition_tree"]
            : nlohmann::json({
                  {"kind", "compare"},
                  {"path", path},
                  {"op", op},
                  {"expected", spec.contains("expected") ? spec["expected"] : nlohmann::json(true)}
              });

    std::set<std::string> ref_nodes;
    collectReferencedNodes(root_ctree, ref_nodes);
    const bool is_multi_node_cond = (ref_nodes.size() >= 2);

    // -----------------------------------------------------------------------
    // Full Compound Historical Sample & Table-Window Lookback
    // -----------------------------------------------------------------------
    int64_t seeded_hold_start_steady_ms = -1;
    int64_t seeded_onset_src_ms = 0;
    int64_t seeded_last_hist_ts_ms = -1;
    bool resolved_from_history = false;
    bool history_had_skew_or_gap_issue = false;
    std::string history_obs_issue_reason;

    if (!stimulus_not_effective && !after_step_id.empty() && store_ != nullptr &&
        !run_id.empty() && (eval_enter_steady_ms > t_base_steady_ms + 25) &&
        (mode == "within" || mode == "within_hold")) {
        std::set<std::string> all_canon_paths;
        collectReferencedPaths(root_ctree, all_canon_paths);

        // Node-side table queries are sampled on the subscription clock, using
        // the same zero-based indexing and first-match rules as live reads.
        std::vector<std::string> attr_paths(all_canon_paths.begin(), all_canon_paths.end());

        // Include up to max_allowed_gap_ms before t_in_cal_ms to establish valid baseline state at t_in_cal_ms,
        // while strictly evaluating candidate achievement timestamps t >= t_in_cal_ms.
        const int64_t query_min_ts = std::max<int64_t>(0, t_in_cal_ms - max_allowed_gap_ms);
        const int64_t query_max_ts = eval_enter_epoch_ms + 200;

        struct TimedScalar {
            int64_t ts_ms = 0;
            nlohmann::json val;
        };
        std::unordered_map<std::string, std::vector<TimedScalar>> attr_series;
        std::set<int64_t> candidate_ts_set;

        if (!attr_paths.empty()) {
            const nlohmann::json raw_samples =
                store_->queryRunSamplesInWindow(run_id, attr_paths, query_min_ts, query_max_ts);
            if (raw_samples.is_array()) {
                for (const auto& s : raw_samples) {
                    if (!s.is_object()) continue;
                    const std::string mp = ResourceTree::canonicalizeGlobalPath(s.value("metric_path", ""));
                    const int64_t sts = s.value("timestamp_ms", int64_t{0});
                    if (mp.empty() || sts <= 0) continue;
                    // Check each path in arrival order before sorting candidate times.
                    // A clock rollback or out-of-order delivery can fabricate an early hit.
                    auto& series = attr_series[mp];
                    if (!series.empty() && sts < series.back().ts_ms) {
                        outcome = "INSUFFICIENT_OBSERVATION";
                        detail = "历史采样时间戳倒退，无法可靠判定响应时间 [" + mp + "]，倒退 " +
                                 std::to_string(series.back().ts_ms - sts) + "ms";
                        resolved_from_history = true;
                        candidate_ts_set.clear();
                        break;
                    }
                    nlohmann::json sval = (s.contains("numeric_value") && !s["numeric_value"].is_null())
                        ? s["numeric_value"]
                        : nlohmann::json(s.value("value_text", ""));
                    if (isTableQuery(mp)) {
                        sval = nlohmann::json::parse(s.value("value_text", ""), nullptr, false);
                        if (sval.is_discarded()) sval = nullptr;
                    }
                    series.push_back({sts, std::move(sval)});
                    if (sts >= t_in_cal_ms && sts <= query_max_ts) {
                        candidate_ts_set.insert(sts);
                    }
                }
            }
        }

        // Missing subscriptions must not be interpreted as observed zero rows.
        for (const auto& ap : attr_paths) {
            if (attr_series.find(ap) == attr_series.end() || attr_series[ap].empty()) {
                if (eval_enter_steady_ms - t_base_steady_ms > std::min(max_allowed_gap_ms, within_cfg_ms)) {
                    history_had_skew_or_gap_issue = true;
                }
                history_obs_issue_reason = "历史采样区间缺少路径 [" + ap + "] 的采样记录";
            }
        }

        if (!candidate_ts_set.empty()) {
            int64_t streak_onset_ts = -1;
            int64_t prev_valid_ts = -1;
            std::string best_hist_actual, best_hist_expected, best_hist_reason;

            for (const int64_t t_eval : candidate_ts_set) {
                if (prev_valid_ts > 0 && (t_eval - prev_valid_ts) > max_allowed_gap_ms) {
                    streak_onset_ts = -1;
                    history_had_skew_or_gap_issue = true;
                    history_obs_issue_reason = "历史采样序列存在超过上限 " + std::to_string(max_allowed_gap_ms) +
                                               "ms 的断流缺口 (" + std::to_string(t_eval - prev_valid_ts) + "ms)";
                }

                // Non-anticipative slice construction at t_eval: only samples with ts <= t_eval!
                bool slice_missing_or_stale = false;
                std::unordered_map<std::string, int64_t> node_latest_ts;
                std::unordered_map<std::string, nlohmann::json> slice_values;

                for (const auto& ap : attr_paths) {
                    auto sit = attr_series.find(ap);
                    if (sit == attr_series.end() || sit->second.empty()) {
                        slice_missing_or_stale = true;
                        break;
                    }
                    const auto& vec = sit->second;
                    auto ub = std::upper_bound(
                        vec.begin(), vec.end(), t_eval,
                        [](int64_t target, const TimedScalar& item) { return target < item.ts_ms; });
                    if (ub == vec.begin()) {
                        // No sample at or before t_eval (strictly forbid future-sample lookahead!)
                        slice_missing_or_stale = true;
                        break;
                    }
                    const auto& latest = *std::prev(ub);
                    if ((t_eval - latest.ts_ms) > max_allowed_gap_ms) {
                        // Stale attribute sample beyond allowed freshness window
                        slice_missing_or_stale = true;
                        history_had_skew_or_gap_issue = true;
                        history_obs_issue_reason = "属性 [" + ap + "] 采样陈旧超过 " +
                                                   std::to_string(max_allowed_gap_ms) + "ms";
                        break;
                    }
                    // A fresh miss (e.g. out of range) invalidates any earlier hit.
                    if (!latest.val.is_null()) slice_values[ap] = latest.val;
                    const std::string owner = extractOwnerNodeFromPath(ap);
                    if (!owner.empty()) {
                        auto nit = node_latest_ts.find(owner);
                        if (nit == node_latest_ts.end() || latest.ts_ms < nit->second) {
                            node_latest_ts[owner] = latest.ts_ms;
                        }
                    }
                }

                if (slice_missing_or_stale) {
                    streak_onset_ts = -1;
                    continue;
                }

                // Cross-node sample timestamp alignment check
                if (is_multi_node_cond && node_latest_ts.size() >= 2) {
                    int64_t min_nts = node_latest_ts.begin()->second;
                    int64_t max_nts = min_nts;
                    for (const auto& [_, nts] : node_latest_ts) {
                        if (nts < min_nts) min_nts = nts;
                        if (nts > max_nts) max_nts = nts;
                    }
                    if ((max_nts - min_nts) > max_align_skew_ms) {
                        streak_onset_ts = -1;
                        history_had_skew_or_gap_issue = true;
                        history_obs_issue_reason = "跨节点历史采样时间偏差 " +
                            std::to_string(max_nts - min_nts) + "ms 超过允许对齐阈值 " +
                            std::to_string(max_align_skew_ms) + "ms";
                        continue;
                    }
                }

                prev_valid_ts = t_eval;

                std::string s_act, s_exp, s_rsn;
                const bool sat = evalConditionNodeWithReader(
                    root_ctree,
                    [&slice_values](const std::string& cp) -> std::optional<nlohmann::json> {
                        auto it = slice_values.find(cp);
                        if (it != slice_values.end()) return it->second;
                        return std::nullopt;
                    },
                    s_act,
                    s_exp,
                    s_rsn);

                if (sat) {
                    if (streak_onset_ts < 0) {
                        streak_onset_ts = t_eval;
                    }
                    best_hist_actual = s_act;
                    best_hist_expected = s_exp;
                    best_hist_reason = s_rsn;

                    if (mode == "within") {
                        const int64_t rel_ms = std::max<int64_t>(0, t_eval - t_in_cal_ms);
                        if (rel_ms <= within_cfg_ms) {
                            passed = true;
                            functional_pass = true;
                            outcome = "PASS_ON_TIME";
                            first_onset_src_ms = t_in_src_ms + rel_ms;
                            hold_confirmed_src_ms = first_onset_src_ms;
                            center_recv_ms = eval_enter_epoch_ms;
                            actual_str = s_act;
                            expected_str = s_exp;
                            detail = "进入断言前已基于采样记录按时达标 (参考 [" + after_step_id +
                                     "] 后 " + std::to_string(rel_ms) + "ms): " + s_rsn;
                            resolved_from_history = true;
                            break;
                        } else if (ext_obs_ms > 0 && rel_ms <= within_cfg_ms + ext_obs_ms) {
                            passed = false;
                            functional_pass = true;
                            late_recovered = true;
                            outcome = "FAIL_TIMEOUT_LATE";
                            first_onset_src_ms = t_in_src_ms + rel_ms;
                            hold_confirmed_src_ms = first_onset_src_ms;
                            center_recv_ms = eval_enter_epoch_ms;
                            actual_str = s_act;
                            expected_str = s_exp;
                            detail = "业务超时后晚恢复 (参考 [" + after_step_id + "] 限时 " +
                                     std::to_string(within_cfg_ms) + "ms 未达标，在 " +
                                     std::to_string(rel_ms) + "ms 处恢复): " + s_rsn;
                            resolved_from_history = true;
                            break;
                        }
                    } else if (mode == "within_hold") {
                        const int64_t h_ms = std::max<int64_t>(1, hold_cfg_ms);
                        const int64_t cur_h = t_eval - streak_onset_ts;
                        if (static_cast<double>(cur_h) > hold_achieved_ms) {
                            hold_achieved_ms = static_cast<double>(cur_h);
                        }
                        if (cur_h >= h_ms) {
                            const int64_t onset_rel = std::max<int64_t>(0, streak_onset_ts - t_in_cal_ms);
                            const int64_t conf_rel = std::max<int64_t>(0, t_eval - t_in_cal_ms);
                            if (onset_rel <= within_cfg_ms) {
                                passed = true;
                                functional_pass = true;
                                outcome = "PASS_ON_TIME";
                                first_onset_src_ms = t_in_src_ms + onset_rel;
                                hold_confirmed_src_ms = t_in_src_ms + conf_rel;
                                hold_achieved_ms = static_cast<double>(cur_h);
                                center_recv_ms = eval_enter_epoch_ms;
                                actual_str = s_act;
                                expected_str = s_exp;
                                detail = "进入断言前已完成连续保持达标 (参考 [" + after_step_id +
                                         "] 后 " + std::to_string(onset_rel) + "ms 起连续保持 " +
                                         std::to_string(cur_h) + "ms): " + s_rsn;
                                resolved_from_history = true;
                                break;
                            } else if (ext_obs_ms > 0 && conf_rel <= within_cfg_ms + ext_obs_ms) {
                                passed = false;
                                functional_pass = true;
                                late_recovered = true;
                                outcome = "FAIL_TIMEOUT_LATE";
                                first_onset_src_ms = t_in_src_ms + onset_rel;
                                hold_confirmed_src_ms = t_in_src_ms + conf_rel;
                                hold_achieved_ms = static_cast<double>(cur_h);
                                center_recv_ms = eval_enter_epoch_ms;
                                actual_str = s_act;
                                expected_str = s_exp;
                                detail = "业务超时后晚恢复 (参考 [" + after_step_id + "] 限时 " +
                                         std::to_string(within_cfg_ms) + "ms 未达标，在 " +
                                         std::to_string(onset_rel) + "ms 处进入稳态并连续保持 " +
                                         std::to_string(cur_h) + "ms): " + s_rsn;
                                resolved_from_history = true;
                                break;
                            }
                        }
                    }
                } else {
                    streak_onset_ts = -1;
                }
            }

            // Seamless handoff of an active historical hold streak into live polling!
            if (!resolved_from_history && mode == "within_hold" && streak_onset_ts > 0 &&
                prev_valid_ts > 0 && (eval_enter_epoch_ms - prev_valid_ts) <= max_allowed_gap_ms) {
                const int64_t rel_onset = std::max<int64_t>(0, streak_onset_ts - t_in_cal_ms);
                seeded_hold_start_steady_ms = t_base_steady_ms + rel_onset;
                seeded_onset_src_ms = streak_onset_ts;
                seeded_last_hist_ts_ms = prev_valid_ts;
            }
        }
    }

    // -----------------------------------------------------------------------
    // Online Polling (with cross-node alignment check & real sample advance)
    // -----------------------------------------------------------------------
    if (stimulus_not_effective || resolved_from_history) {
        // Already resolved
    } else if (mode == "within_hold") {
        const int64_t within_ms = within_cfg_ms;
        const int64_t hold_ms = std::max<int64_t>(1, hold_cfg_ms);
        const int64_t primary_onset_deadline = t_base_steady_ms + within_ms;
        const int64_t ext_end_deadline = primary_onset_deadline + ext_obs_ms;

        int64_t hold_start_ms = seeded_hold_start_steady_ms;
        int64_t hold_onset_src_ms = seeded_onset_src_ms;
        int64_t last_fresh_steady_ms = (seeded_last_hist_ts_ms > 0)
            ? std::min(eval_enter_steady_ms, t_base_steady_ms + std::max<int64_t>(0, seeded_last_hist_ts_ms - t_in_src_ms))
            : eval_enter_steady_ms;
        int64_t max_stale_gap_ms = 0;
        int fresh_sample_cnt = (seeded_hold_start_steady_ms >= 0) ? 1 : 0;
        std::string last_stale_reason = history_obs_issue_reason;
        std::string last_fail_detail;
        bool obs_skew_failed = false;
        bool ended_with_unconfirmed_ext_hold = false;

        while (!cancel_flag.load()) {
            std::string poll_reason;
            SamplePollMeta pmeta;
            const bool ok_now = checkOnce(spec, actual_str, expected_str, poll_reason, true, &pmeta);
            const int64_t cur_ms = nowSteadyMs();
            const bool skew_exceeded = is_multi_node_cond && (pmeta.max_cross_node_skew_ms > max_align_skew_ms);

            if (!pmeta.all_fresh || skew_exceeded) {
                const int64_t gap = std::max<int64_t>(0, cur_ms - last_fresh_steady_ms);
                if (gap > max_stale_gap_ms) max_stale_gap_ms = gap;
                if (skew_exceeded) {
                    obs_skew_failed = true;
                    last_stale_reason = "跨节点采样时间偏差 " + std::to_string(pmeta.max_cross_node_skew_ms) +
                                        "ms 超过允许对齐阈值 " + std::to_string(max_align_skew_ms) + "ms";
                } else {
                    last_stale_reason = pmeta.stale_reason;
                }
                hold_start_ms = -1;
                hold_onset_src_ms = 0;
            } else {
                const int64_t gap = std::max<int64_t>(0, cur_ms - last_fresh_steady_ms);
                if (fresh_sample_cnt > 0 && gap > max_stale_gap_ms) {
                    max_stale_gap_ms = gap;
                }
                if (fresh_sample_cnt > 0 && gap > max_allowed_gap_ms) {
                    hold_start_ms = -1;
                    hold_onset_src_ms = 0;
                }
                last_fresh_steady_ms = cur_ms;
                ++fresh_sample_cnt;

                if (ok_now) {
                    detail = poll_reason;
                    if (hold_start_ms < 0) {
                        hold_start_ms = cur_ms;
                        hold_onset_src_ms = pmeta.sample_src_epoch_ms > 0 ? pmeta.sample_src_epoch_ms : nowEpochMs();
                    }
                    const int64_t cur_src = pmeta.sample_src_epoch_ms > 0 ? pmeta.sample_src_epoch_ms : nowEpochMs();
                    const int64_t cur_hold = (hold_onset_src_ms > 0 && cur_src >= hold_onset_src_ms)
                        ? (cur_src - hold_onset_src_ms)
                        : std::max<int64_t>(0, cur_ms - hold_start_ms);
                    if (static_cast<double>(cur_hold) > hold_achieved_ms) {
                        hold_achieved_ms = static_cast<double>(cur_hold);
                    }
                    if (cur_hold >= hold_ms && fresh_sample_cnt >= 2) {
                        const int64_t onset_rel_cal = std::max<int64_t>(0, hold_onset_src_ms - t_in_cal_ms);
                        const int64_t conf_rel_cal = std::max<int64_t>(onset_rel_cal + cur_hold, cur_src - t_in_cal_ms);
                        first_onset_src_ms = t_in_src_ms + onset_rel_cal;
                        hold_confirmed_src_ms = t_in_src_ms + conf_rel_cal;
                        center_recv_ms = nowEpochMs();
                        if (hold_start_ms <= primary_onset_deadline) {
                            passed = true;
                            functional_pass = true;
                            outcome = "PASS_ON_TIME";
                            const int64_t onset_rel = std::max<int64_t>(0, hold_start_ms - t_base_steady_ms);
                            detail = "按时收敛并连续保持 " + std::to_string(hold_ms) +
                                     "ms (首次连续达标起点 " + std::to_string(onset_rel) +
                                     "ms <= 时限 " + std::to_string(within_ms) + "ms): " + poll_reason;
                        } else {
                            passed = false;
                            functional_pass = true;
                            late_recovered = true;
                            outcome = "FAIL_TIMEOUT_LATE";
                            const int64_t rec_onset_ms =
                                std::max<int64_t>(within_ms + 1, hold_start_ms - t_base_steady_ms);
                            detail = "业务超时后晚恢复 (限时 " + std::to_string(within_ms) +
                                     "ms 未达标, 在 " + std::to_string(rec_onset_ms) +
                                     "ms 处进入稳态并完成连续保持 " + std::to_string(hold_ms) + "ms)";
                        }
                        break;
                    }
                } else {
                    last_fail_detail = poll_reason;
                    detail = poll_reason;
                    hold_start_ms = -1;
                    hold_onset_src_ms = 0;
                }
            }

            const int64_t effective_cutoff =
                (hold_start_ms >= 0 && hold_start_ms <= primary_onset_deadline)
                    ? std::max(ext_end_deadline, hold_start_ms + hold_ms + poll_ms)
                    : ext_end_deadline;

            if (cur_ms >= effective_cutoff) {
                if (hold_start_ms > primary_onset_deadline && ext_obs_ms > 0) {
                    ended_with_unconfirmed_ext_hold = true;
                }
                break;
            }
            const int64_t rem = effective_cutoff - cur_ms;
            interruptibleSleepMs(std::min<int64_t>(poll_ms, rem));
        }

        if (!passed && !late_recovered && !cancel_flag.load()) {
            center_recv_ms = nowEpochMs();
            if (fresh_sample_cnt == 0 || max_stale_gap_ms > max_allowed_gap_ms ||
                obs_skew_failed || history_had_skew_or_gap_issue) {
                outcome = "INSUFFICIENT_OBSERVATION";
                detail = "观测采样证据不足、时间对齐超限或存在断流缺口: " +
                         (!last_stale_reason.empty() ? last_stale_reason : last_fail_detail);
            } else {
                outcome = "FAIL_FUNCTIONAL";
                const std::string rsn_tail = !last_fail_detail.empty()
                    ? (": " + last_fail_detail)
                    : (eval_enter_steady_ms > primary_onset_deadline
                           ? " (进入断言时刻已超过业务截止窗口且无有效达标历史采样)"
                           : "");
                if (ended_with_unconfirmed_ext_hold) {
                    detail = "扩展观察期结束时连续保持条件尚未完成确认 (已保持 " +
                             std::to_string(static_cast<int64_t>(hold_achieved_ms)) + "ms / 需 " +
                             std::to_string(hold_ms) + "ms)" + rsn_tail;
                } else if (hold_achieved_ms > 0.0) {
                    detail = "业务状态曾短暂达标但未满足连续 " + std::to_string(hold_ms) +
                             "ms 稳定保持要求 (最长连续保持 " +
                             std::to_string(static_cast<int64_t>(hold_achieved_ms)) + "ms)" + rsn_tail;
                } else if (ext_obs_ms > 0) {
                    detail = "彻底未恢复 (within " + std::to_string(within_ms) +
                             "ms + observe " + std::to_string(ext_obs_ms) +
                             "ms 内均未满足稳态保持)" + rsn_tail;
                } else {
                    detail = "响应超时未达标 (within " + std::to_string(within_ms) +
                             "ms 内未收敛保持)" + rsn_tail;
                }
            }
        }
    } else if (mode == "within") {
        const int64_t within_ms = within_cfg_ms;
        const int64_t deadline = t_base_steady_ms + within_ms;
        int64_t last_fresh_steady_ms = eval_enter_steady_ms;
        int64_t max_stale_gap_ms = 0;
        int fresh_sample_cnt = 0;
        std::string last_stale_reason = history_obs_issue_reason;
        std::string last_fail_detail;
        bool obs_skew_failed = false;

        while (!cancel_flag.load()) {
            const int64_t pre_poll_ms = nowSteadyMs();
            if (pre_poll_ms > deadline && fresh_sample_cnt > 0) break;

            std::string poll_reason;
            SamplePollMeta pmeta;
            const bool ok_now = checkOnce(spec, actual_str, expected_str, poll_reason, true, &pmeta);
            const int64_t cur_ms = nowSteadyMs();
            const bool skew_exceeded = is_multi_node_cond && (pmeta.max_cross_node_skew_ms > max_align_skew_ms);

            if (!pmeta.all_fresh || skew_exceeded) {
                const int64_t gap = std::max<int64_t>(0, cur_ms - last_fresh_steady_ms);
                if (gap > max_stale_gap_ms) max_stale_gap_ms = gap;
                if (skew_exceeded) {
                    obs_skew_failed = true;
                    last_stale_reason = "跨节点采样时间偏差 " + std::to_string(pmeta.max_cross_node_skew_ms) +
                                        "ms 超过允许对齐阈值 " + std::to_string(max_align_skew_ms) + "ms";
                } else {
                    last_stale_reason = pmeta.stale_reason;
                }
            } else {
                const int64_t gap = std::max<int64_t>(0, cur_ms - last_fresh_steady_ms);
                if (fresh_sample_cnt > 0 && gap > max_stale_gap_ms) max_stale_gap_ms = gap;
                last_fresh_steady_ms = cur_ms;
                ++fresh_sample_cnt;
                if (ok_now) {
                    const int64_t cur_cal = pmeta.sample_src_epoch_ms > 0 ? pmeta.sample_src_epoch_ms : nowEpochMs();
                    const int64_t rel_cal = std::max<int64_t>(0, cur_cal - t_in_cal_ms);
                    if (cur_ms <= deadline) {
                        first_onset_src_ms = t_in_src_ms + rel_cal;
                        hold_confirmed_src_ms = first_onset_src_ms;
                        center_recv_ms = nowEpochMs();
                        detail = poll_reason;
                        passed = true;
                        functional_pass = true;
                        outcome = "PASS_ON_TIME";
                        break;
                    } else if (ext_obs_ms > 0 && cur_ms <= deadline + ext_obs_ms) {
                        const int64_t rec_ms = std::max<int64_t>(within_ms + 1, std::max(rel_cal, cur_ms - t_base_steady_ms));
                        first_onset_src_ms = t_in_src_ms + rec_ms;
                        hold_confirmed_src_ms = first_onset_src_ms;
                        center_recv_ms = nowEpochMs();
                        passed = false;
                        functional_pass = true;
                        late_recovered = true;
                        outcome = "FAIL_TIMEOUT_LATE";
                        detail = "业务超时后晚恢复 (限时 " + std::to_string(within_ms) +
                                 "ms 未达标, 在 " + std::to_string(rec_ms) + "ms 处晚恢复)";
                        break;
                    }
                } else {
                    last_fail_detail = poll_reason;
                    detail = poll_reason;
                }
            }
            if (cur_ms >= deadline) break;
            interruptibleSleepMs(std::min<int64_t>(poll_ms, deadline - cur_ms));
        }

        if (!passed && !late_recovered && !cancel_flag.load()) {
            if (ext_obs_ms > 0) {
                const int64_t ext_deadline = deadline + ext_obs_ms;
                while (!cancel_flag.load()) {
                    const int64_t cur_ms = nowSteadyMs();
                    if (cur_ms >= ext_deadline) break;
                    interruptibleSleepMs(std::min<int64_t>(poll_ms, ext_deadline - cur_ms));
                    if (cancel_flag.load()) break;
                    std::string poll_reason;
                    SamplePollMeta pmeta;
                    const bool ok_ext = checkOnce(spec, actual_str, expected_str, poll_reason, true, &pmeta);
                    const int64_t after_poll_ms = nowSteadyMs();
                    const bool skew_exceeded = is_multi_node_cond && (pmeta.max_cross_node_skew_ms > max_align_skew_ms);
                    if (!pmeta.all_fresh || skew_exceeded) {
                        const int64_t gap = std::max<int64_t>(0, after_poll_ms - last_fresh_steady_ms);
                        if (gap > max_stale_gap_ms) max_stale_gap_ms = gap;
                        if (skew_exceeded) {
                            obs_skew_failed = true;
                            last_stale_reason = "跨节点采样时间偏差 " + std::to_string(pmeta.max_cross_node_skew_ms) +
                                                "ms 超过允许对齐阈值 " + std::to_string(max_align_skew_ms) + "ms";
                        } else {
                            last_stale_reason = pmeta.stale_reason;
                        }
                    } else {
                        const int64_t gap = std::max<int64_t>(0, after_poll_ms - last_fresh_steady_ms);
                        if (fresh_sample_cnt > 0 && gap > max_stale_gap_ms) max_stale_gap_ms = gap;
                        last_fresh_steady_ms = after_poll_ms;
                        ++fresh_sample_cnt;
                        if (ok_ext && after_poll_ms <= ext_deadline) {
                            const int64_t rec_ms =
                                std::max<int64_t>(within_ms + 1, after_poll_ms - t_base_steady_ms);
                            first_onset_src_ms = pmeta.sample_src_epoch_ms > 0 ? pmeta.sample_src_epoch_ms : nowEpochMs();
                            hold_confirmed_src_ms = first_onset_src_ms;
                            center_recv_ms = nowEpochMs();
                            late_recovered = true;
                            functional_pass = true;
                            outcome = "FAIL_TIMEOUT_LATE";
                            detail = "业务超时后晚恢复 (限时 " + std::to_string(within_ms) +
                                     "ms 未达标, 在 " + std::to_string(rec_ms) + "ms 处晚恢复)";
                            break;
                        } else if (!ok_ext) {
                            last_fail_detail = poll_reason;
                        }
                    }
                }
                if (!late_recovered && !cancel_flag.load()) {
                    center_recv_ms = nowEpochMs();
                    if (fresh_sample_cnt == 0 || max_stale_gap_ms > max_allowed_gap_ms ||
                        obs_skew_failed || history_had_skew_or_gap_issue) {
                        outcome = "INSUFFICIENT_OBSERVATION";
                        detail = "观测采样证据不足、时间对齐超限或存在断流缺口: " +
                                 (!last_stale_reason.empty() ? last_stale_reason : last_fail_detail);
                    } else {
                        outcome = "FAIL_FUNCTIONAL";
                        detail = "彻底未恢复 (限时 " + std::to_string(within_ms) +
                                 "ms + 扩展观察 " + std::to_string(ext_obs_ms) +
                                 "ms 内均未满足)" +
                                 (!last_fail_detail.empty() ? (": " + last_fail_detail) : "");
                    }
                }
            } else {
                center_recv_ms = nowEpochMs();
                if (fresh_sample_cnt == 0 || max_stale_gap_ms > max_allowed_gap_ms ||
                    obs_skew_failed || history_had_skew_or_gap_issue) {
                    outcome = "INSUFFICIENT_OBSERVATION";
                    detail = "观测采样证据不足、时间对齐超限或节点离线: " +
                             (!last_stale_reason.empty() ? last_stale_reason : last_fail_detail);
                } else {
                    outcome = "FAIL_FUNCTIONAL";
                    if (!last_fail_detail.empty()) {
                        detail = "响应超时未达标 (" + std::to_string(within_ms) + "ms 内未满足): " + last_fail_detail;
                    } else {
                        detail = "响应超时未达标 (参考事件后 " + std::to_string(within_ms) +
                                 "ms 截止窗口内未采集到有效达标证据，进入断言时已超时)";
                    }
                }
            }
        }
    } else if (mode == "hold") {
        const int64_t hold_ms = std::max<int64_t>(1, spec.value("hold_ms", 2000));
        const int64_t t0_st = nowSteadyMs();
        const int64_t deadline = t0_st + hold_ms;
        passed = true;
        int fresh_sample_cnt = 0;
        bool obs_lost = false;
        while (!cancel_flag.load()) {
            SamplePollMeta pmeta;
            const bool ok_now = checkOnce(spec, actual_str, expected_str, detail, true, &pmeta);
            const int64_t cur_ms = nowSteadyMs();
            const bool skew_exceeded = is_multi_node_cond && (pmeta.max_cross_node_skew_ms > max_align_skew_ms);
            if (!pmeta.all_fresh || skew_exceeded) {
                passed = false;
                obs_lost = true;
                hold_achieved_ms = static_cast<double>(std::max<int64_t>(0, cur_ms - t0_st));
                outcome = "INSUFFICIENT_OBSERVATION";
                detail = skew_exceeded
                    ? ("持续保持核验期间跨节点采样时间偏差超限 (" + std::to_string(pmeta.max_cross_node_skew_ms) + "ms)")
                    : ("持续保持核验期间采样中断或节点离线: " + pmeta.stale_reason);
                break;
            }
            if (fresh_sample_cnt == 0) {
                first_onset_src_ms = pmeta.sample_src_epoch_ms > 0 ? pmeta.sample_src_epoch_ms : nowEpochMs();
            }
            ++fresh_sample_cnt;
            if (!ok_now) {
                passed = false;
                first_onset_src_ms = 0;
                hold_achieved_ms = static_cast<double>(std::max<int64_t>(0, cur_ms - t0_st));
                outcome = "FAIL_FUNCTIONAL";
                detail = "保持期内状态发生越界 (" + std::to_string(cur_ms - t0_st) + "ms 处违背): " + detail;
                break;
            }
            if (cur_ms >= deadline) {
                break;
            }
            interruptibleSleepMs(std::min<int64_t>(poll_ms, deadline - cur_ms));
        }
        center_recv_ms = nowEpochMs();
        if (passed && !cancel_flag.load()) {
            functional_pass = true;
            outcome = "PASS_ON_TIME";
            hold_achieved_ms = static_cast<double>(hold_ms);
            hold_confirmed_src_ms = center_recv_ms;
            detail = "在 " + std::to_string(hold_ms) + "ms 窗口内持续保持稳定 (" + actual_str + ")";
        } else if (cancel_flag.load()) {
            passed = false;
            outcome = "ITEM_NOT_EXECUTED";
            detail = "测试被用户中止";
        } else if (!obs_lost) {
            outcome = "FAIL_FUNCTIONAL";
        }
    } else {
        SamplePollMeta pmeta;
        passed = checkOnce(spec, actual_str, expected_str, detail, true, &pmeta);
        center_recv_ms = nowEpochMs();
        const bool skew_exceeded = is_multi_node_cond && (pmeta.max_cross_node_skew_ms > max_align_skew_ms);
        if (!pmeta.all_fresh || skew_exceeded) {
            passed = false;
            functional_pass = false;
            outcome = "INSUFFICIENT_OBSERVATION";
            if (skew_exceeded) {
                detail = "跨节点采样时间偏差 " + std::to_string(pmeta.max_cross_node_skew_ms) +
                         "ms 超过允许对齐阈值 " + std::to_string(max_align_skew_ms) + "ms";
            }
        } else if (passed) {
            functional_pass = true;
            outcome = "PASS_ON_TIME";
            first_onset_src_ms = pmeta.sample_src_epoch_ms > 0 ? pmeta.sample_src_epoch_ms : center_recv_ms;
            hold_confirmed_src_ms = first_onset_src_ms;
        } else {
            functional_pass = false;
            outcome = "FAIL_FUNCTIONAL";
        }
    }

    if (cancel_flag.load() && !passed && !late_recovered && outcome != "STIMULUS_NOT_EFFECTIVE") {
        outcome = "ITEM_NOT_EXECUTED";
        detail = "测试被用户取消";
    }

    const int64_t eval_finished_ms = nowEpochMs();
    if (center_recv_ms <= 0) center_recv_ms = eval_finished_ms;
    const double elapsed_ms = static_cast<double>(nowSteadyUs() - eval_enter_steady_us) / 1000.0;

    return {
        {"run_id", run_id},
        {"stage", stage},
        {"assertion_id", aid},
        {"name", name},
        {"mode", mode},
        {"expression", expr},
        {"passed", passed},
        {"functional_pass", functional_pass},
        {"late_recovered", late_recovered},
        {"outcome", outcome},
        {"after_step_id", after_step_id},
        {"t_in_src_ms", t_in_src_ms},
        {"t_in_approx_mode", t_in_approx_mode},
        {"first_onset_src_ms", first_onset_src_ms},
        {"hold_confirmed_src_ms", hold_confirmed_src_ms},
        {"hold_required_ms", hold_required_ms},
        {"hold_achieved_ms", hold_achieved_ms},
        {"biz_deadline_ms", biz_deadline_ms},
        {"extended_observe_ms", static_cast<double>(ext_obs_ms)},
        {"center_recv_ms", center_recv_ms},
        {"eval_finished_ms", eval_finished_ms},
        {"actual_value", actual_str},
        {"expected_value", expected_str},
        {"elapsed_ms", elapsed_ms},
        {"detail", detail},
        {"timestamp_ms", eval_finished_ms}
    };
}

}  // namespace thesis
