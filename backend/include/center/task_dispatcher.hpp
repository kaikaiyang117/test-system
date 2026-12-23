#pragma once

#include <atomic>
#include <cstdint>
#include <string>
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

    bool configureNodeSampling(const std::string& node_name, const nlohmann::json& sampling_cfg);
    void stopAllNodesSampling(int timeout_ms = 3000);
    void cancelAllRunningTasks(bool recover_faults = true);

    // Request an immediate fresh subtree snapshot from a node via harmless read or heartbeat sync
    void refreshNodeSnapshot(const std::string& node_name);

    uint64_t bumpPlanRevision();
    uint64_t currentPlanRevision() const;

private:
    CenterTcpServer& tcp_server_;
    GlobalResourceTree& global_tree_;
    WsPushServer& ws_server_;
    std::atomic<uint64_t> plan_revision_{1};
};

}  // namespace thesis
