#pragma once

#include <cstdint>
#include <deque>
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
    int64_t last_tree_update_epoch_ms = 0;
    int64_t last_tree_source_epoch_ms = 0;
    std::string remote_endpoint;
    nlohmann::json subtree = nlohmann::json::object();  // Frontend TreeNode JSON for /root/<节点名>
    nlohmann::json host_metrics = nlohmann::json::object();

    // 4-timestamp heartbeat RTT & Node-relative-to-Center clock offset (5-sample sliding mean)
    double clock_offset_ms = 0.0;
    double rtt_ms = 0.0;
    int clock_sync_count = 0;
    std::deque<double> recent_offsets_ms;
    std::deque<double> recent_rtts_ms;

    // Run-scoped clock skew upper-bound tracking
    double max_abs_clock_offset_ms = 0.0;
    double clock_skew_tolerance_ms = 50.0;
    bool has_custom_skew_tolerance = false;

    // Four time benchmark bounds & runtime overrides
    double obs_lag_bound_ms = 100.0;
    double clock_residual_override_ms = -1.0;
    bool force_clock_drift_exceeded = false;

    double config_obs_lag_bound_ms = 100.0;
    double config_clock_residual_override_ms = -1.0;
    double config_clock_skew_tolerance_ms = 50.0;
    bool config_has_custom_skew_tolerance = false;
};

class GlobalResourceTree {
public:
    GlobalResourceTree() = default;

    void loadClusterConfig(const nlohmann::json& cluster_cfg);
    void reloadClusterConfigPreservingSessions(const nlohmann::json& cluster_cfg);

    void setActiveProfileId(const std::string& profile_id);
    std::string activeProfileId() const;

    void onNodeRegistered(const std::string& node_name,
                          const std::string& remote_endpoint,
                          const nlohmann::json& payload);

    void onNodeHeartbeat(const std::string& node_name,
                         const nlohmann::json& payload);

    void updateNodeClockSync(const std::string& node_name,
                             int64_t t1_ms,
                             int64_t t2_ms,
                             int64_t t3_ms,
                             int64_t t4_ms);

    double getNodeClockOffsetMs(const std::string& node_name) const;
    double getNodeRttMs(const std::string& node_name) const;
    double getNodeMaxAbsClockOffsetMs(const std::string& node_name) const;
    double getNodeClockResidualBoundMs(const std::string& node_name) const;
    double getNodeObsLagBoundMs(const std::string& node_name) const;

    void setNodeTemporalBoundsOverride(const std::string& node_name, const nlohmann::json& ov);
    void clearTemporalBoundsOverrides();

    void resetRunClockStats();
    double getMaxAbsClockSkewMs() const;
    bool isClockDriftExceeded(double default_tol_ms = 50.0) const;
    bool isSimStepSyncOk() const;

    void onNodeDisconnected(const std::string& node_name);

    void checkHeartbeatTimeouts(int64_t timeout_ms);

    bool hasNodeConfigured(const std::string& node_name) const;
    bool isNodeOnline(const std::string& node_name) const;
    int64_t getNodeLastTreeUpdateEpochMs(const std::string& node_name) const;
    int64_t getNodeLastTreeSourceEpochMs(const std::string& node_name) const;

    nlohmann::json getNodesStatusJson() const;
    nlohmann::json getNodeTreeJson(const std::string& node_name) const;
    nlohmann::json getGlobalTreeJson() const;
    nlohmann::json getClusterConfigJson() const;

    std::optional<nlohmann::json> readGlobalValue(const std::string& query) const;
    std::optional<int> getCommandTimeoutMs(const std::string& path) const;
    nlohmann::json getCommandMetadata(const std::string& path) const;
    std::string getNodeBusinessIp(const std::string& node_name) const;
    std::string resolveNativeCommandPath(const std::string& node_name) const;
    std::vector<std::string> listConfiguredNodeNames() const;

    void recordCommandTrace(CommandTraceRecord rec) { history_.record(std::move(rec)); }
    std::vector<CommandTraceRecord> queryHistory(const std::string& prefix = "", std::size_t limit = 80) const {
        return history_.query(prefix, limit);
    }

private:
    mutable std::shared_mutex mtx_;
    std::string active_profile_id_;
    nlohmann::json raw_cluster_cfg_ = nlohmann::json::object();
    std::vector<std::string> ordered_names_;
    std::unordered_map<std::string, ManagedNodeEntry> nodes_;
    CommandHistoryBuffer history_{1000};
};

}  // namespace thesis
