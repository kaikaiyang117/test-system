#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>

namespace thesis {

using FaultCleanupFn = std::function<bool(std::string* err_out)>;

struct ActiveFaultEntry {
    std::string fault_id;
    std::string fault_type;
    std::string description;
    int64_t created_epoch_ms = 0;
    int64_t deadline_steady_ms = 0;
    int64_t duration_ms = 0;
    bool recovering = false;
    int64_t next_retry_steady_ms = 0;
    std::string last_error;
    FaultCleanupFn cleanup_fn;
};

class FaultRecoveryTimer {
public:
    FaultRecoveryTimer();
    ~FaultRecoveryTimer();

    void start();
    void stop();

    void setStateChangeCallback(std::function<void()> cb);

    std::string registerFault(const std::string& fault_type,
                              const std::string& description,
                              int64_t duration_ms,
                              FaultCleanupFn cleanup_fn);

    std::string registerFault(const std::string& fault_type,
                              const std::string& description,
                              int64_t duration_ms,
                              std::function<void()> cleanup_fn);

    bool recoverFaultNow(const std::string& fault_id, std::string* err_out = nullptr);
    std::size_t recoverFaultsByType(const std::string& fault_type,
                                    const std::string& reason,
                                    bool* all_ok_out = nullptr,
                                    std::string* err_out = nullptr);
    std::size_t recoverAllActiveFaults(const std::string& reason,
                                       bool* all_ok_out = nullptr,
                                       std::string* err_out = nullptr);

    std::size_t activeCount() const;
    std::vector<nlohmann::json> activeFaultRows() const;

private:
    void timerLoop();
    void notifyStateChanged() const;

    mutable std::mutex mtx_;
    std::condition_variable cv_;
    std::unordered_map<std::string, ActiveFaultEntry> active_;
    std::function<void()> state_change_cb_;
    std::atomic<bool> running_{false};
    std::thread worker_;
};

}  // namespace thesis
