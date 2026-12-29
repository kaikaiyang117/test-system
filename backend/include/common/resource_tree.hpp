#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/command_timer.hpp"
#include "common/path_lock_manager.hpp"

namespace thesis {

enum class ResourceKind {
    ResourceObject,
    Attribute,
    DataTable,
    Command
};

inline std::string resourceKindToString(ResourceKind k) {
    switch (k) {
        case ResourceKind::ResourceObject: return "ResourceObject";
        case ResourceKind::Attribute:      return "Attribute";
        case ResourceKind::DataTable:      return "DataTable";
        case ResourceKind::Command:        return "Command";
    }
    return "ResourceObject";
}

struct CommandParamDef {
    std::string name;
    std::string type;
    nlohmann::json default_value = nullptr;
    std::string description;
};

struct CommandResult {
    bool ok = true;
    std::string message;
    nlohmann::json data = nlohmann::json::object();
    int64_t start_epoch_ms = 0;
    int64_t end_epoch_ms = 0;
    double duration_ms = 0.0;

    nlohmann::json toJson() const {
        return {
            {"ok", ok},
            {"message", message},
            {"data", data},
            {"start_epoch_ms", start_epoch_ms},
            {"end_epoch_ms", end_epoch_ms},
            {"duration_ms", duration_ms}
        };
    }
};

using AttributeGetter = std::function<nlohmann::json()>;
using CommandHandler = std::function<CommandResult(const nlohmann::json& args)>;
using LockPrefixResolver = std::function<std::vector<std::string>(const nlohmann::json& args)>;

struct DataTableRowEntry {
    uint64_t cursor = 0;
    int64_t source_timestamp_ms = 0;
    int64_t collect_timestamp_ms = 0;
    nlohmann::json row;
};

struct ResourceNode {
    using Ptr = std::shared_ptr<ResourceNode>;

    std::string name;
    std::string path;
    ResourceKind kind = ResourceKind::ResourceObject;

    // Attribute fields
    std::string data_type = "String";
    nlohmann::json value = "";
    bool read_only = true;
    AttributeGetter getter;
    int64_t updated_epoch_ms = 0;

    // DataTable fields
    std::vector<std::pair<std::string, std::string>> columns;
    std::vector<nlohmann::json> rows;
    uint64_t next_row_cursor = 1;
    std::vector<DataTableRowEntry> row_entries;

    // Command fields
    std::vector<CommandParamDef> params;
    std::string description;
    std::string exec_status = "Idle";
    CommandHandler handler;
    std::vector<std::string> lock_prefixes;
    LockPrefixResolver lock_resolver;
    int timeout_ms = 0;
    std::string side_effect = "idempotent";
    nlohmann::json precondition = nlohmann::json::object();

    // Object children (ordered)
    std::vector<Ptr> children;
};

class ResourceTree {
public:
    explicit ResourceTree(std::string owner_node = "");

    void setOwnerNode(const std::string& owner_node);
    const std::string& ownerNode() const { return owner_node_; }

    ResourceNode::Ptr ensureObject(const std::string& path);

    void registerAttribute(const std::string& path,
                           const std::string& data_type,
                           const nlohmann::json& initial_value,
                           bool read_only = true,
                           AttributeGetter getter = nullptr);

    bool setAttributeValue(const std::string& path, const nlohmann::json& val);
    std::optional<nlohmann::json> getAttributeValue(const std::string& path, bool invoke_getter = false);

    void registerDataTable(const std::string& path,
                           const std::vector<std::pair<std::string, std::string>>& columns);

    bool setDataTableRows(const std::string& path, const std::vector<nlohmann::json>& rows);
    bool appendDataTableRow(const std::string& path, const nlohmann::json& row, std::size_t max_rows = 200);
    std::vector<nlohmann::json> getDataTableRows(const std::string& path) const;
    bool hasDataTable(const std::string& path) const;
    uint64_t getDataTableLatestCursor(const std::string& path) const;
    std::vector<nlohmann::json> getDataTableRowsSinceCursor(const std::string& path,
                                                            uint64_t after_cursor,
                                                            uint64_t* out_latest_cursor = nullptr) const;
    nlohmann::json querySingleTableJson(const std::string& path,
                                        std::size_t limit = 100,
                                        uint64_t after_cursor = 0) const;

    void registerCommand(const std::string& path,
                         const std::vector<CommandParamDef>& params,
                         CommandHandler handler,
                         const std::string& description = "");

    void registerCommand(const std::string& path,
                         const std::vector<CommandParamDef>& params,
                         CommandHandler handler,
                         const std::string& description,
                         const std::vector<std::string>& lock_prefixes,
                         int timeout_ms = 0,
                         const std::string& side_effect = "idempotent",
                         const nlohmann::json& precondition = nlohmann::json::object());

    static std::string canonicalizeGlobalPath(const std::string& raw);
    static bool isReadOnlySutPath(const std::string& canonical_path);
    std::string resolveLocalPath(const std::string& raw) const;

    bool setCommandTimeoutMs(const std::string& path, int timeout_ms);
    bool setCommandLockResolver(const std::string& path, LockPrefixResolver resolver);
    bool removeSubtree(const std::string& path);

    CommandResult invokeCommand(const std::string& path,
                                const nlohmann::json& args = nlohmann::json::object(),
                                bool controlled_read_only = false,
                                bool lock_already_held = false);

    void refreshDynamicAttributes();

    // Supports:
    //   /root/节点/分组/属性
    //   /root/节点/分组/数据表.#rowCount
    //   /root/节点/分组/数据表[0].列名
    //   /root/节点/分组/数据表[键列=匹配值].目标列
    std::optional<nlohmann::json> readValueByQuery(const std::string& query) const;

    nlohmann::json toFrontendJson(const std::string& subtree_path = "/root",
                                  bool include_table_rows = true) const;
    std::vector<std::string> listAllPaths() const;

    CommandHistoryBuffer& history() { return history_; }
    const CommandHistoryBuffer& history() const { return history_; }

    PathLockManager& lockManager() { return lock_mgr_; }
    const PathLockManager& lockManager() const { return lock_mgr_; }

    static std::optional<nlohmann::json> queryFrontendTreeJson(const nlohmann::json& tree_json,
                                                               const std::string& query);

private:
    void ensureExecHistoryTableLocked();
    void appendExecHistoryRow(const std::string& cmd_name,
                              const std::string& cmd_path,
                              const std::string& side_effect,
                              int64_t start_ms,
                              int64_t end_ms,
                              double dur_ms,
                              bool ok,
                              const std::string& msg);
    std::optional<nlohmann::json> readValueUnlocked(const std::string& canonical_query) const;
    static std::vector<std::string> splitPath(const std::string& path);
    static nlohmann::json serializeNodeToFrontend(const ResourceNode::Ptr& node,
                                                  const std::string& owner,
                                                  bool include_table_rows = true);

    std::string owner_node_;
    mutable std::shared_mutex mtx_;
    ResourceNode::Ptr root_;
    std::unordered_map<std::string, ResourceNode::Ptr> index_;
    CommandHistoryBuffer history_;
    PathLockManager lock_mgr_;
};

}  // namespace thesis
