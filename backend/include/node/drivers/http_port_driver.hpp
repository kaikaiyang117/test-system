#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"

namespace thesis {

class HttpPortDriver {
public:
    struct MonitoredPort {
        std::string label;
        std::string attr_name;
        std::string host;
        int port = 0;
    };

    HttpPortDriver(nlohmann::json node_config, ResourceTree& tree);

    void initialize();
    void refreshPorts();

    static bool probeTcpPort(const std::string& host, int port, int timeout_ms, double* latency_ms = nullptr);

private:
    nlohmann::json cfg_;
    std::string node_name_;
    std::string base_path_;
    std::string cmd_base_path_;
    ResourceTree& tree_;
    std::vector<MonitoredPort> ports_;
};

}  // namespace thesis
