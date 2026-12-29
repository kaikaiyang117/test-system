#pragma once

#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"

namespace thesis {

struct ResolvedResourceDecl {
    ResourceKind kind = ResourceKind::Attribute;
    std::string canonical_path;
    std::string name;
    std::string subtree_id;
    std::string service_name;
    std::string mount_root_path;

    // Attribute fields
    std::string data_type = "String";
    nlohmann::json default_value = "";
    bool read_only = true;

    // DataTable fields
    int row_limit = 60;
    std::vector<std::pair<std::string, std::string>> columns;

    // Command fields
    std::string description;
    int timeout_ms = 0;
    std::string side_effect = "idempotent";
    std::vector<std::string> lock_prefixes;
    nlohmann::json precondition = nlohmann::json::object();
    std::vector<CommandParamDef> params;

    // Middleware-neutral protocol/driver binding
    nlohmann::json binding = nlohmann::json::object();
};

struct DescriptorLoadReport {
    bool ok = true;
    bool has_two_level_descriptors = false;
    std::vector<std::string> errors;
    std::vector<std::string> loaded_subtree_files;
    std::vector<ResolvedResourceDecl> resources;
    std::unordered_map<std::string, std::string> service_to_subtree_path;
};

class ResourceDescriptorLoader {
public:
    static bool hasTwoLevelDescriptors(const nlohmann::json& node_cfg);

    static DescriptorLoadReport loadAndValidate(
        const nlohmann::json& node_cfg,
        const std::string& config_file_path = "",
        const std::unordered_set<std::string>& allowed_handlers = {});

    static bool mountValidatedResources(
        const DescriptorLoadReport& report,
        ResourceTree& tree,
        const std::function<CommandHandler(const ResolvedResourceDecl&)>& command_binder = nullptr,
        std::string* err_out = nullptr);
};

}  // namespace thesis
