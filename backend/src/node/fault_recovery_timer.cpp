#include "node/fault_recovery_timer.hpp"
#include <algorithm>
#include <chrono>
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {
constexpr int64_t MIN_FAULT_DURATION_MS = 500;
constexpr int64_t MAX_FAULT_DURATION_MS = 300000;  // Hard 5-minute safety ceiling
}

FaultRecoveryTimer::FaultRecoveryTimer() = default;

FaultRecoveryTimer::~FaultRecoveryTimer() {
    stop();
}

void FaultRecoveryTimer::start() {
    if (running_.exchange(true)) return;
    worker_ = std::thread(&FaultRecoveryTimer::timerLoop, this);
}

void FaultRecoveryTimer::stop() {
    recoverAllActiveFaults("定时恢复器停止");
    if (!running_.exchange(false)) return;
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
}

std::string FaultRecoveryTimer::registerFault(const std::string& fault_type,
                                              const std::string& description,
                                              int64_t duration_ms,
                                              std::function<void()> cleanup_fn) {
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
    return id;
}

bool FaultRecoveryTimer::recoverFaultNow(const std::string& fault_id) {
    std::function<void()> fn;
    std::string desc;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = active_.find(fault_id);
        if (it == active_.end()) return false;
        fn = std::move(it->second.cleanup_fn);
        desc = it->second.description;
        active_.erase(it);
    }
    if (fn) {
        try {
            fn();
            LOG_INFO("FaultRecoveryTimer", "已执行故障恢复 [" + fault_id + "]: " + desc);
        } catch (const std::exception& ex) {
            LOG_ERROR("FaultRecoveryTimer", std::string("故障恢复异常: ") + ex.what());
        }
    }
    return true;
}

std::size_t FaultRecoveryTimer::recoverFaultsByType(const std::string& fault_type, const std::string& reason) {
    std::vector<ActiveFaultEntry> to_clean;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        for (auto it = active_.begin(); it != active_.end();) {
            if (it->second.fault_type == fault_type) {
                to_clean.push_back(std::move(it->second));
                it = active_.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (auto& e : to_clean) {
        if (e.cleanup_fn) {
            try {
                e.cleanup_fn();
                LOG_INFO("FaultRecoveryTimer",
                         "已主动恢复指定类型故障 [" + e.fault_id + "] (" + reason + "): " + e.description);
            } catch (const std::exception& ex) {
                LOG_ERROR("FaultRecoveryTimer", std::string("故障恢复异常: ") + ex.what());
            }
        }
    }
    return to_clean.size();
}

std::size_t FaultRecoveryTimer::recoverAllActiveFaults(const std::string& reason) {
    std::vector<ActiveFaultEntry> to_clean;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        for (auto& [_, entry] : active_) {
            to_clean.push_back(std::move(entry));
        }
        active_.clear();
    }
    for (auto& e : to_clean) {
        if (e.cleanup_fn) {
            try {
                e.cleanup_fn();
                LOG_INFO("FaultRecoveryTimer",
                         "已自动清除故障 [" + e.fault_id + "] (" + reason + "): " + e.description);
            } catch (const std::exception& ex) {
                LOG_ERROR("FaultRecoveryTimer", std::string("自动清除异常: ") + ex.what());
            }
        }
    }
    return to_clean.size();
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
        std::vector<ActiveFaultEntry> expired;
        {
            std::unique_lock<std::mutex> lk(mtx_);
            cv_.wait_for(lk, std::chrono::milliseconds(150), [this]() { return !running_.load(); });
            if (!running_.load()) break;

            const int64_t now_st = nowSteadyMs();
            for (auto it = active_.begin(); it != active_.end();) {
                if (now_st >= it->second.deadline_steady_ms) {
                    expired.push_back(std::move(it->second));
                    it = active_.erase(it);
                } else {
                    ++it;
                }
            }
        }
        for (auto& e : expired) {
            if (e.cleanup_fn) {
                try {
                    e.cleanup_fn();
                    LOG_INFO("FaultRecoveryTimer",
                             "故障到期自动恢复完成 [" + e.fault_id + "]: " + e.description);
                } catch (const std::exception& ex) {
                    LOG_ERROR("FaultRecoveryTimer", std::string("到期恢复执行异常: ") + ex.what());
                }
            }
        }
    }
}

}  // namespace thesis
