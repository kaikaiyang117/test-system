#include "center/sample_aggregator.hpp"
#include <algorithm>
#include <cmath>
#include "common/time_utils.hpp"

namespace thesis {

SampleAggregator::SampleAggregator(SqliteStore& store,
                                   WsPushServer& ws_server,
                                   const GlobalResourceTree* global_tree)
    : store_(store), ws_server_(ws_server), global_tree_(global_tree) {}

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

    const int64_t default_offset_ms = global_tree_
        ? static_cast<int64_t>(std::llround(global_tree_->getNodeClockOffsetMs(node_name)))
        : 0;

    std::vector<nlohmann::json> normalized;
    for (auto item : payload["samples"]) {
        if (!item.is_object()) continue;
        std::string rid = item.value("run_id", cur_run);
        if (rid.empty()) rid = cur_run;
        if (rid.empty()) continue;

        const std::string sample_node = item.value("node_name", node_name);
        const int64_t theta_ms = (sample_node == node_name || !global_tree_)
            ? default_offset_ms
            : static_cast<int64_t>(std::llround(global_tree_->getNodeClockOffsetMs(sample_node)));

        const bool has_node_ts = item.contains("timestamp_ms") && item["timestamp_ms"].is_number();
        const int64_t raw_ts = has_node_ts ? item["timestamp_ms"].get<int64_t>() : nowEpochMs();
        const int64_t center_ts = has_node_ts ? (raw_ts - theta_ms) : raw_ts;
        const int64_t elapsed = (start_ms > 0 && center_ts >= start_ms) ? (center_ts - start_ms) : 0;

        item["run_id"] = rid;
        item["node_name"] = sample_node;
        item["raw_node_timestamp_ms"] = raw_ts;
        item["clock_offset_ms"] = theta_ms;
        item["timestamp_ms"] = center_ts;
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
