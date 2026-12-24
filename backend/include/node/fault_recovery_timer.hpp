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

struct ActiveFaultEntry {
    std::string fault_id;
    std::string fault_type;
    std::string description;
    int64_t created_epoch_ms = 0;
    int64_t deadline_steady_ms = 0;
    int64_t duration_ms = 0;
    std::function<void()> cleanup_fn;
};

class FaultRecoveryTimer {
public:
    FaultRecoveryTimer();
    ~FaultRecoveryTimer();

    void start();
    void stop();

    std::string registerFault(const std::string& fault_type,
                              const std::string& description,
                              int64_t duration_ms,
                              std::function<void()> cleanup_fn);

    bool recoverFaultNow(const std::string& fault_id);
    std::size_t recoverFaultsByType(const std::string& fault_type, const std::string& reason);
    std::size_t recoverAllActiveFaults(const std::string& reason);

    std::size_t activeCount() const;
    std::vector<nlohmann::json> activeFaultRows() const;

private:
    void timerLoop();

    mutable std::mutex mtx_;
    std::condition_variable cv_;
    std::unordered_map<std::string, ActiveFaultEntry> active_;
    std::atomic<bool> running_{false};
    std::thread worker_;
};

}  // namespace thesis
