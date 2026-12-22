#include "center/assertion_evaluator.hpp"
#include <cmath>
#include <set>
#include <sstream>
#include <thread>
#include "common/time_utils.hpp"

namespace thesis {

namespace {

std::string jsonToDisplayStr(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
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
    if (path.rfind("/root/", 0) == 0) {
        std::string rest = path.substr(6);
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

bool AssertionEvaluator::checkOnce(const nlohmann::json& spec,
                                   std::string& actual_str,
                                   std::string& expected_str,
                                   std::string& reason) {
    const std::string path = spec.value("path", "");
    const std::string op = spec.value("op", "==");
    const nlohmann::json expected = spec.contains("expected") ? spec["expected"] : nlohmann::json(true);

    // Refresh owner node(s) before reading so value is live
    std::set<std::string> nodes_to_refresh;
    std::string n1 = extractOwnerNodeFromPath(path);
    if (!n1.empty()) nodes_to_refresh.insert(n1);
    if (expected.is_object() && expected.contains("ref_path")) {
        std::string n2 = extractOwnerNodeFromPath(expected.value("ref_path", ""));
        if (!n2.empty()) nodes_to_refresh.insert(n2);
    }
    for (const auto& nn : nodes_to_refresh) {
        dispatcher_.refreshNodeSnapshot(nn);
    }

    auto actual_opt = global_tree_.readGlobalValue(path);
    if (!actual_opt.has_value()) {
        actual_str = "<未找到路径值>";
        expected_str = jsonToDisplayStr(expected);
        reason = "资源路径无返回值: " + path;
        return false;
    }

    actual_str = jsonToDisplayStr(*actual_opt);

    // Cross-node reference comparison (e.g. CRMS fused coord vs Simulator Truth coord!)
    if (op == "abs_diff_le" || (expected.is_object() && expected.contains("ref_path"))) {
        std::string ref_path = expected.value("ref_path", "");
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

    reason = ok ? ("断言满足 (" + actual_str + " " + op + " " + expected_str + ")")
                : ("断言未满足 (实测=" + actual_str + ", 期望 " + op + " " + expected_str + ")");
    return ok;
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
    const int64_t poll_ms = std::max<int64_t>(150, spec.value("poll_ms", 350));

    std::string expr = path + " " + op + " " +
                       (spec.contains("expected") ? spec["expected"].dump() : "true");
    if (mode == "within") {
        expr += " [限时 " + std::to_string(spec.value("within_ms", 5000)) + "ms]";
    } else if (mode == "hold") {
        expr += " [保持 " + std::to_string(spec.value("hold_ms", 2000)) + "ms]";
    }

    const int64_t start_steady = nowSteadyUs();
    std::string actual_str, expected_str, detail;
    bool passed = false;

    if (mode == "within") {
        const int64_t within_ms = spec.value("within_ms", 5000);
        const int64_t deadline = nowSteadyMs() + within_ms;
        while (!cancel_flag.load()) {
            if (checkOnce(spec, actual_str, expected_str, detail)) {
                passed = true;
                break;
            }
            if (nowSteadyMs() >= deadline) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(poll_ms));
        }
        if (!passed && !cancel_flag.load()) {
            detail = "响应超时 (" + std::to_string(within_ms) + "ms 内未满足): " + detail;
        }
    } else if (mode == "hold") {
        const int64_t hold_ms = spec.value("hold_ms", 2000);
        const int64_t deadline = nowSteadyMs() + hold_ms;
        passed = true;
        while (!cancel_flag.load()) {
            if (!checkOnce(spec, actual_str, expected_str, detail)) {
                passed = false;
                detail = "持续稳定检查中断: " + detail;
                break;
            }
            if (nowSteadyMs() >= deadline) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(poll_ms));
        }
        if (cancel_flag.load()) passed = false;
        if (passed) {
            detail = "在 " + std::to_string(hold_ms) + "ms 窗口内持续保持稳定 (" + actual_str + ")";
        }
    } else {
        passed = checkOnce(spec, actual_str, expected_str, detail);
    }

    double elapsed_ms = static_cast<double>(nowSteadyUs() - start_steady) / 1000.0;
    return {
        {"run_id", run_id},
        {"stage", stage},
        {"assertion_id", aid},
        {"name", name},
        {"mode", mode},
        {"expression", expr},
        {"passed", passed},
        {"actual_value", actual_str},
        {"expected_value", expected_str},
        {"elapsed_ms", elapsed_ms},
        {"detail", detail},
        {"timestamp_ms", nowEpochMs()}
    };
}

}  // namespace thesis
