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

bool isExplicitFaultStep(const nlohmann::json& step) {
    if (!step.value("ok", false)) return false;
    const std::string act = step.value("action_type", "");
    const std::string path = step.value("target_path", "");
    if (act == "fault") return true;
    if (path.find("/故障注入控制/注入") != std::string::npos) return true;
    if (path.find("/故障注入控制/暂停") != std::string::npos) return true;
    if (path.find("注入仿真故障TC07") != std::string::npos) return true;
    return false;
}

bool isServiceUnloadFaultStep(const nlohmann::json& step) {
    if (!step.value("ok", false)) return false;
    const std::string path = step.value("target_path", "");
    return path.find("/停止基础服务") != std::string::npos;
}

bool assertionIndicatesFlagOne(const nlohmann::json& ares, const std::string& attr_leaf) {
    if (!ares.value("passed", false)) return false;
    const std::string expr = ares.value("expression", "");
    if (expr.find(attr_leaf) == std::string::npos) return false;
    // Exclude assertions checking that the flag is 0 before fault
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

}  // namespace

nlohmann::json MetricAnalyzer::analyzeAndPersist(const std::string& run_id, SqliteStore& store) {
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

    // =========================================================================
    // 1. 融合航迹定位误差统计 (Track Fusion Localization Error Statistics)
    // =========================================================================
    const auto& truth_east = by_path["/root/仿真环境节点/客观真值态势/可疑目标船东向真值m"];
    const auto& truth_north = by_path["/root/仿真环境节点/客观真值态势/可疑目标船北向真值m"];

    if (!truth_east.empty() && !truth_north.empty()) {
        std::vector<ErrorSamplePoint> raw_error_points;
        std::set<std::string> active_hosts;

        for (const std::string& fnode : {std::string("1号无人艇"), std::string("岸基指挥节点")}) {
            const std::string p_east = "/root/" + fnode + "/CRMS业务状态/融合东向坐标m";
            const std::string p_north = "/root/" + fnode + "/CRMS业务状态/融合北向坐标m";
            const std::string p_est = "/root/" + fnode + "/CRMS业务状态/融合航迹已建立";

            const auto& fus_east = by_path[p_east];
            const auto& fus_north = by_path[p_north];
            const auto& fus_est = by_path[p_est];
            if (fus_east.empty() || fus_north.empty()) continue;

            const bool has_est_series = !fus_est.empty();
            for (const auto& fe : fus_east) {
                auto fn = findNearestWithinMs(fus_north, fe.timestamp_ms, 600);
                if (!fn.has_value()) continue;

                const bool non_zero_coords =
                    (std::fabs(fe.value) > 1e-6 || std::fabs(fn->value) > 1e-6);
                if (has_est_series) {
                    auto est = findNearestWithinMs(fus_est, fe.timestamp_ms, 600);
                    if (!est.has_value() || std::fabs(est->value - 1.0) >= 1e-6) continue;
                    if (!non_zero_coords) continue;
                } else {
                    if (!non_zero_coords) continue;
                }

                auto te = findNearestWithinMs(truth_east, fe.timestamp_ms, 600);
                auto tn = findNearestWithinMs(truth_north, fe.timestamp_ms, 600);
                if (!te.has_value() || !tn.has_value()) continue;

                // Skip uninitialized/post-stop (0, 0) truth snapshots when target is out in scenario sea area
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
                    fnode
                });
                active_hosts.insert(fnode);
            }
        }

        std::sort(raw_error_points.begin(), raw_error_points.end(),
                  [](const ErrorSamplePoint& a, const ErrorSamplePoint& b) {
                      return a.timestamp_ms < b.timestamp_ms;
                  });

        std::vector<ErrorSamplePoint> error_points;
        error_points.reserve(raw_error_points.size());
        for (const auto& pt : raw_error_points) {
            if (!error_points.empty() && (pt.timestamp_ms - error_points.back().timestamp_ms) < 40) {
                continue;
            }
            error_points.push_back(pt);
        }

        if (!error_points.empty()) {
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
                    {"metric_path", "/root/中心评估指标/航迹融合定位误差m"},
                    {"timestamp_ms", pt.timestamp_ms},
                    {"elapsed_run_ms", elapsed},
                    {"value_text", formatDouble3(rounded)},
                    {"numeric_value", rounded}
                });
            }

            // Persist derived error curve only if not already inserted
            bool already_persisted = false;
            for (const auto& s : all_samples) {
                if (s.value("node_name", "") == "中心评估指标" &&
                    s.value("metric_path", "") == "/root/中心评估指标/航迹融合定位误差m") {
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

            metrics_to_save.push_back({
                {"metric_name", "航迹融合定位RMSE"},
                {"metric_value", round3(rmse)},
                {"unit", "m"},
                {"detail", "融合节点(" + host_desc + ")相对客观真值平面均方根定位误差 (配对 " +
                           std::to_string(n) + " 点)"}
            });
            metrics_to_save.push_back({
                {"metric_name", "航迹融合平均误差MAE"},
                {"metric_value", round3(mae)},
                {"unit", "m"},
                {"detail", "融合节点(" + host_desc + ")相对客观真值平均欧氏距离误差"}
            });
            metrics_to_save.push_back({
                {"metric_name", "航迹融合最大误差Max"},
                {"metric_value", round3(max_err)},
                {"unit", "m"},
                {"detail", "融合航迹建航稳定期峰值平面欧氏定位误差"}
            });
            metrics_to_save.push_back({
                {"metric_name", "航迹融合配对样本数"},
                {"metric_value", static_cast<double>(n)},
                {"unit", "点"},
                {"detail", "时间戳差值 <= 600ms 的有效建航融合与真值配对样本数"}
            });
        }
    }

    // =========================================================================
    // 2. 故障检出与替补接管恢复耗时统计 (Fault Detection & Takeover Recovery)
    // =========================================================================
    const nlohmann::json* anchor_fault = nullptr;
    auto pickEarliestAnchor = [&](bool require_exec_stage, bool explicit_only) {
        for (const auto& st : step_logs) {
            if (!st.is_object()) continue;
            if (require_exec_stage && st.value("stage", "") != "测试执行") continue;
            const bool match = explicit_only ? isExplicitFaultStep(st) : isServiceUnloadFaultStep(st);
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
    if (!anchor_fault) pickEarliestAnchor(true, false);
    if (!anchor_fault) pickEarliestAnchor(false, false);

    if (anchor_fault != nullptr) {
        const int64_t t_fault = anchor_fault->value("end_epoch_ms", int64_t{0});
        const int64_t t_fault_start = anchor_fault->value("start_epoch_ms", t_fault);
        const std::string fault_step_id = anchor_fault->value("step_id", "FAULT");

        auto findEarliestFlagOne = [&](const std::string& attr_leaf) -> std::optional<int64_t> {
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

        const auto t_detect = findEarliestFlagOne("南侧故障已检出");
        const auto t_recover = findEarliestFlagOne("替补接替已就位");

        if (t_detect.has_value()) {
            const int64_t dt_detect_ms = std::max<int64_t>(0, *t_detect - t_fault);
            metrics_to_save.push_back({
                {"metric_name", "故障检出耗时"},
                {"metric_value", static_cast<double>(dt_detect_ms)},
                {"unit", "ms"},
                {"detail", "故障步骤 [" + fault_step_id + "] 生效至南侧故障已检出首次置 1 的响应耗时"}
            });
        }

        if (t_recover.has_value()) {
            int64_t eff_recover = *t_recover;
            if (t_detect.has_value() && eff_recover < *t_detect) {
                eff_recover = *t_detect;
            }
            const int64_t dt_recover_ms = std::max<int64_t>(0, eff_recover - t_fault);
            metrics_to_save.push_back({
                {"metric_name", "替补接管恢复耗时"},
                {"metric_value", static_cast<double>(dt_recover_ms)},
                {"unit", "ms"},
                {"detail", "故障步骤 [" + fault_step_id + "] 生效至 3号无人艇 替补接替已就位首次置 1 的总恢复耗时"}
            });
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
