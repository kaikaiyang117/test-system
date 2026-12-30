#include "center/metric_analyzer.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>
#include "common/logger.hpp"
#include "common/path_resolver.hpp"

namespace thesis {

namespace {

struct TimedValue {
    int64_t timestamp_ms = 0;
    int64_t elapsed_run_ms = 0;
    double value = 0.0;
};

struct ErrorSamplePoint {
    int64_t timestamp_ms = 0;
    int64_t elapsed_run_ms = 0;
    double error_m = 0.0;
    std::string host_node;
};

double round3(double v) {
    return std::round(v * 1000.0) / 1000.0;
}

std::string formatDouble3(double v) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3) << round3(v);
    return oss.str();
}

std::string formatDouble1(double v) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << (std::round(v * 10.0) / 10.0);
    return oss.str();
}

std::string asciiToLower(std::string s) {
    for (char& ch : s) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return s;
}

const nlohmann::json& unwrapCellJson(const nlohmann::json& cell) {
    if (cell.is_object() && cell.contains("value")) {
        return cell["value"];
    }
    return cell;
}

bool parseJsonDoubleValue(const nlohmann::json& raw, double& out) {
    const nlohmann::json& v = unwrapCellJson(raw);
    if (v.is_number()) {
        out = v.get<double>();
        return std::isfinite(out);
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
            std::size_t pos = 0;
            const double d = std::stod(s, &pos);
            if (pos == s.size() && std::isfinite(d)) {
                out = d;
                return true;
            }
        } catch (...) {
        }
    }
    return false;
}

bool parseJsonInt64Value(const nlohmann::json& raw, int64_t& out) {
    const nlohmann::json& v = unwrapCellJson(raw);
    if (v.is_number_integer()) {
        out = v.get<int64_t>();
        return true;
    }
    if (v.is_number_unsigned()) {
        out = static_cast<int64_t>(v.get<uint64_t>());
        return true;
    }
    if (v.is_number_float()) {
        const double d = v.get<double>();
        if (std::isfinite(d)) {
            out = static_cast<int64_t>(std::llround(d));
            return true;
        }
    }
    if (v.is_string()) {
        try {
            std::size_t pos = 0;
            const long long parsed = std::stoll(v.get<std::string>(), &pos);
            if (pos == v.get<std::string>().size()) {
                out = static_cast<int64_t>(parsed);
                return true;
            }
        } catch (...) {
        }
    }
    return false;
}

std::string jsonStringOr(const nlohmann::json& obj,
                         const std::string& key,
                         const std::string& def = "") {
    if (!obj.is_object() || !obj.contains(key) || obj[key].is_null()) return def;
    const nlohmann::json& v = unwrapCellJson(obj[key]);
    if (v.is_string()) return v.get<std::string>();
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_unsigned()) return std::to_string(v.get<uint64_t>());
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    return def;
}

double jsonDoubleOr(const nlohmann::json& obj, const std::string& key, double def) {
    if (!obj.is_object() || !obj.contains(key) || obj[key].is_null()) return def;
    double val = 0.0;
    return parseJsonDoubleValue(obj[key], val) ? val : def;
}

int64_t jsonInt64Or(const nlohmann::json& obj, const std::string& key, int64_t def) {
    if (!obj.is_object() || !obj.contains(key) || obj[key].is_null()) return def;
    int64_t val = 0;
    return parseJsonInt64Value(obj[key], val) ? val : def;
}

bool extractNumericSample(const nlohmann::json& sample, double& out) {
    if (sample.contains("numeric_value") && sample["numeric_value"].is_number()) {
        out = sample["numeric_value"].get<double>();
        return std::isfinite(out);
    }
    if (sample.contains("value_text") && sample["value_text"].is_string()) {
        const std::string s = sample["value_text"].get<std::string>();
        if (s == "true") {
            out = 1.0;
            return true;
        }
        if (s == "false") {
            out = 0.0;
            return true;
        }
        try {
            std::size_t pos = 0;
            double d = std::stod(s, &pos);
            if (pos == s.size() && std::isfinite(d)) {
                out = d;
                return true;
            }
        } catch (...) {
        }
    }
    return false;
}

std::optional<TimedValue> findNearestWithinMs(const std::vector<TimedValue>& sorted_series,
                                              int64_t target_ts,
                                              int64_t max_diff_ms) {
    if (sorted_series.empty()) return std::nullopt;
    auto it = std::lower_bound(
        sorted_series.begin(), sorted_series.end(), target_ts,
        [](const TimedValue& tv, int64_t ts) { return tv.timestamp_ms < ts; });

    std::optional<TimedValue> best;
    int64_t best_diff = max_diff_ms + 1;

    if (it != sorted_series.end()) {
        int64_t diff = std::llabs(it->timestamp_ms - target_ts);
        if (diff <= max_diff_ms && diff < best_diff) {
            best = *it;
            best_diff = diff;
        }
    }
    if (it != sorted_series.begin()) {
        auto prev = std::prev(it);
        int64_t diff = std::llabs(prev->timestamp_ms - target_ts);
        if (diff <= max_diff_ms && diff < best_diff) {
            best = *prev;
            best_diff = diff;
        }
    }
    return best;
}

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() &&
           s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool pathMatchesAnyPattern(const std::string& path, const std::vector<std::string>& patterns) {
    for (const auto& pat : patterns) {
        if (!pat.empty() && path.find(pat) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool assertionIndicatesFlagOne(const nlohmann::json& ares, const std::string& attr_leaf) {
    if (!ares.value("passed", false)) return false;
    const std::string expr = ares.value("expression", "");
    if (expr.find(attr_leaf) == std::string::npos) return false;
    const std::string zero_pat1 = attr_leaf + " == 0";
    const std::string zero_pat2 = attr_leaf + " = 0";
    if (expr.find(zero_pat1) != std::string::npos || expr.find(zero_pat2) != std::string::npos) {
        return false;
    }
    const std::string pos_pat1 = attr_leaf + " == 1";
    const std::string pos_pat2 = attr_leaf + " >= 1";
    const std::string pos_pat3 = attr_leaf + " = 1";
    if (expr.find(pos_pat1) != std::string::npos ||
        expr.find(pos_pat2) != std::string::npos ||
        expr.find(pos_pat3) != std::string::npos) {
        return true;
    }
    return ares.value("expected_value", "") == "1" && ares.value("actual_value", "") == "1";
}

void evaluateSpatialError2DRule(
    const nlohmann::json& rule,
    const std::string& run_id,
    int64_t run_start_ms,
    const nlohmann::json& all_samples,
    std::unordered_map<std::string, std::vector<TimedValue>>& by_path,
    SqliteStore& store,
    std::vector<nlohmann::json>& metrics_to_save) {
    const std::string truth_x_path = rule.value("truth_x_path", "");
    const std::string truth_y_path = rule.value("truth_y_path", "");
    if (truth_x_path.empty() || truth_y_path.empty()) return;

    auto it_tx = by_path.find(truth_x_path);
    auto it_ty = by_path.find(truth_y_path);
    if (it_tx == by_path.end() || it_ty == by_path.end() ||
        it_tx->second.empty() || it_ty->second.empty()) {
        return;
    }
    const auto& truth_east = it_tx->second;
    const auto& truth_north = it_ty->second;

    const std::string name_prefix = rule.value("name_prefix", "二维定位");
    const std::string unit = rule.value("unit", "m");
    const std::string derived_path = rule.value(
        "derived_sample_path", "/root/中心评估指标/" + name_prefix + "定位误差" + unit);
    const int64_t pair_window_ms = std::max<int64_t>(50, rule.value("pair_window_ms", int64_t{600}));
    const int64_t min_dedup_ms = std::max<int64_t>(0, rule.value("min_dedup_interval_ms", int64_t{40}));

    std::vector<ErrorSamplePoint> raw_error_points;
    std::set<std::string> active_hosts;

    if (rule.contains("candidate_sources") && rule["candidate_sources"].is_array()) {
        for (const auto& src : rule["candidate_sources"]) {
            if (!src.is_object()) continue;
            const std::string fnode = src.value("node", "");
            const std::string p_east = src.value("x_path", "");
            const std::string p_north = src.value("y_path", "");
            const std::string p_valid = src.value("valid_path", "");
            const double valid_target = src.value("valid_value", 1.0);
            if (p_east.empty() || p_north.empty()) continue;

            auto it_fx = by_path.find(p_east);
            auto it_fy = by_path.find(p_north);
            if (it_fx == by_path.end() || it_fy == by_path.end() ||
                it_fx->second.empty() || it_fy->second.empty()) {
                continue;
            }
            const auto& fus_east = it_fx->second;
            const auto& fus_north = it_fy->second;
            const std::vector<TimedValue>* fus_valid = nullptr;
            if (!p_valid.empty()) {
                auto it_fv = by_path.find(p_valid);
                if (it_fv != by_path.end() && !it_fv->second.empty()) {
                    fus_valid = &it_fv->second;
                }
            }

            for (const auto& fe : fus_east) {
                auto fn = findNearestWithinMs(fus_north, fe.timestamp_ms, pair_window_ms);
                if (!fn.has_value()) continue;

                const bool non_zero_coords =
                    (std::fabs(fe.value) > 1e-6 || std::fabs(fn->value) > 1e-6);
                if (fus_valid != nullptr) {
                    auto est = findNearestWithinMs(*fus_valid, fe.timestamp_ms, pair_window_ms);
                    if (!est.has_value() || std::fabs(est->value - valid_target) >= 1e-6) continue;
                    if (!non_zero_coords) continue;
                } else {
                    if (!non_zero_coords) continue;
                }

                auto te = findNearestWithinMs(truth_east, fe.timestamp_ms, pair_window_ms);
                auto tn = findNearestWithinMs(truth_north, fe.timestamp_ms, pair_window_ms);
                if (!te.has_value() || !tn.has_value()) continue;

                // Skip uninitialized/post-stop (0, 0) truth snapshots when target is out in active workspace
                if (std::fabs(te->value) < 1e-6 && std::fabs(tn->value) < 1e-6 &&
                    (std::fabs(fe.value) > 50.0 || std::fabs(fn->value) > 50.0)) {
                    continue;
                }

                const double err_m = std::hypot(fe.value - te->value, fn->value - tn->value);
                if (!std::isfinite(err_m)) continue;

                raw_error_points.push_back({
                    fe.timestamp_ms,
                    fe.elapsed_run_ms,
                    err_m,
                    fnode.empty() ? "被测节点" : fnode
                });
                active_hosts.insert(fnode.empty() ? "被测节点" : fnode);
            }
        }
    }

    std::sort(raw_error_points.begin(), raw_error_points.end(),
              [](const ErrorSamplePoint& a, const ErrorSamplePoint& b) {
                  return a.timestamp_ms < b.timestamp_ms;
              });

    std::vector<ErrorSamplePoint> error_points;
    error_points.reserve(raw_error_points.size());
    for (const auto& pt : raw_error_points) {
        if (!error_points.empty() && min_dedup_ms > 0 &&
            (pt.timestamp_ms - error_points.back().timestamp_ms) < min_dedup_ms) {
            continue;
        }
        error_points.push_back(pt);
    }

    if (error_points.empty()) return;

    std::vector<nlohmann::json> derived_samples;
    derived_samples.reserve(error_points.size());

    double sum_err = 0.0;
    double sum_sq = 0.0;
    double max_err = 0.0;

    for (const auto& pt : error_points) {
        sum_err += pt.error_m;
        sum_sq += pt.error_m * pt.error_m;
        max_err = std::max(max_err, pt.error_m);

        const int64_t elapsed = (run_start_ms > 0 && pt.timestamp_ms >= run_start_ms)
                                    ? (pt.timestamp_ms - run_start_ms)
                                    : pt.elapsed_run_ms;
        const double rounded = round3(pt.error_m);
        derived_samples.push_back({
            {"run_id", run_id},
            {"stage", "测试执行"},
            {"node_name", "中心评估指标"},
            {"metric_path", derived_path},
            {"timestamp_ms", pt.timestamp_ms},
            {"elapsed_run_ms", elapsed},
            {"value_text", formatDouble3(rounded)},
            {"numeric_value", rounded}
        });
    }

    bool already_persisted = false;
    for (const auto& s : all_samples) {
        if (s.value("node_name", "") == "中心评估指标" &&
            s.value("metric_path", "") == derived_path) {
            already_persisted = true;
            break;
        }
    }
    if (!already_persisted) {
        store.insertSampleBatch(derived_samples);
    }

    const std::size_t n = error_points.size();
    const double mae = sum_err / static_cast<double>(n);
    const double rmse = std::sqrt(sum_sq / static_cast<double>(n));

    std::string host_desc;
    for (const auto& h : active_hosts) {
        if (!host_desc.empty()) host_desc += "+";
        host_desc += h;
    }

    const std::string rmse_name = rule.value("rmse_metric_name", name_prefix + "定位RMSE");
    const std::string mae_name = rule.value("mae_metric_name", name_prefix + "平均误差MAE");
    const std::string max_name = rule.value("max_metric_name", name_prefix + "最大误差Max");
    const std::string count_name = rule.value("count_metric_name", name_prefix + "配对样本数");
    const std::string count_unit = rule.value("count_unit", "点");

    metrics_to_save.push_back({
        {"metric_name", rmse_name},
        {"metric_value", round3(rmse)},
        {"unit", unit},
        {"detail", "融合节点(" + host_desc + ")相对客观真值平面均方根定位误差 (配对 " +
                   std::to_string(n) + " 点)"}
    });
    metrics_to_save.push_back({
        {"metric_name", mae_name},
        {"metric_value", round3(mae)},
        {"unit", unit},
        {"detail", "融合节点(" + host_desc + ")相对客观真值平均欧氏距离误差"}
    });
    metrics_to_save.push_back({
        {"metric_name", max_name},
        {"metric_value", round3(max_err)},
        {"unit", unit},
        {"detail", name_prefix + "稳定期峰值平面欧氏定位误差"}
    });
    metrics_to_save.push_back({
        {"metric_name", count_name},
        {"metric_value", static_cast<double>(n)},
        {"unit", count_unit},
        {"detail", "时间戳差值 <= " + std::to_string(pair_window_ms) + "ms 的有效观测与真值配对样本数"}
    });
}

void evaluateFaultRecoveryLatencyRule(
    const nlohmann::json& rule,
    const nlohmann::json& step_logs,
    const nlohmann::json& assertion_results,
    const std::unordered_map<std::string, std::vector<TimedValue>>& by_path,
    std::vector<nlohmann::json>& metrics_to_save) {
    std::vector<std::string> fault_patterns;
    if (rule.contains("fault_action_patterns") && rule["fault_action_patterns"].is_array()) {
        for (const auto& p : rule["fault_action_patterns"]) {
            if (p.is_string()) fault_patterns.push_back(p.get<std::string>());
        }
    }
    if (fault_patterns.empty()) {
        fault_patterns = {"/测试站组件/网络链路控制/注入", "/测试站组件/网络链路控制/暂停", "/故障注入控制/注入", "/故障注入控制/暂停"};
    }

    std::vector<std::string> fallback_patterns;
    if (rule.contains("fallback_fault_patterns") && rule["fallback_fault_patterns"].is_array()) {
        for (const auto& p : rule["fallback_fault_patterns"]) {
            if (p.is_string()) fallback_patterns.push_back(p.get<std::string>());
        }
    }

    auto isBusinessPhase = [](const std::string& stg) -> bool {
        return !stg.empty() && stg != "环境准备" && stg != "setup" &&
               stg != "环境清理" && stg != "cleanup";
    };
    auto isCleanupOrRestorePath = [](const std::string& tpath) -> bool {
        return tpath.find("/清除") != std::string::npos ||
               tpath.find("/恢复") != std::string::npos;
    };

    auto isExplicitFault = [&](const nlohmann::json& step) -> bool {
        if (!step.value("ok", false)) return false;
        const std::string tpath = step.value("target_path", "");
        if (isCleanupOrRestorePath(tpath)) return false;
        if (step.value("action_type", "") == "fault") return true;
        return pathMatchesAnyPattern(tpath, fault_patterns);
    };
    auto isFallbackFault = [&](const nlohmann::json& step) -> bool {
        if (!step.value("ok", false)) return false;
        const std::string tpath = step.value("target_path", "");
        if (isCleanupOrRestorePath(tpath)) return false;
        return pathMatchesAnyPattern(tpath, fallback_patterns);
    };

    const nlohmann::json* anchor_fault = nullptr;
    auto pickEarliestAnchor = [&](bool require_exec_stage, bool explicit_only) {
        for (const auto& st : step_logs) {
            if (!st.is_object()) continue;
            if (require_exec_stage && !isBusinessPhase(st.value("stage", ""))) continue;
            const bool match = explicit_only ? isExplicitFault(st) : isFallbackFault(st);
            if (!match) continue;
            const int64_t end_ms = st.value("end_epoch_ms", int64_t{0});
            if (end_ms <= 0) continue;
            if (!anchor_fault || end_ms < anchor_fault->value("end_epoch_ms", std::numeric_limits<int64_t>::max())) {
                anchor_fault = &st;
            }
        }
    };

    pickEarliestAnchor(true, true);
    if (!anchor_fault) pickEarliestAnchor(false, true);
    if (!anchor_fault && !fallback_patterns.empty()) pickEarliestAnchor(true, false);
    if (!anchor_fault && !fallback_patterns.empty()) pickEarliestAnchor(false, false);

    if (anchor_fault == nullptr) return;

    int64_t raw_fault_eff = anchor_fault->value("stimulus_effective_epoch_ms", int64_t{0});
    if (raw_fault_eff <= 0) {
        raw_fault_eff = anchor_fault->value("source_end_epoch_ms", int64_t{0});
    }
    if (raw_fault_eff <= 0) {
        raw_fault_eff = anchor_fault->value("end_epoch_ms", int64_t{0});
    }
    // Prefer calibrated t_in_src_ms recorded on assertions explicitly anchored `after <fault_step_id>`
    const std::string af_sid = anchor_fault->value("step_id", "");
    const std::string af_pid = anchor_fault->value("parent_step_id", "");
    for (const auto& ar : assertion_results) {
        if (!ar.is_object()) continue;
        const std::string a_after = ar.value("after_step_id", "");
        const int64_t a_tin = ar.value("t_in_src_ms", int64_t{0});
        if (a_tin > 0 && (!a_after.empty()) && (a_after == af_sid || (!af_pid.empty() && a_after == af_pid))) {
            raw_fault_eff = a_tin;
            break;
        }
    }
    const int64_t t_fault = raw_fault_eff;
    const int64_t t_fault_start = anchor_fault->value("source_start_epoch_ms", int64_t{0}) > 0
        ? anchor_fault->value("source_start_epoch_ms", int64_t{0})
        : anchor_fault->value("start_epoch_ms", t_fault);
    const std::string fault_step_id = anchor_fault->value("step_id", "FAULT");

    auto findEarliestFlagOne = [&](const std::string& attr_leaf) -> std::optional<int64_t> {
        if (attr_leaf.empty()) return std::nullopt;
        std::optional<int64_t> best_ge;
        std::optional<int64_t> best_during;
        const std::string suffix = "/" + attr_leaf;

        for (const auto& [mpath, series] : by_path) {
            if (!endsWith(mpath, suffix)) continue;
            for (const auto& pt : series) {
                if (std::fabs(pt.value - 1.0) >= 1e-6) continue;
                if (pt.timestamp_ms >= t_fault) {
                    if (!best_ge || pt.timestamp_ms < *best_ge) best_ge = pt.timestamp_ms;
                } else if (pt.timestamp_ms >= t_fault_start) {
                    if (!best_during || pt.timestamp_ms < *best_during) best_during = pt.timestamp_ms;
                }
            }
        }

        for (const auto& ares : assertion_results) {
            if (!ares.is_object() || !assertionIndicatesFlagOne(ares, attr_leaf)) continue;
            const int64_t onset_ts = ares.value("first_onset_src_ms", int64_t{0});
            const int64_t ts = onset_ts > 0 ? onset_ts : ares.value("timestamp_ms", int64_t{0});
            if (ts <= 0) continue;
            if (ts >= t_fault) {
                if (!best_ge || ts < *best_ge) best_ge = ts;
            } else if (ts >= t_fault_start) {
                if (!best_during || ts < *best_during) best_during = ts;
            }
        }

        return best_ge.has_value() ? best_ge : best_during;
    };

    const std::string detect_suffix = rule.value("detect_attr_suffix", "");
    const std::string recovery_suffix = rule.value("recovery_attr_suffix", "");
    const std::string detect_metric = rule.value("detect_metric_name", "故障检出耗时");
    const std::string recovery_metric = rule.value("recovery_metric_name", "替补接管恢复耗时");
    const std::string recovery_label = rule.value("recovery_label", recovery_suffix);
    const std::string unit = rule.value("unit", "ms");

    const auto t_detect = findEarliestFlagOne(detect_suffix);
    const auto t_recover = findEarliestFlagOne(recovery_suffix);

    if (t_detect.has_value()) {
        const int64_t dt_detect_ms = std::max<int64_t>(0, *t_detect - t_fault);
        metrics_to_save.push_back({
            {"metric_name", detect_metric},
            {"metric_value", static_cast<double>(dt_detect_ms)},
            {"unit", unit},
            {"detail", "故障步骤 [" + fault_step_id + "] 生效至" + detect_suffix + "首次置 1 的响应耗时"}
        });
    }

    if (t_recover.has_value()) {
        int64_t eff_recover = *t_recover;
        if (t_detect.has_value() && eff_recover < *t_detect) {
            eff_recover = *t_detect;
        }
        const int64_t dt_recover_ms = std::max<int64_t>(0, eff_recover - t_fault);
        metrics_to_save.push_back({
            {"metric_name", recovery_metric},
            {"metric_value", static_cast<double>(dt_recover_ms)},
            {"unit", unit},
            {"detail", "故障步骤 [" + fault_step_id + "] 生效至 " + recovery_label + " 首次置 1 的总恢复耗时"}
        });
    }
}

struct PlatformPoseSample {
    int64_t timestamp_ms = 0;
    double east_m = 0.0;
    double north_m = 0.0;
    double heading_deg = 0.0;
    bool has_heading = false;
    std::string status;
};

struct EscortCandidateSeries {
    std::string platform_name;
    std::vector<PlatformPoseSample> samples;
};

struct EscortSlotSpec {
    std::string slot_name;
    double desired_east_m = 0.0;
    double desired_north_m = 0.0;
    std::string status_col;
    std::set<std::string> exclude_statuses_lower;
    std::vector<EscortCandidateSeries> candidates;
};

struct SlotTickEval {
    double radial_error_m = 0.0;
    double tangential_error_m = 0.0;
    double position_error_m = 0.0;
    double bearing_error_deg = 0.0;
    bool in_band = false;
    std::string platform_name;
};

struct AlignedFormationTick {
    int64_t timestamp_ms = 0;
    double max_position_error_m = 0.0;
    bool all_in_band = false;
    std::vector<SlotTickEval> slot_evals;
};

double wrappedAngleDiffDeg(double rad_a, double rad_b) {
    constexpr double kRadToDeg = 180.0 / 3.14159265358979323846;
    double diff_deg = std::fabs((rad_a - rad_b) * kRadToDeg);
    diff_deg = std::fmod(diff_deg, 360.0);
    if (diff_deg > 180.0) {
        diff_deg = 360.0 - diff_deg;
    }
    return diff_deg;
}

double interpolateHeadingDeg(double h0_deg, double h1_deg, double alpha) {
    double diff = std::fmod(h1_deg - h0_deg, 360.0);
    if (diff > 180.0) {
        diff -= 360.0;
    } else if (diff < -180.0) {
        diff += 360.0;
    }
    double out = std::fmod(h0_deg + alpha * diff, 360.0);
    if (out < 0.0) {
        out += 360.0;
    }
    return out;
}

bool extractRowTimestampMs(const nlohmann::json& item,
                           const nlohmann::json& row,
                           int64_t& ts_out) {
    int64_t src_ts = 0;
    const bool has_item_src =
        item.is_object() && item.contains("source_timestamp_ms") &&
        !item["source_timestamp_ms"].is_null() &&
        parseJsonInt64Value(item["source_timestamp_ms"], src_ts);
    int64_t col_ts = 0;
    const bool has_item_col =
        item.is_object() && item.contains("collect_timestamp_ms") &&
        !item["collect_timestamp_ms"].is_null() &&
        parseJsonInt64Value(item["collect_timestamp_ms"], col_ts);

    if (has_item_src) {
        if (src_ts > 0) {
            ts_out = src_ts;
            return true;
        }
        if (src_ts == 0) {
            ts_out = (has_item_col && col_ts > 0) ? col_ts : 0;
            return true;
        }
    }
    if (has_item_col && col_ts >= 0) {
        ts_out = col_ts;
        return true;
    }

    for (const char* key : {"timestamp_ms", "sim_time_ms"}) {
        int64_t v = 0;
        if (item.is_object() && item.contains(key) && !item[key].is_null() &&
            parseJsonInt64Value(item[key], v) && v >= 0) {
            ts_out = v;
            return true;
        }
    }

    for (const char* key : {"source_timestamp_ms", "timestamp_ms", "sim_time_ms", "仿真时间ms", "collect_timestamp_ms"}) {
        int64_t v = 0;
        if (row.is_object() && row.contains(key) && !row[key].is_null() &&
            parseJsonInt64Value(row[key], v) && v >= 0) {
            ts_out = v;
            return true;
        }
    }
    return false;
}

void normalizePoseSeries(std::vector<PlatformPoseSample>& series) {
    if (series.empty()) return;
    constexpr int64_t kEpochDomainThresholdMs = 100000000000LL;
    int64_t max_ts = 0;
    for (const auto& pt : series) {
        max_ts = std::max(max_ts, pt.timestamp_ms);
    }
    if (max_ts >= kEpochDomainThresholdMs) {
        series.erase(
            std::remove_if(series.begin(), series.end(),
                           [](const PlatformPoseSample& pt) { return pt.timestamp_ms <= 0; }),
            series.end());
    }
    std::stable_sort(series.begin(), series.end(),
                     [](const PlatformPoseSample& a, const PlatformPoseSample& b) {
                         return a.timestamp_ms < b.timestamp_ms;
                     });
    std::vector<PlatformPoseSample> deduped;
    deduped.reserve(series.size());
    for (const auto& pt : series) {
        if (!deduped.empty() && deduped.back().timestamp_ms == pt.timestamp_ms) {
            deduped.back() = pt;
        } else {
            deduped.push_back(pt);
        }
    }
    series = std::move(deduped);
}

bool isStatusExcluded(const std::string& status,
                      const std::set<std::string>& excluded_lower) {
    if (status.empty() || excluded_lower.empty()) return false;
    return excluded_lower.count(asciiToLower(status)) > 0;
}

std::optional<PlatformPoseSample> queryPoseAtTick(
    const std::vector<PlatformPoseSample>& series,
    int64_t target_ts,
    int64_t pair_window_ms,
    const std::set<std::string>& excluded_lower,
    bool interpolate) {
    if (series.empty()) return std::nullopt;

    auto it = std::lower_bound(
        series.begin(), series.end(), target_ts,
        [](const PlatformPoseSample& s, int64_t ts) { return s.timestamp_ms < ts; });

    if (it != series.end() && it->timestamp_ms == target_ts) {
        if (isStatusExcluded(it->status, excluded_lower)) return std::nullopt;
        return *it;
    }

    if (it == series.begin()) {
        if ((it->timestamp_ms - target_ts) <= pair_window_ms &&
            !isStatusExcluded(it->status, excluded_lower)) {
            return *it;
        }
        return std::nullopt;
    }

    if (it == series.end()) {
        const auto& back = series.back();
        if ((target_ts - back.timestamp_ms) <= pair_window_ms &&
            !isStatusExcluded(back.status, excluded_lower)) {
            return back;
        }
        return std::nullopt;
    }

    const auto prev = std::prev(it);
    const int64_t span_ms = it->timestamp_ms - prev->timestamp_ms;
    const int64_t diff_prev = target_ts - prev->timestamp_ms;
    const int64_t diff_next = it->timestamp_ms - target_ts;

    // A raw telemetry gap exceeding pair_window_ms must not be bridged across intermediate ticks
    if (span_ms > pair_window_ms) {
        return std::nullopt;
    }

    const bool prev_excl = isStatusExcluded(prev->status, excluded_lower);
    const bool next_excl = isStatusExcluded(it->status, excluded_lower);
    if (prev_excl && next_excl) {
        return std::nullopt;
    }
    if (prev_excl || next_excl) {
        if (diff_prev <= diff_next) {
            return (!prev_excl && diff_prev <= pair_window_ms)
                       ? std::optional<PlatformPoseSample>(*prev)
                       : std::nullopt;
        }
        return (!next_excl && diff_next <= pair_window_ms)
                   ? std::optional<PlatformPoseSample>(*it)
                   : std::nullopt;
    }

    if (!interpolate || span_ms <= 0) {
        const auto& nearest = (diff_prev <= diff_next) ? *prev : *it;
        return (std::min(diff_prev, diff_next) <= pair_window_ms)
                   ? std::optional<PlatformPoseSample>(nearest)
                   : std::nullopt;
    }

    const double alpha = static_cast<double>(diff_prev) / static_cast<double>(span_ms);
    PlatformPoseSample out;
    out.timestamp_ms = target_ts;
    out.east_m = prev->east_m + alpha * (it->east_m - prev->east_m);
    out.north_m = prev->north_m + alpha * (it->north_m - prev->north_m);
    if (prev->has_heading && it->has_heading) {
        out.heading_deg = interpolateHeadingDeg(prev->heading_deg, it->heading_deg, alpha);
        out.has_heading = true;
    } else if (prev->has_heading || it->has_heading) {
        out.heading_deg = prev->has_heading ? prev->heading_deg : it->heading_deg;
        out.has_heading = true;
    }
    out.status = (diff_prev <= diff_next) ? prev->status : it->status;
    return out;
}

std::unordered_map<std::string, std::vector<TimedValue>> indexNumericSamplesByPath(
    const nlohmann::json& all_samples) {
    std::unordered_map<std::string, std::vector<TimedValue>> by_path;
    if (!all_samples.is_array()) return by_path;
    for (const auto& s : all_samples) {
        if (!s.is_object()) continue;
        if (jsonStringOr(s, "node_name", "") == "中心评估指标") continue;
        const std::string mpath = jsonStringOr(s, "metric_path", "");
        if (mpath.empty()) continue;
        double val = 0.0;
        if (!extractNumericSample(s, val)) continue;
        by_path[mpath].push_back({
            jsonInt64Or(s, "timestamp_ms", int64_t{0}),
            jsonInt64Or(s, "elapsed_run_ms", int64_t{0}),
            val
        });
    }
    for (auto& [_, vec] : by_path) {
        std::sort(vec.begin(), vec.end(),
                  [](const TimedValue& a, const TimedValue& b) {
                      return a.timestamp_ms < b.timestamp_ms;
                  });
    }
    return by_path;
}

std::vector<PlatformPoseSample> buildPoseSeriesFromSamplePaths(
    const std::unordered_map<std::string, std::vector<TimedValue>>& by_path,
    const std::string& x_path,
    const std::string& y_path,
    const std::string& heading_path,
    const std::string& valid_path,
    double valid_target,
    int64_t pair_window_ms) {
    std::vector<PlatformPoseSample> out;
    if (x_path.empty() || y_path.empty()) return out;
    auto it_x = by_path.find(x_path);
    auto it_y = by_path.find(y_path);
    if (it_x == by_path.end() || it_y == by_path.end() ||
        it_x->second.empty() || it_y->second.empty()) {
        return out;
    }

    const std::vector<TimedValue>* heading_vec = nullptr;
    if (!heading_path.empty()) {
        auto it_h = by_path.find(heading_path);
        if (it_h != by_path.end() && !it_h->second.empty()) {
            heading_vec = &it_h->second;
        }
    }
    const std::vector<TimedValue>* valid_vec = nullptr;
    if (!valid_path.empty()) {
        auto it_v = by_path.find(valid_path);
        if (it_v != by_path.end() && !it_v->second.empty()) {
            valid_vec = &it_v->second;
        }
    }

    out.reserve(it_x->second.size());
    for (const auto& px : it_x->second) {
        auto py = findNearestWithinMs(it_y->second, px.timestamp_ms, pair_window_ms);
        if (!py.has_value()) continue;
        if (valid_vec != nullptr) {
            auto pv = findNearestWithinMs(*valid_vec, px.timestamp_ms, pair_window_ms);
            if (!pv.has_value() || std::fabs(pv->value - valid_target) >= 1e-6) {
                continue;
            }
        }
        if (!std::isfinite(px.value) || !std::isfinite(py->value)) continue;
        PlatformPoseSample sample;
        sample.timestamp_ms = px.timestamp_ms;
        sample.east_m = px.value;
        sample.north_m = py->value;
        if (heading_vec != nullptr) {
            auto ph = findNearestWithinMs(*heading_vec, px.timestamp_ms, pair_window_ms);
            if (ph.has_value() && std::isfinite(ph->value)) {
                sample.heading_deg = ph->value;
                sample.has_heading = true;
            }
        }
        out.push_back(std::move(sample));
    }
    normalizePoseSeries(out);
    return out;
}

std::unordered_map<std::string, std::vector<PlatformPoseSample>> extractPlatformSeriesFromTableRows(
    const nlohmann::json& truth_table_rows,
    const std::string& truth_table_path,
    const std::string& platform_col,
    const std::string& east_col,
    const std::string& north_col,
    const std::string& heading_col,
    const std::string& status_col) {
    std::unordered_map<std::string, std::vector<PlatformPoseSample>> by_platform;
    if (!truth_table_rows.is_array() || platform_col.empty() || east_col.empty() || north_col.empty()) {
        return by_platform;
    }

    for (const auto& item : truth_table_rows) {
        if (!item.is_object()) continue;

        if (!truth_table_path.empty() && item.contains("table_path") && item["table_path"].is_string()) {
            const std::string item_tbl = item["table_path"].get<std::string>();
            if (!item_tbl.empty() && item_tbl != truth_table_path) {
                continue;
            }
        }

        nlohmann::json parsed_row;
        const nlohmann::json* row_ptr = &item;
        if (item.contains("row") && item["row"].is_object()) {
            row_ptr = &item["row"];
        } else if (item.contains("row_json") && item["row_json"].is_string()) {
            try {
                parsed_row = nlohmann::json::parse(item["row_json"].get<std::string>());
                if (parsed_row.is_object()) {
                    row_ptr = &parsed_row;
                }
            } catch (...) {
                continue;
            }
        }

        const nlohmann::json& row = *row_ptr;
        if (!row.is_object()) continue;

        const std::string pname = jsonStringOr(row, platform_col, "");
        if (pname.empty()) continue;

        if (!row.contains(east_col) || !row.contains(north_col)) continue;
        double east_m = 0.0;
        double north_m = 0.0;
        if (!parseJsonDoubleValue(row[east_col], east_m) ||
            !parseJsonDoubleValue(row[north_col], north_m)) {
            continue;
        }

        int64_t ts_ms = 0;
        if (!extractRowTimestampMs(item, row, ts_ms)) {
            continue;
        }

        PlatformPoseSample pose;
        pose.timestamp_ms = ts_ms;
        pose.east_m = east_m;
        pose.north_m = north_m;
        if (!heading_col.empty() && row.contains(heading_col)) {
            double hdg = 0.0;
            if (parseJsonDoubleValue(row[heading_col], hdg)) {
                pose.heading_deg = hdg;
                pose.has_heading = true;
            }
        }
        if (!status_col.empty() && row.contains(status_col)) {
            pose.status = jsonStringOr(row, status_col, "");
        }
        by_platform[pname].push_back(std::move(pose));
    }

    for (auto& [_, vec] : by_platform) {
        normalizePoseSeries(vec);
    }
    return by_platform;
}

bool isStepLogTruthyOk(const nlohmann::json& st) {
    if (!st.is_object() || !st.contains("ok") || st["ok"].is_null()) return false;
    const auto& v = st["ok"];
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number_integer()) return v.get<int64_t>() != 0;
    if (v.is_number_unsigned()) return v.get<uint64_t>() != 0;
    if (v.is_number_float()) return std::fabs(v.get<double>()) > 1e-9;
    if (v.is_string()) {
        const std::string s = asciiToLower(v.get<std::string>());
        return s == "1" || s == "true";
    }
    return false;
}

bool tryExtractReplayFrameRecords(const nlohmann::json& st, nlohmann::json& frames_out) {
    if (!isStepLogTruthyOk(st)) return false;
    const std::string key = st.contains("output_json") ? "output_json" : (st.contains("output") ? "output" : "");
    if (key.empty()) return false;
    nlohmann::json out_obj;
    if (st[key].is_object()) {
        out_obj = st[key];
    } else if (st[key].is_string()) {
        const std::string raw = st[key].get<std::string>();
        if (raw.empty()) return false;
        out_obj = nlohmann::json::parse(raw, nullptr, false);
        if (out_obj.is_discarded() || !out_obj.is_object()) return false;
    } else {
        return false;
    }
    if (!out_obj.contains("frame_records") ||
        !out_obj["frame_records"].is_array() ||
        out_obj["frame_records"].empty()) {
        return false;
    }
    frames_out = std::move(out_obj["frame_records"]);
    return true;
}

std::set<std::string> extractConfigStringSet(const nlohmann::json& rule,
                                             const std::string& array_key,
                                             const std::string& single_key) {
    std::set<std::string> out;
    if (!rule.is_object()) return out;
    if (rule.contains(array_key) && rule[array_key].is_array()) {
        for (const auto& item : rule[array_key]) {
            if (item.is_string() && !item.get<std::string>().empty()) {
                out.insert(item.get<std::string>());
            }
        }
    }
    if (rule.contains(single_key) && rule[single_key].is_string()) {
        const std::string s = rule[single_key].get<std::string>();
        if (!s.empty()) out.insert(s);
    }
    return out;
}

void evaluateOfflineReplayMetricsRule(
    const std::string& run_id,
    const nlohmann::json& rule,
    const nlohmann::json& step_logs,
    SqliteStore& store,
    std::vector<nlohmann::json>& metrics_to_save) {
    if (!step_logs.is_array() || step_logs.empty()) return;

    const std::string target_stage = jsonStringOr(rule, "stage", "测试执行");
    std::vector<nlohmann::json> replay_frame_batches;

    if (!target_stage.empty()) {
        for (const auto& st : step_logs) {
            if (!st.is_object() || st.value("stage", "") != target_stage) continue;
            nlohmann::json frames;
            if (tryExtractReplayFrameRecords(st, frames)) {
                replay_frame_batches.push_back(std::move(frames));
            }
        }
    }
    if (replay_frame_batches.empty()) {
        for (const auto& st : step_logs) {
            if (!st.is_object()) continue;
            nlohmann::json frames;
            if (tryExtractReplayFrameRecords(st, frames)) {
                replay_frame_batches.push_back(std::move(frames));
            }
        }
    }

    // Auto-skip on non-replay runs without emitting any metrics
    if (replay_frame_batches.empty()) return;

    std::map<int64_t, std::vector<int64_t>> writes_by_frame;
    std::unordered_map<int64_t, int64_t> max_write_by_sim;

    for (const auto& batch : replay_frame_batches) {
        for (const auto& rec : batch) {
            if (!rec.is_object()) continue;
            int64_t fidx = 0;
            int64_t wr_ep = 0;
            if (!rec.contains("frame_idx") || !parseJsonInt64Value(rec["frame_idx"], fidx)) continue;
            if (!rec.contains("source_write_epoch_ms") ||
                !parseJsonInt64Value(rec["source_write_epoch_ms"], wr_ep)) {
                continue;
            }
            writes_by_frame[fidx].push_back(wr_ep);

            int64_t sim_ms = 0;
            if (rec.contains("sim_time_ms") && parseJsonInt64Value(rec["sim_time_ms"], sim_ms)) {
                auto it = max_write_by_sim.find(sim_ms);
                if (it == max_write_by_sim.end()) {
                    max_write_by_sim[sim_ms] = wr_ep;
                } else {
                    it->second = std::max(it->second, wr_ep);
                }
            }
        }
    }

    if (!writes_by_frame.empty()) {
        const auto& first_vec = writes_by_frame.begin()->second;
        const auto [first_min, first_max] = std::minmax_element(first_vec.begin(), first_vec.end());
        const double startup_spread_ms = static_cast<double>(*first_max - *first_min);

        double max_all_spread_ms = 0.0;
        for (const auto& [_, vec] : writes_by_frame) {
            if (vec.empty()) continue;
            const auto [mn, mx] = std::minmax_element(vec.begin(), vec.end());
            max_all_spread_ms = std::max(max_all_spread_ms, static_cast<double>(*mx - *mn));
        }

        const std::string startup_metric_name =
            jsonStringOr(rule, "startup_spread_metric_name", "回放首帧同步极差");
        if (!startup_metric_name.empty()) {
            metrics_to_save.push_back({
                {"metric_name", startup_metric_name},
                {"metric_value", round3(startup_spread_ms)},
                {"unit", "ms"},
                {"detail", "回放节点数=" + std::to_string(replay_frame_batches.size()) +
                           ", 总帧数=" + std::to_string(writes_by_frame.size()) +
                           ", 全帧最大极差=" + formatDouble1(max_all_spread_ms) + "ms"}
            });
        }

        if (rule.contains("all_frames_max_spread_metric_name")) {
            const std::string max_spread_name =
                jsonStringOr(rule, "all_frames_max_spread_metric_name", "");
            if (!max_spread_name.empty()) {
                metrics_to_save.push_back({
                    {"metric_name", max_spread_name},
                    {"metric_value", round3(max_all_spread_ms)},
                    {"unit", "ms"},
                    {"detail", "回放节点数=" + std::to_string(replay_frame_batches.size()) +
                               ", 覆盖帧数=" + std::to_string(writes_by_frame.size())}
                });
            }
        }
    }

    const nlohmann::json all_tw_rows = store.queryTableWindowRows(run_id, "", 0, "", "", 250000);
    if (!all_tw_rows.is_array()) return;

    // Relay in-order frame count & drop/out-of-order anomaly statistics
    const std::set<std::string> relay_table_paths =
        extractConfigStringSet(rule, "relay_table_paths", "relay_table_path");
    const std::string relay_sub_id = jsonStringOr(rule, "relay_sub_id", "");
    const std::string relay_seq_col = jsonStringOr(rule, "relay_seq_col", "relay_seq");
    const std::string relay_sim_time_col = jsonStringOr(rule, "relay_sim_time_col", "sim_time_ms");
    const int64_t expected_step_ms = jsonInt64Or(rule, "relay_expected_step_ms", int64_t{1000});

    std::vector<std::pair<int64_t, int64_t>> relay_rows;
    if (!relay_table_paths.empty() || !relay_sub_id.empty()) {
        for (const auto& entry : all_tw_rows) {
            if (!entry.is_object()) continue;
            const std::string tpath = entry.value("table_path", "");
            const std::string sid = entry.value("sub_id", "");
            const bool matched =
                (!relay_table_paths.empty() && relay_table_paths.count(tpath) > 0) ||
                (!relay_sub_id.empty() && sid == relay_sub_id);
            if (!matched) continue;
            if (!entry.contains("row") || !entry["row"].is_object()) continue;
            const auto& row = entry["row"];
            int64_t seq = 0;
            int64_t sim_ms = 0;
            if (!row.contains(relay_seq_col) || !parseJsonInt64Value(row[relay_seq_col], seq)) continue;
            if (!row.contains(relay_sim_time_col) ||
                !parseJsonInt64Value(row[relay_sim_time_col], sim_ms)) {
                continue;
            }
            relay_rows.emplace_back(seq, sim_ms);
        }
    }

    if (!relay_rows.empty()) {
        int64_t inorder_frames = 1;
        int64_t drop_count = 0;
        int64_t out_of_order_count = 0;
        int64_t prev_seq = relay_rows[0].first;
        int64_t prev_sim = relay_rows[0].second;

        for (std::size_t i = 1; i < relay_rows.size(); ++i) {
            const int64_t seq_i = relay_rows[i].first;
            const int64_t sim_i = relay_rows[i].second;
            if (seq_i <= prev_seq || sim_i <= prev_sim) {
                ++out_of_order_count;
            } else {
                ++inorder_frames;
                if (seq_i > prev_seq + 1) {
                    drop_count += (seq_i - prev_seq - 1);
                } else if (expected_step_ms > 0 && sim_i > prev_sim + expected_step_ms) {
                    drop_count += ((sim_i - prev_sim) / expected_step_ms - 1);
                }
                prev_seq = seq_i;
                prev_sim = sim_i;
            }
        }

        const std::string inorder_name =
            jsonStringOr(rule, "relay_inorder_metric_name", "中继转发有效保序帧数");
        if (!inorder_name.empty()) {
            metrics_to_save.push_back({
                {"metric_name", inorder_name},
                {"metric_value", static_cast<double>(inorder_frames)},
                {"unit", "帧"},
                {"detail", "有效保序=" + std::to_string(inorder_frames) +
                           "帧, 丢帧=" + std::to_string(drop_count) +
                           ", 乱序/重复=" + std::to_string(out_of_order_count)}
            });
        }

        if (rule.contains("relay_anomaly_metric_name")) {
            const std::string anomaly_name = jsonStringOr(rule, "relay_anomaly_metric_name", "");
            if (!anomaly_name.empty()) {
                metrics_to_save.push_back({
                    {"metric_name", anomaly_name},
                    {"metric_value", static_cast<double>(drop_count + out_of_order_count)},
                    {"unit", "帧"},
                    {"detail", "丢帧=" + std::to_string(drop_count) +
                               ", 乱序/重复=" + std::to_string(out_of_order_count)}
                });
            }
        }
    }

    // Fusion median processing latency & optional reference truth localization RMSE
    const std::set<std::string> fusion_table_paths =
        extractConfigStringSet(rule, "fusion_table_paths", "fusion_table_path");
    const std::string fusion_sub_id = jsonStringOr(rule, "fusion_sub_id", "");
    const std::string fusion_sim_time_col = jsonStringOr(rule, "fusion_sim_time_col", "sim_time_ms");
    const std::string fusion_east_col = jsonStringOr(rule, "fusion_east_col", "east_m");
    const std::string fusion_north_col = jsonStringOr(rule, "fusion_north_col", "north_m");

    struct DedupFusionEntry {
        int64_t sim_time_ms = 0;
        int64_t collect_timestamp_ms = 0;
        bool has_coords = false;
        double east_m = 0.0;
        double north_m = 0.0;
    };
    std::vector<DedupFusionEntry> dedup_fusion;
    std::set<int64_t> seen_fusion_sim;

    if (!fusion_table_paths.empty() || !fusion_sub_id.empty()) {
        for (const auto& entry : all_tw_rows) {
            if (!entry.is_object()) continue;
            const std::string tpath = entry.value("table_path", "");
            const std::string sid = entry.value("sub_id", "");
            const bool matched =
                (!fusion_table_paths.empty() && fusion_table_paths.count(tpath) > 0) ||
                (!fusion_sub_id.empty() && sid == fusion_sub_id);
            if (!matched) continue;
            if (!entry.contains("row") || !entry["row"].is_object()) continue;
            const auto& row = entry["row"];
            int64_t sim_ms = 0;
            if (!row.contains(fusion_sim_time_col) ||
                !parseJsonInt64Value(row[fusion_sim_time_col], sim_ms)) {
                continue;
            }
            if (!seen_fusion_sim.insert(sim_ms).second) {
                continue;
            }

            DedupFusionEntry item;
            item.sim_time_ms = sim_ms;
            item.collect_timestamp_ms = jsonInt64Or(
                entry, "collect_timestamp_ms", jsonInt64Or(entry, "source_timestamp_ms", int64_t{0}));
            double east_val = 0.0;
            double north_val = 0.0;
            if (row.contains(fusion_east_col) && row.contains(fusion_north_col) &&
                parseJsonDoubleValue(row[fusion_east_col], east_val) &&
                parseJsonDoubleValue(row[fusion_north_col], north_val)) {
                item.has_coords = true;
                item.east_m = east_val;
                item.north_m = north_val;
            }
            dedup_fusion.push_back(item);
        }
    }

    if (!dedup_fusion.empty()) {
        std::vector<double> latencies;
        latencies.reserve(dedup_fusion.size());
        for (const auto& item : dedup_fusion) {
            auto it = max_write_by_sim.find(item.sim_time_ms);
            if (it == max_write_by_sim.end() || item.collect_timestamp_ms <= 0) continue;
            const double raw_lat = static_cast<double>(item.collect_timestamp_ms - it->second);
            latencies.push_back(std::max(0.0, raw_lat));
        }

        if (!latencies.empty()) {
            std::sort(latencies.begin(), latencies.end());
            const std::size_t n = latencies.size();
            const double median_lat_ms =
                (n % 2 == 1) ? latencies[n / 2] : 0.5 * (latencies[n / 2 - 1] + latencies[n / 2]);
            const std::string med_lat_name =
                jsonStringOr(rule, "fusion_median_latency_metric_name", "离线回放融合中位处理时延");
            if (!med_lat_name.empty()) {
                metrics_to_save.push_back({
                    {"metric_name", med_lat_name},
                    {"metric_value", round3(median_lat_ms)},
                    {"unit", "ms"},
                    {"detail", "配对融合帧=" + std::to_string(n) +
                               ", 最小=" + formatDouble1(latencies.front()) +
                               "ms, 最大=" + formatDouble1(latencies.back()) + "ms"}
                });
            }
        }

        const std::string truth_path_str = jsonStringOr(rule, "reference_truth_json_path", "");
        if (!truth_path_str.empty()) {
            std::ifstream ifs(truth_path_str);
            if (ifs.is_open()) {
                const nlohmann::json truth_doc = nlohmann::json::parse(ifs, nullptr, false);
                if (!truth_doc.is_discarded() && truth_doc.is_object()) {
                    const std::string frames_key = jsonStringOr(rule, "truth_frames_key", "frames");
                    const std::string truth_sim_col =
                        jsonStringOr(rule, "truth_sim_time_col", "sim_time_ms");
                    const std::string truth_east_col =
                        jsonStringOr(rule, "truth_east_col", "truth_east_m");
                    const std::string truth_north_col =
                        jsonStringOr(rule, "truth_north_col", "truth_north_m");

                    std::unordered_map<int64_t, std::pair<double, double>> truth_by_sim;
                    if (truth_doc.contains(frames_key) && truth_doc[frames_key].is_array()) {
                        for (const auto& f : truth_doc[frames_key]) {
                            if (!f.is_object()) continue;
                            int64_t sim_ms = 0;
                            double te = 0.0;
                            double tn = 0.0;
                            if (!f.contains(truth_sim_col) ||
                                !parseJsonInt64Value(f[truth_sim_col], sim_ms)) {
                                continue;
                            }
                            if (!f.contains(truth_east_col) ||
                                !parseJsonDoubleValue(f[truth_east_col], te)) {
                                continue;
                            }
                            if (!f.contains(truth_north_col) ||
                                !parseJsonDoubleValue(f[truth_north_col], tn)) {
                                continue;
                            }
                            truth_by_sim[sim_ms] = {te, tn};
                        }
                    }

                    double sum_sq = 0.0;
                    double max_err_m = 0.0;
                    std::size_t paired_count = 0;
                    for (const auto& item : dedup_fusion) {
                        if (!item.has_coords) continue;
                        auto it = truth_by_sim.find(item.sim_time_ms);
                        if (it == truth_by_sim.end()) continue;
                        const double err_m = std::hypot(
                            item.east_m - it->second.first, item.north_m - it->second.second);
                        if (!std::isfinite(err_m)) continue;
                        sum_sq += err_m * err_m;
                        max_err_m = std::max(max_err_m, err_m);
                        ++paired_count;
                    }

                    if (paired_count > 0) {
                        const double rmse_m =
                            std::sqrt(sum_sq / static_cast<double>(paired_count));
                        const std::string rmse_name =
                            jsonStringOr(rule, "fusion_rmse_metric_name", "离线回放融合定位RMSE");
                        if (!rmse_name.empty()) {
                            metrics_to_save.push_back({
                                {"metric_name", rmse_name},
                                {"metric_value", round3(rmse_m)},
                                {"unit", "m"},
                                {"detail", "参考真值配对帧=" + std::to_string(paired_count) +
                                           ", 最大误差=" + formatDouble3(max_err_m) + "m"}
                            });
                        }
                    }
                }
            }
        }
    }
}

}  // namespace

nlohmann::json MetricAnalyzer::evaluateEscortFormationRuleData(
    const nlohmann::json& rule,
    const nlohmann::json& truth_table_rows,
    const nlohmann::json& metric_samples) {
    const std::string name_prefix = jsonStringOr(rule, "name_prefix", "协同阵位包络");
    const std::string derived_path = jsonStringOr(
        rule, "derived_sample_path", "/root/中心评估指标/" + name_prefix + "最大合位置误差m");

    auto makeEmptyResult = [&]() -> nlohmann::json {
        return {
            {"valid", false},
            {"has_data", false},
            {"converged", false},
            {"reconverged", false},
            {"tick_count", 0},
            {"eval_tick_count", 0},
            {"radial_error_m", 0.0},
            {"tangential_error_m", 0.0},
            {"position_error_m", 0.0},
            {"bearing_error_deg", 0.0},
            {"max_position_error_m", 0.0},
            {"enter_band_epoch_ms", int64_t{0}},
            {"converged_hold_epoch_ms", int64_t{0}},
            {"converged_elapsed_ms", int64_t{0}},
            {"derived_sample_path", derived_path},
            {"slots", nlohmann::json::array()},
            {"metrics", nlohmann::json::array()},
            {"derived_samples", nlohmann::json::array()}
        };
    };

    if (!rule.is_object() || !rule.contains("escorts") || !rule["escorts"].is_array() ||
        rule["escorts"].empty()) {
        return makeEmptyResult();
    }

    const std::string run_id = jsonStringOr(rule, "run_id", "");
    const std::string truth_table_path = jsonStringOr(rule, "truth_table_path", "");
    const std::string target_platform_name = jsonStringOr(rule, "target_platform_name", "");
    const std::string platform_col = jsonStringOr(rule, "platform_col", "平台名称");
    const std::string east_col = jsonStringOr(rule, "east_col", "东向真值m");
    const std::string north_col = jsonStringOr(rule, "north_col", "北向真值m");
    const std::string heading_col = jsonStringOr(rule, "heading_col", "航向deg");
    const std::string default_status_col = jsonStringOr(rule, "status_col", "平台状态");
    const std::string truth_x_path = jsonStringOr(rule, "truth_x_path", "");
    const std::string truth_y_path = jsonStringOr(rule, "truth_y_path", "");
    const std::string truth_heading_path = jsonStringOr(rule, "truth_heading_path", "");

    const int64_t align_step_ms = std::max<int64_t>(10, jsonInt64Or(rule, "align_step_ms", int64_t{100}));
    const int64_t pair_window_ms = std::max<int64_t>(10, jsonInt64Or(rule, "pair_window_ms", int64_t{500}));
    const double radial_threshold_m = jsonDoubleOr(rule, "radial_threshold_m", 20.0);
    const double tangential_threshold_m = jsonDoubleOr(rule, "tangential_threshold_m", 40.0);
    const double position_threshold_m = jsonDoubleOr(rule, "position_threshold_m", 50.0);
    const double bearing_threshold_deg = jsonDoubleOr(rule, "bearing_threshold_deg", 10.0);
    const int64_t hold_duration_ms = std::max<int64_t>(0, jsonInt64Or(rule, "hold_duration_ms", int64_t{2000}));
    const bool radial_projected = (jsonStringOr(rule, "radial_mode", "range_diff") == "projected");
    const bool interpolate_timeline = (jsonStringOr(rule, "align_mode", "interpolate") != "nearest");

    std::set<std::string> default_excluded_lower = {"fault", "offline", "disabled"};
    if (rule.contains("exclude_statuses") && rule["exclude_statuses"].is_array()) {
        default_excluded_lower.clear();
        for (const auto& item : rule["exclude_statuses"]) {
            if (item.is_string() && !item.get<std::string>().empty()) {
                default_excluded_lower.insert(asciiToLower(item.get<std::string>()));
            }
        }
    }

    const auto by_path = indexNumericSamplesByPath(metric_samples);

    // Cache table extractions keyed by status_col so custom per-slot status_col is supported in O(N)
    std::unordered_map<std::string, std::unordered_map<std::string, std::vector<PlatformPoseSample>>> table_cache;
    auto getTableMapForStatusCol =
        [&](const std::string& st_col) -> const std::unordered_map<std::string, std::vector<PlatformPoseSample>>& {
        auto it = table_cache.find(st_col);
        if (it == table_cache.end()) {
            it = table_cache.emplace(
                st_col,
                extractPlatformSeriesFromTableRows(
                    truth_table_rows, truth_table_path, platform_col,
                    east_col, north_col, heading_col, st_col)).first;
        }
        return it->second;
    };

    // 1. Extract target trajectory from truth_table_rows, falling back to metric_samples (truth_x_path / truth_y_path)
    std::vector<PlatformPoseSample> target_series;
    if (!target_platform_name.empty()) {
        const auto& tbl_map = getTableMapForStatusCol(default_status_col);
        auto it_t = tbl_map.find(target_platform_name);
        if (it_t != tbl_map.end()) {
            target_series = it_t->second;
        }
    }
    if (target_series.empty() && !truth_x_path.empty() && !truth_y_path.empty()) {
        target_series = buildPoseSeriesFromSamplePaths(
            by_path, truth_x_path, truth_y_path, truth_heading_path, "", 1.0, pair_window_ms);
    }
    if (target_series.empty()) {
        return makeEmptyResult();
    }

    // 2. Extract candidate escort trajectories per slot
    std::vector<EscortSlotSpec> slots;
    slots.reserve(rule["escorts"].size());
    std::size_t slot_idx = 0;
    for (const auto& scfg : rule["escorts"]) {
        if (!scfg.is_object()) continue;
        ++slot_idx;
        EscortSlotSpec slot;
        slot.slot_name = jsonStringOr(scfg, "slot_name", "阵位" + std::to_string(slot_idx));
        slot.desired_east_m = jsonDoubleOr(scfg, "desired_offset_east_m", 0.0);
        slot.desired_north_m = jsonDoubleOr(scfg, "desired_offset_north_m", 0.0);
        slot.status_col = jsonStringOr(scfg, "status_col", default_status_col);
        slot.exclude_statuses_lower = default_excluded_lower;
        if (scfg.contains("exclude_statuses") && scfg["exclude_statuses"].is_array()) {
            slot.exclude_statuses_lower.clear();
            for (const auto& ex : scfg["exclude_statuses"]) {
                if (ex.is_string() && !ex.get<std::string>().empty()) {
                    slot.exclude_statuses_lower.insert(asciiToLower(ex.get<std::string>()));
                }
            }
        }

        std::vector<std::string> cand_names;
        if (scfg.contains("candidate_platforms") && scfg["candidate_platforms"].is_array()) {
            for (const auto& cp : scfg["candidate_platforms"]) {
                if (cp.is_string() && !cp.get<std::string>().empty()) {
                    cand_names.push_back(cp.get<std::string>());
                }
            }
        } else {
            const std::string single_pf = jsonStringOr(scfg, "platform", "");
            if (!single_pf.empty()) {
                cand_names.push_back(single_pf);
            }
        }

        const auto& tbl_map = getTableMapForStatusCol(slot.status_col);
        for (const auto& cname : cand_names) {
            auto it_c = tbl_map.find(cname);
            if (it_c != tbl_map.end() && !it_c->second.empty()) {
                slot.candidates.push_back({cname, it_c->second});
            }
        }

        // Fallback to metric_samples (candidate_sources or x_path/y_path) when table rows have no matching series
        if (slot.candidates.empty()) {
            if (scfg.contains("candidate_sources") && scfg["candidate_sources"].is_array()) {
                std::size_t src_idx = 0;
                for (const auto& src : scfg["candidate_sources"]) {
                    if (!src.is_object()) continue;
                    ++src_idx;
                    const std::string sx = jsonStringOr(src, "x_path", "");
                    const std::string sy = jsonStringOr(src, "y_path", "");
                    const std::string sh = jsonStringOr(src, "heading_path", "");
                    const std::string sv = jsonStringOr(src, "valid_path", "");
                    const double sv_val = jsonDoubleOr(src, "valid_value", 1.0);
                    std::string label = jsonStringOr(src, "platform", jsonStringOr(src, "node", ""));
                    if (label.empty()) {
                        label = (src_idx <= cand_names.size()) ? cand_names[src_idx - 1]
                                                               : (slot.slot_name + "#候选" + std::to_string(src_idx));
                    }
                    auto s_vec = buildPoseSeriesFromSamplePaths(
                        by_path, sx, sy, sh, sv, sv_val, pair_window_ms);
                    if (!s_vec.empty()) {
                        slot.candidates.push_back({label, std::move(s_vec)});
                    }
                }
            }
            const std::string sx = jsonStringOr(scfg, "x_path", "");
            const std::string sy = jsonStringOr(scfg, "y_path", "");
            if (slot.candidates.empty() && !sx.empty() && !sy.empty()) {
                const std::string sh = jsonStringOr(scfg, "heading_path", "");
                const std::string sv = jsonStringOr(scfg, "valid_path", "");
                const double sv_val = jsonDoubleOr(scfg, "valid_value", 1.0);
                const std::string label = !cand_names.empty() ? cand_names.front() : slot.slot_name;
                auto s_vec = buildPoseSeriesFromSamplePaths(
                    by_path, sx, sy, sh, sv, sv_val, pair_window_ms);
                if (!s_vec.empty()) {
                    slot.candidates.push_back({label, std::move(s_vec)});
                }
            }
        }

        if (slot.candidates.empty()) {
            return makeEmptyResult();
        }
        slots.push_back(std::move(slot));
    }

    if (slots.empty()) {
        return makeEmptyResult();
    }

    // 3. Determine timeline bounds [t_start, t_end]
    int64_t t_start = target_series.front().timestamp_ms;
    int64_t t_end = target_series.back().timestamp_ms;
    for (const auto& slot : slots) {
        for (const auto& cand : slot.candidates) {
            if (!cand.samples.empty()) {
                t_start = std::min(t_start, cand.samples.front().timestamp_ms);
                t_end = std::max(t_end, cand.samples.back().timestamp_ms);
            }
        }
    }
    if (t_end < t_start) {
        return makeEmptyResult();
    }

    constexpr int64_t kMaxAlignedTicks = 500000;
    int64_t eff_step_ms = align_step_ms;
    if ((t_end - t_start) / eff_step_ms > kMaxAlignedTicks) {
        eff_step_ms = std::max<int64_t>(eff_step_ms, (t_end - t_start) / kMaxAlignedTicks);
    }

    std::vector<int64_t> grid_ticks;
    grid_ticks.reserve(static_cast<std::size_t>((t_end - t_start) / eff_step_ms) + 2);
    for (int64_t t = t_start; t <= t_end; t += eff_step_ms) {
        grid_ticks.push_back(t);
    }
    if (!grid_ticks.empty() && grid_ticks.back() < t_end) {
        grid_ticks.push_back(t_end);
    }

    // Determine effective run_start_ms in the same clock domain as [t_start, t_end]
    constexpr int64_t kEpochDomainThresholdMs = 100000000000LL;
    int64_t eff_run_start_ms = t_start;
    const bool timeline_is_epoch = (t_start >= kEpochDomainThresholdMs);
    if (rule.contains("run_start_ms") && !rule["run_start_ms"].is_null()) {
        const int64_t cfg_start = jsonInt64Or(rule, "run_start_ms", t_start);
        const bool cfg_is_epoch = (cfg_start >= kEpochDomainThresholdMs);
        if (cfg_is_epoch == timeline_is_epoch && cfg_start <= t_end) {
            eff_run_start_ms = cfg_start;
        }
    } else if (metric_samples.is_array()) {
        for (const auto& s : metric_samples) {
            if (!s.is_object()) continue;
            const int64_t sts = jsonInt64Or(s, "timestamp_ms", int64_t{-1});
            const int64_t sel = jsonInt64Or(s, "elapsed_run_ms", int64_t{-1});
            if (sts >= 0 && sel >= 0) {
                const int64_t inferred = sts - sel;
                const bool inf_is_epoch = (inferred >= kEpochDomainThresholdMs);
                if (inf_is_epoch == timeline_is_epoch && inferred <= t_end) {
                    eff_run_start_ms = inferred;
                    break;
                }
            }
        }
    }

    const int64_t raw_cfg_run_start_ms = jsonInt64Or(rule, "run_start_ms", int64_t{0});

    // 4. Evaluate 4 spatial error metrics across aligned timeline & track continuous hold
    const std::size_t num_slots = slots.size();
    const std::set<std::string> empty_excluded;
    constexpr double kThresholdEps = 1e-9;

    std::vector<AlignedFormationTick> aligned_ticks;
    aligned_ticks.reserve(grid_ticks.size());

    bool streak_active = false;
    bool streak_qualified = false;
    int64_t streak_enter_ms = 0;
    int64_t prev_in_band_tick_ms = 0;

    bool converged = false;
    int64_t first_enter_band_ms = 0;
    int64_t first_converged_hold_ms = 0;
    int64_t last_enter_band_ms = 0;
    int qualified_streak_count = 0;

    std::vector<std::size_t> slot_in_band_counts(num_slots, 0);
    std::vector<std::set<std::string>> slot_selected_platforms(num_slots);
    std::vector<std::string> slot_final_platform(num_slots);

    for (const int64_t tick_ms : grid_ticks) {
        if (streak_active && (tick_ms - prev_in_band_tick_ms) > pair_window_ms) {
            streak_active = false;
            streak_qualified = false;
        }

        auto target_pose = queryPoseAtTick(
            target_series, tick_ms, pair_window_ms, empty_excluded, interpolate_timeline);
        if (!target_pose.has_value()) {
            streak_active = false;
            streak_qualified = false;
            continue;
        }

        AlignedFormationTick tick_eval;
        tick_eval.timestamp_ms = tick_ms;
        tick_eval.slot_evals.resize(num_slots);
        tick_eval.all_in_band = true;
        tick_eval.max_position_error_m = 0.0;

        bool all_slots_available = true;
        for (std::size_t i = 0; i < num_slots; ++i) {
            const auto& slot = slots[i];
            const double d_east = slot.desired_east_m;
            const double d_north = slot.desired_north_m;

            const PlatformPoseSample* best_pose = nullptr;
            PlatformPoseSample best_pose_storage;
            std::string best_platform;
            double best_pos_err = std::numeric_limits<double>::infinity();

            for (const auto& cand : slot.candidates) {
                auto cpose = queryPoseAtTick(
                    cand.samples, tick_ms, pair_window_ms,
                    slot.exclude_statuses_lower, interpolate_timeline);
                if (!cpose.has_value()) continue;
                const double r_e = cpose->east_m - target_pose->east_m;
                const double r_n = cpose->north_m - target_pose->north_m;
                const double pos_err = std::hypot(r_e - d_east, r_n - d_north);
                if (!std::isfinite(pos_err)) continue;
                if (pos_err < best_pos_err) {
                    best_pos_err = pos_err;
                    best_pose_storage = *cpose;
                    best_pose = &best_pose_storage;
                    best_platform = cand.platform_name;
                }
            }

            if (best_pose == nullptr) {
                all_slots_available = false;
                break;
            }

            const double r_e = best_pose->east_m - target_pose->east_m;
            const double r_n = best_pose->north_m - target_pose->north_m;
            const double r_actual = std::hypot(r_e, r_n);
            const double r_desired = std::hypot(d_east, d_north);
            const double e_e = r_e - d_east;
            const double e_n = r_n - d_north;

            double radial_err = 0.0;
            double tangential_err = 0.0;
            double bearing_err_deg = 0.0;
            if (r_desired > 1e-9) {
                const double er_x = d_east / r_desired;
                const double er_y = d_north / r_desired;
                const double et_x = -er_y;
                const double et_y = er_x;
                if (radial_projected) {
                    radial_err = std::fabs(e_e * er_x + e_n * er_y);
                } else {
                    radial_err = std::fabs(r_actual - r_desired);
                }
                tangential_err = std::fabs(e_e * et_x + e_n * et_y);
                if (r_actual > 1e-9) {
                    bearing_err_deg = wrappedAngleDiffDeg(
                        std::atan2(r_e, r_n), std::atan2(d_east, d_north));
                } else {
                    bearing_err_deg = 180.0;
                }
            } else {
                radial_err = r_actual;
                tangential_err = 0.0;
                bearing_err_deg = 0.0;
            }

            const double position_err = std::hypot(e_e, e_n);
            const bool slot_ok =
                (radial_err <= radial_threshold_m + kThresholdEps) &&
                (tangential_err <= tangential_threshold_m + kThresholdEps) &&
                (position_err <= position_threshold_m + kThresholdEps) &&
                (bearing_err_deg <= bearing_threshold_deg + kThresholdEps);

            tick_eval.slot_evals[i] = {
                radial_err,
                tangential_err,
                position_err,
                bearing_err_deg,
                slot_ok,
                best_platform
            };
            if (slot_ok) {
                ++slot_in_band_counts[i];
            } else {
                tick_eval.all_in_band = false;
            }
            tick_eval.max_position_error_m = std::max(tick_eval.max_position_error_m, position_err);
            if (!best_platform.empty()) {
                slot_selected_platforms[i].insert(best_platform);
                slot_final_platform[i] = best_platform;
            }
        }

        if (!all_slots_available) {
            streak_active = false;
            streak_qualified = false;
            continue;
        }

        if (tick_eval.all_in_band) {
            if (!streak_active) {
                streak_active = true;
                streak_qualified = false;
                streak_enter_ms = tick_ms;
            }
            prev_in_band_tick_ms = tick_ms;
            if ((tick_ms - streak_enter_ms) >= hold_duration_ms) {
                if (!converged) {
                    converged = true;
                    first_enter_band_ms = streak_enter_ms;
                    first_converged_hold_ms = tick_ms;
                }
                if (!streak_qualified) {
                    streak_qualified = true;
                    ++qualified_streak_count;
                    last_enter_band_ms = streak_enter_ms;
                }
            }
        } else {
            streak_active = false;
            streak_qualified = false;
        }

        aligned_ticks.push_back(std::move(tick_eval));
    }

    if (aligned_ticks.empty()) {
        return makeEmptyResult();
    }

    // 5. Select post-convergence window (or tail window if not converged) for steady-state error means
    std::vector<const AlignedFormationTick*> eval_ticks;
    if (converged) {
        const int64_t eval_from_ms = last_enter_band_ms;
        for (const auto& tk : aligned_ticks) {
            if (tk.timestamp_ms >= eval_from_ms) {
                eval_ticks.push_back(&tk);
            }
        }
    } else {
        const int64_t total_span_ms = std::max<int64_t>(0, aligned_ticks.back().timestamp_ms - aligned_ticks.front().timestamp_ms);
        const int64_t tail_span_ms = std::max<int64_t>(hold_duration_ms, total_span_ms / 4);
        const int64_t tail_cutoff_ms = aligned_ticks.back().timestamp_ms - tail_span_ms;
        for (const auto& tk : aligned_ticks) {
            if (tk.timestamp_ms >= tail_cutoff_ms) {
                eval_ticks.push_back(&tk);
            }
        }
    }
    if (eval_ticks.empty()) {
        const std::size_t fallback_n = std::max<std::size_t>(1, aligned_ticks.size() / 4);
        for (std::size_t idx = aligned_ticks.size() - fallback_n; idx < aligned_ticks.size(); ++idx) {
            eval_ticks.push_back(&aligned_ticks[idx]);
        }
    }

    std::vector<double> slot_sum_radial(num_slots, 0.0);
    std::vector<double> slot_sum_tangential(num_slots, 0.0);
    std::vector<double> slot_sum_position(num_slots, 0.0);
    std::vector<double> slot_sum_bearing(num_slots, 0.0);
    double total_radial = 0.0;
    double total_tangential = 0.0;
    double total_position = 0.0;
    double total_bearing = 0.0;

    for (const auto* tk : eval_ticks) {
        for (std::size_t i = 0; i < num_slots; ++i) {
            const auto& se = tk->slot_evals[i];
            slot_sum_radial[i] += se.radial_error_m;
            slot_sum_tangential[i] += se.tangential_error_m;
            slot_sum_position[i] += se.position_error_m;
            slot_sum_bearing[i] += se.bearing_error_deg;
            total_radial += se.radial_error_m;
            total_tangential += se.tangential_error_m;
            total_position += se.position_error_m;
            total_bearing += se.bearing_error_deg;
        }
    }

    const double eval_tick_d = static_cast<double>(eval_ticks.size());
    const double total_pairs_d = eval_tick_d * static_cast<double>(num_slots);
    const double mean_radial = total_radial / total_pairs_d;
    const double mean_tangential = total_tangential / total_pairs_d;
    const double mean_position = total_position / total_pairs_d;
    const double mean_bearing = total_bearing / total_pairs_d;

    double peak_max_position = 0.0;
    nlohmann::json derived_samples = nlohmann::json::array();
    for (const auto& tk : aligned_ticks) {
        peak_max_position = std::max(peak_max_position, tk.max_position_error_m);
        const int64_t elapsed_ms = std::max<int64_t>(0, tk.timestamp_ms - eff_run_start_ms);
        const int64_t sample_ts_ms =
            (!timeline_is_epoch && raw_cfg_run_start_ms >= kEpochDomainThresholdMs)
                ? (raw_cfg_run_start_ms + elapsed_ms)
                : tk.timestamp_ms;
        const double rounded = round3(tk.max_position_error_m);
        derived_samples.push_back({
            {"run_id", run_id},
            {"stage", "测试执行"},
            {"node_name", "中心评估指标"},
            {"metric_path", derived_path},
            {"timestamp_ms", sample_ts_ms},
            {"elapsed_run_ms", elapsed_ms},
            {"value_text", formatDouble3(rounded)},
            {"numeric_value", rounded}
        });
    }

    nlohmann::json slots_summary = nlohmann::json::array();
    std::string slot_desc;
    for (std::size_t i = 0; i < num_slots; ++i) {
        if (!slot_desc.empty()) slot_desc += "+";
        slot_desc += slots[i].slot_name;
        nlohmann::json pfs = nlohmann::json::array();
        for (const auto& pf : slot_selected_platforms[i]) {
            pfs.push_back(pf);
        }
        slots_summary.push_back({
            {"slot_name", slots[i].slot_name},
            {"desired_offset_east_m", slots[i].desired_east_m},
            {"desired_offset_north_m", slots[i].desired_north_m},
            {"radial_error_m", round3(slot_sum_radial[i] / eval_tick_d)},
            {"tangential_error_m", round3(slot_sum_tangential[i] / eval_tick_d)},
            {"position_error_m", round3(slot_sum_position[i] / eval_tick_d)},
            {"bearing_error_deg", round3(slot_sum_bearing[i] / eval_tick_d)},
            {"in_band_tick_count", slot_in_band_counts[i]},
            {"selected_platforms", std::move(pfs)},
            {"final_platform", slot_final_platform[i]}
        });
    }

    const int64_t converged_elapsed_ms =
        converged ? std::max<int64_t>(0, first_enter_band_ms - eff_run_start_ms) : int64_t{0};
    const bool reconverged = (qualified_streak_count >= 2);
    const std::string window_desc = converged ? "收敛保持期" : "尾段评估窗";

    const std::string radial_metric_name =
        jsonStringOr(rule, "radial_metric_name", name_prefix + "径向距离误差");
    const std::string tangential_metric_name =
        jsonStringOr(rule, "tangential_metric_name", name_prefix + "切向位置误差");
    const std::string position_metric_name =
        jsonStringOr(rule, "position_metric_name", name_prefix + "合位置欧氏误差");
    const std::string bearing_metric_name =
        jsonStringOr(rule, "bearing_metric_name", name_prefix + "方位角偏差");
    const std::string hold_metric_name =
        jsonStringOr(rule, "hold_convergence_metric_name", name_prefix + "连续保持收敛耗时");

    nlohmann::json rule_metrics = nlohmann::json::array();
    rule_metrics.push_back({
        {"metric_name", radial_metric_name},
        {"metric_value", round3(mean_radial)},
        {"unit", "m"},
        {"detail", "各伴随阵位(" + slot_desc + ")" + window_desc + "平均径向距离误差 (阈值 <= " +
                   formatDouble1(radial_threshold_m) + "m, 评估 " +
                   std::to_string(eval_ticks.size()) + " 步)"}
    });
    rule_metrics.push_back({
        {"metric_name", tangential_metric_name},
        {"metric_value", round3(mean_tangential)},
        {"unit", "m"},
        {"detail", "各伴随阵位(" + slot_desc + ")" + window_desc + "平均切向位置误差 (阈值 <= " +
                   formatDouble1(tangential_threshold_m) + "m)"}
    });
    rule_metrics.push_back({
        {"metric_name", position_metric_name},
        {"metric_value", round3(mean_position)},
        {"unit", "m"},
        {"detail", "各伴随阵位(" + slot_desc + ")" + window_desc + "平均合位置欧氏误差 (阈值 <= " +
                   formatDouble1(position_threshold_m) + "m)"}
    });
    rule_metrics.push_back({
        {"metric_name", bearing_metric_name},
        {"metric_value", round3(mean_bearing)},
        {"unit", "deg"},
        {"detail", "各伴随阵位(" + slot_desc + ")" + window_desc + "平均方位角偏差 (阈值 <= " +
                   formatDouble1(bearing_threshold_deg) + "deg)"}
    });
    if (converged) {
        rule_metrics.push_back({
            {"metric_name", hold_metric_name},
            {"metric_value", static_cast<double>(converged_elapsed_ms)},
            {"unit", "ms"},
            {"detail", "全阵位(" + slot_desc + ")同时满足四项阈值(径向<=" +
                       formatDouble1(radial_threshold_m) + "m, 切向<=" +
                       formatDouble1(tangential_threshold_m) + "m, 合位置<=" +
                       formatDouble1(position_threshold_m) + "m, 方位角<=" +
                       formatDouble1(bearing_threshold_deg) + "deg)并连续保持 >= " +
                       std::to_string(hold_duration_ms) + "ms 的首次入带收敛耗时"}
        });
    }

    return {
        {"valid", true},
        {"has_data", true},
        {"converged", converged},
        {"reconverged", reconverged},
        {"tick_count", aligned_ticks.size()},
        {"eval_tick_count", eval_ticks.size()},
        {"align_step_ms", eff_step_ms},
        {"pair_window_ms", pair_window_ms},
        {"hold_duration_ms", hold_duration_ms},
        {"timeline_start_ms", t_start},
        {"timeline_end_ms", t_end},
        {"run_start_ms", eff_run_start_ms},
        {"enter_band_epoch_ms", converged ? first_enter_band_ms : int64_t{0}},
        {"converged_hold_epoch_ms", converged ? first_converged_hold_ms : int64_t{0}},
        {"converged_elapsed_ms", converged ? converged_elapsed_ms : int64_t{0}},
        {"final_enter_band_epoch_ms", converged ? last_enter_band_ms : int64_t{0}},
        {"radial_error_m", round3(mean_radial)},
        {"tangential_error_m", round3(mean_tangential)},
        {"position_error_m", round3(mean_position)},
        {"bearing_error_deg", round3(mean_bearing)},
        {"max_position_error_m", round3(peak_max_position)},
        {"derived_sample_path", derived_path},
        {"slots", std::move(slots_summary)},
        {"metrics", std::move(rule_metrics)},
        {"derived_samples", std::move(derived_samples)}
    };
}

nlohmann::json MetricAnalyzer::analyzeAndPersist(const std::string& run_id,
                                                 SqliteStore& store,
                                                 const nlohmann::json& cluster_config) {
    if (run_id.empty()) return nlohmann::json::array();

    const nlohmann::json detail = store.getRunDetail(run_id);
    if (!detail.contains("run") || !detail["run"].is_object()) {
        return nlohmann::json::array();
    }

    const int64_t run_start_ms = detail["run"].value("start_epoch_ms", int64_t{0});
    const nlohmann::json all_samples = store.queryRunSamples(run_id, "", "", 200000);
    const nlohmann::json step_logs = detail.value("step_logs", nlohmann::json::array());
    const nlohmann::json assertion_results = detail.value("assertion_results", nlohmann::json::array());

    // Index numeric time-series by metric_path (skipping previously derived center metrics)
    std::unordered_map<std::string, std::vector<TimedValue>> by_path;
    for (const auto& s : all_samples) {
        if (!s.is_object()) continue;
        if (s.value("node_name", "") == "中心评估指标") continue;
        const std::string mpath = s.value("metric_path", "");
        if (mpath.empty()) continue;
        double val = 0.0;
        if (!extractNumericSample(s, val)) continue;
        by_path[mpath].push_back({
            s.value("timestamp_ms", int64_t{0}),
            s.value("elapsed_run_ms", int64_t{0}),
            val
        });
    }
    for (auto& [_, vec] : by_path) {
        std::sort(vec.begin(), vec.end(),
                  [](const TimedValue& a, const TimedValue& b) { return a.timestamp_ms < b.timestamp_ms; });
    }

    std::vector<nlohmann::json> metrics_to_save;

    if (cluster_config.is_object() &&
        cluster_config.contains("metric_rules") &&
        cluster_config["metric_rules"].is_array()) {
        for (const auto& rule : cluster_config["metric_rules"]) {
            if (!rule.is_object()) continue;
            const std::string rtype = rule.value("type", "");
            if (rtype == "spatial_error_2d") {
                evaluateSpatialError2DRule(
                    rule, run_id, run_start_ms, all_samples, by_path, store, metrics_to_save);
            } else if (rtype == "fault_recovery_latency") {
                evaluateFaultRecoveryLatencyRule(
                    rule, step_logs, assertion_results, by_path, metrics_to_save);
            } else if (rtype == "escort_formation_error") {
                const std::string truth_table_path = jsonStringOr(rule, "truth_table_path", "");
                const nlohmann::json truth_table_rows =
                    store.queryTableWindowRows(run_id, "", 0, "", truth_table_path, 250000);
                nlohmann::json rule_with_ctx = rule;
                if (!rule_with_ctx.contains("run_id")) {
                    rule_with_ctx["run_id"] = run_id;
                }
                if (!rule_with_ctx.contains("run_start_ms") && run_start_ms > 0) {
                    rule_with_ctx["run_start_ms"] = run_start_ms;
                }

                const nlohmann::json eval_res =
                    evaluateEscortFormationRuleData(rule_with_ctx, truth_table_rows, all_samples);
                if (eval_res.value("has_data", false)) {
                    const std::string derived_path = jsonStringOr(eval_res, "derived_sample_path", "");
                    if (!derived_path.empty() &&
                        eval_res.contains("derived_samples") &&
                        eval_res["derived_samples"].is_array() &&
                        !eval_res["derived_samples"].empty()) {
                        bool already_persisted = false;
                        for (const auto& s : all_samples) {
                            if (s.value("node_name", "") == "中心评估指标" &&
                                s.value("metric_path", "") == derived_path) {
                                already_persisted = true;
                                break;
                            }
                        }
                        if (!already_persisted) {
                            std::vector<nlohmann::json> derived_batch;
                            derived_batch.reserve(eval_res["derived_samples"].size());
                            for (const auto& ds : eval_res["derived_samples"]) {
                                derived_batch.push_back(ds);
                            }
                            store.insertSampleBatch(derived_batch);
                        }
                    }

                    if (eval_res.contains("metrics") && eval_res["metrics"].is_array()) {
                        for (const auto& m : eval_res["metrics"]) {
                            metrics_to_save.push_back(m);
                        }
                    }
                }
            } else if (rtype == "offline_replay_metrics") {
                evaluateOfflineReplayMetricsRule(
                    run_id, rule, step_logs, store, metrics_to_save);
            }
        }
    }

    store.replaceRunMetrics(run_id, metrics_to_save);
    if (!metrics_to_save.empty()) {
        LOG_INFO("MetricAnalyzer",
                 "已完成运行 [" + run_id + "] 定量指标评估，生成 " +
                 std::to_string(metrics_to_save.size()) + " 项统计指标");
    }
    return nlohmann::json(metrics_to_save);
}

}  // namespace thesis
