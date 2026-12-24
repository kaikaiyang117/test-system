#include "common/path_lock_manager.hpp"
#include <algorithm>
#include "common/time_utils.hpp"

namespace thesis {

// ---- ReadLockGuard ----

PathLockManager::ReadLockGuard::ReadLockGuard(const PathLockManager* mgr) noexcept : mgr_(mgr) {
    if (mgr_) {
        mgr_->onReadEnter();
    }
}

PathLockManager::ReadLockGuard::~ReadLockGuard() noexcept {
    if (mgr_) {
        mgr_->onReadExit();
        mgr_ = nullptr;
    }
}

PathLockManager::ReadLockGuard::ReadLockGuard(ReadLockGuard&& other) noexcept : mgr_(other.mgr_) {
    other.mgr_ = nullptr;
}

PathLockManager::ReadLockGuard& PathLockManager::ReadLockGuard::operator=(ReadLockGuard&& other) noexcept {
    if (this != &other) {
        if (mgr_) {
            mgr_->onReadExit();
        }
        mgr_ = other.mgr_;
        other.mgr_ = nullptr;
    }
    return *this;
}

// ---- WriteLockGuard ----

PathLockManager::WriteLockGuard::WriteLockGuard(PathLockManager* mgr, uint64_t token) noexcept
    : mgr_(mgr), token_(token) {}

PathLockManager::WriteLockGuard::~WriteLockGuard() noexcept {
    release();
}

PathLockManager::WriteLockGuard::WriteLockGuard(WriteLockGuard&& other) noexcept
    : mgr_(other.mgr_), token_(other.token_) {
    other.mgr_ = nullptr;
    other.token_ = 0;
}

PathLockManager::WriteLockGuard& PathLockManager::WriteLockGuard::operator=(WriteLockGuard&& other) noexcept {
    if (this != &other) {
        release();
        mgr_ = other.mgr_;
        token_ = other.token_;
        other.mgr_ = nullptr;
        other.token_ = 0;
    }
    return *this;
}

void PathLockManager::WriteLockGuard::release() noexcept {
    if (mgr_ && token_ != 0) {
        mgr_->releaseWrite(token_);
        mgr_ = nullptr;
        token_ = 0;
    }
}

// ---- ControlledReadLockGuard ----

PathLockManager::ControlledReadLockGuard::ControlledReadLockGuard(PathLockManager* mgr, uint64_t token) noexcept
    : mgr_(mgr), token_(token) {}

PathLockManager::ControlledReadLockGuard::~ControlledReadLockGuard() noexcept {
    release();
}

PathLockManager::ControlledReadLockGuard::ControlledReadLockGuard(ControlledReadLockGuard&& other) noexcept
    : mgr_(other.mgr_), token_(other.token_) {
    other.mgr_ = nullptr;
    other.token_ = 0;
}

PathLockManager::ControlledReadLockGuard& PathLockManager::ControlledReadLockGuard::operator=(
    ControlledReadLockGuard&& other) noexcept {
    if (this != &other) {
        release();
        mgr_ = other.mgr_;
        token_ = other.token_;
        other.mgr_ = nullptr;
        other.token_ = 0;
    }
    return *this;
}

void PathLockManager::ControlledReadLockGuard::release() noexcept {
    if (mgr_ && token_ != 0) {
        mgr_->releaseControlledRead(token_);
        mgr_ = nullptr;
        token_ = 0;
    }
}

// ---- PathLockManager ----

std::string PathLockManager::normalizePath(const std::string& raw) {
    if (raw.empty() || raw == "/") return "/root";
    std::string p = raw;
    while (p.size() > 1 && p.back() == '/') {
        p.pop_back();
    }
    if (p.front() != '/') {
        p = "/" + p;
    }
    return p;
}

std::string PathLockManager::parentPath(const std::string& raw) {
    std::string norm = normalizePath(raw);
    if (norm == "/root") return "/root";
    auto pos = norm.rfind('/');
    if (pos == std::string::npos || pos == 0) return "/root";
    return norm.substr(0, pos);
}

bool PathLockManager::pathsOverlap(const std::string& prefix_a, const std::string& prefix_b) {
    const std::string a = normalizePath(prefix_a);
    const std::string b = normalizePath(prefix_b);
    if (a == b) return true;
    if (b.size() > a.size() && b.compare(0, a.size(), a) == 0 && b[a.size()] == '/') {
        return true;
    }
    if (a.size() > b.size() && a.compare(0, b.size(), b) == 0 && a[b.size()] == '/') {
        return true;
    }
    return false;
}

PathLockManager::WriteLockAttempt PathLockManager::tryAcquireWrite(
    const std::vector<std::string>& prefixes,
    const std::string& holder_desc) {
    std::vector<std::string> norm_prefixes;
    norm_prefixes.reserve(prefixes.empty() ? 1 : prefixes.size());
    for (const auto& p : prefixes) {
        if (!p.empty()) {
            std::string np = normalizePath(p);
            if (std::find(norm_prefixes.begin(), norm_prefixes.end(), np) == norm_prefixes.end()) {
                norm_prefixes.push_back(std::move(np));
            }
        }
    }
    if (norm_prefixes.empty()) {
        norm_prefixes.push_back("/root");
    }

    std::lock_guard<std::mutex> lk(write_mtx_);
    for (const auto& active : active_write_locks_) {
        for (const auto& act_p : active.prefixes) {
            for (const auto& req_p : norm_prefixes) {
                if (pathsOverlap(req_p, act_p)) {
                    write_conflicts_.fetch_add(1, std::memory_order_relaxed);
                    WriteLockAttempt fail;
                    fail.acquired = false;
                    fail.conflict_path = act_p;
                    fail.active_holder = active.holder;
                    return fail;
                }
            }
        }
    }
    for (const auto& active_read : active_controlled_read_locks_) {
        for (const auto& act_p : active_read.prefixes) {
            for (const auto& req_p : norm_prefixes) {
                if (pathsOverlap(req_p, act_p)) {
                    write_conflicts_.fetch_add(1, std::memory_order_relaxed);
                    WriteLockAttempt fail;
                    fail.acquired = false;
                    fail.conflict_path = act_p;
                    fail.active_holder = active_read.holder;
                    return fail;
                }
            }
        }
    }

    const uint64_t token = ++next_token_;
    ActiveWriteLock entry;
    entry.token = token;
    entry.prefixes = std::move(norm_prefixes);
    entry.holder = holder_desc;
    entry.acquired_epoch_ms = nowEpochMs();
    entry.acquired_steady_ms = nowSteadyMs();
    active_write_locks_.push_back(std::move(entry));
    total_writes_.fetch_add(1, std::memory_order_relaxed);

    WriteLockAttempt ok;
    ok.acquired = true;
    ok.guard = WriteLockGuard(this, token);
    return ok;
}

PathLockManager::ControlledReadLockAttempt PathLockManager::tryAcquireControlledRead(
    const std::vector<std::string>& prefixes,
    const std::string& holder_desc) {
    std::vector<std::string> norm_prefixes;
    norm_prefixes.reserve(prefixes.empty() ? 1 : prefixes.size());
    for (const auto& p : prefixes) {
        if (!p.empty()) {
            std::string np = normalizePath(p);
            if (std::find(norm_prefixes.begin(), norm_prefixes.end(), np) == norm_prefixes.end()) {
                norm_prefixes.push_back(std::move(np));
            }
        }
    }
    if (norm_prefixes.empty()) {
        norm_prefixes.push_back("/root");
    }

    std::lock_guard<std::mutex> lk(write_mtx_);
    for (const auto& active : active_write_locks_) {
        for (const auto& act_p : active.prefixes) {
            for (const auto& req_p : norm_prefixes) {
                if (pathsOverlap(req_p, act_p)) {
                    controlled_read_conflicts_.fetch_add(1, std::memory_order_relaxed);
                    ControlledReadLockAttempt fail;
                    fail.acquired = false;
                    fail.conflict_path = act_p;
                    fail.active_holder = active.holder;
                    return fail;
                }
            }
        }
    }

    const uint64_t token = ++next_token_;
    ActiveControlledReadLock entry;
    entry.token = token;
    entry.prefixes = std::move(norm_prefixes);
    entry.holder = holder_desc;
    entry.acquired_epoch_ms = nowEpochMs();
    entry.acquired_steady_ms = nowSteadyMs();
    active_controlled_read_locks_.push_back(std::move(entry));
    total_controlled_reads_.fetch_add(1, std::memory_order_relaxed);

    ControlledReadLockAttempt ok;
    ok.acquired = true;
    ok.guard = ControlledReadLockGuard(this, token);
    return ok;
}

void PathLockManager::releaseWrite(uint64_t token) noexcept {
    if (token == 0) return;
    std::lock_guard<std::mutex> lk(write_mtx_);
    auto it = std::remove_if(active_write_locks_.begin(), active_write_locks_.end(),
                             [token](const ActiveWriteLock& e) { return e.token == token; });
    active_write_locks_.erase(it, active_write_locks_.end());
}

void PathLockManager::releaseControlledRead(uint64_t token) noexcept {
    if (token == 0) return;
    std::lock_guard<std::mutex> lk(write_mtx_);
    auto it = std::remove_if(active_controlled_read_locks_.begin(), active_controlled_read_locks_.end(),
                             [token](const ActiveControlledReadLock& e) { return e.token == token; });
    active_controlled_read_locks_.erase(it, active_controlled_read_locks_.end());
}

PathLockManager::ReadLockGuard PathLockManager::acquireRead(const std::string& /*path*/) const noexcept {
    return ReadLockGuard(this);
}

void PathLockManager::onReadEnter() const noexcept {
    active_reads_.fetch_add(1, std::memory_order_relaxed);
    total_reads_.fetch_add(1, std::memory_order_relaxed);
}

void PathLockManager::onReadExit() const noexcept {
    active_reads_.fetch_sub(1, std::memory_order_relaxed);
}

bool PathLockManager::isPathWriteLocked(const std::string& path,
                                        std::string* out_conflict_path,
                                        std::string* out_holder) const {
    const std::string norm = normalizePath(path);
    std::lock_guard<std::mutex> lk(write_mtx_);
    for (const auto& active : active_write_locks_) {
        for (const auto& act_p : active.prefixes) {
            if (pathsOverlap(norm, act_p)) {
                if (out_conflict_path) *out_conflict_path = act_p;
                if (out_holder) *out_holder = active.holder;
                return true;
            }
        }
    }
    return false;
}

bool PathLockManager::isPathControlledReadLocked(const std::string& path,
                                                 std::string* out_conflict_path,
                                                 std::string* out_holder) const {
    const std::string norm = normalizePath(path);
    std::lock_guard<std::mutex> lk(write_mtx_);
    for (const auto& active : active_controlled_read_locks_) {
        for (const auto& act_p : active.prefixes) {
            if (pathsOverlap(norm, act_p)) {
                if (out_conflict_path) *out_conflict_path = act_p;
                if (out_holder) *out_holder = active.holder;
                return true;
            }
        }
    }
    return false;
}

std::size_t PathLockManager::activeWriteCount() const {
    std::lock_guard<std::mutex> lk(write_mtx_);
    return active_write_locks_.size();
}

std::size_t PathLockManager::activeControlledReadCount() const {
    std::lock_guard<std::mutex> lk(write_mtx_);
    return active_controlled_read_locks_.size();
}

nlohmann::json PathLockManager::getLockStatusJson() const {
    nlohmann::json active_arr = nlohmann::json::array();
    nlohmann::json active_ctrl_reads_arr = nlohmann::json::array();
    const int64_t now_st = nowSteadyMs();
    {
        std::lock_guard<std::mutex> lk(write_mtx_);
        for (const auto& e : active_write_locks_) {
            active_arr.push_back({
                {"token", e.token},
                {"prefixes", e.prefixes},
                {"holder", e.holder},
                {"acquired_epoch_ms", e.acquired_epoch_ms},
                {"held_ms", std::max<int64_t>(0, now_st - e.acquired_steady_ms)}
            });
        }
        for (const auto& r : active_controlled_read_locks_) {
            active_ctrl_reads_arr.push_back({
                {"token", r.token},
                {"prefixes", r.prefixes},
                {"holder", r.holder},
                {"acquired_epoch_ms", r.acquired_epoch_ms},
                {"held_ms", std::max<int64_t>(0, now_st - r.acquired_steady_ms)}
            });
        }
    }
    return {
        {"active_reads", activeReadCount()},
        {"total_reads", totalReadCount()},
        {"active_writes", active_arr.size()},
        {"total_writes", totalWriteCount()},
        {"write_conflicts", writeConflictCount()},
        {"active_write_locks", std::move(active_arr)},
        {"active_controlled_reads", active_ctrl_reads_arr.size()},
        {"total_controlled_reads", totalControlledReadCount()},
        {"controlled_read_conflicts", controlledReadConflictCount()},
        {"active_controlled_read_locks", std::move(active_ctrl_reads_arr)}
    };
}

}  // namespace thesis
