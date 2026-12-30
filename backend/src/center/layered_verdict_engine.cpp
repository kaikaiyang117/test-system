#include "center/layered_verdict_engine.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace thesis {

namespace {

std::string extractOwnerNodeFromPathLocal(const std::string& path) {
    if (path.empty()) return "";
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
    if (path.front() == '/') {
        std::string rest = path.substr(1);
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

bool isBusinessStageName(const std::string& stg) {
    return !stg.empty() && stg != "环境准备" && stg != "环境清理";
}

std::vector<std::string> resolveBusinessStageOrder(const nlohmann::json& spec) {
    std::vector<std::string> out;
    if (spec.is_object() && spec.contains("phase_order") && spec["phase_order"].is_array()) {
        for (const auto& p : spec["phase_order"]) {
            if (p.is_string() && isBusinessStageName(p.get<std::string>())) {
                if (std::find(out.begin(), out.end(), p.get<std::string>()) == out.end()) {
                    out.push_back(p.get<std::string>());
                }
            }
        }
    }
    if (!out.empty()) return out;
    if (spec.is_object() && spec.contains("stages") && spec["stages"].is_object()) {
        if (spec["stages"].contains("测试执行")) {
            out.push_back("测试执行");
        }
        for (auto it = spec["stages"].begin(); it != spec["stages"].end(); ++it) {
            if (isBusinessStageName(it.key()) &&
                std::find(out.begin(), out.end(), it.key()) == out.end()) {
                out.push_back(it.key());
            }
        }
    }
    if (out.empty()) out.push_back("测试执行");
    return out;
}

void collectReferencedNodesLocal(const nlohmann::json& spec_or_tree,
                                 std::set<std::string>& nodes_out) {
    if (!spec_or_tree.is_object()) return;
    if (spec_or_tree.contains("condition_tree") && spec_or_tree["condition_tree"].is_object() &&
        !spec_or_tree["condition_tree"].empty()) {
        collectReferencedNodesLocal(spec_or_tree["condition_tree"], nodes_out);
        return;
    }
    const std::string kind = spec_or_tree.value("kind", "compare");
    if (kind == "logic") {
        if (spec_or_tree.contains("left")) collectReferencedNodesLocal(spec_or_tree["left"], nodes_out);
        if (spec_or_tree.contains("right")) collectReferencedNodesLocal(spec_or_tree["right"], nodes_out);
        return;
    }
    std::string n1 = extractOwnerNodeFromPathLocal(spec_or_tree.value("path", ""));
    if (!n1.empty()) nodes_out.insert(n1);
    if (spec_or_tree.contains("expected") && spec_or_tree["expected"].is_object() &&
        spec_or_tree["expected"].contains("ref_path")) {
        std::string n2 = extractOwnerNodeFromPathLocal(spec_or_tree["expected"].value("ref_path", ""));
        if (!n2.empty()) nodes_out.insert(n2);
    }
}

double readDoubleField(const nlohmann::json& obj, const char* key, double fallback = 0.0) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    const auto& v = obj[key];
    if (v.is_number()) return v.get<double>();
    if (v.is_string()) {
        try {
            std::size_t idx = 0;
            const std::string s = v.get<std::string>();
            double d = std::stod(s, &idx);
            if (idx == s.size()) return d;
        } catch (...) {
        }
    }
    return fallback;
}

int64_t readInt64Field(const nlohmann::json& obj, const char* key, int64_t fallback = 0) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    const auto& v = obj[key];
    if (v.is_number_integer() || v.is_number_unsigned()) return v.get<int64_t>();
    if (v.is_number_float()) return static_cast<int64_t>(std::llround(v.get<double>()));
    if (v.is_string()) {
        try {
            std::size_t idx = 0;
            const std::string s = v.get<std::string>();
            long long n = std::stoll(s, &idx);
            if (idx == s.size()) return static_cast<int64_t>(n);
        } catch (...) {
        }
    }
    return fallback;
}

bool readBoolField(const nlohmann::json& obj, const char* key, bool fallback) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    const auto& v = obj[key];
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number()) return v.get<double>() != 0.0;
    if (v.is_string()) {
        const std::string s = v.get<std::string>();
        if (s == "true" || s == "1") return true;
        if (s == "false" || s == "0") return false;
    }
    return fallback;
}

std::string formatMs(double ms) {
    std::ostringstream oss;
    if (std::fabs(ms - std::round(ms)) < 1e-6) {
        oss << static_cast<int64_t>(std::llround(ms));
    } else {
        oss << std::fixed << std::setprecision(2) << ms;
    }
    return oss.str();
}

std::string normalizeExecStatus(const std::string& raw_status) {
    if (raw_status.empty() || raw_status == EXEC_STATUS_AS_PLANNED) {
        return EXEC_STATUS_AS_PLANNED;
    }
    if (raw_status == EXEC_STATUS_AFTER_ADJUST) {
        return EXEC_STATUS_AFTER_ADJUST;
    }
    if (raw_status == EXEC_STATUS_WINDOW_INSUFFICIENT) {
        return EXEC_STATUS_WINDOW_INSUFFICIENT;
    }
    if (raw_status == EXEC_STATUS_PRECOND_UNMET) {
        return EXEC_STATUS_PRECOND_UNMET;
    }
    if (raw_status == EXEC_STATUS_STIMULUS_FAILED) {
        return EXEC_STATUS_STIMULUS_FAILED;
    }
    if (raw_status == EXEC_STATUS_UNKNOWN) {
        return EXEC_STATUS_UNKNOWN;
    }
    return EXEC_STATUS_UNKNOWN;
}

bool isNonExecutedStatus(const std::string& st) {
    return st == EXEC_STATUS_WINDOW_INSUFFICIENT ||
           st == EXEC_STATUS_PRECOND_UNMET ||
           st == EXEC_STATUS_UNKNOWN;
}

std::string outcomeToVerdictCategory(const std::string& timing_outcome) {
    if (timing_outcome == OUTCOME_STIMULUS_NOT_EFFECTIVE ||
        timing_outcome == OUTCOME_INSUFFICIENT_OBS ||
        timing_outcome == OUTCOME_ITEM_NOT_EXECUTED) {
        return "TEST_SYSTEM_EXCEPTION";
    }
    return "SUT_VERDICT";
}

struct DropoutCheckResult {
    bool has_dropout = false;
    double max_gap_ms = 0.0;
    std::string reason;
};

DropoutCheckResult checkObservationContinuity(const nlohmann::json& sample,
                                              int64_t t_in_src_ms,
                                              double biz_deadline_ms,
                                              double extended_observe_ms) {
    DropoutCheckResult res;
    const double max_allowed_gap_ms = std::max(0.0, readDoubleField(sample, "max_allowed_gap_ms", 0.0));

    if (readBoolField(sample, "has_observation_dropout", false)) {
        res.has_dropout = true;
        res.max_gap_ms = std::max(0.0, readDoubleField(sample, "max_observed_gap_ms", max_allowed_gap_ms + 1.0));
        res.reason = "观测流显式标记存在采样或订阅断流空洞";
        return res;
    }

    if (max_allowed_gap_ms <= 0.0) {
        return res;
    }

    if (sample.contains("max_observed_gap_ms") && sample["max_observed_gap_ms"].is_number()) {
        const double obs_gap = std::max(0.0, sample["max_observed_gap_ms"].get<double>());
        if (obs_gap > res.max_gap_ms) res.max_gap_ms = obs_gap;
        if (obs_gap > max_allowed_gap_ms) {
            res.has_dropout = true;
            res.reason = "关键观测窗口最大采样间隔 " + formatMs(obs_gap) +
                         "ms 超出允许阈值 " + formatMs(max_allowed_gap_ms) + "ms";
            return res;
        }
    }

    if (sample.contains("observation_timestamps_ms") && sample["observation_timestamps_ms"].is_array()) {
        std::vector<int64_t> ts_all;
        ts_all.reserve(sample["observation_timestamps_ms"].size());
        for (const auto& elem : sample["observation_timestamps_ms"]) {
            if (elem.is_number_integer() || elem.is_number_unsigned()) {
                ts_all.push_back(elem.get<int64_t>());
            } else if (elem.is_number_float()) {
                ts_all.push_back(static_cast<int64_t>(std::llround(elem.get<double>())));
            }
        }
        std::sort(ts_all.begin(), ts_all.end());

        const bool has_win_start = sample.contains("obs_window_start_ms") && sample["obs_window_start_ms"].is_number();
        const bool has_win_end = sample.contains("obs_window_end_ms") && sample["obs_window_end_ms"].is_number();
        int64_t win_start = has_win_start ? readInt64Field(sample, "obs_window_start_ms", 0) : t_in_src_ms;
        int64_t win_end = has_win_end
            ? readInt64Field(sample, "obs_window_end_ms", 0)
            : ((t_in_src_ms > 0 && (biz_deadline_ms + extended_observe_ms) > 0.0)
                   ? (t_in_src_ms + static_cast<int64_t>(std::llround(biz_deadline_ms + extended_observe_ms)))
                   : 0);
        const bool check_window_bounds = (has_win_start || has_win_end) && (win_end >= win_start) && (win_end > 0 || has_win_end);

        if (ts_all.empty()) {
            res.has_dropout = true;
            res.max_gap_ms = check_window_bounds
                ? std::max(0.0, static_cast<double>(win_end - win_start))
                : (max_allowed_gap_ms + 1.0);
            res.reason = "关键观测窗口内无有效采样或表订阅数据点 (允许最大间隔 " +
                         formatMs(max_allowed_gap_ms) + "ms)";
            return res;
        }

        if (check_window_bounds) {
            std::vector<int64_t> in_win;
            in_win.reserve(ts_all.size());
            for (int64_t t : ts_all) {
                if (t >= win_start && t <= win_end) {
                    in_win.push_back(t);
                }
            }
            if (in_win.empty()) {
                res.has_dropout = true;
                res.max_gap_ms = std::max(0.0, static_cast<double>(win_end - win_start));
                res.reason = "观测窗口 [" + std::to_string(win_start) + ", " + std::to_string(win_end) +
                             "]ms 内采样点为空 (允许最大间隔 " + formatMs(max_allowed_gap_ms) + "ms)";
                return res;
            }
            const double lead_gap = std::max(0.0, static_cast<double>(in_win.front() - win_start));
            if (lead_gap > res.max_gap_ms) res.max_gap_ms = lead_gap;
            for (std::size_t i = 1; i < in_win.size(); ++i) {
                const double g = std::max(0.0, static_cast<double>(in_win[i] - in_win[i - 1]));
                if (g > res.max_gap_ms) res.max_gap_ms = g;
            }
            const double trail_gap = std::max(0.0, static_cast<double>(win_end - in_win.back()));
            if (trail_gap > res.max_gap_ms) res.max_gap_ms = trail_gap;
        } else {
            for (std::size_t i = 1; i < ts_all.size(); ++i) {
                const double g = std::max(0.0, static_cast<double>(ts_all[i] - ts_all[i - 1]));
                if (g > res.max_gap_ms) res.max_gap_ms = g;
            }
        }

        if (res.max_gap_ms > max_allowed_gap_ms) {
            res.has_dropout = true;
            res.reason = "关键观测窗口存在断流空洞 (最大采样间隔 " + formatMs(res.max_gap_ms) +
                         "ms > 允许阈值 " + formatMs(max_allowed_gap_ms) + "ms)";
            return res;
        }
    }

    return res;
}

double resolveObservedSourceDeltaMs(const nlohmann::json& sample,
                                    int64_t t_in_src_ms,
                                    int64_t t_out_src_ms) {
    const bool has_t_in = (sample.contains("t_in_src_ms") && sample["t_in_src_ms"].is_number()) ||
                          (sample.contains("t_in_src") && sample["t_in_src"].is_number());
    const bool has_t_out = (sample.contains("t_out_src_ms") && sample["t_out_src_ms"].is_number()) ||
                           (sample.contains("t_out_src") && sample["t_out_src"].is_number());
    if ((t_in_src_ms > 0 && t_out_src_ms > 0) ||
        (has_t_in && has_t_out && (t_in_src_ms != 0 || t_out_src_ms != 0))) {
        return std::max(0.0, static_cast<double>(t_out_src_ms - t_in_src_ms));
    }
    if (sample.contains("dt_observed_ms") && sample["dt_observed_ms"].is_number()) {
        return std::max(0.0, sample["dt_observed_ms"].get<double>());
    }
    return std::max(0.0, static_cast<double>(t_out_src_ms - t_in_src_ms));
}

bool evaluateFunctionalAchievement(const nlohmann::json& sample,
                                   int64_t t_out_src_ms,
                                   std::string& fail_reason_out) {
    bool func_ok = false;
    const bool has_func_pass = sample.contains("functional_pass") && sample["functional_pass"].is_boolean();
    const bool has_within =
        sample.contains("functional_pass_within_deadline") && sample["functional_pass_within_deadline"].is_boolean();
    const bool has_rec_ext =
        sample.contains("functional_recovered_in_ext") && sample["functional_recovered_in_ext"].is_boolean();

    if (has_func_pass) {
        func_ok = sample["functional_pass"].get<bool>();
        if (!func_ok && has_rec_ext && sample["functional_recovered_in_ext"].get<bool>()) {
            func_ok = true;
        }
    } else if (has_within || has_rec_ext) {
        func_ok = readBoolField(sample, "functional_pass_within_deadline", false) ||
                  readBoolField(sample, "functional_recovered_in_ext", false);
    } else if (readBoolField(sample, "late_recovered", false)) {
        func_ok = true;
    } else if (t_out_src_ms > 0 ||
               (sample.contains("dt_observed_ms") && sample["dt_observed_ms"].is_number() &&
                sample["dt_observed_ms"].get<double>() >= 0.0)) {
        func_ok = true;
    }

    if (!func_ok) {
        fail_reason_out = "被测业务目标条件在限时与扩展观察窗口内均未恢复达标";
        return false;
    }

    const double hold_req_ms = std::max(0.0, readDoubleField(sample, "hold_required_ms", 0.0));
    if (hold_req_ms > 0.0 && sample.contains("hold_achieved_ms") && sample["hold_achieved_ms"].is_number()) {
        const double hold_ach_ms = std::max(0.0, sample["hold_achieved_ms"].get<double>());
        if (hold_ach_ms + 1e-9 < hold_req_ms) {
            fail_reason_out = "目标状态持续保持时长不足 (实测保持 " + formatMs(hold_ach_ms) +
                              "ms < 要求保持 " + formatMs(hold_req_ms) + "ms)";
            return false;
        }
    }

    return true;
}

struct NodeUncertaintyBounds {
    double eps_ms = 0.0;
    double delta_in_ms = 0.0;
    double delta_out_ms = 0.0;
};

std::unordered_map<std::string, NodeUncertaintyBounds> extractNodeUncertaintyMap(
    const nlohmann::json& spec,
    const GlobalResourceTree& global_tree) {
    std::unordered_map<std::string, NodeUncertaintyBounds> bounds_map;
    const nlohmann::json cluster_cfg = global_tree.getClusterConfigJson();
    const double default_eps = std::max(
        0.0, readDoubleField(spec, "default_eps_ms",
                             readDoubleField(cluster_cfg, "default_clock_residual_bound_ms", 0.0)));
    const double default_delta = std::max(
        0.0, readDoubleField(spec, "default_delta_ms",
                             readDoubleField(cluster_cfg, "default_obs_lag_bound_ms", 0.0)));

    const nlohmann::json nodes_status = global_tree.getNodesStatusJson();
    if (nodes_status.is_array()) {
        for (const auto& nobj : nodes_status) {
            if (!nobj.is_object()) continue;
            const std::string name = nobj.value("name", "");
            if (name.empty()) continue;

            NodeUncertaintyBounds b;
            const nlohmann::json cfg =
                (nobj.contains("config") && nobj["config"].is_object()) ? nobj["config"] : nlohmann::json::object();

            if (nobj.contains("clock_residual_bound_ms") && nobj["clock_residual_bound_ms"].is_number()) {
                b.eps_ms = std::max(0.0, nobj["clock_residual_bound_ms"].get<double>());
            } else if (cfg.contains("clock_residual_bound_ms") && cfg["clock_residual_bound_ms"].is_number()) {
                b.eps_ms = std::max(0.0, cfg["clock_residual_bound_ms"].get<double>());
            } else {
                const double live_eps =
                    global_tree.getNodeMaxAbsClockOffsetMs(name) + 0.5 * global_tree.getNodeRttMs(name);
                b.eps_ms = std::max(default_eps, std::max(0.0, live_eps));
            }

            double base_lag = default_delta;
            if (nobj.contains("obs_lag_bound_ms") && nobj["obs_lag_bound_ms"].is_number()) {
                base_lag = std::max(0.0, nobj["obs_lag_bound_ms"].get<double>());
            } else if (cfg.contains("obs_lag_bound_ms") && cfg["obs_lag_bound_ms"].is_number()) {
                base_lag = std::max(0.0, cfg["obs_lag_bound_ms"].get<double>());
            }
            b.delta_in_ms = std::max(0.0, readDoubleField(nobj, "input_lag_bound_ms",
                                                          readDoubleField(cfg, "input_lag_bound_ms", base_lag)));
            b.delta_out_ms = std::max(0.0, readDoubleField(nobj, "output_lag_bound_ms",
                                                           readDoubleField(cfg, "output_lag_bound_ms", base_lag)));
            bounds_map[name] = b;
        }
    }

    if (spec.is_object()) {
        for (const char* eps_map_key : {"node_clock_bounds", "clock_residual_bounds_ms"}) {
            if (spec.contains(eps_map_key) && spec[eps_map_key].is_object()) {
                for (auto it = spec[eps_map_key].begin(); it != spec[eps_map_key].end(); ++it) {
                    if (it.value().is_number()) {
                        bounds_map[it.key()].eps_ms = std::max(0.0, it.value().get<double>());
                    }
                }
            }
        }
        for (const char* lag_map_key : {"node_lag_bounds", "obs_lag_bounds_ms"}) {
            if (spec.contains(lag_map_key) && spec[lag_map_key].is_object()) {
                for (auto it = spec[lag_map_key].begin(); it != spec[lag_map_key].end(); ++it) {
                    if (it.value().is_number()) {
                        const double v = std::max(0.0, it.value().get<double>());
                        bounds_map[it.key()].delta_in_ms = v;
                        bounds_map[it.key()].delta_out_ms = v;
                    }
                }
            }
        }
    }
    return bounds_map;
}

bool hasTrueGatekeeperFlag(const nlohmann::json& obj) {
    if (!obj.is_object()) return false;
    for (const char* key : {"expired", "lock_conflict", "lease_frozen",
                            "frozen_by_lease", "precondition_failed", "dep_failed"}) {
        if (!obj.contains(key)) continue;
        const auto& v = obj[key];
        if (v.is_boolean() && v.get<bool>()) return true;
        if ((v.is_number_integer() || v.is_number_unsigned()) && v.get<int64_t>() != 0) return true;
    }
    return false;
}

struct ParsedStepLog {
    std::string step_id;
    std::string step_name;
    std::string node_name;
    std::string action_type;
    std::string target_path;
    bool ok = false;
    std::string message;
    int64_t start_epoch_ms = 0;
    int64_t end_epoch_ms = 0;
    double duration_ms = 0.0;
    std::string parent_step_id;
    std::string group_kind;
    bool optional_flag = false;
    int plan_revision = 0;
    int64_t source_start_epoch_ms = 0;
    int64_t source_end_epoch_ms = 0;
    int64_t stimulus_effective_epoch_ms = 0;
    std::string approx_mode;
    bool skipped = false;
    bool gate_blocked = false;
    bool frozen_by_lease = false;
    bool adjusted_by_rebind = false;
    bool gatekeeper_rejected = false;
    std::string exec_status;
    nlohmann::json output_obj = nlohmann::json::object();
};

ParsedStepLog parseStepLogEntry(const nlohmann::json& row) {
    ParsedStepLog p;
    p.step_id = row.value("step_id", "");
    p.step_name = row.value("step_name", p.step_id);
    p.node_name = row.value("node_name", "");
    p.action_type = row.value("action_type", "command");
    p.target_path = row.value("target_path", "");
    p.ok = readBoolField(row, "ok", false);
    p.message = row.value("message", "");
    p.start_epoch_ms = readInt64Field(row, "start_epoch_ms", 0);
    p.end_epoch_ms = readInt64Field(row, "end_epoch_ms", 0);
    p.duration_ms = readDoubleField(row, "duration_ms", 0.0);

    if (row.contains("output_json") && row["output_json"].is_string()) {
        auto parsed = nlohmann::json::parse(row["output_json"].get<std::string>(), nullptr, false);
        if (parsed.is_object()) {
            p.output_obj = std::move(parsed);
        }
    } else if (row.contains("output") && row["output"].is_object()) {
        p.output_obj = row["output"];
    }

    p.parent_step_id = row.value("parent_step_id", p.output_obj.value("parent_step_id", ""));
    p.group_kind = row.value("group_kind", p.output_obj.value("group_kind", ""));
    p.optional_flag = readBoolField(row, "optional_flag", readBoolField(p.output_obj, "optional", false));
    p.plan_revision = static_cast<int>(readInt64Field(row, "plan_revision", readInt64Field(p.output_obj, "plan_revision", 0)));
    p.source_start_epoch_ms = readInt64Field(row, "source_start_epoch_ms",
                                             readInt64Field(p.output_obj, "source_start_epoch_ms", 0));
    p.source_end_epoch_ms = readInt64Field(row, "source_end_epoch_ms",
                                           readInt64Field(p.output_obj, "source_end_epoch_ms", 0));
    p.stimulus_effective_epoch_ms = readInt64Field(row, "stimulus_effective_epoch_ms", 0);
    if (p.stimulus_effective_epoch_ms <= 0) {
        for (const char* dk : {"stimulus_effective_epoch_ms", "effect_epoch_ms",
                               "fault_applied_epoch_ms", "sim_effect_epoch_ms"}) {
            const int64_t dv = readInt64Field(p.output_obj, dk, 0);
            if (dv > 0) {
                p.stimulus_effective_epoch_ms = dv;
                break;
            }
        }
    }
    p.approx_mode = row.value("approx_mode", p.output_obj.value("approx_mode", ""));
    p.skipped = readBoolField(p.output_obj, "skipped", false);
    p.gate_blocked = readBoolField(p.output_obj, "gate_blocked", false);
    p.frozen_by_lease = readBoolField(p.output_obj, "frozen_by_lease", false);
    p.adjusted_by_rebind = readBoolField(p.output_obj, "adjusted_by_rebind", false);
    p.exec_status = p.output_obj.value("exec_status", "");

    const bool data_gate_rej =
        (row.contains("data") && row["data"].is_object() && hasTrueGatekeeperFlag(row["data"])) ||
        (p.output_obj.contains("data") && p.output_obj["data"].is_object() &&
         hasTrueGatekeeperFlag(p.output_obj["data"]));
    p.gatekeeper_rejected = !p.ok &&
                            (hasTrueGatekeeperFlag(row) ||
                             hasTrueGatekeeperFlag(p.output_obj) ||
                             data_gate_rej);

    if (p.node_name.empty()) {
        p.node_name = extractOwnerNodeFromPathLocal(p.target_path);
    }
    return p;
}

bool isAssertionSpecItem(const nlohmann::json& st) {
    if (!st.is_object()) return false;
    return st.value("type", "") == "assertion" ||
           st.value("action", "") == "assert" ||
           st.contains("assertion_id");
}

bool isStimulusSpecItem(const nlohmann::json& st) {
    if (!st.is_object() || isAssertionSpecItem(st)) return false;
    const std::string itype = st.value("type", "step");
    if (itype != "step" && itype != "task") return false;
    const std::string act = st.value("action", "command");
    return act != "wait" && act != "wait_until" && act != "branch" && act != "retrieve";
}

}  // namespace

nlohmann::json LayeredVerdictEngine::evaluateItemSample(const nlohmann::json& sample) {
    const std::string run_id = sample.value("run_id", "");
    const std::string item_id = sample.value("item_id", sample.value("id", ""));
    const std::string item_name = sample.value("item_name", sample.value("name", item_id));
    const bool optional_flag =
        readBoolField(sample, "optional_flag", readBoolField(sample, "optional", false));

    std::string exec_status = normalizeExecStatus(sample.value("exec_status", EXEC_STATUS_AS_PLANNED));

    const int64_t t_in_src_ms =
        readInt64Field(sample, "t_in_src_ms", readInt64Field(sample, "t_in_src", 0));
    const int64_t t_out_src_ms =
        readInt64Field(sample, "t_out_src_ms", readInt64Field(sample, "t_out_src", 0));
    const double eps_in_ms =
        std::max(0.0, readDoubleField(sample, "eps_in_ms", readDoubleField(sample, "eps_in", 0.0)));
    const double eps_out_ms =
        std::max(0.0, readDoubleField(sample, "eps_out_ms", readDoubleField(sample, "eps_out", 0.0)));
    const double delta_in_ms =
        std::max(0.0, readDoubleField(sample, "delta_in_ms", readDoubleField(sample, "delta_in", 0.0)));
    const double delta_out_ms =
        std::max(0.0, readDoubleField(sample, "delta_out_ms", readDoubleField(sample, "delta_out", 0.0)));
    const double biz_deadline_ms = std::max(0.0, readDoubleField(sample, "biz_deadline_ms", 0.0));
    const double extended_observe_ms = std::max(0.0, readDoubleField(sample, "extended_observe_ms", 0.0));
    const bool clock_drift_exceeded = readBoolField(sample, "clock_drift_exceeded", false);
    const bool sim_step_sync_ok = readBoolField(sample, "sim_step_sync_ok", true);

    const std::string custom_detail = sample.value("detail", "");

    auto buildRow = [&](const std::string& final_exec_status,
                        bool stimulus_valid,
                        bool functional_pass,
                        const std::string& timing_outcome,
                        double dt_obs,
                        double dt_min,
                        double dt_max,
                        bool late_recovered,
                        const std::string& detail_text) -> nlohmann::json {
        const bool item_passed =
            (final_exec_status == EXEC_STATUS_AS_PLANNED || final_exec_status == EXEC_STATUS_AFTER_ADJUST) &&
            stimulus_valid && functional_pass && (timing_outcome == OUTCOME_PASS_ON_TIME);
        return {
            {"run_id", run_id},
            {"item_id", item_id},
            {"item_name", item_name},
            {"optional_flag", optional_flag},
            {"exec_status", final_exec_status},
            {"stimulus_valid", stimulus_valid},
            {"functional_pass", functional_pass},
            {"timing_outcome", timing_outcome},
            {"t_in_src_ms", t_in_src_ms},
            {"t_out_src_ms", t_out_src_ms},
            {"t_out_confirmed_src_ms", readInt64Field(sample, "t_out_confirmed_src_ms", t_out_src_ms)},
            {"t_in_approx_mode", sample.value("t_in_approx_mode", "")},
            {"hold_required_ms", readDoubleField(sample, "hold_required_ms", 0.0)},
            {"hold_achieved_ms", readDoubleField(sample, "hold_achieved_ms", 0.0)},
            {"extended_observe_ms", extended_observe_ms},
            {"dt_observed_ms", dt_obs},
            {"dt_min_ms", dt_min},
            {"dt_max_ms", dt_max},
            {"biz_deadline_ms", biz_deadline_ms},
            {"late_recovered", late_recovered},
            {"eps_in_ms", eps_in_ms},
            {"eps_out_ms", eps_out_ms},
            {"delta_in_ms", delta_in_ms},
            {"delta_out_ms", delta_out_ms},
            {"passed", item_passed},
            {"verdict_category", outcomeToVerdictCategory(timing_outcome)},
            {"detail", detail_text}
        };
    };

    // Gate 0: Non-executed sub-item statuses (6-state separation redline)
    if (isNonExecutedStatus(exec_status)) {
        std::string det = custom_detail;
        if (det.empty()) {
            if (exec_status == EXEC_STATUS_WINDOW_INSUFFICIENT) {
                det = "剩余时间窗口不足，测试子项已按规划裁剪取消 [ITEM_NOT_EXECUTED]";
            } else if (exec_status == EXEC_STATUS_PRECOND_UNMET) {
                det = "前置门控条件未满足，测试子项跳过未执行 [ITEM_NOT_EXECUTED]";
            } else {
                det = "受控节点通信中断或非幂等动作终态未知，测试子项执行状态未知 [ITEM_NOT_EXECUTED]";
            }
        }
        return buildRow(exec_status, false, false, OUTCOME_ITEM_NOT_EXECUTED, 0.0, 0.0, 0.0, false, det);
    }

    // Layer 1a: Stimulus effectiveness check
    bool stimulus_effective = true;
    if (sample.contains("stimulus_effective") && sample["stimulus_effective"].is_boolean()) {
        stimulus_effective = sample["stimulus_effective"].get<bool>();
    } else if (sample.contains("stimulus_valid") && sample["stimulus_valid"].is_boolean()) {
        stimulus_effective = sample["stimulus_valid"].get<bool>();
    }
    const bool require_stimulus_ts = readBoolField(sample, "require_stimulus_ts", false);
    if (exec_status == EXEC_STATUS_STIMULUS_FAILED ||
        !stimulus_effective ||
        (require_stimulus_ts && t_in_src_ms <= 0)) {
        std::string det = custom_detail;
        if (det.empty()) {
            if (require_stimulus_ts && t_in_src_ms <= 0 && stimulus_effective &&
                exec_status != EXEC_STATUS_STIMULUS_FAILED) {
                det = "缺少有效的源端前置激励时间戳，施测有效性核查未通过 [STIMULUS_NOT_EFFECTIVE]";
            } else {
                det = "前置激励未实际生效，归类为施测异常而非被测业务功能缺陷 [STIMULUS_NOT_EFFECTIVE]";
            }
        }
        return buildRow(EXEC_STATUS_STIMULUS_FAILED, false, false, OUTCOME_STIMULUS_NOT_EFFECTIVE,
                        0.0, 0.0, 0.0, false, det);
    }

    const double s_obs = resolveObservedSourceDeltaMs(sample, t_in_src_ms, t_out_src_ms);
    const double dt_min_ms = std::max(0.0, s_obs - eps_in_ms - eps_out_ms - delta_out_ms);
    const double dt_max_ms = s_obs + eps_in_ms + eps_out_ms + delta_in_ms;

    // Layer 1b: Simulation step sync & observation window continuity check
    if (!sim_step_sync_ok) {
        std::string det = custom_detail.empty()
            ? "仿真环境步进同步核查未通过，观测证据不足，不计入被测软件功能缺陷 [INSUFFICIENT_OBSERVATION]"
            : custom_detail;
        return buildRow(exec_status, true, false, OUTCOME_INSUFFICIENT_OBS,
                        s_obs, dt_min_ms, dt_max_ms, false, det);
    }

    const DropoutCheckResult dropout =
        checkObservationContinuity(sample, t_in_src_ms, biz_deadline_ms, extended_observe_ms);
    if (dropout.has_dropout) {
        std::string det = custom_detail.empty()
            ? (dropout.reason + "，观测证据不足，不计入被测软件功能缺陷 [INSUFFICIENT_OBSERVATION]")
            : custom_detail;
        return buildRow(exec_status, true, false, OUTCOME_INSUFFICIENT_OBS,
                        s_obs, dt_min_ms, dt_max_ms, false, det);
    }

    // Layer 2: Business functional correctness (across deadline + extended observation window & hold check)
    std::string func_fail_reason;
    const bool func_ok = evaluateFunctionalAchievement(sample, t_out_src_ms, func_fail_reason);
    if (!func_ok) {
        std::string det = custom_detail.empty()
            ? (func_fail_reason + " [FAIL_FUNCTIONAL]")
            : custom_detail;
        return buildRow(exec_status, true, false, OUTCOME_FAIL_FUNCTIONAL,
                        s_obs, dt_min_ms, dt_max_ms, false, det);
    }

    // Layer 3: Dual-end non-anticipative observation lag & clock-residual interval timing verdict
    if (biz_deadline_ms <= 0.0) {
        std::string det = custom_detail.empty()
            ? "业务功能核查通过 (无时限约束子项) [PASS_ON_TIME]"
            : custom_detail;
        return buildRow(exec_status, true, true, OUTCOME_PASS_ON_TIME,
                        s_obs, dt_min_ms, dt_max_ms, false, det);
    }

    if (clock_drift_exceeded) {
        std::string det = custom_detail.empty()
            ? ("运行期间节点时钟漂移超出容差阈值，响应时间区间 [" + formatMs(dt_min_ms) + ", " +
               formatMs(dt_max_ms) + "]ms 时效证据不足 [INCONCLUSIVE_TIMING]")
            : custom_detail;
        return buildRow(exec_status, true, true, OUTCOME_INCONCLUSIVE_TIMING,
                        s_obs, dt_min_ms, dt_max_ms, false, det);
    }

    const bool all_sub_assertions_on_time =
        !sample.contains("functional_pass_within_deadline") ||
        readBoolField(sample, "functional_pass_within_deadline", true);
    const bool sub_assertion_late_recovered =
        readBoolField(sample, "functional_recovered_in_ext", false);

    if (!all_sub_assertions_on_time && sub_assertion_late_recovered) {
        std::string det = custom_detail.empty()
            ? ("测试子项内存在超出自身业务截止时限但在扩展观察期晚恢复的断言 [FAIL_TIMEOUT_LATE]")
            : custom_detail;
        return buildRow(exec_status, true, true, OUTCOME_FAIL_TIMEOUT_LATE,
                        s_obs, dt_min_ms, dt_max_ms, true, det);
    }

    if (dt_max_ms <= biz_deadline_ms && all_sub_assertions_on_time) {
        std::string det = custom_detail.empty()
            ? ("响应时间不确定区间 [" + formatMs(dt_min_ms) + ", " + formatMs(dt_max_ms) +
               "]ms 整体不大于业务截止时限 " + formatMs(biz_deadline_ms) + "ms，按时达标 [PASS_ON_TIME]")
            : custom_detail;
        return buildRow(exec_status, true, true, OUTCOME_PASS_ON_TIME,
                        s_obs, dt_min_ms, dt_max_ms, false, det);
    }

    if (dt_min_ms > biz_deadline_ms) {
        std::string det = custom_detail.empty()
            ? ("业务功能在扩展观察期恢复，但响应时间下界 " + formatMs(dt_min_ms) +
               "ms 超出业务截止时限 " + formatMs(biz_deadline_ms) +
               "ms (区间 [" + formatMs(dt_min_ms) + ", " + formatMs(dt_max_ms) +
               "]ms)，超时晚恢复违约 [FAIL_TIMEOUT_LATE]")
            : custom_detail;
        return buildRow(exec_status, true, true, OUTCOME_FAIL_TIMEOUT_LATE,
                        s_obs, dt_min_ms, dt_max_ms, true, det);
    }

    std::string det = custom_detail.empty()
        ? ("响应时间不确定区间 [" + formatMs(dt_min_ms) + ", " + formatMs(dt_max_ms) +
           "]ms 横跨业务截止时限 " + formatMs(biz_deadline_ms) +
           "ms，受观测滞后与时钟残差限制判为时效证据不足 [INCONCLUSIVE_TIMING]")
        : custom_detail;
    return buildRow(exec_status, true, true, OUTCOME_INCONCLUSIVE_TIMING,
                    s_obs, dt_min_ms, dt_max_ms, false, det);
}

nlohmann::json LayeredVerdictEngine::evaluateSinglePointBaseline(const nlohmann::json& sample) {
    const std::string run_id = sample.value("run_id", "");
    const std::string item_id = sample.value("item_id", sample.value("id", ""));
    const std::string item_name = sample.value("item_name", sample.value("name", item_id));
    const bool optional_flag =
        readBoolField(sample, "optional_flag", readBoolField(sample, "optional", false));
    const std::string raw_exec_status = normalizeExecStatus(sample.value("exec_status", EXEC_STATUS_AS_PLANNED));

    const int64_t t_in_src_ms =
        readInt64Field(sample, "t_in_src_ms", readInt64Field(sample, "t_in_src", 0));
    const int64_t t_out_src_ms =
        readInt64Field(sample, "t_out_src_ms", readInt64Field(sample, "t_out_src", 0));
    const int64_t t_in_center_ms =
        readInt64Field(sample, "t_in_center_ms", readInt64Field(sample, "t_in_center", t_in_src_ms));
    const int64_t t_out_center_ms =
        readInt64Field(sample, "t_out_center_ms", readInt64Field(sample, "t_out_center", t_out_src_ms));
    const double biz_deadline_ms = std::max(0.0, readDoubleField(sample, "biz_deadline_ms", 0.0));

    double dt_center_ms = 0.0;
    const bool has_c_in = (sample.contains("t_in_center_ms") && sample["t_in_center_ms"].is_number()) ||
                          (sample.contains("t_in_center") && sample["t_in_center"].is_number());
    const bool has_c_out = (sample.contains("t_out_center_ms") && sample["t_out_center_ms"].is_number()) ||
                           (sample.contains("t_out_center") && sample["t_out_center"].is_number());
    if ((t_in_center_ms > 0 && t_out_center_ms > 0) ||
        (has_c_in && has_c_out && (t_in_center_ms != 0 || t_out_center_ms != 0))) {
        dt_center_ms = std::max(0.0, static_cast<double>(t_out_center_ms - t_in_center_ms));
    } else if (sample.contains("dt_center_ms") && sample["dt_center_ms"].is_number()) {
        dt_center_ms = std::max(0.0, sample["dt_center_ms"].get<double>());
    } else {
        dt_center_ms = resolveObservedSourceDeltaMs(sample, t_in_src_ms, t_out_src_ms);
    }

    if (isNonExecutedStatus(raw_exec_status)) {
        return {
            {"run_id", run_id},
            {"item_id", item_id},
            {"item_name", item_name},
            {"optional_flag", optional_flag},
            {"exec_status", raw_exec_status},
            {"stimulus_valid", false},
            {"functional_pass", false},
            {"timing_outcome", OUTCOME_ITEM_NOT_EXECUTED},
            {"t_in_center_ms", t_in_center_ms},
            {"t_out_center_ms", t_out_center_ms},
            {"dt_center_ms", dt_center_ms},
            {"biz_deadline_ms", biz_deadline_ms},
            {"late_recovered", false},
            {"passed", false},
            {"verdict_category", "TEST_SYSTEM_EXCEPTION"},
            {"detail", "中心单点基线: 测试子项未执行 [ITEM_NOT_EXECUTED]"}
        };
    }

    bool stim_eff = true;
    if (sample.contains("stimulus_effective") && sample["stimulus_effective"].is_boolean()) {
        stim_eff = sample["stimulus_effective"].get<bool>();
    } else if (sample.contains("stimulus_valid") && sample["stimulus_valid"].is_boolean()) {
        stim_eff = sample["stimulus_valid"].get<bool>();
    }
    const bool naive_assumes_stimulus_sent = readBoolField(sample, "naive_assumes_stimulus_sent", true);

    bool center_func_ok = false;
    if (sample.contains("center_observed_pass") && sample["center_observed_pass"].is_boolean()) {
        center_func_ok = sample["center_observed_pass"].get<bool>();
    } else if (naive_assumes_stimulus_sent &&
               (!stim_eff || raw_exec_status == EXEC_STATUS_STIMULUS_FAILED)) {
        // Naive single-point baseline lacks Layer-1 stimulus validity check and misattributes
        // missing target state change to a SUT functional defect.
        center_func_ok = false;
    } else {
        const bool truncates_at_dl = readBoolField(sample, "single_point_truncates_at_deadline", false);
        const bool has_within_flag =
            sample.contains("functional_pass_within_deadline") && sample["functional_pass_within_deadline"].is_boolean();
        if (truncates_at_dl && biz_deadline_ms > 0.0 &&
            (dt_center_ms > biz_deadline_ms || (has_within_flag && !sample["functional_pass_within_deadline"].get<bool>()))) {
            center_func_ok = false;
        } else if (has_within_flag && !sample["functional_pass_within_deadline"].get<bool>() &&
                   !readBoolField(sample, "single_point_has_ext_window", false)) {
            center_func_ok = false;
        } else {
            std::string unused_reason;
            center_func_ok = evaluateFunctionalAchievement(sample, t_out_center_ms, unused_reason);
        }
    }

    std::string eff_exec_status =
        (raw_exec_status == EXEC_STATUS_STIMULUS_FAILED && naive_assumes_stimulus_sent)
            ? std::string(EXEC_STATUS_AS_PLANNED)
            : raw_exec_status;

    if (!center_func_ok) {
        return {
            {"run_id", run_id},
            {"item_id", item_id},
            {"item_name", item_name},
            {"optional_flag", optional_flag},
            {"exec_status", eff_exec_status},
            {"stimulus_valid", true},
            {"functional_pass", false},
            {"timing_outcome", OUTCOME_FAIL_FUNCTIONAL},
            {"t_in_center_ms", t_in_center_ms},
            {"t_out_center_ms", t_out_center_ms},
            {"dt_center_ms", dt_center_ms},
            {"biz_deadline_ms", biz_deadline_ms},
            {"late_recovered", false},
            {"passed", false},
            {"verdict_category", "SUT_VERDICT"},
            {"detail", "中心单点基线: 未做施测有效性及断流核查，直接判为被测业务功能失败 [FAIL_FUNCTIONAL]"}
        };
    }

    if (biz_deadline_ms > 0.0 && dt_center_ms > biz_deadline_ms) {
        return {
            {"run_id", run_id},
            {"item_id", item_id},
            {"item_name", item_name},
            {"optional_flag", optional_flag},
            {"exec_status", eff_exec_status},
            {"stimulus_valid", true},
            {"functional_pass", true},
            {"timing_outcome", OUTCOME_FAIL_TIMEOUT_LATE},
            {"t_in_center_ms", t_in_center_ms},
            {"t_out_center_ms", t_out_center_ms},
            {"dt_center_ms", dt_center_ms},
            {"biz_deadline_ms", biz_deadline_ms},
            {"late_recovered", true},
            {"passed", false},
            {"verdict_category", "SUT_VERDICT"},
            {"detail", "中心单点基线: 中心侧观测时延 " + formatMs(dt_center_ms) +
                       "ms > 业务时限 " + formatMs(biz_deadline_ms) + "ms [FAIL_TIMEOUT_LATE]"}
        };
    }

    return {
        {"run_id", run_id},
        {"item_id", item_id},
        {"item_name", item_name},
        {"optional_flag", optional_flag},
        {"exec_status", eff_exec_status},
        {"stimulus_valid", true},
        {"functional_pass", true},
        {"timing_outcome", OUTCOME_PASS_ON_TIME},
        {"t_in_center_ms", t_in_center_ms},
        {"t_out_center_ms", t_out_center_ms},
        {"dt_center_ms", dt_center_ms},
        {"biz_deadline_ms", biz_deadline_ms},
        {"late_recovered", false},
        {"passed", true},
        {"verdict_category", "SUT_VERDICT"},
        {"detail", "中心单点基线: 中心侧单点时延 " + formatMs(dt_center_ms) +
                   "ms <= 业务时限 " + formatMs(biz_deadline_ms) + "ms [PASS_ON_TIME]"}
    };
}

nlohmann::json LayeredVerdictEngine::evaluateBatchComparison(const nlohmann::json& samples_array) {
    const nlohmann::json* arr_ptr = nullptr;
    if (samples_array.is_array()) {
        arr_ptr = &samples_array;
    } else if (samples_array.is_object() && samples_array.contains("samples") &&
               samples_array["samples"].is_array()) {
        arr_ptr = &samples_array["samples"];
    }

    nlohmann::json comparisons = nlohmann::json::array();
    nlohmann::json layered_outcomes = nlohmann::json::array();
    nlohmann::json baseline_outcomes = nlohmann::json::array();

    int total = 0;
    int differing_count = 0;
    int ground_truth_count = 0;
    int layered_match_count = 0;
    int baseline_match_count = 0;
    int layered_false_pass_count = 0;
    int baseline_false_pass_count = 0;

    if (arr_ptr != nullptr) {
        for (const auto& s : *arr_ptr) {
            if (!s.is_object()) continue;
            nlohmann::json layered = evaluateItemSample(s);
            nlohmann::json baseline = evaluateSinglePointBaseline(s);

            const std::string l_out = layered.value("timing_outcome", "");
            const std::string b_out = baseline.value("timing_outcome", "");
            const bool differ = (l_out != b_out);
            if (differ) ++differing_count;

            std::string expected_truth =
                s.value("expected_timing_outcome",
                        s.value("expected_outcome", s.value("ground_truth_outcome", "")));

            nlohmann::json entry = {
                {"index", total},
                {"item_id", layered.value("item_id", "")},
                {"item_name", layered.value("item_name", "")},
                {"layered_3d", layered},
                {"layered", layered},
                {"single_point_baseline", baseline},
                {"differ", differ}
            };

            if (!expected_truth.empty()) {
                ++ground_truth_count;
                const bool l_match = (l_out == expected_truth);
                const bool b_match = (b_out == expected_truth);
                if (l_match) ++layered_match_count;
                if (b_match) ++baseline_match_count;
                if (l_out == OUTCOME_PASS_ON_TIME && expected_truth != OUTCOME_PASS_ON_TIME) {
                    ++layered_false_pass_count;
                }
                if (b_out == OUTCOME_PASS_ON_TIME && expected_truth != OUTCOME_PASS_ON_TIME) {
                    ++baseline_false_pass_count;
                }
                entry["expected_outcome"] = expected_truth;
                entry["layered_matches_truth"] = l_match;
                entry["baseline_matches_truth"] = b_match;
            }

            layered_outcomes.push_back(std::move(layered));
            baseline_outcomes.push_back(std::move(baseline));
            comparisons.push_back(std::move(entry));
            ++total;
        }
    }

    return {
        {"total_samples", total},
        {"differing_count", differing_count},
        {"disagreement_count", differing_count},
        {"ground_truth_count", ground_truth_count},
        {"layered_accuracy_count", layered_match_count},
        {"baseline_accuracy_count", baseline_match_count},
        {"baseline_misjudgment_count", ground_truth_count - baseline_match_count},
        {"layered_false_pass_count", layered_false_pass_count},
        {"baseline_false_pass_count", baseline_false_pass_count},
        {"layered_3d", layered_outcomes},
        {"layered_outcomes", std::move(layered_outcomes)},
        {"single_point_baseline", baseline_outcomes},
        {"baseline_outcomes", std::move(baseline_outcomes)},
        {"results", comparisons},
        {"comparisons", comparisons},
        {"items", std::move(comparisons)}
    };
}

bool LayeredVerdictEngine::isNodeGatekeeperRejected(const nlohmann::json& step_res) {
    if (!step_res.is_object() || readBoolField(step_res, "ok", false)) {
        return false;
    }
    if (hasTrueGatekeeperFlag(step_res)) {
        return true;
    }
    if (step_res.contains("output") && step_res["output"].is_object() &&
        hasTrueGatekeeperFlag(step_res["output"])) {
        return true;
    }
    if (step_res.contains("data") && step_res["data"].is_object() &&
        hasTrueGatekeeperFlag(step_res["data"])) {
        return true;
    }
    if (step_res.contains("output") && step_res["output"].is_object() &&
        step_res["output"].contains("data") && step_res["output"]["data"].is_object() &&
        hasTrueGatekeeperFlag(step_res["output"]["data"])) {
        return true;
    }
    return false;
}

nlohmann::json LayeredVerdictEngine::finalizeRunOutcomes(
    const std::string& run_id,
    const nlohmann::json& spec,
    const std::vector<nlohmann::json>& preset_item_outcomes,
    bool clock_drift_exceeded,
    bool sim_step_sync_ok,
    SqliteStore& store,
    const GlobalResourceTree& global_tree) {
    const nlohmann::json detail = store.getRunDetail(run_id);
    const nlohmann::json raw_steps = detail.value("step_logs", nlohmann::json::array());
    const nlohmann::json raw_assertions = detail.value("assertion_results", nlohmann::json::array());
    const nlohmann::json existing_db_outcomes = detail.value("test_item_outcomes", nlohmann::json::array());
    const nlohmann::json table_win_summary = detail.value("table_window_summary", nlohmann::json::array());
    const nlohmann::json metric_series = detail.value("metric_series", nlohmann::json::array());

    const auto node_bounds = extractNodeUncertaintyMap(spec, global_tree);

    // Index executed step logs in execution order (focusing on 测试执行 stage, keeping fallback lookup across all stages)
    std::vector<ParsedStepLog> exec_stage_steps;
    std::unordered_map<std::string, std::size_t> exec_step_idx_by_id;
    std::unordered_map<std::string, ParsedStepLog> any_step_by_id;

    if (raw_steps.is_array()) {
        for (const auto& row : raw_steps) {
            if (!row.is_object()) continue;
            ParsedStepLog p = parseStepLogEntry(row);
            if (p.step_id.empty()) continue;
            any_step_by_id[p.step_id] = p;
            if (isBusinessStageName(row.value("stage", ""))) {
                exec_step_idx_by_id[p.step_id] = exec_stage_steps.size();
                exec_stage_steps.push_back(std::move(p));
            }
        }
    }

    // Index assertion results across all business execution phases
    std::vector<nlohmann::json> exec_assertions;
    std::unordered_map<std::string, nlohmann::json> exec_assertion_by_id;
    if (raw_assertions.is_array()) {
        for (const auto& a : raw_assertions) {
            if (!a.is_object() || !isBusinessStageName(a.value("stage", ""))) continue;
            const std::string aid = a.value("assertion_id", "");
            exec_assertions.push_back(a);
            if (!aid.empty()) {
                exec_assertion_by_id[aid] = a;
            }
        }
    }
    // Also synthesize assertion records for any local predispatch assert shards logged only in step_logs
    for (const auto& sl : exec_stage_steps) {
        if (sl.action_type == "assert" && !sl.skipped && !sl.gatekeeper_rejected &&
            exec_assertion_by_id.find(sl.step_id) == exec_assertion_by_id.end()) {
            nlohmann::json synth_a = {
                {"stage", "测试执行"},
                {"assertion_id", sl.step_id},
                {"name", sl.step_name},
                {"mode", "immediate"},
                {"expression", sl.target_path},
                {"passed", sl.ok},
                {"late_recovered", false},
                {"outcome", sl.ok ? OUTCOME_PASS_ON_TIME : OUTCOME_FAIL_FUNCTIONAL},
                {"elapsed_ms", sl.duration_ms},
                {"detail", sl.message},
                {"timestamp_ms", sl.source_end_epoch_ms > 0 ? sl.source_end_epoch_ms : sl.end_epoch_ms}
            };
            exec_assertions.push_back(synth_a);
            exec_assertion_by_id[sl.step_id] = std::move(synth_a);
        }
    }

    // Merge pre-recorded outcomes (DB rows inserted during run + caller preset_item_outcomes; caller preset wins)
    std::vector<nlohmann::json> merged_presets;
    std::unordered_map<std::string, std::size_t> preset_idx_by_key;
    auto absorbPreset = [&](const nlohmann::json& po, bool overwrite) {
        if (!po.is_object()) return;
        const std::string pid = po.value("item_id", "");
        const std::string pname = po.value("item_name", pid);
        const std::string primary_key = !pid.empty() ? pid : pname;
        if (primary_key.empty()) return;

        auto it = preset_idx_by_key.find(primary_key);
        if (it == preset_idx_by_key.end() && !pname.empty()) {
            it = preset_idx_by_key.find(pname);
        }
        if (it != preset_idx_by_key.end()) {
            if (overwrite) {
                const std::string prev_st =
                    normalizeExecStatus(merged_presets[it->second].value("exec_status", ""));
                const std::string next_st =
                    normalizeExecStatus(po.value("exec_status", ""));
                const bool prev_terminal_non_ok =
                    isNonExecutedStatus(prev_st) || prev_st == EXEC_STATUS_STIMULUS_FAILED;
                const bool next_only_executed =
                    (next_st == EXEC_STATUS_AS_PLANNED || next_st == EXEC_STATUS_AFTER_ADJUST);
                if (!prev_terminal_non_ok || !next_only_executed) {
                    merged_presets[it->second] = po;
                    if (!pid.empty()) preset_idx_by_key[pid] = it->second;
                    if (!pname.empty()) preset_idx_by_key[pname] = it->second;
                }
            }
            return;
        }
        const std::size_t idx = merged_presets.size();
        merged_presets.push_back(po);
        if (!pid.empty()) preset_idx_by_key[pid] = idx;
        if (!pname.empty()) preset_idx_by_key[pname] = idx;
    };

    if (existing_db_outcomes.is_array()) {
        for (const auto& db_o : existing_db_outcomes) {
            absorbPreset(db_o, false);
        }
    }
    for (const auto& pre_o : preset_item_outcomes) {
        absorbPreset(pre_o, true);
    }

    std::vector<bool> preset_consumed(merged_presets.size(), false);

    struct DeclaredItemGroup {
        std::string group_key;
        std::string item_id;
        std::string item_name;
        bool optional_flag = false;
        bool in_conditional_branch = false;
        bool from_explicit_tag = false;
        std::string preceding_stimulus_step_id;
        nlohmann::json explicit_item_spec = nlohmann::json::object();
        std::vector<nlohmann::json> stimulus_specs;
        std::vector<nlohmann::json> assertion_specs;
        std::vector<std::string> all_step_ids;
    };

    std::vector<DeclaredItemGroup> item_groups;
    std::unordered_map<std::string, std::size_t> group_idx_by_tag;
    std::unordered_set<std::string> claimed_assertion_ids;

    // 1. Optional explicit spec["test_items"] declarations
    if (spec.is_object() && spec.contains("test_items") && spec["test_items"].is_array()) {
        for (const auto& ti : spec["test_items"]) {
            if (!ti.is_object()) continue;
            const std::string tid = ti.value("item_id", ti.value("test_item", ti.value("name", "")));
            const std::string tname = ti.value("item_name", ti.value("test_item", ti.value("name", tid)));
            if (tid.empty() && tname.empty()) continue;
            const std::string gkey = !tname.empty() ? tname : tid;
            if (group_idx_by_tag.count(gkey)) continue;

            DeclaredItemGroup g;
            g.group_key = gkey;
            g.item_id = !tid.empty() ? tid : tname;
            g.item_name = !tname.empty() ? tname : tid;
            g.optional_flag = readBoolField(ti, "optional_flag", readBoolField(ti, "optional", false));
            g.from_explicit_tag = true;
            g.explicit_item_spec = ti;
            if (ti.contains("stimulus_step_id") && ti["stimulus_step_id"].is_string()) {
                const std::string ssid = ti["stimulus_step_id"].get<std::string>();
                if (!ssid.empty()) {
                    g.preceding_stimulus_step_id = ssid;
                    g.all_step_ids.push_back(ssid);
                }
            }
            if (ti.contains("assertion_id") && ti["assertion_id"].is_string()) {
                const std::string aid = ti["assertion_id"].get<std::string>();
                if (!aid.empty()) {
                    claimed_assertion_ids.insert(aid);
                    g.all_step_ids.push_back(aid);
                }
            }
            group_idx_by_tag[gkey] = item_groups.size();
            if (!g.item_id.empty()) group_idx_by_tag[g.item_id] = item_groups.size();
            item_groups.push_back(std::move(g));
        }
    }

    // 2. Walk spec["stages"]["测试执行"] and event_watchers in 测试执行
    std::string rolling_stimulus_step_id;
    std::unordered_map<std::string, nlohmann::json> untagged_assertion_specs;
    std::unordered_map<std::string, std::string> untagged_assertion_prev_stim;
    std::unordered_set<std::string> stages_with_activity;
    if (raw_steps.is_array()) {
        for (const auto& row : raw_steps) {
            if (row.is_object() && !row.value("stage", "").empty()) {
                stages_with_activity.insert(row.value("stage", ""));
            }
        }
    }
    if (raw_assertions.is_array()) {
        for (const auto& row : raw_assertions) {
            if (row.is_object() && !row.value("stage", "").empty()) {
                stages_with_activity.insert(row.value("stage", ""));
            }
        }
    }

    std::string current_walk_stage;
    std::unordered_map<std::string, std::string> group_declared_stage;

    std::function<void(const nlohmann::json&, bool)> walkExecItems =
        [&](const nlohmann::json& arr, bool inside_branch) {
            if (!arr.is_array()) return;
            for (const auto& item : arr) {
                if (!item.is_object()) continue;
                const std::string itype = item.value("type", "step");
                if (itype == "parallel" && item.contains("branches") && item["branches"].is_array()) {
                    walkExecItems(item["branches"], inside_branch);
                    continue;
                }
                if (itype == "if_branch") {
                    if (item.contains("then_items")) walkExecItems(item["then_items"], true);
                    if (item.contains("else_items")) walkExecItems(item["else_items"], true);
                    continue;
                }

                const std::string sid = item.value("step_id", item.value("assertion_id", ""));
                const std::string tag = item.value("test_item", "");
                const bool is_assert = isAssertionSpecItem(item);
                const bool is_stim = isStimulusSpecItem(item);

                if (!tag.empty()) {
                    std::size_t gidx = 0;
                    auto git = group_idx_by_tag.find(tag);
                    if (git == group_idx_by_tag.end()) {
                        DeclaredItemGroup g;
                        g.group_key = tag;
                        g.item_id = item.value("item_id", tag);
                        g.item_name = tag;
                        g.optional_flag = readBoolField(item, "optional", readBoolField(item, "optional_flag", false));
                        g.in_conditional_branch = inside_branch;
                        g.from_explicit_tag = true;
                        g.preceding_stimulus_step_id = rolling_stimulus_step_id;
                        gidx = item_groups.size();
                        group_idx_by_tag[tag] = gidx;
                        if (!current_walk_stage.empty()) {
                            group_declared_stage[tag] = current_walk_stage;
                        }
                        item_groups.push_back(std::move(g));
                    } else {
                        gidx = git->second;
                        if (readBoolField(item, "optional", readBoolField(item, "optional_flag", false))) {
                            item_groups[gidx].optional_flag = true;
                        }
                        if (!inside_branch) {
                            item_groups[gidx].in_conditional_branch = false;
                        }
                        if (item_groups[gidx].preceding_stimulus_step_id.empty()) {
                            item_groups[gidx].preceding_stimulus_step_id = rolling_stimulus_step_id;
                        }
                    }
                    if (!sid.empty()) {
                        item_groups[gidx].all_step_ids.push_back(sid);
                    }
                    if (is_assert) {
                        item_groups[gidx].assertion_specs.push_back(item);
                        if (!sid.empty()) claimed_assertion_ids.insert(sid);
                    } else {
                        item_groups[gidx].stimulus_specs.push_back(item);
                    }
                } else if (is_assert && !sid.empty()) {
                    untagged_assertion_specs[sid] = item;
                    untagged_assertion_prev_stim[sid] = rolling_stimulus_step_id;
                }

                if (is_stim && !sid.empty()) {
                    rolling_stimulus_step_id = sid;
                } else if (item.value("action", "") == "wait") {
                    // An intentional wait step separates preceding stimulus from subsequent assertion deadline
                    rolling_stimulus_step_id.clear();
                }
            }
        };

    if (spec.is_object() && spec.contains("stages") && spec["stages"].is_object()) {
        for (const auto& bstg : resolveBusinessStageOrder(spec)) {
            if (spec["stages"].contains(bstg)) {
                current_walk_stage = bstg;
                walkExecItems(spec["stages"][bstg], false);
            }
        }
    }
    if (spec.is_object() && spec.contains("event_watchers") && spec["event_watchers"].is_array()) {
        for (const auto& ew : spec["event_watchers"]) {
            if (!ew.is_object() || !isBusinessStageName(ew.value("stage", ""))) continue;
            if (ew.contains("actions") && ew["actions"].is_array()) {
                walkExecItems(ew["actions"], true);
            } else if (ew.contains("then_steps") && ew["then_steps"].is_array()) {
                walkExecItems(ew["then_steps"], true);
            }
        }
    }

    // 3. Synthesize default items for executed untagged assertions in 测试执行
    for (const auto& ares : exec_assertions) {
        const std::string aid = ares.value("assertion_id", "");
        if (aid.empty() || claimed_assertion_ids.count(aid)) continue;
        claimed_assertion_ids.insert(aid);

        DeclaredItemGroup g;
        g.group_key = aid;
        g.item_id = aid;
        g.item_name = ares.value("name", aid);
        g.from_explicit_tag = false;
        g.all_step_ids.push_back(aid);
        auto sit = untagged_assertion_specs.find(aid);
        if (sit != untagged_assertion_specs.end()) {
            g.assertion_specs.push_back(sit->second);
            g.optional_flag = readBoolField(sit->second, "optional", false);
            g.preceding_stimulus_step_id = untagged_assertion_prev_stim[aid];
        }
        item_groups.push_back(std::move(g));
    }

    // Lazy cache for table_window_rows and metric_samples when stream gap checks are needed
    bool loaded_obs_streams = false;
    nlohmann::json cached_table_rows = nlohmann::json::array();
    nlohmann::json cached_metric_samples = nlohmann::json::array();
    auto ensureObsStreamsLoaded = [&]() {
        if (loaded_obs_streams) return;
        loaded_obs_streams = true;
        if (table_win_summary.is_array() && !table_win_summary.empty()) {
            cached_table_rows = store.queryTableWindowRows(run_id, "", 0, "", "", 5000);
        }
        if (metric_series.is_array() && !metric_series.empty()) {
            cached_metric_samples = store.queryRunSamples(run_id, "", "", 5000);
        }
    };

    const double global_max_gap_ms =
        spec.is_object() ? std::max(0.0, readDoubleField(spec, "max_allowed_gap_ms", 0.0)) : 0.0;

    std::vector<nlohmann::json> outcomes;
    outcomes.reserve(item_groups.size() + merged_presets.size());

    // Evaluate each declared/synthesized group
    for (auto& g : item_groups) {
        // Match preset outcome if any
        const nlohmann::json* matched_preset = nullptr;
        auto tryMatchPresetKey = [&](const std::string& k) {
            if (k.empty() || matched_preset != nullptr) return;
            auto pit = preset_idx_by_key.find(k);
            if (pit != preset_idx_by_key.end()) {
                preset_consumed[pit->second] = true;
                matched_preset = &merged_presets[pit->second];
            }
        };
        tryMatchPresetKey(g.item_id);
        tryMatchPresetKey(g.item_name);
        for (const auto& sid : g.all_step_ids) {
            tryMatchPresetKey(sid);
        }

        if (matched_preset != nullptr) {
            if (!matched_preset->value("item_id", "").empty() && g.all_step_ids.size() <= 1) {
                g.item_id = matched_preset->value("item_id", g.item_id);
            }
            if (matched_preset->contains("optional_flag") || matched_preset->contains("optional")) {
                g.optional_flag = g.optional_flag ||
                                  readBoolField(*matched_preset, "optional_flag",
                                                readBoolField(*matched_preset, "optional", false));
            }
            const std::string pre_st = normalizeExecStatus(matched_preset->value("exec_status", ""));
            if (isNonExecutedStatus(pre_st) || pre_st == EXEC_STATUS_STIMULUS_FAILED) {
                nlohmann::json pre_sample = *matched_preset;
                pre_sample["run_id"] = run_id;
                pre_sample["item_id"] = g.item_id;
                pre_sample["item_name"] = g.item_name;
                pre_sample["optional_flag"] = g.optional_flag;
                pre_sample["exec_status"] = pre_st;
                outcomes.push_back(evaluateItemSample(pre_sample));
                continue;
            }
        }

        // Determine exec_status & stimulus validity from step_logs
        std::string exec_status =
            (matched_preset != nullptr)
                ? normalizeExecStatus(matched_preset->value("exec_status", EXEC_STATUS_AS_PLANNED))
                : normalizeExecStatus(g.explicit_item_spec.value("exec_status", EXEC_STATUS_AS_PLANNED));

        bool any_step_executed = false;
        bool any_stim_failed = false;
        bool any_gatekeeper_rejected = false;
        bool any_adjusted_by_rebind = false;
        std::string stim_fail_msg;
        std::string non_exec_status;
        std::string non_exec_msg;
        const ParsedStepLog* primary_stim_log = nullptr;

        for (const auto& st_spec : g.stimulus_specs) {
            const std::string sid = st_spec.value("step_id", "");
            if (sid.empty()) continue;
            auto sit = exec_step_idx_by_id.find(sid);
            const ParsedStepLog* slog = nullptr;
            if (sit != exec_step_idx_by_id.end()) {
                slog = &exec_stage_steps[sit->second];
            } else {
                auto ait = any_step_by_id.find(sid);
                if (ait != any_step_by_id.end()) slog = &ait->second;
            }
            if (slog == nullptr) continue;

            if (slog->gatekeeper_rejected) {
                any_step_executed = true;
                any_stim_failed = true;
                any_gatekeeper_rejected = true;
                if (stim_fail_msg.empty()) stim_fail_msg = slog->message;
                continue;
            }

            if (!slog->exec_status.empty() && isNonExecutedStatus(normalizeExecStatus(slog->exec_status))) {
                non_exec_status = normalizeExecStatus(slog->exec_status);
                non_exec_msg = slog->message;
                continue;
            }
            if (slog->skipped && slog->gate_blocked) {
                non_exec_status = EXEC_STATUS_PRECOND_UNMET;
                non_exec_msg = slog->message;
                continue;
            }
            if (slog->frozen_by_lease) {
                non_exec_status = EXEC_STATUS_UNKNOWN;
                non_exec_msg = slog->message;
                continue;
            }

            any_step_executed = true;
            if (slog->adjusted_by_rebind || slog->exec_status == EXEC_STATUS_AFTER_ADJUST) {
                any_adjusted_by_rebind = true;
            }
            if (!slog->ok) {
                any_stim_failed = true;
                if (stim_fail_msg.empty()) stim_fail_msg = slog->message;
            } else if (primary_stim_log == nullptr && st_spec.value("action", "command") != "wait") {
                primary_stim_log = slog;
            }
        }

        if (exec_status == EXEC_STATUS_AS_PLANNED && any_adjusted_by_rebind) {
            exec_status = EXEC_STATUS_AFTER_ADJUST;
        }

        // Collect executed assertion results for this group
        std::vector<std::pair<nlohmann::json, nlohmann::json>> matched_assertions;
        for (const auto& aspec : g.assertion_specs) {
            const std::string aid = aspec.value("assertion_id", aspec.value("step_id", ""));
            auto ait = exec_assertion_by_id.find(aid);
            if (ait != exec_assertion_by_id.end()) {
                matched_assertions.emplace_back(aspec, ait->second);
            } else if (!aid.empty()) {
                auto sit = exec_step_idx_by_id.find(aid);
                if (sit != exec_step_idx_by_id.end() && exec_stage_steps[sit->second].gatekeeper_rejected) {
                    any_step_executed = true;
                    any_stim_failed = true;
                    any_gatekeeper_rejected = true;
                    if (stim_fail_msg.empty()) stim_fail_msg = exec_stage_steps[sit->second].message;
                }
            }
        }
        if (matched_assertions.empty() && g.explicit_item_spec.contains("assertion_id")) {
            const std::string aid = g.explicit_item_spec.value("assertion_id", "");
            auto ait = exec_assertion_by_id.find(aid);
            if (ait != exec_assertion_by_id.end()) {
                matched_assertions.emplace_back(g.explicit_item_spec, ait->second);
            }
        }

        if (!any_step_executed && matched_assertions.empty()) {
            std::string unrun_after_id;
            for (const auto& aspec : g.assertion_specs) {
                if (aspec.is_object() && !aspec.value("after_step_id", "").empty()) {
                    unrun_after_id = aspec.value("after_step_id", "");
                    break;
                }
            }
            bool ref_stim_failed = false;
            if (!unrun_after_id.empty()) {
                auto ait = any_step_by_id.find(unrun_after_id);
                if (ait != any_step_by_id.end()) {
                    const auto& sl = ait->second;
                    if (!sl.ok || sl.skipped || sl.gate_blocked || sl.gatekeeper_rejected || sl.frozen_by_lease) {
                        ref_stim_failed = true;
                    }
                } else {
                    for (const auto& [k, sl] : any_step_by_id) {
                        if (sl.parent_step_id == unrun_after_id ||
                            (sl.parent_step_id.empty() && k.rfind(unrun_after_id + "__", 0) == 0)) {
                            if (!sl.optional_flag &&
                                (!sl.ok || sl.skipped || sl.gate_blocked || sl.gatekeeper_rejected || sl.frozen_by_lease)) {
                                ref_stim_failed = true;
                                break;
                            }
                        }
                    }
                }
            }
            if (ref_stim_failed) {
                outcomes.push_back(evaluateItemSample({
                    {"run_id", run_id},
                    {"item_id", g.item_id},
                    {"item_name", g.item_name},
                    {"optional_flag", g.optional_flag},
                    {"exec_status", EXEC_STATUS_STIMULUS_FAILED},
                    {"stimulus_effective", false},
                    {"detail", "参考激励步骤 [" + unrun_after_id + "] 执行失败或部分节点未生效，关联业务断言未进入核验 [STIMULUS_NOT_EFFECTIVE]"}
                }));
                continue;
            }
            const auto stg_it = group_declared_stage.find(g.group_key);
            const bool declared_stage_skipped =
                (stg_it != group_declared_stage.end() && !stg_it->second.empty() &&
                 stages_with_activity.count(stg_it->second) == 0);
            if (!non_exec_status.empty()) {
                exec_status = non_exec_status;
            } else if (declared_stage_skipped) {
                exec_status = EXEC_STATUS_PRECOND_UNMET;
                if (non_exec_msg.empty()) {
                    non_exec_msg = "前置业务阶段未通过或中止，所属阶段 [" + stg_it->second + "] 已跳过 [ITEM_NOT_EXECUTED]";
                }
            } else if (g.in_conditional_branch) {
                exec_status = EXEC_STATUS_PRECOND_UNMET;
                if (non_exec_msg.empty()) {
                    non_exec_msg = "条件分支未命中，测试子项未执行 [ITEM_NOT_EXECUTED]";
                }
            } else if (!isNonExecutedStatus(exec_status) && exec_status != EXEC_STATUS_STIMULUS_FAILED) {
                exec_status = EXEC_STATUS_UNKNOWN;
                if (non_exec_msg.empty()) {
                    non_exec_msg = "未采集到测试子项的执行或断言记录，执行终态未知 [ITEM_NOT_EXECUTED]";
                }
            }
            outcomes.push_back(evaluateItemSample({
                {"run_id", run_id},
                {"item_id", g.item_id},
                {"item_name", g.item_name},
                {"optional_flag", g.optional_flag},
                {"exec_status", exec_status},
                {"detail", non_exec_msg}
            }));
            continue;
        }

        if (any_stim_failed) {
            const std::string fail_prefix = any_gatekeeper_rejected
                ? "施测指令被节点本地门禁拦截"
                : "前置激励步骤执行失败";
            outcomes.push_back(evaluateItemSample({
                {"run_id", run_id},
                {"item_id", g.item_id},
                {"item_name", g.item_name},
                {"optional_flag", g.optional_flag},
                {"exec_status", EXEC_STATUS_STIMULUS_FAILED},
                {"stimulus_effective", false},
                {"detail", stim_fail_msg.empty()
                               ? (fail_prefix + "，归类为施测异常 [STIMULUS_NOT_EFFECTIVE]")
                               : (fail_prefix + ": " + stim_fail_msg + " [STIMULUS_NOT_EFFECTIVE]")}
            }));
            continue;
        }

        // Resolve fallback preceding stimulus log when group itself has no stimulus step
        if (primary_stim_log == nullptr) {
            std::string ref_sid;
            if (!g.assertion_specs.empty() &&
                g.assertion_specs.front().contains("time_window") &&
                g.assertion_specs.front()["time_window"].is_object()) {
                ref_sid = g.assertion_specs.front()["time_window"].value(
                    "after_step_id", g.assertion_specs.front()["time_window"].value("after_step", ""));
            }
            if ((ref_sid.empty() || ref_sid == "X0" || ref_sid == "STAGE_START") &&
                !g.preceding_stimulus_step_id.empty()) {
                ref_sid = g.preceding_stimulus_step_id;
            }
            if (!ref_sid.empty() && ref_sid != "X0" && ref_sid != "STAGE_START") {
                auto sit = exec_step_idx_by_id.find(ref_sid);
                if (sit != exec_step_idx_by_id.end() && exec_stage_steps[sit->second].ok &&
                    !exec_stage_steps[sit->second].skipped) {
                    primary_stim_log = &exec_stage_steps[sit->second];
                }
            }
        }

        // Action-only test_item (executed stimulus steps succeeded, no assertions attached)
        if (matched_assertions.empty()) {
            if (!g.assertion_specs.empty()) {
                std::string unrun_after_id;
                for (const auto& aspec : g.assertion_specs) {
                    if (aspec.is_object() && !aspec.value("after_step_id", "").empty()) {
                        unrun_after_id = aspec.value("after_step_id", "");
                        break;
                    }
                }
                bool ref_stim_failed = false;
                if (!unrun_after_id.empty()) {
                    auto ait = any_step_by_id.find(unrun_after_id);
                    if (ait != any_step_by_id.end()) {
                        const auto& sl = ait->second;
                        if (!sl.ok || sl.skipped || sl.gate_blocked || sl.gatekeeper_rejected || sl.frozen_by_lease) {
                            ref_stim_failed = true;
                        }
                    } else {
                        for (const auto& [k, sl] : any_step_by_id) {
                            if (sl.parent_step_id == unrun_after_id ||
                                (sl.parent_step_id.empty() && k.rfind(unrun_after_id + "__", 0) == 0)) {
                                if (!sl.optional_flag &&
                                    (!sl.ok || sl.skipped || sl.gate_blocked || sl.gatekeeper_rejected || sl.frozen_by_lease)) {
                                    ref_stim_failed = true;
                                    break;
                                }
                            }
                        }
                    }
                }
                if (ref_stim_failed) {
                    outcomes.push_back(evaluateItemSample({
                        {"run_id", run_id},
                        {"item_id", g.item_id},
                        {"item_name", g.item_name},
                        {"optional_flag", g.optional_flag},
                        {"exec_status", EXEC_STATUS_STIMULUS_FAILED},
                        {"stimulus_effective", false},
                        {"detail", "参考激励步骤 [" + unrun_after_id + "] 执行失败或部分节点未生效，关联业务断言未进入核验 [STIMULUS_NOT_EFFECTIVE]"}
                    }));
                    continue;
                }
                // Declared assertion never produced a result for other reasons
                outcomes.push_back(evaluateItemSample({
                    {"run_id", run_id},
                    {"item_id", g.item_id},
                    {"item_name", g.item_name},
                    {"optional_flag", g.optional_flag},
                    {"exec_status", EXEC_STATUS_UNKNOWN},
                    {"detail", "前置激励已执行但关联断言未返回核查结果，执行状态未知 [ITEM_NOT_EXECUTED]"}
                }));
                continue;
            }
            int64_t t_in = 0;
            int64_t t_out = 0;
            double eps_in = 0.0;
            double delta_in = 0.0;
            if (primary_stim_log != nullptr) {
                t_in = primary_stim_log->source_start_epoch_ms > 0
                    ? primary_stim_log->source_start_epoch_ms
                    : primary_stim_log->start_epoch_ms;
                t_out = primary_stim_log->source_end_epoch_ms > 0
                    ? primary_stim_log->source_end_epoch_ms
                    : primary_stim_log->end_epoch_ms;
                auto bit = node_bounds.find(primary_stim_log->node_name);
                if (bit != node_bounds.end()) {
                    eps_in = bit->second.eps_ms;
                    delta_in = bit->second.delta_in_ms;
                }
            }
            outcomes.push_back(evaluateItemSample({
                {"run_id", run_id},
                {"item_id", g.item_id},
                {"item_name", g.item_name},
                {"optional_flag", g.optional_flag},
                {"exec_status", exec_status},
                {"stimulus_effective", true},
                {"sim_step_sync_ok", sim_step_sync_ok},
                {"functional_pass", true},
                {"t_in_src_ms", t_in},
                {"t_out_src_ms", t_out},
                {"eps_in_ms", eps_in},
                {"eps_out_ms", eps_in},
                {"delta_in_ms", delta_in},
                {"delta_out_ms", 0.0},
                {"biz_deadline_ms", readDoubleField(g.explicit_item_spec, "biz_deadline_ms", 0.0)},
                {"clock_drift_exceeded", clock_drift_exceeded}
            }));
            continue;
        }

        // Combine group assertion(s) with dual-end node uncertainty bounds
        bool all_within_dl = true;
        bool all_eventually_ok = true;
        bool any_late_rec = false;
        double biz_dl_ms = readDoubleField(g.explicit_item_spec, "biz_deadline_ms", 0.0);
        double ext_obs_ms = readDoubleField(g.explicit_item_spec, "extended_observe_ms", 0.0);
        double hold_req_ms = readDoubleField(g.explicit_item_spec, "hold_required_ms", 0.0);
        double hold_ach_ms = -1.0;
        int64_t t_out_ms = 0;
        int64_t t_out_confirmed_ms = 0;
        int64_t earliest_assert_start_ms = 0;
        double max_elapsed_ms = 0.0;
        std::string explicit_after_step_id;
        int64_t explicit_t_in_from_ares = 0;
        std::string explicit_t_in_approx_mode;
        bool any_insufficient_obs = false;
        bool any_stim_not_eff_assert = false;
        std::string combined_detail;
        std::set<std::string> out_nodes;
        std::vector<std::string> out_paths;

        for (const auto& [aspec, ares] : matched_assertions) {
            const std::string as_after = aspec.value("after_step_id", ares.value("after_step_id", ""));
            if (!as_after.empty() && explicit_after_step_id.empty()) {
                explicit_after_step_id = as_after;
            }
            const int64_t ar_tin = readInt64Field(ares, "t_in_src_ms", 0);
            if (ar_tin > 0 && explicit_t_in_from_ares == 0) {
                explicit_t_in_from_ares = ar_tin;
                explicit_t_in_approx_mode = ares.value("t_in_approx_mode", "");
            }
            collectReferencedNodesLocal(aspec, out_nodes);
            const std::string p = aspec.value("path", "");
            if (!p.empty()) out_paths.push_back(p);

            const std::string mode = aspec.value("mode", ares.value("mode", "immediate"));
            if (mode == "within" || mode == "within_hold") {
                const double w = std::max(0.0, readDoubleField(aspec, "within_ms", 5000.0));
                if (biz_dl_ms <= 0.0 || w > biz_dl_ms) biz_dl_ms = w;
                const double ext = std::max(0.0, readDoubleField(aspec, "extended_observe_ms", 0.0));
                if (ext > ext_obs_ms) ext_obs_ms = ext;
            }
            if (mode == "hold" || mode == "within_hold") {
                const double h = std::max(0.0, readDoubleField(aspec, "hold_ms", 2000.0));
                if (h > hold_req_ms) hold_req_ms = h;
            }

            const bool apass = readBoolField(ares, "passed", false);
            const std::string aoutc = ares.value("outcome", "");
            const bool alate = readBoolField(ares, "late_recovered", false) ||
                               aoutc == "TIMEOUT_LATE_RECOVERY" ||
                               aoutc == OUTCOME_FAIL_TIMEOUT_LATE;
            if (aoutc == OUTCOME_INSUFFICIENT_OBS) any_insufficient_obs = true;
            if (aoutc == OUTCOME_STIMULUS_NOT_EFFECTIVE) any_stim_not_eff_assert = true;

            if (!apass) all_within_dl = false;
            if (!apass && !alate) all_eventually_ok = false;
            if (alate) any_late_rec = true;

            const double el = std::max(0.0, readDoubleField(ares, "elapsed_ms", 0.0));
            if (el > max_elapsed_ms) max_elapsed_ms = el;
            if (mode == "hold" || mode == "within_hold") {
                if (ares.contains("hold_achieved_ms") && ares["hold_achieved_ms"].is_number()) {
                    hold_ach_ms = std::max(0.0, ares["hold_achieved_ms"].get<double>());
                } else {
                    hold_ach_ms = apass ? hold_req_ms : std::min(el, std::max(0.0, hold_req_ms - 1.0));
                }
            }

            const int64_t ats = readInt64Field(ares, "timestamp_ms", 0);
            const int64_t aonset = readInt64Field(ares, "first_onset_src_ms", 0);
            const int64_t aconf = readInt64Field(ares, "hold_confirmed_src_ms", 0);
            const int64_t eff_out_ts = (aonset > 0) ? aonset : ats;
            if (eff_out_ts > t_out_ms) t_out_ms = eff_out_ts;
            if (aconf > t_out_confirmed_ms) t_out_confirmed_ms = aconf;
            const int64_t astart = ats > 0 ? (ats - static_cast<int64_t>(std::llround(el))) : 0;
            if (astart > 0 && (earliest_assert_start_ms == 0 || astart < earliest_assert_start_ms)) {
                earliest_assert_start_ms = astart;
            }

            const std::string adet = ares.value("detail", "");
            if (!adet.empty()) {
                if (!combined_detail.empty()) combined_detail += "；";
                combined_detail += adet;
            }
        }

        // Anchor t_in_src_ms & input bounds (prefer explicit `after <step_id>` reference event)
        int64_t t_in_ms = 0;
        std::string in_node;
        std::string t_in_approx_mode = explicit_t_in_approx_mode;
        double extra_rpc_approx_delta_in_ms = 0.0;
        bool explicit_after_stim_invalid = any_stim_not_eff_assert;

        auto extractStepEffectiveTiming = [&](const ParsedStepLog& sl,
                                              int64_t& out_ts,
                                              std::string& out_mode,
                                              double& out_extra_delta) {
            out_extra_delta = 0.0;
            int64_t drv_eff = 0;
            for (const char* dk : {"stimulus_effective_epoch_ms", "effect_epoch_ms",
                                   "fault_applied_epoch_ms", "sim_effect_epoch_ms"}) {
                if (sl.output_obj.contains(dk) && sl.output_obj[dk].is_number_integer() &&
                    sl.output_obj[dk].get<int64_t>() > 0) {
                    drv_eff = sl.output_obj[dk].get<int64_t>();
                    break;
                }
            }
            if (drv_eff <= 0 && sl.approx_mode == "driver_effect_ts" && sl.stimulus_effective_epoch_ms > 0) {
                drv_eff = sl.stimulus_effective_epoch_ms;
            }
            if (drv_eff > 0) {
                out_ts = drv_eff;
                out_mode = "driver_effect_ts";
            } else if (sl.source_end_epoch_ms > 0) {
                out_ts = sl.source_end_epoch_ms;
                out_mode = "node_local_end_bounded";
            } else if (sl.stimulus_effective_epoch_ms > 0 && !sl.approx_mode.empty()) {
                out_ts = sl.stimulus_effective_epoch_ms;
                out_mode = sl.approx_mode;
            } else if (sl.end_epoch_ms > 0) {
                out_ts = sl.end_epoch_ms;
                out_mode = "center_rpc_interval_bounded";
                if (sl.start_epoch_ms > 0 && sl.end_epoch_ms >= sl.start_epoch_ms) {
                    out_extra_delta = static_cast<double>(sl.end_epoch_ms - sl.start_epoch_ms);
                }
            } else {
                out_ts = 0;
                out_mode = "node_local_end_bounded";
            }
        };

        auto findDeclaredParallelSpec = [&](const std::string& target_gid) -> const nlohmann::json* {
            if (!spec.is_object() || !spec.contains("stages") || !spec["stages"].is_object()) return nullptr;
            std::function<const nlohmann::json*(const nlohmann::json&)> searchArr =
                [&](const nlohmann::json& arr) -> const nlohmann::json* {
                    if (!arr.is_array()) return nullptr;
                    for (const auto& it : arr) {
                        if (!it.is_object()) continue;
                        if (it.value("type", "") == "parallel") {
                            if (it.value("step_id", "") == target_gid) return &it;
                            if (it.contains("branches")) {
                                if (auto* hit = searchArr(it["branches"])) return hit;
                            }
                        } else if (it.value("type", "") == "if_branch") {
                            if (it.contains("then_items")) {
                                if (auto* hit = searchArr(it["then_items"])) return hit;
                            }
                            if (it.contains("else_items")) {
                                if (auto* hit = searchArr(it["else_items"])) return hit;
                            }
                        }
                    }
                    return nullptr;
                };
            for (auto sit = spec["stages"].begin(); sit != spec["stages"].end(); ++sit) {
                if (auto* hit = searchArr(sit.value())) return hit;
            }
            return nullptr;
        };

        if (!explicit_after_step_id.empty()) {
            const ParsedStepLog* after_log = nullptr;
            auto sit = exec_step_idx_by_id.find(explicit_after_step_id);
            if (sit != exec_step_idx_by_id.end()) {
                after_log = &exec_stage_steps[sit->second];
            } else {
                auto ait = any_step_by_id.find(explicit_after_step_id);
                if (ait != any_step_by_id.end()) after_log = &ait->second;
            }

            if (after_log != nullptr) {
                if (!after_log->ok || after_log->skipped || after_log->gate_blocked ||
                    after_log->gatekeeper_rejected || after_log->frozen_by_lease) {
                    explicit_after_stim_invalid = true;
                } else {
                    primary_stim_log = after_log;
                    in_node = after_log->node_name;
                    extractStepEffectiveTiming(*after_log, t_in_ms, t_in_approx_mode, extra_rpc_approx_delta_in_ms);
                }
            } else {
                // Resolve multi-host expanded task or explicit parallel group by declared spec & parent_step_id logs
                const nlohmann::json* par_spec = findDeclaredParallelSpec(explicit_after_step_id);
                std::vector<std::pair<std::string, bool>> expected_children;  // (child_id, is_optional)
                const bool par_opt = par_spec != nullptr && par_spec->value("optional", false);
                if (par_spec != nullptr && par_spec->contains("branches") && (*par_spec)["branches"].is_array()) {
                    for (const auto& br : (*par_spec)["branches"]) {
                        if (!br.is_object() || isAssertionSpecItem(br)) continue;
                        const std::string bid = br.value("step_id", "");
                        if (!bid.empty()) {
                            expected_children.emplace_back(bid, par_opt || br.value("optional", false));
                        }
                    }
                }
                // Also include any DB step_logs explicitly stamped with parent_step_id == explicit_after_step_id
                if (expected_children.empty()) {
                    for (const auto& [k, sl] : any_step_by_id) {
                        if (sl.parent_step_id == explicit_after_step_id ||
                            (sl.parent_step_id.empty() &&
                             k.rfind(explicit_after_step_id + "__", 0) == 0)) {
                            expected_children.emplace_back(k, sl.optional_flag);
                        }
                    }
                }

                if (expected_children.empty()) {
                    explicit_after_stim_invalid = true;
                } else {
                    bool all_mand_ok = true;
                    bool has_any_mand = false;
                    std::vector<const ParsedStepLog*> ok_mand_logs;
                    std::vector<const ParsedStepLog*> ok_opt_logs;

                    for (const auto& [cid, c_opt] : expected_children) {
                        const ParsedStepLog* clog = nullptr;
                        auto csit = exec_step_idx_by_id.find(cid);
                        if (csit != exec_step_idx_by_id.end()) clog = &exec_stage_steps[csit->second];
                        else {
                            auto cait = any_step_by_id.find(cid);
                            if (cait != any_step_by_id.end()) clog = &cait->second;
                        }
                        const bool c_valid = (clog != nullptr && clog->ok && !clog->skipped &&
                                              !clog->gate_blocked && !clog->gatekeeper_rejected &&
                                              !clog->frozen_by_lease);
                        if (!c_opt) {
                            has_any_mand = true;
                            if (!c_valid) {
                                all_mand_ok = false;
                                break;
                            }
                            ok_mand_logs.push_back(clog);
                        } else if (c_valid) {
                            ok_opt_logs.push_back(clog);
                        }
                    }

                    const auto& active_logs = has_any_mand ? ok_mand_logs : ok_opt_logs;
                    if (!all_mand_ok || active_logs.empty()) {
                        explicit_after_stim_invalid = true;
                    } else {
                        int64_t best_cal_ms = -1;
                        for (const ParsedStepLog* cl : active_logs) {
                            int64_t cts = 0;
                            std::string cmode;
                            double cdelta = 0.0;
                            extractStepEffectiveTiming(*cl, cts, cmode, cdelta);
                            const double coff = (!cl->node_name.empty())
                                ? global_tree.getNodeClockOffsetMs(cl->node_name)
                                : 0.0;
                            const int64_t ccal = (cmode == "center_rpc_interval_bounded")
                                ? cts
                                : (cts - static_cast<int64_t>(std::llround(coff)));
                            if (ccal > best_cal_ms) {
                                best_cal_ms = ccal;
                                primary_stim_log = cl;
                                in_node = cl->node_name;
                                t_in_ms = cts;
                                t_in_approx_mode = cmode;
                                extra_rpc_approx_delta_in_ms = cdelta;
                            }
                        }
                    }
                }
            }
        }

        const bool explicit_stim_link =
            !explicit_after_step_id.empty() ||
            g.explicit_item_spec.contains("stimulus_step_id") || !g.stimulus_specs.empty();

        if (t_in_ms <= 0 && !explicit_after_stim_invalid && primary_stim_log != nullptr) {
            const int64_t cand_end = primary_stim_log->source_end_epoch_ms > 0
                ? primary_stim_log->source_end_epoch_ms
                : primary_stim_log->end_epoch_ms;
            const int64_t cand_start = primary_stim_log->source_start_epoch_ms > 0
                ? primary_stim_log->source_start_epoch_ms
                : primary_stim_log->start_epoch_ms;

            // Only anchor an untagged assertion to a preceding stimulus if it started immediately after it
            const bool adjacent_to_assert =
                explicit_stim_link ||
                (earliest_assert_start_ms > 0 && cand_end > 0 &&
                 std::llabs(earliest_assert_start_ms - cand_end) <= 500);

            if (adjacent_to_assert) {
                in_node = primary_stim_log->node_name;
                if (g.explicit_item_spec.value("stimulus_ts_anchor", "") == "start" && cand_start > 0) {
                    t_in_ms = cand_start;
                } else if (cand_end > 0 && (t_out_ms <= 0 || cand_end <= t_out_ms)) {
                    t_in_ms = cand_end;
                } else if (cand_start > 0) {
                    t_in_ms = cand_start;
                }
            }
        }
        if (t_in_ms <= 0 && explicit_t_in_from_ares > 0) {
            t_in_ms = explicit_t_in_from_ares;
        }
        if (t_in_ms <= 0 && earliest_assert_start_ms > 0) {
            t_in_ms = earliest_assert_start_ms;
            if (t_in_approx_mode.empty()) t_in_approx_mode = "assert_entry";
        }
        if (in_node.empty() && !out_nodes.empty()) {
            in_node = *out_nodes.begin();
        }

        double eps_in = 0.0;
        double delta_in = 0.0;
        if (!in_node.empty()) {
            auto bit = node_bounds.find(in_node);
            if (bit != node_bounds.end()) {
                eps_in = bit->second.eps_ms;
                delta_in = bit->second.delta_in_ms;
            }
        }

        double eps_out = 0.0;
        double delta_out = 0.0;
        for (const auto& onode : out_nodes) {
            auto bit = node_bounds.find(onode);
            if (bit != node_bounds.end()) {
                if (bit->second.eps_ms > eps_out) eps_out = bit->second.eps_ms;
                if (bit->second.delta_out_ms > delta_out) delta_out = bit->second.delta_out_ms;
            }
        }

        double item_max_gap_ms = readDoubleField(g.explicit_item_spec, "max_allowed_gap_ms", global_max_gap_ms);
        bool any_explicit_assert_gap = g.explicit_item_spec.contains("max_allowed_gap_ms");
        for (const auto& [aspec, _] : matched_assertions) {
            const double ag = readDoubleField(aspec, "max_allowed_gap_ms", 0.0);
            if (ag > 0.0) {
                if (!any_explicit_assert_gap) {
                    item_max_gap_ms = ag;
                    any_explicit_assert_gap = true;
                } else {
                    item_max_gap_ms = std::min(item_max_gap_ms, ag);
                }
            }
        }

        if (any_insufficient_obs) {
            outcomes.push_back(evaluateItemSample({
                {"run_id", run_id},
                {"item_id", g.item_id},
                {"item_name", g.item_name},
                {"optional_flag", g.optional_flag},
                {"exec_status", exec_status},
                {"stimulus_effective", !explicit_after_stim_invalid},
                {"sim_step_sync_ok", false},
                {"t_in_src_ms", t_in_ms},
                {"t_out_src_ms", t_out_ms},
                {"biz_deadline_ms", biz_dl_ms},
                {"extended_observe_ms", ext_obs_ms},
                {"detail", combined_detail.empty()
                               ? "断言采样连续性不足或节点快照中断 [INSUFFICIENT_OBSERVATION]"
                               : (combined_detail + " [INSUFFICIENT_OBSERVATION]")}
            }));
            continue;
        }

        nlohmann::json item_sample = {
            {"run_id", run_id},
            {"item_id", g.item_id},
            {"item_name", g.item_name},
            {"optional_flag", g.optional_flag},
            {"exec_status", exec_status},
            {"stimulus_effective", !explicit_after_stim_invalid},
            {"sim_step_sync_ok", sim_step_sync_ok},
            {"functional_pass_within_deadline", all_within_dl},
            {"functional_recovered_in_ext", !all_within_dl && all_eventually_ok && any_late_rec},
            {"functional_pass", all_eventually_ok},
            {"t_in_src_ms", t_in_ms},
            {"t_in_approx_mode", t_in_approx_mode},
            {"t_out_src_ms", t_out_ms},
            {"t_out_confirmed_src_ms", t_out_confirmed_ms > 0 ? t_out_confirmed_ms : t_out_ms},
            {"dt_observed_ms", (t_in_ms > 0 && t_out_ms >= t_in_ms)
                                   ? static_cast<double>(t_out_ms - t_in_ms)
                                   : max_elapsed_ms},
            {"eps_in_ms", readDoubleField(g.explicit_item_spec, "eps_in_ms", eps_in)},
            {"eps_out_ms", readDoubleField(g.explicit_item_spec, "eps_out_ms", eps_out)},
            {"delta_in_ms", readDoubleField(g.explicit_item_spec, "delta_in_ms", delta_in + extra_rpc_approx_delta_in_ms)},
            {"delta_out_ms", readDoubleField(g.explicit_item_spec, "delta_out_ms", delta_out)},
            {"biz_deadline_ms", biz_dl_ms},
            {"extended_observe_ms", ext_obs_ms},
            {"clock_drift_exceeded", clock_drift_exceeded}
        };

        if (hold_req_ms > 0.0 && hold_ach_ms >= 0.0) {
            item_sample["hold_required_ms"] = hold_req_ms;
            item_sample["hold_achieved_ms"] = hold_ach_ms;
        }

        if (item_max_gap_ms > 0.0) {
            ensureObsStreamsLoaded();
            std::vector<int64_t> obs_ts;
            const int64_t win_s = t_in_ms;
            const int64_t win_e = (t_out_ms > t_in_ms)
                ? t_out_ms
                : (t_in_ms + static_cast<int64_t>(std::llround(biz_dl_ms + ext_obs_ms)));

            for (const auto& r : cached_table_rows) {
                if (!r.is_object()) continue;
                const std::string rn = r.value("node_name", "");
                const std::string tp = r.value("table_path", "");
                if (!out_nodes.empty() && out_nodes.count(rn) == 0) continue;
                bool path_ok = out_paths.empty();
                for (const auto& op : out_paths) {
                    if (!tp.empty() && op.rfind(tp, 0) == 0) {
                        path_ok = true;
                        break;
                    }
                }
                if (path_ok) {
                    const int64_t st = readInt64Field(r, "source_timestamp_ms", 0);
                    if (st > 0) obs_ts.push_back(st);
                }
            }
            if (obs_ts.empty()) {
                for (const auto& ms_row : cached_metric_samples) {
                    if (!ms_row.is_object()) continue;
                    const std::string mn = ms_row.value("node_name", "");
                    const std::string mp = ms_row.value("metric_path", "");
                    if (!out_nodes.empty() && out_nodes.count(mn) == 0) continue;
                    bool path_ok = out_paths.empty();
                    for (const auto& op : out_paths) {
                        if (op == mp) {
                            path_ok = true;
                            break;
                        }
                    }
                    if (path_ok) {
                        const int64_t st = readInt64Field(ms_row, "timestamp_ms", 0);
                        if (st > 0) obs_ts.push_back(st);
                    }
                }
            }
            item_sample["max_allowed_gap_ms"] = item_max_gap_ms;
            item_sample["observation_timestamps_ms"] = obs_ts;
            if (win_s > 0 && win_e >= win_s) {
                item_sample["obs_window_start_ms"] = win_s;
                item_sample["obs_window_end_ms"] = win_e;
            }
        }

        nlohmann::json out_row = evaluateItemSample(item_sample);
        if (!combined_detail.empty() && out_row.contains("detail") && out_row["detail"].is_string()) {
            out_row["detail"] = out_row["detail"].get<std::string>() + " | " + combined_detail;
        }
        outcomes.push_back(std::move(out_row));
    }

    // 3b. Synthesize STIMULUS_FAILED outcomes for any untagged steps in 测试执行 rejected by node local gatekeeper
    {
        std::unordered_set<std::string> claimed_step_ids;
        for (const auto& g : item_groups) {
            if (!g.item_id.empty()) claimed_step_ids.insert(g.item_id);
            for (const auto& sid : g.all_step_ids) {
                if (!sid.empty()) claimed_step_ids.insert(sid);
            }
        }
        for (const auto& o : outcomes) {
            if (o.is_object()) {
                const std::string oid = o.value("item_id", "");
                if (!oid.empty()) claimed_step_ids.insert(oid);
            }
        }
        for (const auto& slog : exec_stage_steps) {
            if (!slog.gatekeeper_rejected || slog.step_id.empty()) continue;
            if (!claimed_step_ids.insert(slog.step_id).second) continue;
            auto pit = preset_idx_by_key.find(slog.step_id);
            if (pit != preset_idx_by_key.end()) {
                preset_consumed[pit->second] = true;
            }
            outcomes.push_back(evaluateItemSample({
                {"run_id", run_id},
                {"item_id", slog.step_id},
                {"item_name", slog.step_name.empty() ? slog.step_id : slog.step_name},
                {"optional_flag", false},
                {"exec_status", EXEC_STATUS_STIMULUS_FAILED},
                {"stimulus_effective", false},
                {"detail", "施测指令被节点本地门禁拦截: " + slog.message + " [STIMULUS_NOT_EFFECTIVE]"}
            }));
        }
    }

    // 4. Append any remaining unconsumed preset item outcomes (e.g. dynamic pruned pairs / shards)
    for (std::size_t i = 0; i < merged_presets.size(); ++i) {
        if (preset_consumed[i]) continue;
        nlohmann::json pre_sample = merged_presets[i];
        pre_sample["run_id"] = run_id;
        if (!pre_sample.contains("clock_drift_exceeded")) {
            pre_sample["clock_drift_exceeded"] = clock_drift_exceeded;
        }
        if (!pre_sample.contains("sim_step_sync_ok")) {
            pre_sample["sim_step_sync_ok"] = sim_step_sync_ok;
        }
        outcomes.push_back(evaluateItemSample(pre_sample));
    }

    // Persist finalized rows to SQLite
    store.replaceTestItemOutcomes(run_id, outcomes);

    // 5. Synthesize run-level verdict & summary
    int executed_as_planned_cnt = 0;
    int executed_after_adjust_cnt = 0;
    int cancelled_window_cnt = 0;
    int cancelled_precond_cnt = 0;
    int execution_unknown_cnt = 0;
    int stimulus_failed_cnt = 0;

    int pass_on_time_cnt = 0;
    int fail_timeout_late_cnt = 0;
    int fail_functional_cnt = 0;
    int inconclusive_timing_cnt = 0;
    int insufficient_obs_cnt = 0;
    int item_not_executed_cnt = 0;
    int mandatory_window_cancelled_cnt = 0;
    int mandatory_item_cnt = 0;
    int mandatory_pass_cnt = 0;

    for (const auto& o : outcomes) {
        const std::string est = o.value("exec_status", "");
        const std::string tout = o.value("timing_outcome", "");
        const bool opt = readBoolField(o, "optional_flag", false);
        if (!opt) ++mandatory_item_cnt;

        if (est == EXEC_STATUS_AS_PLANNED) ++executed_as_planned_cnt;
        else if (est == EXEC_STATUS_AFTER_ADJUST) ++executed_after_adjust_cnt;
        else if (est == EXEC_STATUS_WINDOW_INSUFFICIENT) {
            ++cancelled_window_cnt;
            if (!opt) ++mandatory_window_cancelled_cnt;
        } else if (est == EXEC_STATUS_PRECOND_UNMET) ++cancelled_precond_cnt;
        else if (est == EXEC_STATUS_UNKNOWN) ++execution_unknown_cnt;
        else if (est == EXEC_STATUS_STIMULUS_FAILED) ++stimulus_failed_cnt;

        if (tout == OUTCOME_PASS_ON_TIME) {
            ++pass_on_time_cnt;
            if (!opt) ++mandatory_pass_cnt;
        } else if (tout == OUTCOME_FAIL_TIMEOUT_LATE) ++fail_timeout_late_cnt;
        else if (tout == OUTCOME_FAIL_FUNCTIONAL) ++fail_functional_cnt;
        else if (tout == OUTCOME_INCONCLUSIVE_TIMING) ++inconclusive_timing_cnt;
        else if (tout == OUTCOME_INSUFFICIENT_OBS) ++insufficient_obs_cnt;
        else if (tout == OUTCOME_ITEM_NOT_EXECUTED) ++item_not_executed_cnt;
    }

    std::string overall_verdict = "PASS";
    std::string verdict_category = "SUT_VERDICT";
    std::string verdict_code = OUTCOME_PASS_ON_TIME;

    if (fail_functional_cnt > 0) {
        overall_verdict = "FAIL";
        verdict_category = "SUT_VERDICT";
        verdict_code = OUTCOME_FAIL_FUNCTIONAL;
    } else if (fail_timeout_late_cnt > 0) {
        overall_verdict = "FAIL";
        verdict_category = "SUT_VERDICT";
        verdict_code = OUTCOME_FAIL_TIMEOUT_LATE;
    } else if (stimulus_failed_cnt > 0) {
        overall_verdict = "FAIL";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = OUTCOME_STIMULUS_NOT_EFFECTIVE;
    } else if (execution_unknown_cnt > 0 || mandatory_window_cancelled_cnt > 0) {
        overall_verdict = "FAIL";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = OUTCOME_ITEM_NOT_EXECUTED;
    } else if (insufficient_obs_cnt > 0 || !sim_step_sync_ok) {
        overall_verdict = "INCONCLUSIVE";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = OUTCOME_INSUFFICIENT_OBS;
    } else if (inconclusive_timing_cnt > 0 || (clock_drift_exceeded && outcomes.empty())) {
        overall_verdict = "INCONCLUSIVE";
        verdict_category = "SUT_VERDICT";
        verdict_code = OUTCOME_INCONCLUSIVE_TIMING;
    } else if (mandatory_item_cnt > 0 && mandatory_pass_cnt == 0) {
        overall_verdict = "INCONCLUSIVE";
        verdict_category = "TEST_SYSTEM_EXCEPTION";
        verdict_code = OUTCOME_ITEM_NOT_EXECUTED;
    }

    std::ostringstream sum_oss;
    sum_oss << "子项分层判定汇总 (共 " << outcomes.size()
            << " 项: 按时达标 " << pass_on_time_cnt
            << ", 超时晚恢复 " << fail_timeout_late_cnt
            << ", 功能失败 " << fail_functional_cnt
            << ", 时效证据不足 " << inconclusive_timing_cnt
            << ", 观测证据不足 " << insufficient_obs_cnt
            << ", 激励未生效 " << stimulus_failed_cnt
            << ", 未执行 " << item_not_executed_cnt << ") [" << verdict_code << "]";

    return {
        {"run_id", run_id},
        {"outcomes", std::move(outcomes)},
        {"overall_verdict", overall_verdict},
        {"verdict_category", verdict_category},
        {"verdict_code", verdict_code},
        {"summary", sum_oss.str()},
        {"counts", {
            {"total_items", static_cast<int>(
                executed_as_planned_cnt + executed_after_adjust_cnt + cancelled_window_cnt +
                cancelled_precond_cnt + execution_unknown_cnt + stimulus_failed_cnt)},
            {"executed_as_planned", executed_as_planned_cnt},
            {"executed_after_adjust", executed_after_adjust_cnt},
            {"cancelled_window_insufficient", cancelled_window_cnt},
            {"cancelled_precond_unmet", cancelled_precond_cnt},
            {"execution_unknown", execution_unknown_cnt},
            {"stimulus_failed", stimulus_failed_cnt},
            {"pass_on_time", pass_on_time_cnt},
            {"fail_timeout_late", fail_timeout_late_cnt},
            {"fail_functional", fail_functional_cnt},
            {"inconclusive_timing", inconclusive_timing_cnt},
            {"insufficient_observation", insufficient_obs_cnt},
            {"item_not_executed", item_not_executed_cnt}
        }}
    };
}

}  // namespace thesis
