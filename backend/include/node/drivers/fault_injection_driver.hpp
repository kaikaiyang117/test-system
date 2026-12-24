#pragma once

#include <cstdint>
#include <string>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"
#include "node/fault_recovery_timer.hpp"

namespace thesis {

class FaultInjectionDriver {
public:
    FaultInjectionDriver(nlohmann::json node_config,
                         ResourceTree& tree,
                         FaultRecoveryTimer& recovery_timer);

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
    void clearNetem() const;
    void ensureContainerUnpaused() const;
    int64_t resolveTargetProcessPid() const;
    void ensureProcessResumed() const;

    nlohmann::json cfg_;
    std::string node_name_;
    std::string base_path_;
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

    ResourceTree& tree_;
    FaultRecoveryTimer& recovery_timer_;
};

}  // namespace thesis
