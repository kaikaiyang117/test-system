#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"

namespace thesis {

class ProcessHostDriver {
public:
    ProcessHostDriver(nlohmann::json node_config, ResourceTree& tree);

    void initialize();
    nlohmann::json collectHostMetrics();

private:
    enum class RuntimeMode {
        None,
        Docker,
        Systemd,
        Process
    };

    enum class CgroupMode {
        Unknown,
        V2,
        V1,
        DockerStatsFallback,
        ProcPid
    };

    double sampleCpuPercent();
    void sampleMemStats(double& used_pct, int64_t& avail_mb);
    std::string inspectContainerState(const std::string& container_name) const;
    std::string inspectRuntimeStateLocked(int64_t* out_pid = nullptr) const;
    int64_t resolveProcessPidLocked() const;
    int64_t queryCoreProcessPid() const;
    int64_t queryAuxProcessPid() const;
    int64_t getCoreProcessPidThrottled(int64_t min_interval_ms = 500);
    int64_t getAuxProcessPidThrottled(int64_t min_interval_ms = 500);

    void invalidateContainerCache();
    void invalidateContainerCacheLocked();
    bool resolveContainerCgroupLocked();
    bool resolvePidCgroupLocked(int64_t pid, const std::string& cid_str);
    bool readCgroupMetricsLocked(uint64_t& out_cpu_us, uint64_t& out_mem_bytes);
    bool readProcPidMetricsLocked(int64_t pid, uint64_t& out_cpu_us, uint64_t& out_mem_bytes);
    bool fallbackDockerStatsLocked();
    void refreshContainerMetrics(int64_t min_interval_ms = 250);

    nlohmann::json cfg_;
    std::string node_name_;
    std::string base_path_;
    std::string cmd_base_path_;
    RuntimeMode runtime_mode_ = RuntimeMode::None;

    // Docker runtime fields
    std::string crms_container_;
    std::string redis_container_;

    // Systemd runtime fields
    std::string unit_name_;

    // Native process runtime fields
    std::string pid_file_;
    std::string process_match_;
    std::string start_cmd_;
    std::string stop_cmd_;
    std::string restart_cmd_;
    std::string workdir_;

    // Generic config-driven core & auxiliary process inspection fields
    std::string core_process_match_;
    std::string aux_label_;
    std::string aux_process_match_;
    std::string aux_restart_cmd_;
    bool has_aux_service_ = false;

    ResourceTree& tree_;

    std::mutex cpu_mtx_;
    uint64_t prev_total_jiffies_ = 0;
    uint64_t prev_idle_jiffies_ = 0;

    mutable std::mutex pid_query_mtx_;
    int64_t cached_core_pid_ = 0;
    int64_t last_core_pid_query_ms_ = 0;
    int64_t cached_aux_pid_ = 0;
    int64_t last_aux_pid_query_ms_ = 0;

    mutable std::mutex container_mtx_;
    int64_t cached_container_pid_ = 0;
    std::string cached_container_id_;
    bool pid_proc_visible_ = false;
    CgroupMode cgroup_mode_ = CgroupMode::Unknown;
    std::string cgroup_cpu_file_;
    std::string cgroup_mem_file_;
    uint64_t prev_container_cpu_us_ = 0;
    int64_t prev_container_wall_us_ = 0;
    int64_t last_container_sample_ms_ = 0;
    int64_t last_pid_lookup_ms_ = 0;
    int64_t last_docker_stats_ms_ = 0;
    double cached_container_cpu_pct_ = 0.0;
    double cached_container_mem_mb_ = 0.0;
};

}  // namespace thesis
