#pragma once

#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace thesis {

struct CommandTraceRecord {
    std::string trace_id;
    std::string node_name;
    std::string resource_path;
    std::string command_name;
    nlohmann::json params = nlohmann::json::object();
    nlohmann::json output = nlohmann::json::object();
    int64_t start_epoch_ms = 0;
    int64_t end_epoch_ms = 0;
    double duration_ms = 0.0;
    bool ok = false;
    std::string message;

    nlohmann::json toJson() const {
        return {
            {"trace_id", trace_id},
            {"node_name", node_name},
            {"resource_path", resource_path},
            {"command_name", command_name},
            {"params", params},
            {"output", output},
            {"start_epoch_ms", start_epoch_ms},
            {"end_epoch_ms", end_epoch_ms},
            {"duration_ms", duration_ms},
            {"ok", ok},
            {"message", message},
            // Frontend CallHistoryRecord compatibility fields
            {"timestamp", start_epoch_ms},
            {"methodName", command_name},
            {"agentPath", resource_path},
            {"agentName", node_name},
            {"inputs", nlohmann::json::array({{{"value", params.dump()}}})},
            {"outputs", nlohmann::json::array({{{"value", message.empty() ? output.dump() : message}}})},
            {"success", ok}
        };
    }
};

class CommandHistoryBuffer {
public:
    explicit CommandHistoryBuffer(std::size_t max_entries = 600) : max_entries_(max_entries) {}

    void record(CommandTraceRecord rec) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (records_.size() >= max_entries_) {
            records_.pop_front();
        }
        records_.push_back(std::move(rec));
    }

    std::vector<CommandTraceRecord> query(const std::string& path_prefix = "", std::size_t limit = 50) const {
        std::lock_guard<std::mutex> lk(mtx_);
        std::vector<CommandTraceRecord> out;
        for (auto it = records_.rbegin(); it != records_.rend() && out.size() < limit; ++it) {
            if (path_prefix.empty() || it->resource_path.rfind(path_prefix, 0) == 0 ||
                it->node_name == path_prefix) {
                out.push_back(*it);
            }
        }
        return out;
    }

private:
    std::size_t max_entries_;
    mutable std::mutex mtx_;
    std::deque<CommandTraceRecord> records_;
};

}  // namespace thesis
