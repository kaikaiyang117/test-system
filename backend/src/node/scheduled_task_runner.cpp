#include "node/scheduled_task_runner.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include "common/logger.hpp"
#include "common/time_utils.hpp"
#include "protocol/mgmt_protocol.hpp"

namespace thesis {

namespace {

uint64_t extractRevisionField(const nlohmann::json& obj, const char* key = "plan_revision") {
    if (!obj.is_object() || !obj.contains(key)) return 0;
    const auto& v = obj[key];
    if (v.is_number_unsigned()) return v.get<uint64_t>();
    if (v.is_number_integer()) {
        const int64_t r = v.get<int64_t>();
        return r > 0 ? static_cast<uint64_t>(r) : 0;
    }
    return 0;
}

int64_t extractTargetOffsetMs(const nlohmann::json& s) {
    for (const char* k : {"target_ref_ms", "plan_offset_ms", "t_plan_ms", "offset_ms"}) {
        if (s.contains(k) && s[k].is_number()) {
            return static_cast<int64_t>(std::llround(s[k].get<double>()));
        }
    }
    return 0;
}

std::string stripQuerySuffix(const std::string& raw_query) {
    if (raw_query.empty()) return "";
    std::string q = raw_query;
    const std::string rc_suffix = ".#rowCount";
    if (q.size() > rc_suffix.size() &&
        q.compare(q.size() - rc_suffix.size(), rc_suffix.size(), rc_suffix) == 0) {
        return PathLockManager::normalizePath(q.substr(0, q.size() - rc_suffix.size()));
    }
    auto lb = q.find('[');
    if (lb != std::string::npos) {
        return PathLockManager::normalizePath(q.substr(0, lb));
    }
    return PathLockManager::normalizePath(q);
}

std::string scalarJsonToStr(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_unsigned()) return std::to_string(v.get<uint64_t>());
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

void collectConditionPaths(const nlohmann::json& cnode,
                           const std::string& owner_prefix,
                           std::vector<std::string>& out_paths) {
    if (!cnode.is_object() || cnode.empty()) return;
    if (cnode.contains("condition_tree") && cnode["condition_tree"].is_object() &&
        !cnode["condition_tree"].empty()) {
        collectConditionPaths(cnode["condition_tree"], owner_prefix, out_paths);
        return;
    }
    const std::string kind = cnode.value("kind", "compare");
    if (kind == "logic") {
        if (cnode.contains("left")) collectConditionPaths(cnode["left"], owner_prefix, out_paths);
        if (cnode.contains("right")) collectConditionPaths(cnode["right"], owner_prefix, out_paths);
        return;
    }
    auto addIfLocal = [&](const std::string& raw_p) {
        if (raw_p.empty()) return;
        std::string clean = stripQuerySuffix(raw_p);
        if (clean.rfind(owner_prefix, 0) == 0 &&
            std::find(out_paths.begin(), out_paths.end(), clean) == out_paths.end()) {
            out_paths.push_back(std::move(clean));
        }
    };
    addIfLocal(cnode.value("path", ""));
    addIfLocal(cnode.value("left_path", ""));
    addIfLocal(cnode.value("right_path", ""));
    if (cnode.contains("expected") && cnode["expected"].is_object()) {
        addIfLocal(cnode["expected"].value("ref_path", ""));
    }
}

}  // namespace

ScheduledTaskRunner::ScheduledTaskRunner(const std::string& node_name,
                                         const nlohmann::json& node_config,
                                         ResourceTree& tree,
                                         NodeTcpClient& tcp_client,
                                         LocalStepExecutor& executor)
    : node_name_(node_name),
      tree_(tree),
      tcp_client_(tcp_client),
      executor_(executor) {
    default_lease_freeze_ms_ = std::max<int64_t>(
        500, node_config.value("lease_freeze_ms", int64_t{10000}));
    default_guard_window_ms_ = std::max<int64_t>(
        0, node_config.value("guard_window_ms", int64_t{80}));

    const std::string mon_base = "/root/" + node_name_ + "/测试站组件/指令执行记录";
    frozen_attr_path_ = mon_base + "/预分发冻结分片数";
    pending_attr_path_ = mon_base + "/预分发待执行分片数";

    tree_.registerAttribute(
        frozen_attr_path_, "Int", int64_t{0}, true,
        [this]() -> nlohmann::json {
            return frozen_shard_count_.load(std::memory_order_acquire);
        });
    tree_.registerAttribute(
        pending_attr_path_, "Int", int64_t{0}, true,
        [this]() -> nlohmann::json {
            return pending_shard_count_.load(std::memory_order_acquire);
        });
}

ScheduledTaskRunner::~ScheduledTaskRunner() {
    stop();
}

void ScheduledTaskRunner::start() {
    if (running_.exchange(true)) return;
    exec_workers_.reserve(kExecWorkerCount);
    for (std::size_t i = 0; i < kExecWorkerCount; ++i) {
        exec_workers_.emplace_back(&ScheduledTaskRunner::execWorkerLoop, this);
    }
    scheduler_thread_ = std::thread(&ScheduledTaskRunner::schedulerLoop, this);
}

void ScheduledTaskRunner::stop() {
    if (!running_.exchange(false)) return;
    cv_.notify_all();
    exec_cv_.notify_all();
    if (scheduler_thread_.joinable()) scheduler_thread_.join();
    for (auto& w : exec_workers_) {
        if (w.joinable()) w.join();
    }
    exec_workers_.clear();
}

bool ScheduledTaskRunner::isWriteShard(const ScheduledShard& s) {
    return s.side_effect != "readonly" && s.action != "assert" && s.action != "wait";
}

bool ScheduledTaskRunner::isPendingState(ShardState st) {
    return st == ShardState::LOADED ||
           st == ShardState::ARMED ||
           st == ShardState::LOCKED ||
           st == ShardState::WAITING_DEPS;
}

void ScheduledTaskRunner::recomputePendingCountLocked() {
    int64_t cnt = 0;
    for (const auto& [_, s] : shards_) {
        if (isPendingState(s.state)) {
            ++cnt;
        }
    }
    pending_shard_count_.store(cnt, std::memory_order_release);
}

void ScheduledTaskRunner::syncMonitorAttributes() {
    tree_.setAttributeValue(frozen_attr_path_, frozen_shard_count_.load(std::memory_order_acquire));
    tree_.setAttributeValue(pending_attr_path_, pending_shard_count_.load(std::memory_order_acquire));
}

void ScheduledTaskRunner::pruneFinishedRunsLocked(const std::string& active_run_id) {
    if (shards_.size() < 256) return;
    for (auto it = shards_.begin(); it != shards_.end(); ) {
        if (it->second.run_id != active_run_id &&
            (it->second.state == ShardState::COMPLETED ||
             it->second.state == ShardState::CANCELLED ||
             it->second.state == ShardState::FROZEN_LEASE_EXPIRED)) {
            it = shards_.erase(it);
        } else {
            ++it;
        }
    }
    const int64_t now_st = nowSteadyMs();
    for (auto rit = run_refs_.begin(); rit != run_refs_.end(); ) {
        if (rit->first != active_run_id && (now_st - rit->second.created_steady_ms) > 120000) {
            rit = run_refs_.erase(rit);
        } else {
            ++rit;
        }
    }
}

void ScheduledTaskRunner::armShardLocked(ScheduledShard& shard,
                                         int64_t ref_epoch_ms,
                                         std::chrono::steady_clock::time_point steady_now_tp,
                                         int64_t steady_now_us,
                                         int64_t calibrated_now_us) {
    const int64_t target_epoch_ms = shard.has_explicit_target_epoch
        ? shard.explicit_target_epoch_ms
        : (ref_epoch_ms + shard.target_ref_ms);
    const int64_t delta_us = (target_epoch_ms * 1000) - calibrated_now_us;

    shard.target_epoch_ms = target_epoch_ms;
    shard.target_local_steady_us = steady_now_us + delta_us;
    shard.target_local_steady_ms = (shard.target_local_steady_us >= 0)
        ? (shard.target_local_steady_us / 1000)
        : ((shard.target_local_steady_us - 999) / 1000);
    shard.target_local_tp = steady_now_tp + std::chrono::microseconds(delta_us);
    shard.state = ShardState::ARMED;
}

bool ScheduledTaskRunner::isLeaseExpired(int64_t threshold_ms) const {
    const int64_t eff_ms = threshold_ms > 0 ? threshold_ms : default_lease_freeze_ms_;
    const int64_t now_st = nowSteadyMs();
    if (!tcp_client_.isConnected()) {
        const int64_t disc_st = tcp_client_.disconnectedSinceSteadyMs();
        if (disc_st > 0 && (now_st - disc_st) >= eff_ms) {
            return true;
        }
    }
    const int64_t last_contact = tcp_client_.lastCenterContactSteadyMs();
    if (last_contact > 0 && (now_st - last_contact) >= eff_ms) {
        return true;
    }
    return false;
}

nlohmann::json ScheduledTaskRunner::buildFrozenStepResult(const ScheduledShard& s) const {
    const int64_t now_cal = tcp_client_.calibratedReferenceEpochMs();
    nlohmann::json out = {
        {"from_predispatch", true},
        {"shard_id", s.shard_id},
        {"step_id", s.step_id},
        {"name", s.step_name},
        {"run_id", s.run_id},
        {"stage", s.stage},
        {"node_name", node_name_},
        {"action", s.effective_action},
        {"category", s.category},
        {"path", s.target_path},
        {"plan_revision", s.plan_revision},
        {"ok", false},
        {"frozen_by_lease", true},
        {"exec_status", "CANCELLED_PRECOND_UNMET"},
        {"message", "管理会话租约超时自动冻结未触发写入分片"},
        {"start_epoch_ms", now_cal},
        {"end_epoch_ms", now_cal},
        {"source_start_epoch_ms", now_cal},
        {"source_end_epoch_ms", now_cal},
        {"target_epoch_ms", s.target_epoch_ms},
        {"duration_ms", 0.0},
        {"output", {
            {"from_predispatch", true},
            {"shard_id", s.shard_id},
            {"frozen_by_lease", true},
            {"exec_status", "CANCELLED_PRECOND_UNMET"},
            {"source_start_epoch_ms", now_cal},
            {"source_end_epoch_ms", now_cal},
            {"target_epoch_ms", s.target_epoch_ms}
        }}
    };
    if (!s.test_item.empty()) {
        out["test_item"] = s.test_item;
    }
    return out;
}

bool ScheduledTaskRunner::checkAndFreezeExpiredLeaseLocked() {
    bool froze_any = false;
    const int64_t now_st = nowSteadyMs();
    const int64_t since_contact = now_st - tcp_client_.lastCenterContactSteadyMs();

    for (auto& [_, s] : shards_) {
        if ((s.state == ShardState::LOADED ||
             s.state == ShardState::ARMED ||
             s.state == ShardState::LOCKED) &&
            isWriteShard(s) &&
            isLeaseExpired(s.lease_freeze_ms)) {
            s.state = ShardState::FROZEN_LEASE_EXPIRED;
            const int64_t total_frozen =
                frozen_shard_count_.fetch_add(1, std::memory_order_acq_rel) + 1;
            pending_uplink_results_.push_back(buildFrozenStepResult(s));
            froze_any = true;
            LOG_WARN("ScheduledTaskRunner:" + node_name_,
                     "管理会话租约超时自动冻结未触发写入分片: shard=" + s.shard_id +
                     ", path=" + s.target_path +
                     ", since_contact_ms=" + std::to_string(since_contact) +
                     ", lease_freeze_ms=" + std::to_string(s.lease_freeze_ms) +
                     ", 累计冻结数=" + std::to_string(total_frozen));
        }
    }
    if (froze_any) {
        recomputePendingCountLocked();
    }
    return froze_any;
}

nlohmann::json ScheduledTaskRunner::handleLoadShard(const nlohmann::json& payload) {
    const std::string top_run_id = payload.value("run_id", "");
    const std::string top_stage = payload.value("stage", "测试执行");
    const uint64_t top_rev = extractRevisionField(payload, "plan_revision");

    uint64_t active_min_rev = 0;
    if (!executor_.checkOrAdvanceRevision(top_rev, &active_min_rev)) {
        return {
            {"ok", false},
            {"expired", true},
            {"run_id", top_run_id},
            {"node_name", node_name_},
            {"plan_revision", top_rev},
            {"min_accepted_revision", active_min_rev},
            {"loaded_count", 0},
            {"loaded_shards", nlohmann::json::array()},
            {"message", "过期任务指令已被节点修订序号拦截"}
        };
    }

    std::vector<nlohmann::json> raw_shards;
    if (payload.contains("shards") && payload["shards"].is_array()) {
        for (const auto& item : payload["shards"]) {
            if (item.is_object()) raw_shards.push_back(item);
        }
    } else if (payload.contains("shard") && payload["shard"].is_object()) {
        raw_shards.push_back(payload["shard"]);
    } else if (payload.contains("shard_id") || payload.contains("step")) {
        raw_shards.push_back(payload);
    }

    nlohmann::json loaded_ids = nlohmann::json::array();
    {
        std::lock_guard<std::mutex> lk(mtx_);
        pruneFinishedRunsLocked(top_run_id);

        const auto steady_now_tp = std::chrono::steady_clock::now();
        const int64_t steady_now_us = std::chrono::duration_cast<std::chrono::microseconds>(
            steady_now_tp.time_since_epoch()).count();
        const int64_t calibrated_now_us = tcp_client_.calibratedReferenceEpochUs();

        for (const auto& s : raw_shards) {
            nlohmann::json step_obj = (s.contains("step") && s["step"].is_object()) ? s["step"] : s;
            std::string shard_id = s.value("shard_id", "");
            if (shard_id.empty()) {
                shard_id = step_obj.value("step_id", generateUniqueId("shard"));
            }
            std::string step_id = step_obj.value("step_id", shard_id);
            if (!step_obj.contains("step_id") || step_obj["step_id"].get<std::string>().empty()) {
                step_obj["step_id"] = step_id;
            }

            ScheduledShard entry;
            entry.run_id = s.value("run_id", top_run_id);
            entry.stage = s.value("stage", top_stage);
            entry.shard_id = shard_id;
            entry.step_id = step_id;
            entry.step_name = step_obj.value("name", s.value("name", step_id));
            entry.internal_key = entry.run_id + ":" + entry.shard_id;

            const uint64_t item_rev = extractRevisionField(s, "plan_revision");
            entry.plan_revision = item_rev > 0 ? item_rev : top_rev;
            entry.target_ref_ms = extractTargetOffsetMs(s);
            if (s.contains("target_epoch_ms") && s["target_epoch_ms"].is_number()) {
                const int64_t explicit_ep = static_cast<int64_t>(
                    std::llround(s["target_epoch_ms"].get<double>()));
                if (explicit_ep > 0) {
                    entry.has_explicit_target_epoch = true;
                    entry.explicit_target_epoch_ms = explicit_ep;
                }
            }

            entry.guard_window_ms = std::max<int64_t>(
                0, s.value("guard_window_ms", step_obj.value("guard_window_ms", default_guard_window_ms_)));
            entry.lease_freeze_ms = std::max<int64_t>(
                500, s.value("lease_freeze_ms", step_obj.value("lease_freeze_ms", default_lease_freeze_ms_)));
            entry.dep_wait_timeout_ms = std::max<int64_t>(
                50, s.value("dep_wait_timeout_ms", int64_t{5000}));

            if (step_obj.value("type", "") == "assertion") {
                entry.action = "assert";
            } else {
                entry.action = step_obj.value("action", s.value("action", "command"));
            }
            entry.category = step_obj.value("category", s.value("category", "command"));
            entry.effective_action = (entry.category == "fault") ? "fault" : entry.action;
            entry.side_effect = s.value("side_effect", step_obj.value("side_effect", ""));
            entry.test_item = s.value("test_item", step_obj.value("test_item", ""));
            entry.optional_flag = s.value("optional", step_obj.value("optional", false));
            entry.target_path = step_obj.value("path", s.value("path", ""));

            if (s.contains("lock_prefixes") && s["lock_prefixes"].is_array()) {
                for (const auto& lp : s["lock_prefixes"]) {
                    if (lp.is_string() && !lp.get<std::string>().empty()) {
                        entry.lock_prefixes.push_back(lp.get<std::string>());
                    }
                }
            }
            if (s.contains("wait_deps") && s["wait_deps"].is_array()) {
                for (const auto& dep : s["wait_deps"]) {
                    if (dep.is_string() && !dep.get<std::string>().empty()) {
                        entry.wait_deps.push_back(dep.get<std::string>());
                    }
                }
            } else if (step_obj.contains("wait_deps") && step_obj["wait_deps"].is_array()) {
                for (const auto& dep : step_obj["wait_deps"]) {
                    if (dep.is_string() && !dep.get<std::string>().empty()) {
                        entry.wait_deps.push_back(dep.get<std::string>());
                    }
                }
            }

            if (s.contains("gate_condition_tree") && s["gate_condition_tree"].is_object() &&
                !s["gate_condition_tree"].empty()) {
                entry.gate_condition_tree = s["gate_condition_tree"];
            } else if (step_obj.contains("gate_condition_tree") &&
                       step_obj["gate_condition_tree"].is_object() &&
                       !step_obj["gate_condition_tree"].empty()) {
                entry.gate_condition_tree = step_obj["gate_condition_tree"];
            }

            entry.step = std::move(step_obj);

            // Immediately arm if explicit target_epoch_ms is given or START_REF_TIME already arrived
            // (unless caller explicitly requested awaiting a fresh START_REF_TIME for this wave)
            const bool await_start_ref_time = payload.value("await_start_ref_time", false);
            auto ref_it = run_refs_.find(entry.run_id);
            if (!await_start_ref_time && entry.has_explicit_target_epoch) {
                armShardLocked(entry, 0, steady_now_tp, steady_now_us, calibrated_now_us);
            } else if (!await_start_ref_time && ref_it != run_refs_.end() && ref_it->second.started) {
                armShardLocked(entry, ref_it->second.ref_epoch_ms,
                               steady_now_tp, steady_now_us, calibrated_now_us);
            } else {
                entry.state = ShardState::LOADED;
            }

            shards_[entry.internal_key] = std::move(entry);
            loaded_ids.push_back(shard_id);
        }

        recomputePendingCountLocked();
    }

    cv_.notify_all();
    syncMonitorAttributes();

    return {
        {"ok", true},
        {"run_id", top_run_id},
        {"node_name", node_name_},
        {"plan_revision", top_rev},
        {"min_accepted_revision", executor_.minAcceptedRevision()},
        {"loaded_count", loaded_ids.size()},
        {"loaded_shards", std::move(loaded_ids)}
    };
}

void ScheduledTaskRunner::handleStartRefTime(const nlohmann::json& payload) {
    const std::string run_id = payload.value("run_id", "");
    const uint64_t rev = extractRevisionField(payload, "plan_revision");

    int64_t ref_epoch_ms = 0;
    for (const char* k : {"ref_epoch_ms", "t_ref_ms", "start_ref_epoch_ms"}) {
        if (payload.contains(k) && payload[k].is_number()) {
            ref_epoch_ms = static_cast<int64_t>(std::llround(payload[k].get<double>()));
            break;
        }
    }
    if (ref_epoch_ms <= 0) {
        ref_epoch_ms = tcp_client_.calibratedReferenceEpochMs();
    }

    if (!executor_.checkOrAdvanceRevision(rev)) {
        LOG_WARN("ScheduledTaskRunner:" + node_name_,
                 "忽略过期 START_REF_TIME: rev=" + std::to_string(rev) +
                 " < min_accepted=" + std::to_string(executor_.minAcceptedRevision()));
        return;
    }

    std::size_t armed_cnt = 0;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        const auto steady_now_tp = std::chrono::steady_clock::now();
        const int64_t steady_now_us = std::chrono::duration_cast<std::chrono::microseconds>(
            steady_now_tp.time_since_epoch()).count();
        const int64_t calibrated_now_us = tcp_client_.calibratedReferenceEpochUs();

        run_refs_[run_id] = RunRefState{ref_epoch_ms, rev, true, nowSteadyMs()};

        for (auto& [_, s] : shards_) {
            if (!run_id.empty() && s.run_id != run_id) continue;
            if (s.state == ShardState::LOADED) {
                if (rev > 0 && s.plan_revision > 0 && s.plan_revision < rev) {
                    s.state = ShardState::CANCELLED;
                    continue;
                }
                if (rev > s.plan_revision) {
                    s.plan_revision = rev;
                }
                armShardLocked(s, ref_epoch_ms, steady_now_tp, steady_now_us, calibrated_now_us);
                ++armed_cnt;
            }
        }
        recomputePendingCountLocked();
    }

    cv_.notify_all();
    syncMonitorAttributes();
    LOG_INFO("ScheduledTaskRunner:" + node_name_,
             "已接收参考零点 START_REF_TIME: run=" + run_id +
             ", T_ref=" + std::to_string(ref_epoch_ms) +
             ", 激活分片数=" + std::to_string(armed_cnt));
}

nlohmann::json ScheduledTaskRunner::handleCancelShard(const nlohmann::json& payload) {
    const std::string run_id = payload.value("run_id", "");
    uint64_t new_rev = extractRevisionField(payload, "new_plan_revision");
    if (new_rev == 0) {
        new_rev = extractRevisionField(payload, "plan_revision");
    }
    const bool cancel_all_pending = payload.value("cancel_all_pending", false);

    std::vector<std::string> target_ids;
    if (payload.contains("shard_ids") && payload["shard_ids"].is_array()) {
        for (const auto& id : payload["shard_ids"]) {
            if (id.is_string() && !id.get<std::string>().empty()) {
                target_ids.push_back(id.get<std::string>());
            }
        }
    } else if (payload.contains("shard_id") && payload["shard_id"].is_string()) {
        const std::string single = payload["shard_id"].get<std::string>();
        if (!single.empty()) target_ids.push_back(single);
    }

    nlohmann::json cancelled_shards = nlohmann::json::array();
    nlohmann::json locked_or_executing_shards = nlohmann::json::array();

    {
        std::lock_guard<std::mutex> lk(mtx_);
        const int64_t now_st_ms = nowSteadyMs();

        if (cancel_all_pending) {
            for (auto& [_, s] : shards_) {
                if (!run_id.empty() && s.run_id != run_id) continue;
                if (s.state == ShardState::EXECUTING || s.state == ShardState::COMPLETED) {
                    locked_or_executing_shards.push_back(s.shard_id);
                } else if (s.state != ShardState::CANCELLED &&
                           s.state != ShardState::FROZEN_LEASE_EXPIRED) {
                    s.state = ShardState::CANCELLED;
                    cancelled_shards.push_back(s.shard_id);
                }
            }
        } else {
            for (const auto& sid : target_ids) {
                for (auto& [_, s] : shards_) {
                    if (s.shard_id != sid) continue;
                    if (!run_id.empty() && s.run_id != run_id) continue;

                    if (s.state == ShardState::EXECUTING ||
                        s.state == ShardState::COMPLETED ||
                        s.state == ShardState::LOCKED) {
                        locked_or_executing_shards.push_back(sid);
                    } else if (s.state == ShardState::ARMED ||
                               s.state == ShardState::WAITING_DEPS) {
                        if (now_st_ms >= (s.target_local_steady_ms - s.guard_window_ms)) {
                            if (s.state == ShardState::ARMED) {
                                s.state = ShardState::LOCKED;
                            }
                            locked_or_executing_shards.push_back(sid);
                        } else {
                            s.state = ShardState::CANCELLED;
                            cancelled_shards.push_back(sid);
                        }
                    } else if (s.state == ShardState::LOADED) {
                        s.state = ShardState::CANCELLED;
                        cancelled_shards.push_back(sid);
                    }
                }
            }
        }

        if (new_rev > 0) {
            executor_.advanceMinAcceptedRevision(new_rev);
            for (auto& [_, rem] : shards_) {
                if (!run_id.empty() && rem.run_id != run_id) continue;
                if (rem.state == ShardState::LOADED ||
                    rem.state == ShardState::ARMED ||
                    rem.state == ShardState::LOCKED ||
                    rem.state == ShardState::WAITING_DEPS ||
                    rem.state == ShardState::EXECUTING) {
                    if (rem.plan_revision < new_rev) {
                        rem.plan_revision = new_rev;
                    }
                }
            }
            if (!run_id.empty()) {
                auto rit = run_refs_.find(run_id);
                if (rit != run_refs_.end() && rit->second.plan_revision < new_rev) {
                    rit->second.plan_revision = new_rev;
                }
            }
        }

        recomputePendingCountLocked();
    }

    cv_.notify_all();
    syncMonitorAttributes();

    return {
        {"ok", true},
        {"run_id", run_id},
        {"node_name", node_name_},
        {"cancelled_shards", std::move(cancelled_shards)},
        {"locked_or_executing_shards", std::move(locked_or_executing_shards)},
        {"new_plan_revision", new_rev},
        {"min_accepted_revision", executor_.minAcceptedRevision()}
    };
}

void ScheduledTaskRunner::handleEventReadyNotify(const nlohmann::json& payload) {
    const std::string run_id = payload.value("run_id", "");
    const std::string event_id = payload.value("event_id", "");
    if (event_id.empty()) return;

    ReadyEventInfo info;
    info.ok = payload.value("ok", true);
    info.gate_blocked = payload.value("gate_blocked", false);
    info.source_epoch_ms = payload.value("source_epoch_ms", int64_t{0});
    info.detail = payload.value("detail", "");

    {
        std::lock_guard<std::mutex> lk(mtx_);
        ready_events_[run_id + ":" + event_id] = info;
    }
    cv_.notify_all();
}

void ScheduledTaskRunner::cancelAllForRun(uint64_t cancel_revision, const std::string& run_id) {
    if (cancel_revision > 0) {
        executor_.advanceMinAcceptedRevision(cancel_revision);
    }
    {
        std::lock_guard<std::mutex> lk(mtx_);
        for (auto& [_, s] : shards_) {
            if (!run_id.empty() && s.run_id != run_id) continue;
            if (isPendingState(s.state)) {
                s.state = ShardState::CANCELLED;
            }
        }
        if (run_id.empty()) {
            run_refs_.clear();
            ready_events_.clear();
        } else {
            run_refs_.erase(run_id);
            const std::string pref = run_id + ":";
            for (auto it = ready_events_.begin(); it != ready_events_.end(); ) {
                if (it->first.rfind(pref, 0) == 0) {
                    it = ready_events_.erase(it);
                } else {
                    ++it;
                }
            }
        }
        recomputePendingCountLocked();
    }
    syncMonitorAttributes();
    cv_.notify_all();
}

bool ScheduledTaskRunner::lookupReadyEventLocked(const std::string& run_id,
                                                 const std::string& dep_id,
                                                 ReadyEventInfo& out_info) const {
    auto it = ready_events_.find(run_id + ":" + dep_id);
    if (it != ready_events_.end()) {
        out_info = it->second;
        return true;
    }
    if (run_id.empty()) {
        auto it2 = ready_events_.find(":" + dep_id);
        if (it2 != ready_events_.end()) {
            out_info = it2->second;
            return true;
        }
    }
    return false;
}

void ScheduledTaskRunner::recordLocalReadyAndNotify(const std::string& run_id,
                                                    const std::string& shard_id,
                                                    const std::string& step_id,
                                                    bool ok,
                                                    int64_t source_epoch_ms,
                                                    const std::string& detail,
                                                    bool gate_blocked) {
    const std::string ev_id = shard_id + ".done";
    {
        std::lock_guard<std::mutex> lk(mtx_);
        ReadyEventInfo info{ok, gate_blocked, source_epoch_ms, detail};
        ready_events_[run_id + ":" + ev_id] = info;
        if (!step_id.empty() && step_id != shard_id) {
            const std::string step_ev = step_id + ".done";
            ready_events_[run_id + ":" + step_ev] = info;
        }
    }
    cv_.notify_all();

    tcp_client_.sendUplink(proto::MSG_EVENT_READY_NOTIFY, {
        {"run_id", run_id},
        {"event_id", ev_id},
        {"shard_id", shard_id},
        {"node_name", node_name_},
        {"source_epoch_ms", source_epoch_ms},
        {"ok", ok},
        {"gate_blocked", gate_blocked},
        {"detail", detail}
    });
}

void ScheduledTaskRunner::sendOrQueueStepResult(nlohmann::json res) {
    if (tcp_client_.isConnected() && tcp_client_.sendUplink(proto::MSG_STEP_RESULT, res)) {
        return;
    }
    std::lock_guard<std::mutex> lk(mtx_);
    pending_uplink_results_.push_back(std::move(res));
}

std::vector<std::string> ScheduledTaskRunner::resolveControlledReadPrefixes(
    const ScheduledShard& shard) const {
    if (!shard.lock_prefixes.empty()) {
        return shard.lock_prefixes;
    }
    std::vector<std::string> prefixes;
    const std::string owner_prefix = "/root/" + node_name_ + "/";
    if (!shard.target_path.empty()) {
        prefixes.push_back(stripQuerySuffix(shard.target_path));
    }
    collectConditionPaths(shard.step, owner_prefix, prefixes);
    collectConditionPaths(shard.gate_condition_tree, owner_prefix, prefixes);
    if (prefixes.empty()) {
        prefixes.push_back("/root/" + node_name_);
    }
    return prefixes;
}

bool ScheduledTaskRunner::evaluateConditionTree(const nlohmann::json& cnode,
                                                std::string& detail_out) const {
    if (!cnode.is_object() || cnode.empty()) {
        detail_out = "空门控条件视为满足";
        return true;
    }
    if (cnode.contains("condition_tree") && cnode["condition_tree"].is_object() &&
        !cnode["condition_tree"].empty()) {
        return evaluateConditionTree(cnode["condition_tree"], detail_out);
    }

    const std::string kind = cnode.value("kind", "compare");
    if (kind == "logic") {
        const std::string lop = cnode.value("logic_op", cnode.value("op", "&&"));
        std::string ld;
        const bool lok = evaluateConditionTree(
            cnode.value("left", nlohmann::json::object()), ld);
        if (lop == "&&" && !lok) {
            detail_out = ld;
            return false;
        }
        if (lop == "||" && lok) {
            detail_out = ld;
            return true;
        }
        std::string rd;
        const bool rok = evaluateConditionTree(
            cnode.value("right", nlohmann::json::object()), rd);
        if (lop == "&&") {
            detail_out = (lok && rok) ? ("(" + ld + ") && (" + rd + ")") : rd;
            return lok && rok;
        }
        detail_out = (lok || rok) ? (lok ? ld : rd) : ("(" + ld + ") || (" + rd + ")");
        return lok || rok;
    }

    const std::string path = cnode.value("path", cnode.value("left_path", ""));
    const std::string op = cnode.value("op", (kind == "abs_diff") ? "abs_diff_le" : "==");
    const nlohmann::json expected =
        cnode.contains("expected") ? cnode["expected"] : nlohmann::json(true);

    auto actual_opt = tree_.readValueByQuery(path);
    if (!actual_opt.has_value()) {
        detail_out = "资源路径无返回值: " + path;
        return false;
    }

    if (kind == "abs_diff" || op == "abs_diff_le" ||
        (expected.is_object() && expected.contains("ref_path"))) {
        std::string ref_path = cnode.value("right_path", "");
        double tol = cnode.value("tolerance", 25.0);
        if (expected.is_object()) {
            if (expected.contains("ref_path")) ref_path = expected.value("ref_path", ref_path);
            if (expected.contains("tolerance") && expected["tolerance"].is_number()) {
                tol = expected["tolerance"].get<double>();
            }
        }
        auto ref_opt = tree_.readValueByQuery(ref_path);
        if (!ref_opt.has_value()) {
            detail_out = "参考对比路径无返回值: " + ref_path;
            return false;
        }
        double a = 0.0, b = 0.0;
        if (!tryParseNumeric(*actual_opt, a) || !tryParseNumeric(*ref_opt, b)) {
            detail_out = "对比路径值不是数值";
            return false;
        }
        const double diff = std::fabs(a - b);
        const bool ok = (diff <= tol);
        detail_out = ok ? "数值偏差在阈值范围内" : "数值偏差超出阈值";
        return ok;
    }

    if (op == "abs_diff_scalar_le" || (expected.is_object() && expected.contains("ref_value"))) {
        const nlohmann::json ref_v = expected.value("ref_value", nlohmann::json(0.0));
        const double tol = expected.value("tolerance", 5.0);
        double a = 0.0, b = 0.0;
        if (!tryParseNumeric(*actual_opt, a) || !tryParseNumeric(ref_v, b)) {
            detail_out = "对比目标不是数值";
            return false;
        }
        const bool ok = (std::fabs(a - b) <= tol);
        detail_out = ok ? "数值偏差在阈值范围内" : "数值偏差超出阈值";
        return ok;
    }

    const std::string actual_str = scalarJsonToStr(*actual_opt);
    const std::string expected_str = scalarJsonToStr(expected);
    double a_num = 0.0, e_num = 0.0;
    const bool both_num = tryParseNumeric(*actual_opt, a_num) && tryParseNumeric(expected, e_num);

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

    detail_out = ok
        ? ("条件满足 (" + actual_str + " " + op + " " + expected_str + ")")
        : ("条件未满足 (实测=" + actual_str + ", 期望 " + op + " " + expected_str + ")");
    return ok;
}

nlohmann::json ScheduledTaskRunner::executeLocalAssertShard(const ScheduledShard& shard) {
    const std::string mode = shard.step.value("mode", "immediate");
    const int64_t poll_ms = std::max<int64_t>(20, shard.step.value("poll_ms", int64_t{100}));
    const int64_t s0_us = nowSteadyUs();
    std::string detail;
    bool passed = false;

    auto evalOnce = [&]() -> bool {
        if (refresh_hook_) {
            try { refresh_hook_(); } catch (...) {}
        }
        tree_.refreshDynamicAttributes();
        return evaluateConditionTree(shard.step, detail);
    };

    if (mode == "within_hold") {
        const int64_t within_ms = std::max<int64_t>(0, shard.step.value("within_ms", int64_t{5000}));
        const int64_t hold_ms = std::max<int64_t>(1, shard.step.value("hold_ms", int64_t{2000}));
        const int64_t onset_deadline = nowSteadyMs() + within_ms;
        int64_t hold_start_ms = -1;
        while (running_.load(std::memory_order_acquire)) {
            const bool ok_now = evalOnce();
            const int64_t now_st = nowSteadyMs();
            if (ok_now) {
                if (hold_start_ms < 0) hold_start_ms = now_st;
                if (now_st - hold_start_ms >= hold_ms) {
                    passed = true;
                    break;
                }
            } else {
                hold_start_ms = -1;
            }
            const int64_t hard_stop =
                (hold_start_ms >= 0 && hold_start_ms <= onset_deadline) ? (hold_start_ms + hold_ms) : onset_deadline;
            if (now_st >= hard_stop) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(std::min<int64_t>(poll_ms, hard_stop - now_st)));
        }
    } else if (mode == "within") {
        const int64_t within_ms = std::max<int64_t>(0, shard.step.value("within_ms", int64_t{5000}));
        const int64_t deadline = nowSteadyMs() + within_ms;
        while (running_.load(std::memory_order_acquire)) {
            if (evalOnce()) {
                passed = true;
                break;
            }
            const int64_t now_st = nowSteadyMs();
            if (now_st >= deadline) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(std::min<int64_t>(poll_ms, deadline - now_st)));
        }
    } else if (mode == "hold") {
        const int64_t hold_ms = std::max<int64_t>(0, shard.step.value("hold_ms", int64_t{2000}));
        const int64_t deadline = nowSteadyMs() + hold_ms;
        passed = true;
        while (running_.load(std::memory_order_acquire)) {
            if (!evalOnce()) {
                passed = false;
                break;
            }
            const int64_t now_st = nowSteadyMs();
            if (now_st >= deadline) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(std::min<int64_t>(poll_ms, deadline - now_st)));
        }
    } else {
        passed = evalOnce();
    }

    return {
        {"step_id", shard.step_id},
        {"name", shard.step_name},
        {"run_id", shard.run_id},
        {"stage", shard.stage},
        {"node_name", node_name_},
        {"action", "assert"},
        {"path", shard.target_path},
        {"ok", passed},
        {"message", detail},
        {"duration_ms", static_cast<double>(nowSteadyUs() - s0_us) / 1000.0},
        {"output", {{"detail", detail}, {"passed", passed}}}
    };
}

void ScheduledTaskRunner::schedulerLoop() {
    while (running_.load(std::memory_order_acquire)) {
        bool need_attr_sync = false;
        std::deque<nlohmann::json> to_flush;
        std::vector<TriggeredWorkItem> ready_to_fire;

        {
            std::unique_lock<std::mutex> lk(mtx_);
            if (checkAndFreezeExpiredLeaseLocked()) {
                need_attr_sync = true;
            }

            if (tcp_client_.isConnected() && !pending_uplink_results_.empty()) {
                to_flush.swap(pending_uplink_results_);
            }

            const auto now_tp = std::chrono::steady_clock::now();
            const int64_t now_st_us = std::chrono::duration_cast<std::chrono::microseconds>(
                now_tp.time_since_epoch()).count();
            const int64_t now_st_ms = now_st_us / 1000;

            for (auto& [key, s] : shards_) {
                if (s.state == ShardState::ARMED || s.state == ShardState::LOCKED) {
                    if (now_tp >= s.target_local_tp) {
                        s.state = ShardState::EXECUTING;
                        ready_to_fire.push_back(TriggeredWorkItem{key, now_st_us});
                        need_attr_sync = true;
                    } else if (s.state == ShardState::ARMED &&
                               now_st_ms >= (s.target_local_steady_ms - s.guard_window_ms)) {
                        s.state = ShardState::LOCKED;
                    }
                }
            }

            if (need_attr_sync) {
                recomputePendingCountLocked();
            }
        }

        if (!ready_to_fire.empty()) {
            {
                std::lock_guard<std::mutex> elk(exec_mtx_);
                for (auto& item : ready_to_fire) {
                    exec_queue_.push_back(std::move(item));
                }
            }
            if (ready_to_fire.size() == 1) {
                exec_cv_.notify_one();
            } else {
                exec_cv_.notify_all();
            }
        }

        if (need_attr_sync) {
            syncMonitorAttributes();
        }

        while (!to_flush.empty()) {
            if (!tcp_client_.isConnected() ||
                !tcp_client_.sendUplink(proto::MSG_STEP_RESULT, to_flush.front())) {
                std::lock_guard<std::mutex> lk(mtx_);
                while (!to_flush.empty()) {
                    pending_uplink_results_.push_front(std::move(to_flush.back()));
                    to_flush.pop_back();
                }
                break;
            }
            to_flush.pop_front();
        }

        {
            std::unique_lock<std::mutex> lk(mtx_);
            if (!running_.load(std::memory_order_acquire)) break;

            const auto now_tp = std::chrono::steady_clock::now();
            auto next_wake_tp = now_tp + std::chrono::milliseconds(100);
            bool any_immediate = false;

            for (const auto& [_, s] : shards_) {
                if (s.state == ShardState::ARMED || s.state == ShardState::LOCKED) {
                    if (s.target_local_tp <= now_tp) {
                        any_immediate = true;
                        break;
                    }
                    if (s.target_local_tp < next_wake_tp) {
                        next_wake_tp = s.target_local_tp;
                    }
                }
            }

            if (!any_immediate) {
                cv_.wait_until(lk, next_wake_tp);
            }
        }
    }
}

void ScheduledTaskRunner::execWorkerLoop() {
    while (true) {
        TriggeredWorkItem item;
        {
            std::unique_lock<std::mutex> lk(exec_mtx_);
            exec_cv_.wait(lk, [this]() {
                return !running_.load(std::memory_order_acquire) || !exec_queue_.empty();
            });
            if (!running_.load(std::memory_order_acquire) && exec_queue_.empty()) {
                break;
            }
            if (exec_queue_.empty()) continue;
            item = std::move(exec_queue_.front());
            exec_queue_.pop_front();
        }
        try {
            executeTriggeredShard(item);
        } catch (const std::exception& ex) {
            LOG_ERROR("ScheduledTaskRunner:" + node_name_,
                      std::string("预分发分片执行异常: ") + ex.what());
        } catch (...) {
            LOG_ERROR("ScheduledTaskRunner:" + node_name_, "预分发分片执行发生未知异常");
        }
    }
}

void ScheduledTaskRunner::executeTriggeredShard(const TriggeredWorkItem& item) {
    ScheduledShard shard;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = shards_.find(item.internal_key);
        if (it == shards_.end()) return;
        if (it->second.state == ShardState::CANCELLED ||
            it->second.state == ShardState::FROZEN_LEASE_EXPIRED) {
            return;
        }
        if (!item.internal_key.empty() && !it->second.wait_deps.empty()) {
            it->second.state = ShardState::WAITING_DEPS;
            recomputePendingCountLocked();
        }
        shard = it->second;
    }

    const double wakeup_error_ms =
        std::round(static_cast<double>(item.actual_wakeup_steady_us - shard.target_local_steady_us) / 10.0) / 100.0;

    auto finalizeShardState = [&](ShardState final_state) {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            auto it = shards_.find(item.internal_key);
            if (it != shards_.end()) {
                it->second.state = final_state;
            }
            recomputePendingCountLocked();
        }
        syncMonitorAttributes();
    };

    auto attachPredispatchMeta = [&](nlohmann::json& res,
                                     int64_t src_start_ms,
                                     int64_t src_end_ms,
                                     double dur_ms,
                                     bool include_subtree) {
        res["from_predispatch"] = true;
        res["shard_id"] = shard.shard_id;
        res["step_id"] = shard.step_id;
        res["name"] = shard.step_name;
        res["run_id"] = shard.run_id;
        res["stage"] = shard.stage;
        res["node_name"] = node_name_;
        res["action"] = shard.effective_action;
        res["category"] = shard.category;
        if (!res.contains("path") ||
            (res["path"].is_string() && res["path"].get<std::string>().empty())) {
            res["path"] = shard.target_path;
        }
        if (!shard.test_item.empty()) {
            res["test_item"] = shard.test_item;
        }
        res["plan_revision"] = shard.plan_revision;
        res["source_start_epoch_ms"] = src_start_ms;
        res["source_end_epoch_ms"] = src_end_ms;
        res["start_epoch_ms"] = src_start_ms;
        res["end_epoch_ms"] = src_end_ms;
        res["target_epoch_ms"] = shard.target_epoch_ms;
        res["wakeup_error_ms"] = wakeup_error_ms;
        res["duration_ms"] = dur_ms;

        if (!res.contains("output") || !res["output"].is_object()) {
            res["output"] = nlohmann::json::object();
        }
        res["output"]["from_predispatch"] = true;
        res["output"]["shard_id"] = shard.shard_id;
        res["output"]["source_start_epoch_ms"] = src_start_ms;
        res["output"]["source_end_epoch_ms"] = src_end_ms;
        res["output"]["target_epoch_ms"] = shard.target_epoch_ms;
        res["output"]["wakeup_error_ms"] = wakeup_error_ms;
        if (res["output"].value("lock_conflict", false)) {
            res["lock_conflict"] = true;
        }

        if (include_subtree && !res.value("expired", false)) {
            if (refresh_hook_) {
                try { refresh_hook_(); } catch (...) {}
            }
            tree_.refreshDynamicAttributes();
            res["updated_subtree"] =
                tree_.toFrontendJson("/root", tcp_client_.heartbeatTreeMode() == "full");
        }
    };

    // ---- Gate 1: Cross-node / local wait_deps ----
    if (!shard.wait_deps.empty()) {
        const auto dep_deadline_tp =
            std::chrono::steady_clock::now() + std::chrono::milliseconds(shard.dep_wait_timeout_ms);
        std::string failed_dep;
        std::string failed_detail;
        bool dep_failed = false;
        bool companion_gate_skipped = false;
        bool cancelled_while_waiting = false;
        bool frozen_while_waiting = false;

        {
            std::unique_lock<std::mutex> lk(mtx_);
            while (running_.load(std::memory_order_acquire)) {
                auto sit = shards_.find(item.internal_key);
                if (sit == shards_.end() || sit->second.state == ShardState::CANCELLED) {
                    cancelled_while_waiting = true;
                    break;
                }
                if (sit->second.state == ShardState::FROZEN_LEASE_EXPIRED) {
                    frozen_while_waiting = true;
                    break;
                }
                if (isWriteShard(sit->second) && isLeaseExpired(sit->second.lease_freeze_ms)) {
                    sit->second.state = ShardState::FROZEN_LEASE_EXPIRED;
                    frozen_shard_count_.fetch_add(1, std::memory_order_acq_rel);
                    pending_uplink_results_.push_back(buildFrozenStepResult(sit->second));
                    recomputePendingCountLocked();
                    frozen_while_waiting = true;
                    LOG_WARN("ScheduledTaskRunner:" + node_name_,
                             "等待前置依赖期间管理会话租约超时，自动冻结写入分片: shard=" + shard.shard_id);
                    break;
                }

                bool all_ready = true;
                std::string first_missing;
                for (const auto& dep_id : shard.wait_deps) {
                    ReadyEventInfo rinfo;
                    if (!lookupReadyEventLocked(shard.run_id, dep_id, rinfo)) {
                        all_ready = false;
                        if (first_missing.empty()) first_missing = dep_id;
                    } else if (!rinfo.ok) {
                        dep_failed = true;
                        failed_dep = dep_id;
                        failed_detail = rinfo.detail;
                        break;
                    } else if (rinfo.gate_blocked && shard.optional_flag && !shard.test_item.empty()) {
                        companion_gate_skipped = true;
                    }
                }

                if (dep_failed) break;
                if (all_ready) {
                    sit->second.state = ShardState::EXECUTING;
                    shard.plan_revision = sit->second.plan_revision;
                    recomputePendingCountLocked();
                    break;
                }

                const auto now_tp = std::chrono::steady_clock::now();
                if (now_tp >= dep_deadline_tp) {
                    dep_failed = true;
                    failed_dep = first_missing;
                    failed_detail = "等待超时 (" + std::to_string(shard.dep_wait_timeout_ms) + "ms)";
                    break;
                }
                cv_.wait_until(lk, std::min(dep_deadline_tp, now_tp + std::chrono::milliseconds(100)));
            }
        }

        if (!running_.load(std::memory_order_acquire) || cancelled_while_waiting || frozen_while_waiting) {
            syncMonitorAttributes();
            return;
        }
        if (dep_failed) {
            const int64_t now_cal = tcp_client_.calibratedReferenceEpochMs();
            std::string msg = "前置就绪依赖未满足: " + failed_dep;
            if (!failed_detail.empty()) msg += " (" + failed_detail + ")";
            nlohmann::json res = {
                {"ok", false},
                {"dep_failed", true},
                {"message", msg},
                {"output", {{"dep_failed", true}, {"failed_dep", failed_dep}}}
            };
            attachPredispatchMeta(res, now_cal, now_cal, 0.0, false);
            finalizeShardState(ShardState::COMPLETED);
            sendOrQueueStepResult(std::move(res));
            recordLocalReadyAndNotify(shard.run_id, shard.shard_id, shard.step_id, false, now_cal, msg);
            return;
        }
        if (companion_gate_skipped) {
            const int64_t now_cal = tcp_client_.calibratedReferenceEpochMs();
            const std::string msg = "同可选测试项前置操作因本地 guard 未满足跳过，成对恢复分片同步跳过";
            nlohmann::json res = {
                {"ok", true},
                {"skipped", true},
                {"gate_blocked", true},
                {"exec_status", "CANCELLED_PRECOND_UNMET"},
                {"message", msg},
                {"output", {
                    {"skipped", true},
                    {"gate_blocked", true},
                    {"exec_status", "CANCELLED_PRECOND_UNMET"}
                }}
            };
            attachPredispatchMeta(res, now_cal, now_cal, 0.0, false);
            finalizeShardState(ShardState::COMPLETED);
            sendOrQueueStepResult(std::move(res));
            recordLocalReadyAndNotify(shard.run_id, shard.shard_id, shard.step_id, true, now_cal, msg, true);
            return;
        }
    }

    // ---- Gate 2: Session Lease & Plan Revision ----
    {
        bool was_cancelled = false;
        bool newly_frozen = false;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            auto sit = shards_.find(item.internal_key);
            if (sit == shards_.end() ||
                sit->second.state == ShardState::CANCELLED ||
                sit->second.state == ShardState::FROZEN_LEASE_EXPIRED) {
                was_cancelled = true;
            } else {
                shard.plan_revision = sit->second.plan_revision;
                if (isWriteShard(shard) && isLeaseExpired(shard.lease_freeze_ms)) {
                    sit->second.state = ShardState::FROZEN_LEASE_EXPIRED;
                    frozen_shard_count_.fetch_add(1, std::memory_order_acq_rel);
                    pending_uplink_results_.push_back(buildFrozenStepResult(sit->second));
                    recomputePendingCountLocked();
                    newly_frozen = true;
                    LOG_WARN("ScheduledTaskRunner:" + node_name_,
                             "触发时刻检测到管理会话租约超时，自动冻结写入分片: shard=" + shard.shard_id);
                }
            }
        }
        if (newly_frozen) {
            syncMonitorAttributes();
            return;
        }
        if (was_cancelled) {
            return;
        }
    }

    const uint64_t min_rev = executor_.minAcceptedRevision();
    if (shard.plan_revision > 0 && shard.plan_revision < min_rev) {
        const int64_t now_cal = tcp_client_.calibratedReferenceEpochMs();
        nlohmann::json res = {
            {"ok", false},
            {"expired", true},
            {"min_accepted_revision", min_rev},
            {"message", "过期任务指令已被节点修订序号拦截"},
            {"output", {{"expired", true}, {"min_accepted_revision", min_rev}}}
        };
        attachPredispatchMeta(res, now_cal, now_cal, 0.0, false);
        finalizeShardState(ShardState::COMPLETED);
        sendOrQueueStepResult(std::move(res));
        return;
    }

    // ---- Gate 3: PathLockManager Controlled Read Lock (for readonly / assert shards) ----
    PathLockManager::ControlledReadLockGuard controlled_read_guard;
    if (shard.side_effect == "readonly" || shard.action == "assert") {
        const auto prefixes = resolveControlledReadPrefixes(shard);
        auto attempt = tree_.lockManager().tryAcquireControlledRead(prefixes, shard.shard_id);
        if (!attempt.acquired) {
            const int64_t now_cal = tcp_client_.calibratedReferenceEpochMs();
            const std::string msg = "路径受控读锁被并发写锁阻断: " + attempt.conflict_path;
            nlohmann::json res = {
                {"ok", false},
                {"lock_conflict", true},
                {"message", msg},
                {"output", {
                    {"lock_conflict", true},
                    {"conflict_path", attempt.conflict_path},
                    {"active_holder", attempt.active_holder}
                }}
            };
            attachPredispatchMeta(res, now_cal, now_cal, 0.0, false);
            finalizeShardState(ShardState::COMPLETED);
            sendOrQueueStepResult(std::move(res));
            recordLocalReadyAndNotify(shard.run_id, shard.shard_id, shard.step_id, false, now_cal, msg);
            return;
        }
        controlled_read_guard = std::move(attempt.guard);
    }

    // ---- Gate 4: Local Pre-Trigger Gate Condition Tree ----
    if (shard.gate_condition_tree.is_object() && !shard.gate_condition_tree.empty()) {
        if (refresh_hook_) {
            try { refresh_hook_(); } catch (...) {}
        }
        tree_.refreshDynamicAttributes();
        std::string gate_detail;
        if (!evaluateConditionTree(shard.gate_condition_tree, gate_detail)) {
            controlled_read_guard.release();
            const int64_t now_cal = tcp_client_.calibratedReferenceEpochMs();
            const std::string msg = "节点本地触发前实时门控拦截: 条件未满足";
            nlohmann::json res = {
                {"ok", true},
                {"skipped", true},
                {"gate_blocked", true},
                {"exec_status", "CANCELLED_PRECOND_UNMET"},
                {"message", msg},
                {"output", {
                    {"skipped", true},
                    {"gate_blocked", true},
                    {"exec_status", "CANCELLED_PRECOND_UNMET"},
                    {"gate_detail", gate_detail}
                }}
            };
            attachPredispatchMeta(res, now_cal, now_cal, 0.0, true);
            finalizeShardState(ShardState::COMPLETED);
            sendOrQueueStepResult(std::move(res));
            recordLocalReadyAndNotify(shard.run_id, shard.shard_id, shard.step_id, true, now_cal, msg, true);
            return;
        }
    }

    // ---- Execute Step ----
    const int64_t source_start_epoch_ms = tcp_client_.calibratedReferenceEpochMs();
    const int64_t exec_s0_us = nowSteadyUs();
    nlohmann::json res;
    if (shard.action == "assert") {
        res = executeLocalAssertShard(shard);
    } else {
        nlohmann::json step_payload = shard.step;
        if (step_payload.is_object()) {
            step_payload["_from_predispatch"] = true;
            if (controlled_read_guard.ownsLock()) {
                step_payload["_controlled_read_locked"] = true;
            }
        }
        res = executor_.executeStepsPayload({
            {"run_id", shard.run_id},
            {"stage", shard.stage},
            {"plan_revision", shard.plan_revision},
            {"step", std::move(step_payload)}
        });
    }
    const int64_t exec_s1_us = nowSteadyUs();
    const int64_t source_end_epoch_ms = tcp_client_.calibratedReferenceEpochMs();
    const double dur_ms = res.value(
        "duration_ms", static_cast<double>(exec_s1_us - exec_s0_us) / 1000.0);

    controlled_read_guard.release();

    const bool exec_ok = res.value("ok", false);
    const bool exec_gate_blocked = res.value("gate_blocked", false) ||
                                   (res.contains("output") && res["output"].is_object() &&
                                    res["output"].value("gate_blocked", false));
    const std::string exec_msg = res.value("message", exec_ok ? "预分发分片执行完成" : "预分发分片执行失败");

    recordLocalReadyAndNotify(
        shard.run_id, shard.shard_id, shard.step_id, exec_ok, source_end_epoch_ms, exec_msg, exec_gate_blocked);
    attachPredispatchMeta(res, source_start_epoch_ms, source_end_epoch_ms, dur_ms, true);
    finalizeShardState(ShardState::COMPLETED);
    sendOrQueueStepResult(std::move(res));
}

}  // namespace thesis
