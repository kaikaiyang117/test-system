#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"
#include "node/fault_recovery_timer.hpp"

namespace thesis {

class FaultInjectionDriver {
public:
    FaultInjectionDriver(nlohmann::json node_config,
                         ResourceTree& tree,
                         FaultRecoveryTimer& recovery_timer);
    ~FaultInjectionDriver();

    void initialize();
    void refreshFaultStatus();

private:
    enum class CarrierMode {
        None,
        Container,
        HostNic
    };

    std::string detectContainerClusterNic() const;
    std::string buildHostNicNetemCmd(const std::string& nic,
                                     const std::string& netem_spec,
                                     const std::string& peer_ip) const;
    bool clearNetem(std::string* err_out = nullptr) const;
    bool ensureContainerUnpaused(std::string* err_out = nullptr) const;
    int64_t resolveTargetProcessPid() const;
    bool ensureProcessResumed(std::string* err_out = nullptr) const;

    nlohmann::json cfg_;
    std::string resolvePeerIp(const nlohmann::json& args, std::string* err_out = nullptr) const;
    static int64_t extractFaultDurationMs(const nlohmann::json& args, int64_t def_ms);

    std::string node_name_;
    std::string base_path_;
    std::string host_obs_path_;
    std::unordered_map<std::string, std::string> peer_node_ips_;
    CarrierMode carrier_mode_ = CarrierMode::None;
    std::string container_name_;
    std::string fault_target_nic_;
    mutable std::string cached_container_nic_;
    std::string fault_target_cidr_;
    std::string center_host_;
    int center_tcp_port_ = 10087;

    bool has_process_runtime_ = false;
    std::string runtime_mode_str_;
    std::string unit_name_;
    std::string pid_file_;
    std::string process_match_;

    mutable std::mutex netem_mtx_;
    mutable std::atomic<bool> netem_clear_failed_{false};

    ResourceTree& tree_;
    FaultRecoveryTimer& recovery_timer_;
};

}  // namespace thesis
