#include "center/assertion_evaluator.hpp"

#include <cmath>
#include <set>
#include <sstream>
#include <thread>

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

void AssertionEvaluator::collectReferencedNodes(const nlohmann::json& spec_or_tree,
                                                std::set<std::string>& nodes_out) {
    if (!spec_or_tree.is_object()) return;
    if (spec_or_tree.contains("condition_tree") && spec_or_tree["condition_tree"].is_object() &&
        !spec_or_tree["condition_tree"].empty()) {
        collectReferencedNodes(spec_or_tree["condition_tree"], nodes_out);
        return;
    }
    const std::string kind = spec_or_tree.value("kind", "compare");
    if (kind == "logic") {
        if (spec_or_tree.contains("left")) collectReferencedNodes(spec_or_tree["left"], nodes_out);
        if (spec_or_tree.contains("right")) collectReferencedNodes(spec_or_tree["right"], nodes_out);
        return;
    }
    std::string n1 = extractOwnerNodeFromPath(spec_or_tree.value("path", ""));
    if (!n1.empty()) nodes_out.insert(n1);
    if (spec_or_tree.contains("expected") && spec_or_tree["expected"].is_object() &&
        spec_or_tree["expected"].contains("ref_path")) {
        std::string n2 = extractOwnerNodeFromPath(spec_or_tree["expected"].value("ref_path", ""));
        if (!n2.empty()) nodes_out.insert(n2);
    }
}

bool AssertionEvaluator::evalConditionNode(const nlohmann::json& cnode,
                                           std::string& actual_str,
                                           std::string& expected_str,
                                           std::string& reason) {
    const std::string kind = cnode.value("kind", "compare");
    if (kind == "logic") {
        const std::string lop = cnode.value("logic_op", "&&");
        std::string la, le, lr;
        bool lok = evalConditionNode(cnode.value("left", nlohmann::json::object()), la, le, lr);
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
        bool rok = evalConditionNode(cnode.value("right", nlohmann::json::object()), ra, re, rr);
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

    auto actual_opt = global_tree_.readGlobalValue(path);
    if (!actual_opt.has_value()) {
        actual_str = "<未找到路径值>";
        expected_str = jsonToDisplayStr(expected);
        reason = "资源路径无返回值: " + path;
        return false;
    }

    actual_str = jsonToDisplayStr(*actual_opt);

    if (op == "abs_diff_le" || (expected.is_object() && expected.contains("ref_path"))) {
        std::string ref_path = ResourceTree::canonicalizeGlobalPath(expected.value("ref_path", ""));
        double tol = expected.value("tolerance", 25.0);
        auto ref_opt = global_tree_.readGlobalValue(ref_path);
        if (!ref_opt.has_value()) {
            expected_str = ref_path + " (±" + std::to_string(tol) + ")";
            reason = "参考对比路径无返回值: " + ref_path;
            return false;
        }
        double a = 0.0, b = 0.0;
        if (!toDoubleVal(*actual_opt, a) || !toDoubleVal(*ref_opt, b)) {
            expected_str = jsonToDisplayStr(*ref_opt);
            reason = "跨节点对比值不是数值";
            return false;
        }
        double diff = std::fabs(a - b);
        std::ostringstream exp_oss;
        exp_oss << b << " (允许误差 <= " << tol << ", 实测偏差=" << std::round(diff * 100.0) / 100.0 << ")";
        expected_str = exp_oss.str();
        bool ok = (diff <= tol);
        reason = ok ? "跨节点偏差在阈值范围内" : "跨节点偏差超出允许阈值";
        return ok;
    }

    if (op == "abs_diff_scalar_le" || (expected.is_object() && expected.contains("ref_value"))) {
        const nlohmann::json ref_v = expected.value("ref_value", nlohmann::json(0.0));
        const double tol = expected.value("tolerance", 5.0);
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
        reason = ok ? ("数值偏差在阈值范围内 (|" + actual_str + " - " + jsonToDisplayStr(ref_v) + "| <= " + jsonToDisplayStr(tol) + ")")
                    : ("数值偏差超出允许阈值 (实测偏差=" + jsonToDisplayStr(std::round(diff * 100.0) / 100.0) + " > " + jsonToDisplayStr(tol) + ")");
        return ok;
    }

    expected_str = jsonToDisplayStr(expected);
    double a_num = 0.0, e_num = 0.0;
    bool both_num = toDoubleVal(*actual_opt, a_num) && toDoubleVal(expected, e_num);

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

bool AssertionEvaluator::checkOnce(const nlohmann::json& spec,
                                   std::string& actual_str,
                                   std::string& expected_str,
                                   std::string& reason,
                                   bool refresh_snapshots) {
    if (refresh_snapshots) {
        std::set<std::string> nodes_to_refresh;
        collectReferencedNodes(spec, nodes_to_refresh);
        for (const auto& nn : nodes_to_refresh) {
            dispatcher_.refreshNodeSnapshot(nn);
        }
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
    return checkOnce(cond_spec, actual_str, expected_str, detail_out, refresh_snapshots);
}

nlohmann::json AssertionEvaluator::evaluate(const std::string& run_id,
                                            const std::string& stage,
                                            const nlohmann::json& spec,
                                            const std::atomic<bool>& cancel_flag) {
    const std::string aid = spec.value("assertion_id", spec.value("step_id", generateUniqueId("assert")));
    const std::string name = spec.value("name", aid);
    const std::string mode = spec.value("mode", "immediate");
    const std::string path = spec.value("path", "");
    const std::string op = spec.value("op", "==");
    const int64_t poll_ms = std::max<int64_t>(80, spec.value("poll_ms", 200));
    const int64_t ext_obs_ms = std::max<int64_t>(0, spec.value("extended_observe_ms", int64_t{0}));
    const int64_t within_cfg_ms = std::max<int64_t>(0, spec.value("within_ms", int64_t{5000}));
    const int64_t hold_cfg_ms = std::max<int64_t>(0, spec.value("hold_ms", int64_t{0}));

    std::string expr = spec.value("condition_text", "");
    if (expr.empty()) {
        expr = path + " " + op + " " + (spec.contains("expected") ? spec["expected"].dump() : "true");
    }
    if (mode == "within_hold") {
        expr += " [within " + std::to_string(within_cfg_ms) + "ms, hold " + std::to_string(hold_cfg_ms) + "ms";
        if (ext_obs_ms > 0) expr += ", observe " + std::to_string(ext_obs_ms) + "ms";
        expr += "]";
    } else if (mode == "within") {
        expr += " [within " + std::to_string(within_cfg_ms) + "ms";
        if (ext_obs_ms > 0) expr += ", observe " + std::to_string(ext_obs_ms) + "ms";
        expr += "]";
    } else if (mode == "hold") {
        expr += " [hold " + std::to_string(std::max<int64_t>(1, hold_cfg_ms)) + "ms]";
    }

    const int64_t start_steady = nowSteadyUs();
    std::string actual_str, expected_str, detail;
    bool passed = false;
    bool late_recovered = false;
    std::string outcome = "FAIL_FUNCTIONAL";
    double hold_required_ms = (mode == "hold" || mode == "within_hold") ? static_cast<double>(hold_cfg_ms) : 0.0;
    double hold_achieved_ms = 0.0;

    auto interruptibleSleepMs = [&](int64_t total_ms) {
        int64_t waited = 0;
        while (waited < total_ms && !cancel_flag.load()) {
            const int64_t slice = std::min<int64_t>(25, total_ms - waited);
            std::this_thread::sleep_for(std::chrono::milliseconds(slice));
            waited += slice;
        }
    };

    if (mode == "within_hold") {
        const int64_t within_ms = within_cfg_ms;
        const int64_t hold_ms = std::max<int64_t>(1, hold_cfg_ms);
        const int64_t t_base_ms = nowSteadyMs();
        const int64_t primary_onset_deadline = t_base_ms + within_ms;
        const int64_t ext_onset_deadline = primary_onset_deadline + ext_obs_ms;

        int64_t hold_start_ms = -1;
        while (!cancel_flag.load()) {
            const bool ok_now = checkOnce(spec, actual_str, expected_str, detail);
            const int64_t cur_ms = nowSteadyMs();
            if (ok_now) {
                if (hold_start_ms < 0) {
                    hold_start_ms = cur_ms;
                }
                const int64_t cur_hold = cur_ms - hold_start_ms;
                if (static_cast<double>(cur_hold) > hold_achieved_ms) {
                    hold_achieved_ms = static_cast<double>(cur_hold);
                }
                if (cur_hold >= hold_ms) {
                    if (hold_start_ms <= primary_onset_deadline) {
                        passed = true;
                        outcome = "PASS_ON_TIME";
                        detail = "在 " + std::to_string(hold_start_ms - t_base_ms) +
                                 "ms 内达标并持续保持稳定 " + std::to_string(cur_hold) + "ms";
                    } else {
                        late_recovered = true;
                        outcome = "TIMEOUT_LATE_RECOVERY";
                        detail = "业务超时后晚恢复并保持稳定 (限时 " + std::to_string(within_ms) +
                                 "ms 未收敛, 在 " + std::to_string(hold_start_ms - t_base_ms) +
                                 "ms 处达标并持续保持 " + std::to_string(cur_hold) + "ms)";
                    }
                    break;
                }
            } else {
                hold_start_ms = -1;
            }

            // Decide maximum allowed polling instant
            const int64_t onset_limit = (ext_obs_ms > 0) ? ext_onset_deadline : primary_onset_deadline;
            const int64_t hard_stop =
                (hold_start_ms >= 0 && hold_start_ms <= onset_limit)
                    ? (hold_start_ms + hold_ms)
                    : onset_limit;
            if (cur_ms >= hard_stop) {
                break;
            }
            interruptibleSleepMs(std::min<int64_t>(poll_ms, hard_stop - cur_ms));
        }

        if (!passed && !late_recovered && !cancel_flag.load()) {
            outcome = "FAIL_UNRECOVERED";
            if (hold_achieved_ms > 0.0 && hold_achieved_ms < static_cast<double>(hold_ms)) {
                detail = "条件短暂达标但持续稳定时长不足 (实测保持 " +
                         std::to_string(static_cast<int64_t>(std::llround(hold_achieved_ms))) +
                         "ms < 要求保持 " + std::to_string(hold_ms) + "ms): " + detail;
            } else if (ext_obs_ms > 0) {
                detail = "彻底未恢复 (within " + std::to_string(within_ms) +
                         "ms + observe " + std::to_string(ext_obs_ms) +
                         "ms 内均未满足稳态保持): " + detail;
            } else {
                detail = "响应超时 (within " + std::to_string(within_ms) + "ms 内未收敛保持): " + detail;
            }
        }
    } else if (mode == "within") {
        const int64_t within_ms = within_cfg_ms;
        const int64_t t_base_ms = nowSteadyMs();
        const int64_t deadline = t_base_ms + within_ms;
        while (!cancel_flag.load()) {
            if (checkOnce(spec, actual_str, expected_str, detail)) {
                passed = true;
                outcome = "PASS_ON_TIME";
                break;
            }
            const int64_t cur_ms = nowSteadyMs();
            if (cur_ms >= deadline) break;
            interruptibleSleepMs(std::min<int64_t>(poll_ms, deadline - cur_ms));
        }

        if (!passed && !cancel_flag.load()) {
            if (ext_obs_ms > 0) {
                const int64_t ext_deadline = deadline + ext_obs_ms;
                std::string last_reason = detail;
                while (!cancel_flag.load()) {
                    const int64_t cur_ms = nowSteadyMs();
                    if (cur_ms >= ext_deadline) break;
                    interruptibleSleepMs(std::min<int64_t>(poll_ms, ext_deadline - cur_ms));
                    if (cancel_flag.load()) break;
                    if (checkOnce(spec, actual_str, expected_str, last_reason)) {
                        const int64_t rec_ms = std::max<int64_t>(within_ms + 1, nowSteadyMs() - t_base_ms);
                        late_recovered = true;
                        outcome = "TIMEOUT_LATE_RECOVERY";
                        detail = "业务超时后晚恢复 (限时 " + std::to_string(within_ms) +
                                 "ms 未达标, 在 " + std::to_string(rec_ms) + "ms 处晚恢复)";
                        break;
                    }
                }
                if (!late_recovered && !cancel_flag.load()) {
                    outcome = "FAIL_UNRECOVERED";
                    detail = "彻底未恢复 (限时 " + std::to_string(within_ms) +
                             "ms + 扩展观察 " + std::to_string(ext_obs_ms) +
                             "ms 内均未满足): " + last_reason;
                }
            } else {
                outcome = "FAIL_UNRECOVERED";
                detail = "响应超时 (" + std::to_string(within_ms) + "ms 内未满足): " + detail;
            }
        }
    } else if (mode == "hold") {
        const int64_t hold_ms = std::max<int64_t>(0, spec.value("hold_ms", 2000));
        const int64_t t0_st = nowSteadyMs();
        const int64_t deadline = t0_st + hold_ms;
        passed = true;
        while (!cancel_flag.load()) {
            if (!checkOnce(spec, actual_str, expected_str, detail)) {
                passed = false;
                hold_achieved_ms = static_cast<double>(std::max<int64_t>(0, nowSteadyMs() - t0_st));
                outcome = "FAIL_FUNCTIONAL";
                detail = "持续稳定检查中断: " + detail;
                break;
            }
            const int64_t cur_ms = nowSteadyMs();
            hold_achieved_ms = static_cast<double>(std::max<int64_t>(0, cur_ms - t0_st));
            if (cur_ms >= deadline) break;
            interruptibleSleepMs(std::min<int64_t>(poll_ms, deadline - cur_ms));
        }
        if (cancel_flag.load()) {
            passed = false;
        } else if (passed) {
            hold_achieved_ms = static_cast<double>(hold_ms);
            outcome = "PASS_ON_TIME";
            detail = "在 " + std::to_string(hold_ms) + "ms 窗口内持续保持稳定 (" + actual_str + ")";
        }
    } else {
        passed = checkOnce(spec, actual_str, expected_str, detail);
        outcome = passed ? "PASS_ON_TIME" : "FAIL_FUNCTIONAL";
    }

    if (cancel_flag.load()) {
        passed = false;
        late_recovered = false;
        outcome = "CANCELLED";
        if (detail.empty()) detail = "断言检查期间任务被取消";
    }

    double elapsed_ms = static_cast<double>(nowSteadyUs() - start_steady) / 1000.0;
    nlohmann::json out = {
        {"run_id", run_id},
        {"stage", stage},
        {"assertion_id", aid},
        {"name", name},
        {"mode", mode},
        {"expression", expr},
        {"passed", passed},
        {"late_recovered", late_recovered},
        {"outcome", outcome},
        {"actual_value", actual_str},
        {"expected_value", expected_str},
        {"elapsed_ms", elapsed_ms},
        {"detail", detail},
        {"timestamp_ms", nowEpochMs()}
    };
    if (hold_required_ms > 0.0) {
        out["hold_required_ms"] = hold_required_ms;
        out["hold_achieved_ms"] = hold_achieved_ms;
    }
    return out;
}

}  // namespace thesis
