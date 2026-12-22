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
    double sampleCpuPercent();
    void sampleMemStats(double& used_pct, int64_t& avail_mb);
    std::string inspectContainerState(const std::string& container_name);

    nlohmann::json cfg_;
    std::string node_name_;
    std::string base_path_;
    std::string crms_container_;
    std::string redis_container_;
    std::string sim_repo_;
    ResourceTree& tree_;

    std::mutex cpu_mtx_;
    uint64_t prev_total_jiffies_ = 0;
    uint64_t prev_idle_jiffies_ = 0;
};

}  // namespace thesis
