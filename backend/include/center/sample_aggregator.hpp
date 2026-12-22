#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"
#include "center/sqlite_store.hpp"
#include "center/ws_push_server.hpp"

namespace thesis {

class SampleAggregator {
public:
    SampleAggregator(SqliteStore& store,
                     WsPushServer& ws_server,
                     const GlobalResourceTree* global_tree = nullptr);

    void setGlobalTree(const GlobalResourceTree* global_tree) { global_tree_ = global_tree; }
    void bindActiveRun(const std::string& run_id, int64_t run_start_epoch_ms);
    void clearActiveRun();

    void onNodeSampleBatch(const std::string& node_name, const nlohmann::json& payload);

private:
    SqliteStore& store_;
    WsPushServer& ws_server_;
    const GlobalResourceTree* global_tree_ = nullptr;

    mutable std::mutex mtx_;
    std::string active_run_id_;
    int64_t run_start_epoch_ms_ = 0;
};

}  // namespace thesis
