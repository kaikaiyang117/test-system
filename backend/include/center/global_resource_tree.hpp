#pragma once

#include <cstdint>
#include <optional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/command_timer.hpp"

namespace thesis {

struct ManagedNodeEntry {
    nlohmann::json config = nlohmann::json::object();
    std::string name;
    std::string slug;
    std::string type;
    std::string role;
    std::string ip;
    bool online = false;
    int64_t last_heartbeat_ms = 0;
    std::string remote_endpoint;
    nlohmann::json subtree = nlohmann::json::object();  // Frontend TreeNode JSON for /root/<节点名>
    nlohmann::json host_metrics = nlohmann::json::object();
};

class GlobalResourceTree {
public:
    GlobalResourceTree() = default;

    void loadClusterConfig(const nlohmann::json& cluster_cfg);

    void onNodeRegistered(const std::string& node_name,
                          const std::string& remote_endpoint,
                          const nlohmann::json& payload);

    void onNodeHeartbeat(const std::string& node_name,
                         const nlohmann::json& payload);

    void onNodeDisconnected(const std::string& node_name);

    void checkHeartbeatTimeouts(int64_t timeout_ms);

    bool hasNodeConfigured(const std::string& node_name) const;
    bool isNodeOnline(const std::string& node_name) const;

    nlohmann::json getNodesStatusJson() const;
    nlohmann::json getNodeTreeJson(const std::string& node_name) const;
    nlohmann::json getGlobalTreeJson() const;
    nlohmann::json getClusterConfigJson() const;

    std::optional<nlohmann::json> readGlobalValue(const std::string& query) const;
    std::vector<std::string> listConfiguredNodeNames() const;

    void recordCommandTrace(CommandTraceRecord rec) { history_.record(std::move(rec)); }
    std::vector<CommandTraceRecord> queryHistory(const std::string& prefix = "", std::size_t limit = 80) const {
        return history_.query(prefix, limit);
    }

private:
    mutable std::shared_mutex mtx_;
    nlohmann::json raw_cluster_cfg_ = nlohmann::json::object();
    std::vector<std::string> ordered_names_;
    std::unordered_map<std::string, ManagedNodeEntry> nodes_;
    CommandHistoryBuffer history_{1000};
};

}  // namespace thesis
