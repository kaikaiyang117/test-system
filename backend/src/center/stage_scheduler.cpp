#include "center/stage_scheduler.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include "center/layered_verdict_engine.hpp"
#include "center/metric_analyzer.hpp"
#include "common/logger.hpp"
#include "common/time_utils.hpp"
#include "compiler/stn_planner.hpp"

namespace thesis {

namespace {

bool isPureNodeActionStep(const nlohmann::json& item) {
    if (!item.is_object()) return false;
    const std::string itype = item.value("type", "step");
    if (itype != "step") return false;
    const std::string act = item.value("action", "command");
    if (act == "assert" || act == "branch") return false;
    return (act == "command" || act == "fault" || act == "drms" ||
            act == "wait" || act == "wait_until");
}

std::string resolveStepNodeName(const nlohmann::json& item) {
    std::string nn = item.value("node_name", "");
    if (nn.empty()) {
        nn = AssertionEvaluator::extractOwnerNodeFromPath(item.value("path", ""));
    }
    return nn;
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

    std::string prev_end = "X0";
    if (items.is_array()) {
        for (const auto& item : items) {
            if (!item.is_object()) continue;
            const std::string sid = item.value("step_id", "");
            if (sid.empty()) continue;
            const std::string itype = item.value("type", "step");
            if (itype == "parallel" && item.contains("branches") && item["branches"].is_array()) {
                const std::string p_start = sid + ".start";
                const std::string p_end = sid + ".end";
                addLb(prev_end, p_start, 0);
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
    if (!out.contains("path") || !out["path"].is_string() || out["path"].get<std::string>().empty()) {
        out["path"] = step_spec.value("path", "");
    }

    if (!out.contains("output") || !out["output"].is_object()) {
        nlohmann::json prev_out = out.contains("output") ? out["output"] : nlohmann::json(nullptr);
        out["output"] = nlohmann::json::object();
        if (!prev_out.is_null()) {
            out["output"]["raw"] = std::move(prev_out);
        }
    }

    for (const char* k : {"source_start_epoch_ms", "source_end_epoch_ms", "target_epoch_ms",
                          "wakeup_error_ms", "from_predispatch", "exec_status", "skipped",
                          "gate_blocked", "frozen_by_lease", "dep_failed", "lock_conflict",
                          "plan_revision", "shard_id"}) {
        if (raw_payload.contains(k) && !out["output"].contains(k)) {
            out["output"][k] = raw_payload[k];
        }
    }
    out["output"]["from_predispatch"] = out["output"].value("from_predispatch", true);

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
}

StageScheduler::~StageScheduler() {
    cancelActiveRun();
    if (worker_.joinable()) worker_.join();
    awaitAndStopStageTableSubscriptions(false);
}

nlohmann::json StageScheduler::startRun(const nlohmann::json& spec,
                                        const std::string& dsl_source,
                                        bool single_step_mode,
                                        const std::set<std::string>& breakpoints) {
    if (running_.load()) {
        return {{"ok", false}, {"error", "当前已有正在执行的测试任务，请等待完成或先取消"}};
    }
    if (worker_.joinable()) worker_.join();
    awaitAndStopStageTableSubscriptions(false);

    const std::string run_id = generateUniqueId("run");
    const std::string case_name = spec.value("case_name", "未命名测试用例");
    const std::string dispatch_mode =
        (spec.value("dispatch_mode", "predispatch") == "central_rpc") ? "central_rpc" : "predispatch";

    cancel_flag_.store(false);
    timeline_conflict_.store(false);
    current_snapshot_seq_.store(1);
    timeline_.resetForNewRun();

    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        run_ctx_ = RunExecutionContext{};
        preset_item_outcomes_.clear();
        active_run_id_ = run_id;
        run_dispatch_mode_ = dispatch_mode;
        active_spec_ = spec;
        active_stage_for_watcher_.clear();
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
    dynamic_coord_.resetForRun(
        run_id,
        start_epoch_ms,
        plan_rev,
        spec.value("parameters", nlohmann::json::object()));

    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_ = {
            {"run_id", run_id},
            {"case_name", case_name},
            {"dispatch_mode", dispatch_mode},
            {"plan_revision", plan_rev},
            {"snapshot_seq", 1},
            {"running", true},
            {"current_stage", "环境准备"},
            {"current_step_id", ""},
            {"verdict", "RUNNING"},
            {"verdict_category", "SUT_VERDICT"},
            {"verdict_code", "RUNNING"},
            {"start_epoch_ms", start_epoch_ms},
            {"step_statuses", nlohmann::json::object()},
            {"branch_decisions", nlohmann::json::object()},
            {"stage_statuses", {
                {"环境准备", "pending"},
                {"测试执行", "pending"},
                {"环境清理", "pending"}
            }}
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
        store_.insertStepLog(norm_res);

        const bool skipped = payload.value("skipped", false) ||
                             norm_res["output"].value("skipped", false);
        const bool gate_blocked = payload.value("gate_blocked", false) ||
                                  norm_res["output"].value("gate_blocked", false);
        const std::string exec_status = payload.value(
            "exec_status", norm_res["output"].value("exec_status", ""));

        if ((skipped || gate_blocked) &&
            (exec_status == "CANCELLED_PRECOND_UNMET" || gate_blocked)) {
            std::string item_name = step_spec.value("test_item", "");
            if (item_name.empty()) {
                item_name = payload.value("test_item", "");
            }
            if (item_name.empty()) {
                item_name = shard_id;
            }
            nlohmann::json precond_outcome = {
                {"run_id", norm_res.value("run_id", active_rid)},
                {"item_id", shard_id},
                {"item_name", item_name},
                {"optional_flag", step_spec.value("optional", false)},
                {"exec_status", "CANCELLED_PRECOND_UNMET"},
                {"stimulus_valid", false},
                {"functional_pass", false},
                {"timing_outcome", "ITEM_NOT_EXECUTED"},
                {"t_in_src_ms", norm_res["output"].value("source_start_epoch_ms", int64_t{0})},
                {"t_out_src_ms", norm_res["output"].value("source_end_epoch_ms", int64_t{0})},
                {"detail", norm_res.value("message", "前置门控条件未满足，已跳过")}
            };
            {
                std::lock_guard<std::mutex> lk(run_ctx_mtx_);
                preset_item_outcomes_.push_back(precond_outcome);
            }
            store_.insertTestItemOutcome(precond_outcome);
            updateStepState(shard_id, "skipped", norm_res.value("message", "前置门控条件未满足，已跳过"));
            nlohmann::json non_fail_res = norm_res;
            non_fail_res["ok"] = true;
            recordStepOutcome(stage_name, step_spec, non_fail_res);
        } else {
            const bool ok = norm_res.value("ok", false);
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

void StageScheduler::recordStepOutcome(const std::string& stage_name,
                                       const nlohmann::json& step_spec,
                                       const nlohmann::json& step_res) {
    const bool ok = step_res.value("ok", false);
    const std::string sid = step_spec.value("step_id", step_res.value("step_id", ""));
    const std::string node_name = step_spec.value("node_name", step_res.value("node_name", ""));

    if (ok && !sid.empty()) {
        timeline_.recordStepCompleted(sid);
    }

    const bool offline = !ok && isStepNodeOffline(node_name, step_res);
    std::lock_guard<std::mutex> lk(run_ctx_mtx_);
    ++run_ctx_.total_steps;
    if (ok) {
        ++run_ctx_.passed_steps;
        return;
    }

    if (stage_name == "环境准备") {
        ++run_ctx_.setup_failures;
    } else if (stage_name == "测试执行") {
        if (offline) {
            run_ctx_.exec_node_offline = true;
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

    if (stage_name == "环境准备") {
        ++run_ctx_.setup_failures;
    } else if (stage_name == "测试执行") {
        if (offline) {
            run_ctx_.exec_node_offline = true;
        }
        ++run_ctx_.exec_failed_assertions;
        if (late_rec) {
            ++run_ctx_.exec_late_recovered_assertions;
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

bool StageScheduler::startStageTableSubscriptions(const std::string& run_id,
                                                  const std::string& stage_name,
                                                  const nlohmann::json& stage_table_subs,
                                                  bool defer_unanchored_lead) {
    awaitAndStopStageTableSubscriptions(false);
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
        if (sub.contains("stop_condition_tree") && sub["stop_condition_tree"].is_object()) {
            st.stop_condition_tree = sub["stop_condition_tree"];
        }

        bool ctrl_ok = true;
        std::string err_msg;
        bool node_offline = false;

        for (const auto& [nn, tpath] : targets) {
            auto ack = dispatcher_.controlNodeTableWindow(nn, {
                {"run_id", run_id},
                {"sub_id", sub_id},
                {"snapshot_seq", snap_seq},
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
            // Stop any targets opened so far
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
                } else if (stage_name == "测试执行") {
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
        active_table_subs_ = std::move(started_subs);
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
                           now_ms >= cand.copy.anchor_steady_ms) {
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

void StageScheduler::awaitAndStopStageTableSubscriptions(bool wait_for_coverage) {
    if (wait_for_coverage && !cancel_flag_.load() && !timeline_conflict_.load()) {
        while (!cancel_flag_.load() && !timeline_conflict_.load()) {
            bool any_remaining_window = false;
            {
                std::lock_guard<std::mutex> lk(table_sub_mtx_);
                const int64_t now_ms = nowSteadyMs();
                for (const auto& s : active_table_subs_) {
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

    table_sub_monitor_stop_.store(true);
    if (table_sub_monitor_thread_.joinable()) {
        table_sub_monitor_thread_.join();
    }

    std::vector<ActiveTableSubState> to_flush;
    {
        std::lock_guard<std::mutex> lk(table_sub_mtx_);
        for (auto& s : active_table_subs_) {
            if (!s.stopped) {
                s.stopped = true;
                to_flush.push_back(s);
            }
        }
        active_table_subs_.clear();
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
        max_expected_span_ms = std::max<int64_t>(max_expected_span_ms, target_ref_ms + cmd_tmo);
    }

    if (spec_copy.contains("stage_budgets") && spec_copy["stage_budgets"].is_object() &&
        spec_copy["stage_budgets"].contains(stage_name) &&
        spec_copy["stage_budgets"][stage_name].is_number_integer()) {
        max_expected_span_ms = std::max<int64_t>(
            max_expected_span_ms,
            spec_copy["stage_budgets"][stage_name].get<int64_t>() + 15000);
    }

    std::unordered_map<std::string, nlohmann::json> per_node_payloads;
    for (auto& [node_name, shard_arr] : per_node_shards) {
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
    for (const auto& [k, v] : fallback_starts) {
        if (stn_starts.find(k) == stn_starts.end()) {
            stn_starts[k] = v;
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

bool StageScheduler::executeItemsRecursive(const std::string& run_id,
                                           const std::string& stage_name,
                                           const nlohmann::json& items,
                                           bool is_teardown) {
    bool block_ok = true;
    if (!items.is_array()) return true;

    for (const auto& item : items) {
        if (!is_teardown && cancel_flag_.load()) {
            block_ok = false;
            setFailureMessageIfEmpty("用户主动取消测试执行");
            break;
        }
        if (!is_teardown && timeline_conflict_.load()) {
            block_ok = false;
            break;
        }

        const std::string sid = item.value("step_id", "S");
        const std::string sname = item.value("name", sid);
        const std::string itype = item.value("type", "step");

        if (!is_teardown) {
            if (!step_ctrl_.gateBeforeStep(run_id, stage_name, sid, sname)) {
                block_ok = false;
                setFailureMessageIfEmpty("断点等待期间任务被取消");
                break;
            }

            bool skip_opt = false;
            if (!checkAndRecordTimelineWindow(run_id, stage_name, item, skip_opt)) {
                block_ok = false;
                break;
            }
            if (skip_opt) {
                continue;
            }
        }

        if (itype == "if_branch") {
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
            store_.insertStepLog({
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
            });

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

            // Case A: Predispatch monotonic clock triggering for parallel node-action blocks
            bool eligible_for_predispatch = canUsePredispatchNow(is_teardown) && !branches.empty();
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
                    if (!is_teardown) {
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
                        auto ares = assertion_eval_.evaluate(run_id, stage_name, br, cancel_flag_);
                        store_.insertAssertionResult(ares);
                        ws_server_.broadcastEvent("assertion_result", ares);
                        bool ok = ares.value("passed", false);
                        updateStepState(bid, ok ? "passed" : "failed", ares.value("detail", ""));
                        recordAssertionOutcome(stage_name, br, ares);
                        if (!ok) par_ok.store(false);
                    } else {
                        auto sres = dispatcher_.dispatchNodeStep(
                            run_id, stage_name, resolveStepNodeName(br), br);
                        store_.insertStepLog(sres);
                        bool ok = sres.value("ok", false);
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

        if (itype == "assertion") {
            updateStepState(sid, "running");
            auto ares = assertion_eval_.evaluate(run_id, stage_name, item, cancel_flag_);
            store_.insertAssertionResult(ares);
            ws_server_.broadcastEvent("assertion_result", ares);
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
                {
                    std::lock_guard<std::mutex> lk(run_ctx_mtx_);
                    preset_item_outcomes_.push_back(precond_outcome);
                }
                store_.insertTestItemOutcome(precond_outcome);
                updateStepState(sid, "skipped", skip_log.value("message", ""));
                recordStepOutcome(stage_name, item, skip_log);
                continue;
            }
        }

        updateStepState(sid, "running");
        auto sres = dispatcher_.dispatchNodeStep(run_id, stage_name, resolveStepNodeName(item), item);
        store_.insertStepLog(sres);
        bool ok = sres.value("ok", false);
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
                                   const nlohmann::json& stage_table_subs) {
    {
        std::lock_guard<std::mutex> lk(state_mtx_);
        active_state_["current_stage"] = stage_name;
        active_state_["stage_statuses"][stage_name] = "running";
    }
    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        active_stage_for_watcher_ = stage_name;
    }
    timeline_.beginStage(stage_name);
    ws_server_.broadcastEvent("run_progress", activeRunSnapshot());
    LOG_INFO("StageScheduler", ">>> 进入阶段 [" + stage_name + "] (run=" + run_id + ")");

    // Apply stage-level periodic sampling rules
    struct NodeSampleSpec {
        int interval_ms = 500;
        int batch_size = 0;
        std::vector<std::string> paths;
    };
    std::unordered_map<std::string, NodeSampleSpec> per_node_samples;
    for (const auto& sr : sampling_rules) {
        if (sr.value("stage", "") != stage_name) continue;
        int iv = sr.value("interval_ms", 500);
        int bs = (sr.contains("batch_size") && sr["batch_size"].is_number_integer())
            ? sr["batch_size"].get<int>()
            : 0;
        std::vector<std::string> all_paths;
        for (const auto& p : sr.value("paths", nlohmann::json::array())) {
            if (p.is_string()) all_paths.push_back(p.get<std::string>());
        }
        for (const auto& n : sr.value("nodes", nlohmann::json::array())) {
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

    const bool is_teardown = (stage_name == "环境清理");
    const bool use_full_stage_predispatch =
        canPredispatchEntireStage(stage_name, items, stage_table_subs, event_watchers, is_teardown);

    if (!startStageTableSubscriptions(run_id, stage_name, stage_table_subs, use_full_stage_predispatch)) {
        {
            std::lock_guard<std::mutex> lk(state_mtx_);
            active_state_["stage_statuses"][stage_name] = "failed";
        }
        ws_server_.broadcastEvent("run_progress", activeRunSnapshot());
        return false;
    }

    if (!is_teardown) {
        event_watcher_.startStageWatchers(run_id, stage_name, event_watchers, cancel_flag_);
    }

    bool stage_ok = true;
    if (use_full_stage_predispatch) {
        stage_ok = executeFullStagePredispatch(run_id, stage_name, items, stage_table_subs);
    } else {
        stage_ok = executeItemsRecursive(run_id, stage_name, items, is_teardown);
    }

    // Gracefully wait for already-triggered in-flight watcher actions and unregister stage watchers
    event_watcher_.stopStageWatchers();

    // Wait out remaining table coverage window (if stage succeeded and not cancelled) and flush/stop all subscriptions
    awaitAndStopStageTableSubscriptions(stage_ok && !is_teardown);

    {
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        if (stage_name == "环境准备" && (run_ctx_.setup_failures > 0 || run_ctx_.timeline_conflict)) {
            stage_ok = false;
        } else if (stage_name == "测试执行" &&
                   (run_ctx_.exec_hard_step_failed || run_ctx_.exec_failed_assertions > 0 ||
                    run_ctx_.exec_node_offline || run_ctx_.timeline_conflict)) {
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

    store_.createRun(run_id, case_name, dsl_source, start_epoch, dispatch_mode);
    sample_agg_.bindActiveRun(run_id, start_epoch);

    const auto stages = spec.value("stages", nlohmann::json::object());
    const auto sampling_rules = spec.value("sampling_rules", nlohmann::json::array());
    const auto event_watchers = spec.value("event_watchers", nlohmann::json::array());

    // Stage 1: 环境准备
    bool setup_ok = runStageItems(
        run_id, "环境准备",
        stages.value("环境准备", nlohmann::json::array()),
        sampling_rules,
        event_watchers,
        extractStageTableSubscriptions(spec, "环境准备"));

    bool exec_ok = true;
    if (!setup_ok) {
        {
            std::lock_guard<std::mutex> lk(state_mtx_);
            active_state_["stage_statuses"]["测试执行"] = "skipped";
        }
        std::string fmsg;
        {
            std::lock_guard<std::mutex> lk(run_ctx_mtx_);
            fmsg = run_ctx_.failure_msg;
        }
        LOG_WARN("StageScheduler", "环境准备未通过，跳过测试执行阶段并直接进入环境清理: " + fmsg);
    } else if (!cancel_flag_.load() && !timeline_conflict_.load()) {
        // Stage 2: 测试执行
        exec_ok = runStageItems(
            run_id, "测试执行",
            stages.value("测试执行", nlohmann::json::array()),
            sampling_rules,
            event_watchers,
            extractStageTableSubscriptions(spec, "测试执行"));
    }

    // Synchronously stop & flush active stage sampling before teardown
    dispatcher_.stopAllNodesSampling();

    // Stage 3: 环境清理 (ALWAYS runs even on setup error, timeline conflict, test failure, or cancellation!)
    bool td_ok = runStageItems(
        run_id, "环境清理",
        stages.value("环境清理", nlohmann::json::array()),
        sampling_rules,
        nlohmann::json::array(),
        extractStageTableSubscriptions(spec, "环境清理"));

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
    } else if (!exec_ok || ctx_snap.exec_hard_step_failed || ctx_snap.exec_failed_assertions > 0) {
        verdict = "FAIL";
        verdict_category = "SUT_VERDICT";
        if (!ctx_snap.exec_hard_step_failed &&
            ctx_snap.exec_failed_assertions > 0 &&
            ctx_snap.exec_late_recovered_assertions == ctx_snap.exec_failed_assertions) {
            verdict_code = "FAIL_TIMEOUT_LATE";
        } else {
            verdict_code = "FAIL_FUNCTIONAL";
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
            }
        }
        std::lock_guard<std::mutex> lk(run_ctx_mtx_);
        for (const auto& o : preset_item_outcomes_) {
            if (!o.is_object()) continue;
            const std::string iid = o.value("item_id", "");
            if (iid.empty() || seen_preset_ids.insert(iid).second) {
                merged_preset_outcomes.push_back(o);
            }
        }
    }

    const nlohmann::json layered_res = LayeredVerdictEngine::finalizeRunOutcomes(
        run_id,
        spec,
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
            (!exec_ok || ctx_snap.exec_hard_step_failed || ctx_snap.exec_failed_assertions > 0) &&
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
