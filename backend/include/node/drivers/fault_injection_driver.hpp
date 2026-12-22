#pragma once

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
    std::string detectContainerClusterNic() const;
    void clearContainerNetem() const;
    void ensureContainerUnpaused() const;

    nlohmann::json cfg_;
    std::string node_name_;
    std::string base_path_;
    std::string crms_container_;
    ResourceTree& tree_;
    FaultRecoveryTimer& recovery_timer_;
};

}  // namespace thesis
