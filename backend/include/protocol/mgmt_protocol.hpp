#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <nlohmann/json.hpp>

namespace thesis::proto {

// Node -> Center
constexpr const char* MSG_REGISTER_NODE        = "REGISTER_NODE";
constexpr const char* MSG_HEARTBEAT            = "HEARTBEAT";
constexpr const char* MSG_SAMPLE_BATCH         = "SAMPLE_BATCH";
constexpr const char* MSG_STEP_RESULT          = "STEP_RESULT";
constexpr const char* MSG_CMD_RESULT           = "CMD_RESULT";
constexpr const char* MSG_PONG                 = "PONG";
constexpr const char* MSG_LOAD_SHARD_ACK       = "LOAD_SHARD_ACK";
constexpr const char* MSG_EVENT_READY_NOTIFY   = "EVENT_READY_NOTIFY";
constexpr const char* MSG_CANCEL_SHARD_ACK     = "CANCEL_SHARD_ACK";
constexpr const char* MSG_TABLE_DELTA_BATCH    = "TABLE_DELTA_BATCH";
constexpr const char* MSG_QUERY_TABLE_ROWS_ACK = "QUERY_TABLE_ROWS_ACK";

// Center -> Node
constexpr const char* MSG_REGISTER_ACK         = "REGISTER_ACK";
constexpr const char* MSG_HEARTBEAT_ACK        = "HEARTBEAT_ACK";
constexpr const char* MSG_EXEC_STEPS           = "EXEC_STEPS";
constexpr const char* MSG_FORWARD_MANUAL       = "FORWARD_MANUAL_CMD";
constexpr const char* MSG_CONFIG_SAMPLING      = "CONFIGURE_SAMPLING";
constexpr const char* MSG_CANCEL_TASK          = "CANCEL_TASK";
constexpr const char* MSG_PING                 = "PING";
constexpr const char* MSG_LOAD_SHARD           = "LOAD_SHARD";
constexpr const char* MSG_START_REF_TIME       = "START_REF_TIME";
constexpr const char* MSG_CANCEL_SHARD         = "CANCEL_SHARD";
constexpr const char* MSG_TABLE_WINDOW_CTRL    = "TABLE_WINDOW_CTRL";
constexpr const char* MSG_QUERY_TABLE_ROWS     = "QUERY_TABLE_ROWS";

nlohmann::json makeEnvelope(const std::string& type,
                            const std::string& node_name,
                            const nlohmann::json& payload,
                            const std::string& req_id = "");

bool sendFrame(int sock_fd, const nlohmann::json& msg, std::mutex& write_mtx);
bool recvFrame(int sock_fd, nlohmann::json& out_msg);

}  // namespace thesis::proto
