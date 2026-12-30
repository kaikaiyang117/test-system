#include "node/table_window_subscriber.hpp"
#include <algorithm>
#include <chrono>
#include "common/logger.hpp"
#include "common/time_utils.hpp"
#include "protocol/mgmt_protocol.hpp"

namespace thesis {

TableWindowSubscriber::TableWindowSubscriber(const std::string& node_name,
                                             ResourceTree& tree,
                                             NodeTcpClient& tcp_client)
    : node_name_(node_name), tree_(tree), tcp_client_(tcp_client) {}

TableWindowSubscriber::~TableWindowSubscriber() {
    stop();
}

void TableWindowSubscriber::start() {
    if (running_.exchange(true)) return;
    worker_ = std::thread(&TableWindowSubscriber::pollLoop, this);
}

void TableWindowSubscriber::stop() {
    if (!running_.exchange(false)) return;
    stopAllForRun();
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
}

bool TableWindowSubscriber::collectSubscriptionDeltaLocked(ActiveSubscription& sub,
                                                           PendingDeltaBatch& out_batch) {
    uint64_t latest_cursor = sub.last_cursor;
    auto new_rows = tree_.getDataTableRowsSinceCursor(sub.table_path, sub.last_cursor, &latest_cursor);
    // An empty delta says nothing about the table contents. Sample only queries
    // needed by anchored assertions, including empty tables and missing cells.
    for (const auto& query : sub.queries) {
        auto val = tree_.readValueByQuery(query);
        out_batch.samples.push_back({
            {"run_id", sub.run_id}, {"stage", sub.stage}, {"node_name", node_name_},
            {"metric_path", query}, {"timestamp_ms", nowEpochMs()},
            {"value_text", val ? val->dump() : "null"},
            {"numeric_value", val && val->is_number() ? *val : nlohmann::json(nullptr)}
        });
    }
    if (new_rows.empty() && out_batch.samples.empty()) return false;
    if (!new_rows.empty()) sub.last_cursor = new_rows.back().value("cursor", latest_cursor);
    out_batch.stage = sub.stage;
    out_batch.run_id = sub.run_id;
    out_batch.sub_id = sub.sub_id;
    out_batch.snapshot_seq = sub.snapshot_seq;
    out_batch.table_path = sub.table_path;
    out_batch.rows = std::move(new_rows);
    return true;
}

void TableWindowSubscriber::sendDeltaBatches(const std::vector<PendingDeltaBatch>& batches) {
    if (batches.empty() || !tcp_client_.isConnected()) return;
    for (const auto& b : batches) {
        if (!b.samples.empty()) {
            tcp_client_.sendUplink(proto::MSG_SAMPLE_BATCH, {
                {"run_id", b.run_id}, {"stage", b.stage}, {"node_name", node_name_}, {"samples", b.samples}
            });
        }
        const std::size_t total = b.rows.size();
        for (std::size_t offset = 0; offset < total; offset += kMaxRowsPerFrame) {
            const std::size_t count = std::min(kMaxRowsPerFrame, total - offset);
            nlohmann::json chunk = nlohmann::json::array();
            for (std::size_t i = 0; i < count; ++i) {
                chunk.push_back(b.rows[offset + i]);
            }
            nlohmann::json payload = {
                {"run_id", b.run_id},
                {"sub_id", b.sub_id},
                {"snapshot_seq", b.snapshot_seq},
                {"node_name", node_name_},
                {"table_path", b.table_path},
                {"rows", std::move(chunk)}
            };
            tcp_client_.sendUplink(proto::MSG_TABLE_DELTA_BATCH, payload);
        }
    }
}

nlohmann::json TableWindowSubscriber::handleControl(const nlohmann::json& payload) {
    const std::string run_id = payload.value("run_id", "");
    const std::string sub_id = payload.value("sub_id", "");
    const int snapshot_seq = payload.value("snapshot_seq", 1);
    const std::string raw_path = payload.value("table_path", "");
    const std::string table_path = raw_path.empty() ? "" : tree_.resolveLocalPath(raw_path);
    const bool enable = payload.value("enable", true);
    const int64_t from_cursor = payload.value("from_cursor", int64_t{-1});
    const int poll_interval_ms = std::clamp(payload.value("poll_interval_ms", 100), 10, 5000);
    const std::string key = run_id + ":" + sub_id;

    if (enable) {
        const int64_t src_now = tcp_client_.calibratedReferenceEpochMs();
        if (table_path.empty() || !tree_.hasDataTable(table_path)) {
            const std::string err_msg = "数据表路径不存在: " + raw_path;
            tcp_client_.sendUplink(proto::MSG_EVENT_READY_NOTIFY, {
                {"run_id", run_id},
                {"event_id", sub_id + ".ready"},
                {"sub_id", sub_id},
                {"node_name", node_name_},
                {"source_epoch_ms", src_now},
                {"ok", false},
                {"detail", err_msg}
            });
            return {
                {"ok", false},
                {"sub_id", sub_id},
                {"message", err_msg}
            };
        }

        const uint64_t start_cursor = (from_cursor >= 0)
            ? static_cast<uint64_t>(from_cursor)
            : tree_.getDataTableLatestCursor(table_path);

        {
            std::lock_guard<std::mutex> lk(mtx_);
            ActiveSubscription sub;
            sub.key = key;
            sub.run_id = run_id;
            sub.sub_id = sub_id;
            sub.snapshot_seq = snapshot_seq;
            sub.table_path = table_path;
            sub.stage = payload.value("stage", "");
            sub.queries = payload.value("queries", std::vector<std::string>{});
            sub.last_cursor = start_cursor;
            sub.poll_interval_ms = poll_interval_ms;
            sub.next_poll_steady_ms = nowSteadyMs();
            active_subs_[key] = std::move(sub);
        }
        cv_.notify_all();

        tcp_client_.sendUplink(proto::MSG_EVENT_READY_NOTIFY, {
            {"run_id", run_id},
            {"event_id", sub_id + ".ready"},
            {"sub_id", sub_id},
            {"node_name", node_name_},
            {"table_path", table_path},
            {"snapshot_seq", snapshot_seq},
            {"start_cursor", start_cursor},
            {"source_epoch_ms", src_now},
            {"ok", true},
            {"detail", "数据表窗口订阅已就绪"}
        });

        LOG_INFO("TableWindowSubscriber:" + node_name_,
                 "数据表观测窗口已开启: sub=" + sub_id + ", path=" + table_path +
                 ", start_cursor=" + std::to_string(start_cursor) +
                 ", poll=" + std::to_string(poll_interval_ms) + "ms");

        return {
            {"ok", true},
            {"sub_id", sub_id},
            {"start_cursor", start_cursor},
            {"ready_epoch_ms", src_now}
        };
    }

    // enable == false: refresh once and flush tail rows before removing subscription
    if (pre_poll_refresh_) {
        try {
            pre_poll_refresh_();
        } catch (...) {
        }
    }

    std::vector<PendingDeltaBatch> final_batches;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = active_subs_.find(key);
        if (it != active_subs_.end()) {
            PendingDeltaBatch batch;
            if (collectSubscriptionDeltaLocked(it->second, batch)) {
                final_batches.push_back(std::move(batch));
            }
            active_subs_.erase(it);
        } else if (!sub_id.empty()) {
            for (auto sit = active_subs_.begin(); sit != active_subs_.end(); ) {
                if (sit->second.sub_id == sub_id && (run_id.empty() || sit->second.run_id == run_id)) {
                    PendingDeltaBatch batch;
                    if (collectSubscriptionDeltaLocked(sit->second, batch)) {
                        final_batches.push_back(std::move(batch));
                    }
                    sit = active_subs_.erase(sit);
                } else {
                    ++sit;
                }
            }
        }
    }
    sendDeltaBatches(final_batches);

    return {
        {"ok", true},
        {"sub_id", sub_id},
        {"stopped", true}
    };
}

void TableWindowSubscriber::stopAllForRun(const std::string& run_id) {
    bool has_any = false;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        has_any = !active_subs_.empty();
    }
    if (!has_any) return;

    if (pre_poll_refresh_) {
        try {
            pre_poll_refresh_();
        } catch (...) {
        }
    }

    std::vector<PendingDeltaBatch> final_batches;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        for (auto it = active_subs_.begin(); it != active_subs_.end(); ) {
            if (run_id.empty() || it->second.run_id == run_id) {
                PendingDeltaBatch batch;
                if (collectSubscriptionDeltaLocked(it->second, batch)) {
                    final_batches.push_back(std::move(batch));
                }
                it = active_subs_.erase(it);
            } else {
                ++it;
            }
        }
    }
    sendDeltaBatches(final_batches);
}

void TableWindowSubscriber::pollLoop() {
    while (running_.load(std::memory_order_acquire)) {
        bool any_due = false;
        int wait_ms = 50;
        {
            std::unique_lock<std::mutex> lk(mtx_);
            if (active_subs_.empty()) {
                cv_.wait(lk, [this]() {
                    return !running_.load(std::memory_order_acquire) || !active_subs_.empty();
                });
            }
            if (!running_.load(std::memory_order_acquire)) break;
            if (active_subs_.empty()) continue;

            const int64_t now_st = nowSteadyMs();
            int64_t min_remaining_ms = 50;
            for (const auto& [_, sub] : active_subs_) {
                if (now_st >= sub.next_poll_steady_ms) {
                    any_due = true;
                    min_remaining_ms = 0;
                    break;
                }
                min_remaining_ms = std::min<int64_t>(min_remaining_ms, sub.next_poll_steady_ms - now_st);
            }
            wait_ms = static_cast<int>(std::clamp<int64_t>(min_remaining_ms, 1, 50));
            if (!any_due) {
                cv_.wait_for(lk, std::chrono::milliseconds(wait_ms));
                continue;
            }
        }

        if (!running_.load(std::memory_order_acquire)) break;

        if (pre_poll_refresh_) {
            try {
                pre_poll_refresh_();
            } catch (...) {
            }
        }

        std::vector<PendingDeltaBatch> due_batches;
        int next_sleep_ms = 50;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            const int64_t now_st = nowSteadyMs();
            int64_t min_rem = 50;
            for (auto& [_, sub] : active_subs_) {
                if (now_st >= sub.next_poll_steady_ms) {
                    PendingDeltaBatch batch;
                    if (collectSubscriptionDeltaLocked(sub, batch)) {
                        due_batches.push_back(std::move(batch));
                    }
                    sub.next_poll_steady_ms = now_st + sub.poll_interval_ms;
                }
                min_rem = std::min<int64_t>(min_rem, std::max<int64_t>(1, sub.next_poll_steady_ms - now_st));
            }
            next_sleep_ms = static_cast<int>(std::clamp<int64_t>(min_rem, 1, 50));
        }

        sendDeltaBatches(due_batches);

        {
            std::unique_lock<std::mutex> lk(mtx_);
            if (!running_.load(std::memory_order_acquire)) break;
            if (!active_subs_.empty()) {
                cv_.wait_for(lk, std::chrono::milliseconds(next_sleep_ms));
            }
        }
    }
}

}  // namespace thesis
