#include "center/event_watcher.hpp"
#include <algorithm>
#include <chrono>
#include <future>
#include <set>
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace thesis {

EventWatcher::EventWatcher(TaskDispatcher& dispatcher,
                           AssertionEvaluator& assertion_eval,
                           SqliteStore& store,
                           WsPushServer& ws_server,
                           int64_t poll_interval_ms)
    : dispatcher_(dispatcher),
      assertion_eval_(assertion_eval),
      store_(store),
      ws_server_(ws_server),
      poll_interval_ms_(std::clamp<int64_t>(poll_interval_ms, 100, 2000)) {}

EventWatcher::~EventWatcher() {
    stopStageWatchers();
}

void EventWatcher::startStageWatchers(const std::string& run_id,
                                      const std::string& stage_name,
                                      const nlohmann::json& all_watchers,
                                      const std::atomic<bool>& cancel_flag) {
    stopStageWatchers();
    if (!all_watchers.is_array() || all_watchers.empty()) return;

    std::vector<std::shared_ptr<WatcherEntry>> stage_list;
    int auto_idx = 1;
    for (const auto& ew : all_watchers) {
        if (!ew.is_object()) continue;
        if (ew.value("stage", "测试执行") != stage_name) continue;

        auto entry = std::make_shared<WatcherEntry>();
        entry->watcher_id = ew.value("watcher_id", "WATCH_" + std::to_string(auto_idx++));
        entry->stage = stage_name;
        entry->primary_path = ew.value("path", "");
        entry->condition_text = ew.value("condition_text", "");
        if (entry->condition_text.empty() && !entry->primary_path.empty()) {
            entry->condition_text = entry->primary_path + " " + ew.value("op", "==") + " " +
                                    (ew.contains("expected") ? ew["expected"].dump() : "true");
        }
        entry->owner_node = AssertionEvaluator::extractOwnerNodeFromPath(entry->primary_path);
        if (entry->owner_node.empty()) {
            std::set<std::string> refs;
            AssertionEvaluator::collectReferencedNodes(ew, refs);
            if (!refs.empty()) entry->owner_node = *refs.begin();
        }
        entry->delay_ms = std::max<int64_t>(0, ew.value("delay_ms", int64_t{0}));
        entry->max_triggers = std::max(1, ew.value("max_triggers", 1));
        entry->spec = ew;
        entry->actions = ew.value("actions", nlohmann::json::array());
        stage_list.push_back(std::move(entry));
    }

    if (stage_list.empty()) return;

    {
        std::lock_guard<std::mutex> lk(mtx_);
        watchers_ = std::move(stage_list);
        polling_active_.store(true);
    }

    LOG_INFO("EventWatcher",
             "已在阶段 [" + stage_name + "] 注册 " + std::to_string(watchers_.size()) +
             " 个后台事件触发器 (run=" + run_id + ")");
    poll_thread_ = std::thread(&EventWatcher::pollLoop, this, run_id, stage_name, &cancel_flag);
}

void EventWatcher::stopStageWatchers() {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        polling_active_.store(false);
    }
    cv_.notify_all();

    if (poll_thread_.joinable()) {
        poll_thread_.join();
    }

    std::vector<std::thread> to_join;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        to_join = std::move(action_threads_);
        action_threads_.clear();
        watchers_.clear();
    }
    for (auto& t : to_join) {
        if (t.joinable()) t.join();
    }
}

void EventWatcher::pollLoop(std::string run_id,
                            std::string stage_name,
                            const std::atomic<bool>* cancel_flag) {
    while (polling_active_.load() && (!cancel_flag || !cancel_flag->load())) {
        std::vector<std::shared_ptr<WatcherEntry>> active_candidates;
        bool any_remaining = false;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            for (const auto& w : watchers_) {
                if (w->trigger_count < w->max_triggers) {
                    any_remaining = true;
                    if (!w->in_flight.load()) {
                        active_candidates.push_back(w);
                    }
                }
            }
        }

        if (!any_remaining) {
            break;
        }

        if (!active_candidates.empty()) {
            std::set<std::string> nodes_to_refresh;
            for (const auto& w : active_candidates) {
                AssertionEvaluator::collectReferencedNodes(w->spec, nodes_to_refresh);
            }
            for (const auto& nn : nodes_to_refresh) {
                if (!polling_active_.load() || (cancel_flag && cancel_flag->load())) break;
                dispatcher_.refreshNodeSnapshot(nn);
            }

            for (const auto& w : active_candidates) {
                if (!polling_active_.load() || (cancel_flag && cancel_flag->load())) break;
                std::string cond_detail;
                bool cond_met = assertion_eval_.evaluateConditionNow(w->spec, cond_detail, false);
                if (cond_met) {
                    if (w->armed && w->trigger_count < w->max_triggers && !w->in_flight.exchange(true)) {
                        w->armed = false;
                        int trig_idx = ++w->trigger_count;
                        const int64_t detect_epoch = nowEpochMs();
                        const int64_t detect_steady_us = nowSteadyUs();

                        std::lock_guard<std::mutex> lk(mtx_);
                        action_threads_.emplace_back(
                            &EventWatcher::executeTriggeredWatcher,
                            this,
                            w,
                            run_id,
                            stage_name,
                            cond_detail,
                            trig_idx,
                            detect_epoch,
                            detect_steady_us,
                            cancel_flag);
                    }
                } else {
                    if (!w->in_flight.load() && w->trigger_count < w->max_triggers) {
                        w->armed = true;
                    }
                }
            }
        }

        std::unique_lock<std::mutex> lk(mtx_);
        cv_.wait_for(lk, std::chrono::milliseconds(poll_interval_ms_), [this, cancel_flag]() {
            return !polling_active_.load() || (cancel_flag && cancel_flag->load());
        });
    }
}

void EventWatcher::executeTriggeredWatcher(std::shared_ptr<WatcherEntry> entry,
                                           std::string run_id,
                                           std::string stage_name,
                                           std::string cond_detail,
                                           int trigger_index,
                                           int64_t detect_epoch_ms,
                                           int64_t detect_steady_us,
                                           const std::atomic<bool>* cancel_flag) {
    struct InFlightGuard {
        std::atomic<bool>& flag;
        ~InFlightGuard() { flag.store(false); }
    } guard{entry->in_flight};

    if (entry->delay_ms > 0) {
        const int64_t target_steady = nowSteadyMs() + entry->delay_ms;
        while (!cancel_flag || !cancel_flag->load()) {
            const int64_t cur = nowSteadyMs();
            if (cur >= target_steady) break;
            const int64_t rem = target_steady - cur;
            std::this_thread::sleep_for(std::chrono::milliseconds(std::min<int64_t>(15, std::max<int64_t>(1, rem))));
        }
    }

    if (cancel_flag && cancel_flag->load()) {
        return;
    }

    const int64_t fire_epoch_ms = nowEpochMs();
    const int64_t fire_steady_ms = nowSteadyMs();
    const double trigger_dur_ms = static_cast<double>(nowSteadyUs() - detect_steady_us) / 1000.0;
    const std::string msg = "事件触发: " + entry->condition_text;

    store_.insertStepLog({
        {"run_id", run_id},
        {"stage", stage_name},
        {"step_id", entry->watcher_id},
        {"name", "事件触发器 " + entry->watcher_id},
        {"node_name", entry->owner_node.empty() ? "中心控制端" : entry->owner_node},
        {"action", "event_trigger"},
        {"path", entry->primary_path},
        {"ok", true},
        {"message", msg},
        {"start_epoch_ms", detect_epoch_ms},
        {"end_epoch_ms", fire_epoch_ms},
        {"duration_ms", trigger_dur_ms},
        {"output", {
            {"watcher_id", entry->watcher_id},
            {"condition_text", entry->condition_text},
            {"detail", cond_detail},
            {"delay_ms", entry->delay_ms},
            {"trigger_index", trigger_index}
        }}
    });

    if (on_trigger_recorded_) {
        on_trigger_recorded_(entry->watcher_id, fire_steady_ms);
    }
    if (on_step_state_) {
        on_step_state_(entry->watcher_id, "passed", msg);
    }

    ws_server_.broadcastEvent("event_triggered", {
        {"run_id", run_id},
        {"stage", stage_name},
        {"watcher_id", entry->watcher_id},
        {"step_id", entry->watcher_id},
        {"node_name", entry->owner_node.empty() ? "中心控制端" : entry->owner_node},
        {"condition_text", entry->condition_text},
        {"detail", cond_detail},
        {"delay_ms", entry->delay_ms},
        {"trigger_index", trigger_index},
        {"timestamp_ms", fire_epoch_ms}
    });

    LOG_INFO("EventWatcher",
             "触发器 [" + entry->watcher_id + "] 已命中 (" + entry->condition_text +
             "), 异步派发 " + std::to_string(entry->actions.size()) + " 个动作");

    static const std::atomic<bool> kNeverCancel{false};
    const std::atomic<bool>& cflag = cancel_flag ? *cancel_flag : kNeverCancel;
    executeActionItems(run_id, stage_name, entry->actions, cflag);
}

void EventWatcher::executeActionItems(const std::string& run_id,
                                      const std::string& stage_name,
                                      const nlohmann::json& actions,
                                      const std::atomic<bool>& cancel_flag) {
    if (!actions.is_array()) return;

    for (const auto& act : actions) {
        if (cancel_flag.load()) break;
        if (!act.is_object()) continue;

        const std::string sid = act.value("step_id", generateUniqueId("wact"));
        const std::string itype = act.value("type", "step");

        if (itype == "if_branch") {
            std::string cond_detail;
            bool cond_met = assertion_eval_.evaluateConditionNow(act, cond_detail, true);
            const auto& chosen = cond_met
                ? act.value("then_items", nlohmann::json::array())
                : act.value("else_items", nlohmann::json::array());
            executeActionItems(run_id, stage_name, chosen, cancel_flag);
            continue;
        }

        if (itype == "parallel" && act.contains("branches") && act["branches"].is_array()) {
            std::vector<std::future<void>> workers;
            for (const auto& br : act["branches"]) {
                workers.push_back(std::async(std::launch::async, [&, br]() {
                    executeActionItems(run_id, stage_name, nlohmann::json::array({br}), cancel_flag);
                }));
            }
            for (auto& f : workers) f.get();
            continue;
        }

        if (itype == "retrieve_assign") {
            if (on_custom_item_) {
                (void)on_custom_item_(run_id, stage_name, act);
            }
            continue;
        }

        if (itype == "wait" || (act.value("node_name", "").empty() &&
            (act.value("action", "") == "wait" || act.value("action", "") == "wait_until"))) {
            const int64_t wt0 = nowEpochMs();
            const int64_t ws0 = nowSteadyUs();
            bool wok = true;
            std::string wmsg;
            if (act.value("action", "wait") == "wait_until") {
                if (on_step_state_) on_step_state_(sid, "running", "事件触发条件等待中");
                const int64_t tmo = std::max<int64_t>(100, act.value("timeout_ms", int64_t{10000}));
                const int64_t dl = nowSteadyMs() + tmo;
                wok = false;
                while (nowSteadyMs() <= dl && !cancel_flag.load()) {
                    if (assertion_eval_.evaluateConditionNow(act, wmsg, true)) {
                        wok = true;
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                if (!wok) wmsg = "事件触发条件等待超时: " + wmsg;
            } else {
                const int64_t dur = std::max<int64_t>(0, act.value("duration_ms", int64_t{0}));
                if (on_step_state_) on_step_state_(sid, "running", "事件触发固定等待中");
                int64_t waited = 0;
                while (waited < dur && !cancel_flag.load()) {
                    const int64_t sl = std::min<int64_t>(25, dur - waited);
                    std::this_thread::sleep_for(std::chrono::milliseconds(sl));
                    waited += sl;
                }
                wok = !cancel_flag.load();
                wmsg = wok ? ("等待完成 (" + std::to_string(dur) + "ms)") : "等待被取消";
            }
            nlohmann::json wres = {
                {"run_id", run_id},
                {"stage", stage_name},
                {"step_id", sid},
                {"name", act.value("name", sid)},
                {"node_name", "中心控制端"},
                {"action", act.value("action", "wait")},
                {"path", act.value("path", "")},
                {"ok", wok},
                {"message", wmsg},
                {"start_epoch_ms", wt0},
                {"end_epoch_ms", nowEpochMs()},
                {"duration_ms", static_cast<double>(nowSteadyUs() - ws0) / 1000.0}
            };
            store_.insertStepLog(wres);
            if (on_step_state_) on_step_state_(sid, wok ? "passed" : "failed", wmsg);
            if (on_step_result_) on_step_result_(act, wres);
            continue;
        }

        if (itype == "assertion") {
            if (on_step_state_) on_step_state_(sid, "running", "事件触发断言检查中");
            auto ares = assertion_eval_.evaluate(run_id, stage_name, act, cancel_flag);
            store_.insertAssertionResult(ares);
            ws_server_.broadcastEvent("assertion_result", ares);
            bool ok = ares.value("passed", false);
            if (on_step_state_) on_step_state_(sid, ok ? "passed" : "failed", ares.value("detail", ""));
            if (on_assertion_result_) on_assertion_result_(act, ares);
            continue;
        }

        if (on_step_state_) on_step_state_(sid, "running", "事件触发动作执行中");
        auto sres = dispatcher_.dispatchNodeStep(run_id, stage_name, act.value("node_name", ""), act);
        store_.insertStepLog(sres);
        bool ok = sres.value("ok", false);
        if (on_step_state_) on_step_state_(sid, ok ? "passed" : "failed", sres.value("message", ""));
        if (on_step_result_) on_step_result_(act, sres);
    }
}

}  // namespace thesis
