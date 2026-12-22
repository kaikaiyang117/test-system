#include "center/global_resource_tree.hpp"
#include <sstream>
#include "common/resource_tree.hpp"
#include "common/time_utils.hpp"

namespace thesis {

void GlobalResourceTree::loadClusterConfig(const nlohmann::json& cluster_cfg) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    raw_cluster_cfg_ = cluster_cfg;
    ordered_names_.clear();
    nodes_.clear();
    if (cluster_cfg.contains("nodes") && cluster_cfg["nodes"].is_array()) {
        for (const auto& item : cluster_cfg["nodes"]) {
            ManagedNodeEntry entry;
            entry.config = item;
            entry.name = item.value("name", "");
            entry.slug = item.value("slug", "");
            entry.type = item.value("type", "RPI");
            entry.role = item.value("role", "");
            entry.ip = item.value("ip", "127.0.0.1");
            if (!entry.name.empty()) {
                ordered_names_.push_back(entry.name);
                nodes_[entry.name] = std::move(entry);
            }
        }
    }
}

void GlobalResourceTree::onNodeRegistered(const std::string& node_name,
                                          const std::string& remote_endpoint,
                                          const nlohmann::json& payload) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto& entry = nodes_[node_name];
    if (entry.name.empty()) {
        entry.name = node_name;
        entry.type = payload.value("type", "RPI");
        entry.role = payload.value("role", "");
        entry.ip = payload.value("ip", "127.0.0.1");
        ordered_names_.push_back(node_name);
    }
    entry.online = true;
    entry.remote_endpoint = remote_endpoint;
    entry.last_heartbeat_ms = nowEpochMs();
    if (payload.contains("tree") && payload["tree"].is_object()) {
        entry.subtree = payload["tree"];
    }
    if (payload.contains("host_metrics") && payload["host_metrics"].is_object()) {
        entry.host_metrics = payload["host_metrics"];
    }
}

void GlobalResourceTree::onNodeHeartbeat(const std::string& node_name,
                                         const nlohmann::json& payload) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end()) return;
    it->second.online = true;
    it->second.last_heartbeat_ms = nowEpochMs();
    if (payload.contains("tree") && payload["tree"].is_object()) {
        it->second.subtree = payload["tree"];
    }
    if (payload.contains("host_metrics") && payload["host_metrics"].is_object()) {
        it->second.host_metrics = payload["host_metrics"];
    }
}

void GlobalResourceTree::onNodeDisconnected(const std::string& node_name) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it != nodes_.end()) {
        it->second.online = false;
    }
}

void GlobalResourceTree::checkHeartbeatTimeouts(int64_t timeout_ms) {
    const int64_t now = nowEpochMs();
    std::unique_lock<std::shared_mutex> lk(mtx_);
    for (auto& [_, entry] : nodes_) {
        if (entry.online && entry.last_heartbeat_ms > 0 && (now - entry.last_heartbeat_ms) > timeout_ms) {
            entry.online = false;
        }
    }
}

bool GlobalResourceTree::hasNodeConfigured(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    return nodes_.find(node_name) != nodes_.end();
}

bool GlobalResourceTree::isNodeOnline(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    return it != nodes_.end() && it->second.online;
}

nlohmann::json GlobalResourceTree::getNodesStatusJson() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& name : ordered_names_) {
        const auto& e = nodes_.at(name);
        arr.push_back({
            {"name", e.name},
            {"slug", e.slug},
            {"ip", e.ip},
            {"type", e.type},
            {"role", e.role},
            {"online", e.online},
            {"last_heartbeat_ms", e.last_heartbeat_ms},
            {"remote_endpoint", e.remote_endpoint},
            {"host_metrics", e.host_metrics},
            {"config", e.config}
        });
    }
    return arr;
}

nlohmann::json GlobalResourceTree::getNodeTreeJson(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end() || it->second.subtree.empty()) {
        return {
            {"resourceName", node_name},
            {"name", node_name},
            {"path", "/root/" + node_name},
            {"resourceType", "ResourceObject"},
            {"children", nlohmann::json::array()}
        };
    }
    return it->second.subtree;
}

nlohmann::json GlobalResourceTree::getGlobalTreeJson() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    nlohmann::json children = nlohmann::json::array();
    for (const auto& name : ordered_names_) {
        const auto& e = nodes_.at(name);
        if (!e.subtree.empty() && e.subtree.contains("children") && e.subtree["children"].is_array() &&
            !e.subtree["children"].empty()) {
            // Each node's local root has /root/<节点名> as its first child
            for (const auto& ch : e.subtree["children"]) {
                children.push_back(ch);
            }
        } else {
            children.push_back({
                {"resourceName", e.name},
                {"name", e.name},
                {"path", "/root/" + e.name},
                {"platform", e.name},
                {"resourceType", "ResourceObject"},
                {"children", nlohmann::json::array()}
            });
        }
    }
    return {
        {"resourceName", "root"},
        {"name", "root"},
        {"path", "/root"},
        {"resourceType", "ResourceObject"},
        {"children", std::move(children)}
    };
}

nlohmann::json GlobalResourceTree::getClusterConfigJson() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    return raw_cluster_cfg_;
}

std::optional<nlohmann::json> GlobalResourceTree::readGlobalValue(const std::string& query) const {
    // Extract /root/<节点名>/...
    std::string q = query;
    if (q.rfind("/root/", 0) == 0) {
        std::string rest = q.substr(6);
        auto slash = rest.find('/');
        std::string node_name = (slash == std::string::npos) ? rest : rest.substr(0, slash);
        std::shared_lock<std::shared_mutex> lk(mtx_);
        auto it = nodes_.find(node_name);
        if (it == nodes_.end() || it->second.subtree.empty()) return std::nullopt;
        return ResourceTree::queryFrontendTreeJson(it->second.subtree, q);
    }
    nlohmann::json global_tree = getGlobalTreeJson();
    return ResourceTree::queryFrontendTreeJson(global_tree, q);
}

std::vector<std::string> GlobalResourceTree::listConfiguredNodeNames() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    return ordered_names_;
}

}  // namespace thesis
