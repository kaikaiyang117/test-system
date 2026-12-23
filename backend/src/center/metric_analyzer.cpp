#include "center/metric_analyzer.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <optional>
#include <set>
#include <sstream>
#include <unordered_map>
#include <vector>
#include "common/logger.hpp"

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
        fault_patterns = {"/故障注入控制/注入", "/故障注入控制/暂停"};
    }

    std::vector<std::string> fallback_patterns;
    if (rule.contains("fallback_fault_patterns") && rule["fallback_fault_patterns"].is_array()) {
        for (const auto& p : rule["fallback_fault_patterns"]) {
            if (p.is_string()) fallback_patterns.push_back(p.get<std::string>());
        }
    }

    auto isExplicitFault = [&](const nlohmann::json& step) -> bool {
        if (!step.value("ok", false)) return false;
        if (step.value("action_type", "") == "fault") return true;
        return pathMatchesAnyPattern(step.value("target_path", ""), fault_patterns);
    };
    auto isFallbackFault = [&](const nlohmann::json& step) -> bool {
        if (!step.value("ok", false)) return false;
        return pathMatchesAnyPattern(step.value("target_path", ""), fallback_patterns);
    };

    const nlohmann::json* anchor_fault = nullptr;
    auto pickEarliestAnchor = [&](bool require_exec_stage, bool explicit_only) {
        for (const auto& st : step_logs) {
            if (!st.is_object()) continue;
            if (require_exec_stage && st.value("stage", "") != "测试执行") continue;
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

    const int64_t t_fault = anchor_fault->value("end_epoch_ms", int64_t{0});
    const int64_t t_fault_start = anchor_fault->value("start_epoch_ms", t_fault);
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
            const int64_t ts = ares.value("timestamp_ms", int64_t{0});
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

}  // namespace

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
