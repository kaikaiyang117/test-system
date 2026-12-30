#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/center_tcp_server.hpp"
#include "center/global_resource_tree.hpp"
#include "center/ws_push_server.hpp"

namespace thesis {

class TaskDispatcher {
public:
    TaskDispatcher(CenterTcpServer& tcp_server,
                   GlobalResourceTree& global_tree,
                   WsPushServer& ws_server);

    nlohmann::json forwardManualCommand(const std::string& node_name,
                                        const std::string& path,
                                        const nlohmann::json& args,
                                        int timeout_ms = 12000);

    nlohmann::json dispatchNodeStep(const std::string& run_id,
                                    const std::string& stage,
                                    const std::string& node_name,
                                    const nlohmann::json& step,
                                    int timeout_ms = 30000);

    std::vector<nlohmann::json> dispatchConcurrentSteps(const std::string& run_id,
                                                        const std::string& stage,
                                                        const std::vector<nlohmann::json>& steps,
                                                        int timeout_ms = 30000);

    nlohmann::json loadNodeShards(const std::string& node_name,
                                  const nlohmann::json& payload,
                                  int timeout_ms = 5000);

    std::unordered_map<std::string, nlohmann::json> loadShardsConcurrent(
        const std::unordered_map<std::string, nlohmann::json>& per_node_payloads,
        int timeout_ms = 5000);

    void broadcastStartRefTime(const std::vector<std::string>& nodes,
                               const std::string& run_id,
                               uint64_t plan_revision,
                               int64_t ref_epoch_ms);

    nlohmann::json cancelNodeShards(const std::string& node_name,
                                    const nlohmann::json& payload,
                                    int timeout_ms = 3000);

    void forwardEventReadyNotify(const std::vector<std::string>& target_nodes,
                                 const nlohmann::json& payload);

    nlohmann::json controlNodeTableWindow(const std::string& node_name,
                                          const nlohmann::json& payload,
                                          int timeout_ms = 5000);

    nlohmann::json queryNodeTableRows(const std::string& node_name,
                                      const std::string& table_path,
                                      int limit = 100,
                                      int64_t after_cursor = 0,
                                      int timeout_ms = 5000);

    bool configureNodeSampling(const std::string& node_name, const nlohmann::json& sampling_cfg);
    void stopAllNodesSampling(int timeout_ms = 3000);
    void cancelAllRunningTasks(bool recover_faults = true);

    // Request an immediate fresh subtree snapshot from a node; returns true only when a live snapshot was fetched
    bool refreshNodeSnapshot(const std::string& node_name, int64_t* out_source_epoch_ms = nullptr);

    uint64_t bumpPlanRevision();
    uint64_t currentPlanRevision() const;

    GlobalResourceTree& globalTree() { return global_tree_; }
    const GlobalResourceTree& globalTree() const { return global_tree_; }
    int simulatedJitterMaxMs() const { return tcp_server_.simulatedJitterMaxMs(); }

private:
    CenterTcpServer& tcp_server_;
    GlobalResourceTree& global_tree_;
    WsPushServer& ws_server_;
    std::atomic<uint64_t> plan_revision_{1};
};

}  // namespace thesis
