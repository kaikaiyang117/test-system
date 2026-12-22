#include "center/sample_aggregator.hpp"
#include <algorithm>
#include "common/time_utils.hpp"

namespace thesis {

SampleAggregator::SampleAggregator(SqliteStore& store, WsPushServer& ws_server)
    : store_(store), ws_server_(ws_server) {}

void SampleAggregator::bindActiveRun(const std::string& run_id, int64_t run_start_epoch_ms) {
    std::lock_guard<std::mutex> lk(mtx_);
    active_run_id_ = run_id;
    run_start_epoch_ms_ = run_start_epoch_ms;
}

void SampleAggregator::clearActiveRun() {
    std::lock_guard<std::mutex> lk(mtx_);
    active_run_id_.clear();
    run_start_epoch_ms_ = 0;
}

void SampleAggregator::onNodeSampleBatch(const std::string& node_name, const nlohmann::json& payload) {
    if (!payload.contains("samples") || !payload["samples"].is_array()) return;

    std::string cur_run;
    int64_t start_ms = 0;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        cur_run = active_run_id_;
        start_ms = run_start_epoch_ms_;
    }

    std::vector<nlohmann::json> normalized;
    for (auto item : payload["samples"]) {
        if (!item.is_object()) continue;
        std::string rid = item.value("run_id", cur_run);
        if (rid.empty()) rid = cur_run;
        if (rid.empty()) continue;

        int64_t ts = item.value("timestamp_ms", nowEpochMs());
        int64_t elapsed = (start_ms > 0 && ts >= start_ms) ? (ts - start_ms) : 0;
        item["run_id"] = rid;
        item["node_name"] = item.value("node_name", node_name);
        item["elapsed_run_ms"] = elapsed;
        normalized.push_back(std::move(item));
    }

    if (normalized.empty()) return;

    store_.insertSampleBatch(normalized);
    ws_server_.broadcastEvent("sample_batch", {
        {"node_name", node_name},
        {"samples", normalized}
    });
}

}  // namespace thesis
