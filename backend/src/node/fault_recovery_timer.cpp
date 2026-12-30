#include "node/fault_recovery_timer.hpp"
#include <algorithm>
#include <chrono>
#include <unordered_set>
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {
constexpr int64_t MIN_FAULT_DURATION_MS = 500;
constexpr int64_t MAX_FAULT_DURATION_MS = 300000;  // Hard 5-minute safety ceiling
constexpr int64_t RETRY_BACKOFF_MS = 500;

struct PendingRecoveryItem {
    std::string fault_id;
    std::string description;
    FaultCleanupFn cleanup_fn;
};

bool executeCleanupSafe(const FaultCleanupFn& fn, std::string& err_out) {
    if (!fn) return true;
    try {
        const bool ok = fn(&err_out);
        if (!ok && err_out.empty()) {
            err_out = "恢复回调返回失败";
        }
        return ok;
    } catch (const std::exception& ex) {
        err_out = ex.what();
        return false;
    } catch (...) {
        err_out = "未知异常";
        return false;
    }
}
}  // namespace

FaultRecoveryTimer::FaultRecoveryTimer() = default;

FaultRecoveryTimer::~FaultRecoveryTimer() {
    stop();
}

void FaultRecoveryTimer::start() {
    if (running_.exchange(true)) return;
    worker_ = std::thread(&FaultRecoveryTimer::timerLoop, this);
}

void FaultRecoveryTimer::stop() {
    const bool was_running = running_.exchange(false);
    if (was_running) {
        cv_.notify_all();
        if (worker_.joinable()) worker_.join();
    }
    recoverAllActiveFaults("定时恢复器停止");
}

void FaultRecoveryTimer::setStateChangeCallback(std::function<void()> cb) {
    std::lock_guard<std::mutex> lk(mtx_);
    state_change_cb_ = std::move(cb);
}

void FaultRecoveryTimer::notifyStateChanged() const {
    std::function<void()> cb;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        cb = state_change_cb_;
    }
    if (cb) {
        cb();
    }
}

std::string FaultRecoveryTimer::registerFault(const std::string& fault_type,
                                              const std::string& description,
                                              int64_t duration_ms,
                                              FaultCleanupFn cleanup_fn) {
    int64_t clamped_ms = std::clamp(duration_ms, MIN_FAULT_DURATION_MS, MAX_FAULT_DURATION_MS);
    ActiveFaultEntry entry;
    entry.fault_id = generateUniqueId("fault");
    entry.fault_type = fault_type;
    entry.description = description;
    entry.created_epoch_ms = nowEpochMs();
    entry.duration_ms = clamped_ms;
    entry.deadline_steady_ms = nowSteadyMs() + clamped_ms;
    entry.cleanup_fn = std::move(cleanup_fn);

    std::string id = entry.fault_id;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        active_[id] = std::move(entry);
    }
    cv_.notify_all();
    LOG_INFO("FaultRecoveryTimer",
             "已注册故障定时恢复 [" + id + "] " + description +
             ", 超时自动恢复: " + std::to_string(clamped_ms) + " ms");
    notifyStateChanged();
    return id;
}

std::string FaultRecoveryTimer::registerFault(const std::string& fault_type,
                                              const std::string& description,
                                              int64_t duration_ms,
                                              std::function<void()> cleanup_fn) {
    return registerFault(
        fault_type,
        description,
        duration_ms,
        [fn = std::move(cleanup_fn)](std::string*) -> bool {
            if (fn) fn();
            return true;
        });
}

bool FaultRecoveryTimer::recoverFaultNow(const std::string& fault_id, std::string* err_out) {
    FaultCleanupFn fn;
    std::string desc;
    {
        std::unique_lock<std::mutex> lk(mtx_);
        if (active_.find(fault_id) == active_.end()) return false;
        cv_.wait(lk, [&]() {
            auto it = active_.find(fault_id);
            return it == active_.end() || !it->second.recovering;
        });
        auto it = active_.find(fault_id);
        if (it == active_.end()) {
            return true;
        }
        it->second.recovering = true;
        fn = it->second.cleanup_fn;
        desc = it->second.description;
    }

    std::string err;
    const bool ok = executeCleanupSafe(fn, err);
    {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = active_.find(fault_id);
        if (it != active_.end()) {
            if (ok) {
                active_.erase(it);
                LOG_INFO("FaultRecoveryTimer", "已执行故障恢复 [" + fault_id + "]: " + desc);
            } else {
                it->second.recovering = false;
                it->second.last_error = err;
                it->second.next_retry_steady_ms = nowSteadyMs() + RETRY_BACKOFF_MS;
                if (err_out) *err_out = err;
                LOG_ERROR("FaultRecoveryTimer",
                          "故障恢复失败，保留激活状态 [" + fault_id + "] (" + desc + "): " + err);
            }
        }
        cv_.notify_all();
    }
    notifyStateChanged();
    return ok;
}

std::size_t FaultRecoveryTimer::recoverFaultsByType(const std::string& fault_type,
                                                    const std::string& reason,
                                                    bool* all_ok_out,
                                                    std::string* err_out) {
    std::unordered_set<std::string> initial_ids;
    std::vector<PendingRecoveryItem> to_clean;
    std::size_t recovered_count = 0;
    {
        std::unique_lock<std::mutex> lk(mtx_);
        for (const auto& [id, e] : active_) {
            if (e.fault_type == fault_type) {
                initial_ids.insert(id);
            }
        }
        if (initial_ids.empty()) {
            if (all_ok_out) *all_ok_out = true;
            return 0;
        }
        cv_.wait(lk, [&]() {
            for (const auto& [_, e] : active_) {
                if (e.fault_type == fault_type && e.recovering) return false;
            }
            return true;
        });
        for (const auto& id : initial_ids) {
            if (active_.find(id) == active_.end()) {
                ++recovered_count;
            }
        }
        for (auto& [_, e] : active_) {
            if (e.fault_type == fault_type) {
                e.recovering = true;
                to_clean.push_back({e.fault_id, e.description, e.cleanup_fn});
            }
        }
    }

    bool all_ok = true;
    std::string first_err;
    for (auto& item : to_clean) {
        std::string err;
        const bool ok = executeCleanupSafe(item.cleanup_fn, err);
        {
            std::lock_guard<std::mutex> lk(mtx_);
            auto it = active_.find(item.fault_id);
            if (ok) {
                if (it != active_.end()) {
                    active_.erase(it);
                }
                ++recovered_count;
                LOG_INFO("FaultRecoveryTimer",
                         "已主动恢复指定类型故障 [" + item.fault_id + "] (" + reason + "): " + item.description);
            } else {
                all_ok = false;
                if (first_err.empty()) first_err = err;
                if (it != active_.end()) {
                    it->second.recovering = false;
                    it->second.last_error = err;
                    it->second.next_retry_steady_ms = nowSteadyMs() + RETRY_BACKOFF_MS;
                }
                LOG_ERROR("FaultRecoveryTimer",
                          "主动恢复指定类型故障失败 [" + item.fault_id + "] (" + reason + "): " + err);
            }
            cv_.notify_all();
        }
        notifyStateChanged();
    }

    if (all_ok_out) *all_ok_out = all_ok;
    if (!all_ok && err_out) *err_out = first_err;
    return recovered_count;
}

std::size_t FaultRecoveryTimer::recoverAllActiveFaults(const std::string& reason,
                                                       bool* all_ok_out,
                                                       std::string* err_out) {
    std::unordered_set<std::string> initial_ids;
    std::vector<PendingRecoveryItem> to_clean;
    std::size_t recovered_count = 0;
    {
        std::unique_lock<std::mutex> lk(mtx_);
        for (const auto& [id, _] : active_) {
            initial_ids.insert(id);
        }
        if (initial_ids.empty()) {
            if (all_ok_out) *all_ok_out = true;
            return 0;
        }
        cv_.wait(lk, [&]() {
            for (const auto& [_, e] : active_) {
                if (e.recovering) return false;
            }
            return true;
        });
        for (const auto& id : initial_ids) {
            if (active_.find(id) == active_.end()) {
                ++recovered_count;
            }
        }
        for (auto& [_, e] : active_) {
            e.recovering = true;
            to_clean.push_back({e.fault_id, e.description, e.cleanup_fn});
        }
    }

    bool all_ok = true;
    std::string first_err;
    for (auto& item : to_clean) {
        std::string err;
        const bool ok = executeCleanupSafe(item.cleanup_fn, err);
        {
            std::lock_guard<std::mutex> lk(mtx_);
            auto it = active_.find(item.fault_id);
            if (ok) {
                if (it != active_.end()) {
                    active_.erase(it);
                }
                ++recovered_count;
                LOG_INFO("FaultRecoveryTimer",
                         "已自动清除故障 [" + item.fault_id + "] (" + reason + "): " + item.description);
            } else {
                all_ok = false;
                if (first_err.empty()) first_err = err;
                if (it != active_.end()) {
                    it->second.recovering = false;
                    it->second.last_error = err;
                    it->second.next_retry_steady_ms = nowSteadyMs() + RETRY_BACKOFF_MS;
                }
                LOG_ERROR("FaultRecoveryTimer",
                          "自动清除故障失败 [" + item.fault_id + "] (" + reason + "): " + err);
            }
            cv_.notify_all();
        }
        notifyStateChanged();
    }

    if (all_ok_out) *all_ok_out = all_ok;
    if (!all_ok && err_out) *err_out = first_err;
    return recovered_count;
}

std::size_t FaultRecoveryTimer::activeCount() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return active_.size();
}

std::vector<nlohmann::json> FaultRecoveryTimer::activeFaultRows() const {
    const int64_t now_st = nowSteadyMs();
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<nlohmann::json> rows;
    for (const auto& [_, e] : active_) {
        int64_t rem = std::max<int64_t>(0, e.deadline_steady_ms - now_st);
        rows.push_back({
            {"故障编号", e.fault_id},
            {"故障类型", e.fault_type},
            {"故障描述", e.description},
            {"剩余恢复毫秒", rem}
        });
    }
    return rows;
}

void FaultRecoveryTimer::timerLoop() {
    while (running_.load()) {
        std::vector<PendingRecoveryItem> expired;
        {
            std::unique_lock<std::mutex> lk(mtx_);
            int64_t wait_ms = 150;
            const int64_t now_before = nowSteadyMs();
            for (const auto& [_, e] : active_) {
                if (e.recovering) continue;
                const int64_t target_ms = std::max(e.deadline_steady_ms, e.next_retry_steady_ms);
                const int64_t diff = target_ms - now_before;
                if (diff <= 0) {
                    wait_ms = 0;
                    break;
                }
                if (diff < wait_ms) {
                    wait_ms = diff;
                }
            }
            if (wait_ms > 0) {
                cv_.wait_for(lk, std::chrono::milliseconds(wait_ms), [this]() { return !running_.load(); });
            }
            if (!running_.load()) break;

            const int64_t now_st = nowSteadyMs();
            for (auto& [_, e] : active_) {
                if (!e.recovering &&
                    now_st >= e.deadline_steady_ms &&
                    now_st >= e.next_retry_steady_ms) {
                    e.recovering = true;
                    expired.push_back({e.fault_id, e.description, e.cleanup_fn});
                }
            }
        }

        for (auto& item : expired) {
            std::string err;
            const bool ok = executeCleanupSafe(item.cleanup_fn, err);
            {
                std::lock_guard<std::mutex> lk(mtx_);
                auto it = active_.find(item.fault_id);
                if (it != active_.end()) {
                    if (ok) {
                        active_.erase(it);
                        LOG_INFO("FaultRecoveryTimer",
                                 "故障到期自动恢复完成 [" + item.fault_id + "]: " + item.description);
                    } else {
                        it->second.recovering = false;
                        it->second.last_error = err;
                        it->second.next_retry_steady_ms = nowSteadyMs() + RETRY_BACKOFF_MS;
                        LOG_ERROR("FaultRecoveryTimer",
                                  "故障到期自动恢复失败，保留激活状态待重试 [" + item.fault_id + "] (" +
                                  item.description + "): " + err);
                    }
                }
                cv_.notify_all();
            }
            notifyStateChanged();
        }
    }
}

}  // namespace thesis
