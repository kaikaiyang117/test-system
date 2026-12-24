#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace thesis {

class PathLockManager {
public:
    class ReadLockGuard {
    public:
        ReadLockGuard() noexcept = default;
        explicit ReadLockGuard(const PathLockManager* mgr) noexcept;
        ~ReadLockGuard() noexcept;

        ReadLockGuard(const ReadLockGuard&) = delete;
        ReadLockGuard& operator=(const ReadLockGuard&) = delete;

        ReadLockGuard(ReadLockGuard&& other) noexcept;
        ReadLockGuard& operator=(ReadLockGuard&& other) noexcept;

        bool ownsLock() const noexcept { return mgr_ != nullptr; }

    private:
        const PathLockManager* mgr_ = nullptr;
    };

    class WriteLockGuard {
    public:
        WriteLockGuard() noexcept = default;
        WriteLockGuard(PathLockManager* mgr, uint64_t token) noexcept;
        ~WriteLockGuard() noexcept;

        WriteLockGuard(const WriteLockGuard&) = delete;
        WriteLockGuard& operator=(const WriteLockGuard&) = delete;

        WriteLockGuard(WriteLockGuard&& other) noexcept;
        WriteLockGuard& operator=(WriteLockGuard&& other) noexcept;

        void release() noexcept;
        bool ownsLock() const noexcept { return mgr_ != nullptr && token_ != 0; }
        uint64_t token() const noexcept { return token_; }

    private:
        PathLockManager* mgr_ = nullptr;
        uint64_t token_ = 0;
    };

    struct WriteLockAttempt {
        bool acquired = false;
        WriteLockGuard guard;
        std::string conflict_path;
        std::string active_holder;
    };

    class ControlledReadLockGuard {
    public:
        ControlledReadLockGuard() noexcept = default;
        ControlledReadLockGuard(PathLockManager* mgr, uint64_t token) noexcept;
        ~ControlledReadLockGuard() noexcept;

        ControlledReadLockGuard(const ControlledReadLockGuard&) = delete;
        ControlledReadLockGuard& operator=(const ControlledReadLockGuard&) = delete;

        ControlledReadLockGuard(ControlledReadLockGuard&& other) noexcept;
        ControlledReadLockGuard& operator=(ControlledReadLockGuard&& other) noexcept;

        void release() noexcept;
        bool ownsLock() const noexcept { return mgr_ != nullptr && token_ != 0; }
        uint64_t token() const noexcept { return token_; }

    private:
        PathLockManager* mgr_ = nullptr;
        uint64_t token_ = 0;
    };

    struct ControlledReadLockAttempt {
        bool acquired = false;
        ControlledReadLockGuard guard;
        std::string conflict_path;
        std::string active_holder;
    };

    struct ActiveWriteLock {
        uint64_t token = 0;
        std::vector<std::string> prefixes;
        std::string holder;
        int64_t acquired_epoch_ms = 0;
        int64_t acquired_steady_ms = 0;
    };

    struct ActiveControlledReadLock {
        uint64_t token = 0;
        std::vector<std::string> prefixes;
        std::string holder;
        int64_t acquired_epoch_ms = 0;
        int64_t acquired_steady_ms = 0;
    };

    PathLockManager() = default;

    static std::string normalizePath(const std::string& raw);
    static std::string parentPath(const std::string& raw);
    static bool pathsOverlap(const std::string& prefix_a, const std::string& prefix_b);

    WriteLockAttempt tryAcquireWrite(const std::vector<std::string>& prefixes,
                                     const std::string& holder_desc);

    ControlledReadLockAttempt tryAcquireControlledRead(const std::vector<std::string>& prefixes,
                                                       const std::string& holder_desc);

    ReadLockGuard acquireRead(const std::string& path = "/root") const noexcept;

    bool isPathWriteLocked(const std::string& path,
                           std::string* out_conflict_path = nullptr,
                           std::string* out_holder = nullptr) const;

    bool isPathControlledReadLocked(const std::string& path,
                                    std::string* out_conflict_path = nullptr,
                                    std::string* out_holder = nullptr) const;

    uint64_t activeReadCount() const noexcept {
        return active_reads_.load(std::memory_order_relaxed);
    }
    uint64_t totalReadCount() const noexcept {
        return total_reads_.load(std::memory_order_relaxed);
    }
    std::size_t activeWriteCount() const;
    uint64_t totalWriteCount() const noexcept {
        return total_writes_.load(std::memory_order_relaxed);
    }
    uint64_t writeConflictCount() const noexcept {
        return write_conflicts_.load(std::memory_order_relaxed);
    }
    std::size_t activeControlledReadCount() const;
    uint64_t totalControlledReadCount() const noexcept {
        return total_controlled_reads_.load(std::memory_order_relaxed);
    }
    uint64_t controlledReadConflictCount() const noexcept {
        return controlled_read_conflicts_.load(std::memory_order_relaxed);
    }

    nlohmann::json getLockStatusJson() const;

private:
    void releaseWrite(uint64_t token) noexcept;
    void releaseControlledRead(uint64_t token) noexcept;
    void onReadEnter() const noexcept;
    void onReadExit() const noexcept;

    mutable std::mutex write_mtx_;
    uint64_t next_token_ = 0;
    std::vector<ActiveWriteLock> active_write_locks_;
    std::vector<ActiveControlledReadLock> active_controlled_read_locks_;

    mutable std::atomic<uint64_t> active_reads_{0};
    mutable std::atomic<uint64_t> total_reads_{0};
    std::atomic<uint64_t> total_writes_{0};
    std::atomic<uint64_t> write_conflicts_{0};
    std::atomic<uint64_t> total_controlled_reads_{0};
    std::atomic<uint64_t> controlled_read_conflicts_{0};
};

}  // namespace thesis
