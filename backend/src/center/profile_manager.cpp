#include "center/profile_manager.hpp"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <unordered_map>
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace fs = std::filesystem;

namespace thesis {

namespace {

bool readJsonFile(const fs::path& p, nlohmann::json& out, std::string* err_out) {
    std::ifstream ifs(p);
    if (!ifs.is_open()) {
        if (err_out) *err_out = "无法打开配置文件: " + p.string();
        return false;
    }
    try {
        out = nlohmann::json::parse(ifs);
        return true;
    } catch (const std::exception& ex) {
        if (err_out) *err_out = "解析 JSON 失败 (" + p.string() + "): " + ex.what();
        return false;
    }
}

bool writeJsonFile(const fs::path& p, const nlohmann::json& doc, std::string* err_out) {
    std::error_code ec;
    if (p.has_parent_path()) {
        fs::create_directories(p.parent_path(), ec);
    }
    const fs::path tmp = p.string() + ".tmp";
    {
        std::ofstream ofs(tmp);
        if (!ofs.is_open()) {
            if (err_out) *err_out = "无法写入配置文件: " + p.string();
            return false;
        }
        ofs << doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) << "\n";
        if (!ofs.good()) {
            if (err_out) *err_out = "写入配置文件失败: " + p.string();
            return false;
        }
    }
    fs::rename(tmp, p, ec);
    if (ec) {
        fs::copy_file(tmp, p, fs::copy_options::overwrite_existing, ec);
        std::error_code rm_ec;
        fs::remove(tmp, rm_ec);
        if (ec) {
            if (err_out) *err_out = "保存配置文件失败: " + p.string() + " (" + ec.message() + ")";
            return false;
        }
    }
    return true;
}

}  // namespace

bool ProfileManager::isSafeIdentifier(const std::string& s) {
    if (s.empty() || s.size() > 64) return false;
    for (char c : s) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-')) {
            return false;
        }
    }
    return true;
}

bool ProfileManager::resolveSafeRepoPathLocked(const std::string& rel_or_abs,
                                               std::string& abs_out,
                                               std::string* err_out) const {
    if (rel_or_abs.empty()) {
        if (err_out) *err_out = "配置路径不能为空";
        return false;
    }
    fs::path raw_p(rel_or_abs);
    for (const auto& part : raw_p) {
        if (part == "..") {
            if (err_out) *err_out = "非法路径（禁止包含 .. 路径穿越）: " + rel_or_abs;
            return false;
        }
    }
    std::error_code ec;
    const fs::path root_norm = fs::weakly_canonical(fs::path(repo_root_), ec);
    const fs::path combined = raw_p.is_absolute() ? raw_p : (fs::path(repo_root_) / raw_p);
    const fs::path target_norm = fs::weakly_canonical(combined, ec);
    if (ec) {
        if (err_out) *err_out = "无法规范化路径: " + rel_or_abs;
        return false;
    }
    const std::string root_str = root_norm.string();
    const std::string target_str = target_norm.string();
    if (!standalone_mode_ && !root_str.empty()) {
        if (target_str != root_str &&
            target_str.rfind(root_str + "/", 0) != 0) {
            if (err_out) *err_out = "配置路径越出工程根目录边界: " + rel_or_abs;
            return false;
        }
    }
    abs_out = target_str;
    return true;
}

bool ProfileManager::loadMergedClusterConfigLocked(const ClusterProfileEntry& prof,
                                                   nlohmann::json& merged_cluster_out,
                                                   nlohmann::json* full_nodes_out,
                                                   std::string* err_out) const {
    std::string cluster_abs;
    if (!resolveSafeRepoPathLocked(prof.cluster_config, cluster_abs, err_out)) {
        return false;
    }
    nlohmann::json cluster_cfg;
    if (!readJsonFile(cluster_abs, cluster_cfg, err_out)) {
        return false;
    }

    std::string nodes_dir_abs;
    const bool has_nodes_dir =
        !prof.nodes_dir.empty() && resolveSafeRepoPathLocked(prof.nodes_dir, nodes_dir_abs, nullptr);

    nlohmann::json merged_nodes = nlohmann::json::array();
    if (cluster_cfg.contains("nodes") && cluster_cfg["nodes"].is_array()) {
        for (const auto& item : cluster_cfg["nodes"]) {
            if (!item.is_object()) continue;
            nlohmann::json merged_item = item;
            const std::string slug = item.value("slug", "");
            if (has_nodes_dir && isSafeIdentifier(slug)) {
                fs::path node_file = fs::path(nodes_dir_abs) / (slug + ".json");
                std::error_code ec;
                if (fs::exists(node_file, ec)) {
                    nlohmann::json file_doc;
                    if (readJsonFile(node_file, file_doc, nullptr) && file_doc.is_object()) {
                        nlohmann::json combined = file_doc;
                        for (auto it = item.begin(); it != item.end(); ++it) {
                            combined[it.key()] = it.value();
                        }
                        combined["_node_config_path"] = node_file.string();
                        merged_item = std::move(combined);
                    }
                }
            }
            merged_nodes.push_back(std::move(merged_item));
        }
    }
    cluster_cfg["nodes"] = merged_nodes;
    cluster_cfg["profile_id"] = prof.id;
    cluster_cfg["profile_name"] = prof.name;
    merged_cluster_out = std::move(cluster_cfg);
    if (full_nodes_out) {
        *full_nodes_out = std::move(merged_nodes);
    }
    return true;
}

int ProfileManager::countProfileNodesLocked(const ClusterProfileEntry& prof) const {
    std::string cluster_abs;
    if (!resolveSafeRepoPathLocked(prof.cluster_config, cluster_abs, nullptr)) return 0;
    nlohmann::json doc;
    if (!readJsonFile(cluster_abs, doc, nullptr)) return 0;
    if (doc.contains("nodes") && doc["nodes"].is_array()) {
        return static_cast<int>(doc["nodes"].size());
    }
    return 0;
}

nlohmann::json ProfileManager::profileToMetaJsonLocked(const ClusterProfileEntry& p) const {
    return {
        {"id", p.id},
        {"name", p.name},
        {"description", p.description},
        {"cluster_config", p.cluster_config},
        {"nodes_dir", p.nodes_dir},
        {"testcase_dir", p.testcase_dir},
        {"node_count", countProfileNodesLocked(p)},
        {"external_tools", p.external_tools.is_array() ? p.external_tools : nlohmann::json::array()},
        {"is_default", p.id == default_profile_id_},
        {"is_active", p.id == active_profile_id_}
    };
}

bool ProfileManager::writeProfilesRegistryLocked(std::string* err_out) const {
    if (standalone_mode_ || profiles_json_path_.empty()) return true;
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& p : profiles_) {
        arr.push_back({
            {"id", p.id},
            {"name", p.name},
            {"description", p.description},
            {"cluster_config", p.cluster_config},
            {"nodes_dir", p.nodes_dir},
            {"testcase_dir", p.testcase_dir},
            {"external_tools", p.external_tools.is_array() ? p.external_tools : nlohmann::json::array()}
        });
    }
    nlohmann::json root = {
        {"default_profile_id", default_profile_id_},
        {"profiles", std::move(arr)}
    };
    return writeJsonFile(profiles_json_path_, root, err_out);
}

bool ProfileManager::initializeFromProfilesFile(const std::string& profiles_json_path,
                                                const std::string& requested_profile_id,
                                                GlobalResourceTree& global_tree,
                                                std::string* err_out) {
    std::lock_guard<std::mutex> lk(mtx_);
    standalone_mode_ = false;
    std::error_code ec;
    fs::path pfile = fs::weakly_canonical(fs::path(profiles_json_path), ec);
    if (ec) pfile = fs::path(profiles_json_path);
    profiles_json_path_ = pfile.string();
    repo_root_ = pfile.parent_path().parent_path().string();

    nlohmann::json doc;
    if (!readJsonFile(pfile, doc, err_out)) {
        return false;
    }

    default_profile_id_ = doc.value("default_profile_id", "");
    profiles_.clear();
    if (doc.contains("profiles") && doc["profiles"].is_array()) {
        for (const auto& item : doc["profiles"]) {
            if (!item.is_object()) continue;
            ClusterProfileEntry e;
            e.id = item.value("id", "");
            if (!isSafeIdentifier(e.id)) continue;
            e.name = item.value("name", e.id);
            e.description = item.value("description", "");
            e.cluster_config = item.value("cluster_config", "");
            e.nodes_dir = item.value("nodes_dir", "");
            e.testcase_dir = item.value("testcase_dir", "testcases");
            if (item.contains("external_tools") && item["external_tools"].is_array()) {
                e.external_tools = item["external_tools"];
            }
            profiles_.push_back(std::move(e));
        }
    }
    if (profiles_.empty()) {
        if (err_out) *err_out = "profiles.json 中未定义任何有效配置档";
        return false;
    }

    const std::string target_id = requested_profile_id.empty() ? default_profile_id_ : requested_profile_id;
    auto it = std::find_if(profiles_.begin(), profiles_.end(), [&](const ClusterProfileEntry& e) {
        return e.id == target_id;
    });
    if (it == profiles_.end()) {
        if (!requested_profile_id.empty()) {
            if (err_out) *err_out = "未找到指定的集群配置档: " + requested_profile_id;
            return false;
        }
        it = profiles_.begin();
    }

    nlohmann::json merged_cluster;
    if (!loadMergedClusterConfigLocked(*it, merged_cluster, nullptr, err_out)) {
        return false;
    }
    std::string tc_abs;
    if (!resolveSafeRepoPathLocked(it->testcase_dir, tc_abs, err_out)) {
        return false;
    }

    active_profile_id_ = it->id;
    active_testcase_dir_ = tc_abs;
    global_tree.setActiveProfileId(active_profile_id_);
    global_tree.loadClusterConfig(merged_cluster);
    LOG_INFO("ProfileManager",
             "已激活被测集群配置档: " + it->id + " (" + it->name + "), testcase_dir=" + active_testcase_dir_);
    return true;
}

bool ProfileManager::initializeStandalone(const std::string& cluster_cfg_path,
                                          const std::string& testcase_dir,
                                          GlobalResourceTree& global_tree,
                                          std::string* err_out) {
    std::lock_guard<std::mutex> lk(mtx_);
    standalone_mode_ = true;
    profiles_json_path_.clear();
    repo_root_ = fs::path(cluster_cfg_path).parent_path().string();

    nlohmann::json cluster_cfg;
    if (!readJsonFile(cluster_cfg_path, cluster_cfg, err_out)) {
        return false;
    }

    fs::path sibling_nodes = fs::path(cluster_cfg_path).parent_path() / "nodes";
    std::error_code nd_ec;
    const bool has_sibling_nodes = fs::exists(sibling_nodes, nd_ec) && fs::is_directory(sibling_nodes, nd_ec);

    ClusterProfileEntry e;
    e.id = "default-cluster";
    e.name = cluster_cfg.value("description", "独立集群工作区");
    e.description = cluster_cfg.value("description", "");
    e.cluster_config = cluster_cfg_path;
    e.nodes_dir = has_sibling_nodes ? sibling_nodes.string() : "";
    e.testcase_dir = testcase_dir;
    e.external_tools = nlohmann::json::array();

    nlohmann::json merged_standalone = cluster_cfg;
    if (has_sibling_nodes) {
        nlohmann::json tmp_merged;
        if (loadMergedClusterConfigLocked(e, tmp_merged, nullptr, nullptr)) {
            merged_standalone = std::move(tmp_merged);
        }
    }

    profiles_.clear();
    profiles_.push_back(e);
    default_profile_id_ = e.id;
    active_profile_id_ = e.id;
    active_testcase_dir_ = testcase_dir;
    global_tree.setActiveProfileId(active_profile_id_);
    global_tree.loadClusterConfig(merged_standalone);
    return true;
}

std::string ProfileManager::activeProfileId() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return active_profile_id_;
}

std::string ProfileManager::defaultProfileId() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return default_profile_id_;
}

std::string ProfileManager::activeTestcaseDir() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return active_testcase_dir_;
}

nlohmann::json ProfileManager::listProfilesJson() const {
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& p : profiles_) {
        arr.push_back(profileToMetaJsonLocked(p));
    }
    return {
        {"ok", true},
        {"active_profile_id", active_profile_id_},
        {"default_profile_id", default_profile_id_},
        {"profiles", std::move(arr)}
    };
}

nlohmann::json ProfileManager::getProfileDetailJson(const std::string& profile_id,
                                                    std::string* err_out,
                                                    int* status_out) const {
    std::lock_guard<std::mutex> lk(mtx_);
    const std::string target_id = profile_id.empty() ? active_profile_id_ : profile_id;
    auto it = std::find_if(profiles_.begin(), profiles_.end(), [&](const ClusterProfileEntry& e) {
        return e.id == target_id;
    });
    if (it == profiles_.end()) {
        if (err_out) *err_out = "未找到配置档: " + target_id;
        if (status_out) *status_out = 404;
        return {};
    }

    nlohmann::json merged_cluster;
    nlohmann::json full_nodes;
    if (!loadMergedClusterConfigLocked(*it, merged_cluster, &full_nodes, err_out)) {
        if (status_out) *status_out = 500;
        return {};
    }

    nlohmann::json cluster_header = merged_cluster;
    cluster_header.erase("nodes");
    if (status_out) *status_out = 200;
    return {
        {"ok", true},
        {"profile", profileToMetaJsonLocked(*it)},
        {"cluster", std::move(cluster_header)},
        {"nodes", std::move(full_nodes)}
    };
}

bool ProfileManager::activateProfile(const std::string& profile_id,
                                     CenterTcpServer& tcp_server,
                                     GlobalResourceTree& global_tree,
                                     WsPushServer& ws_server,
                                     nlohmann::json* result_out,
                                     std::string* err_out,
                                     int* status_out) {
    nlohmann::json merged_cluster;
    nlohmann::json prof_meta;
    std::string tc_abs;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = std::find_if(profiles_.begin(), profiles_.end(), [&](const ClusterProfileEntry& e) {
            return e.id == profile_id;
        });
        if (it == profiles_.end()) {
            if (err_out) *err_out = "未找到指定的集群配置档: " + profile_id;
            if (status_out) *status_out = 404;
            return false;
        }
        if (!loadMergedClusterConfigLocked(*it, merged_cluster, nullptr, err_out)) {
            if (status_out) *status_out = 500;
            return false;
        }
        if (!resolveSafeRepoPathLocked(it->testcase_dir, tc_abs, err_out)) {
            if (status_out) *status_out = 400;
            return false;
        }
        std::error_code ec;
        fs::create_directories(tc_abs, ec);

        active_profile_id_ = it->id;
        active_testcase_dir_ = tc_abs;
        prof_meta = profileToMetaJsonLocked(*it);
    }

    global_tree.setActiveProfileId(profile_id);
    tcp_server.disconnectAllNodeSessions();
    global_tree.loadClusterConfig(merged_cluster);

    const int64_t ts = nowEpochMs();
    ws_server.broadcastRawJson({
        {"event", "profile_switched"},
        {"type", "profile_switched"},
        {"profile_id", profile_id},
        {"timestamp_ms", ts},
        {"data", {
            {"type", "profile_switched"},
            {"profile_id", profile_id},
            {"profile", prof_meta}
        }}
    });
    ws_server.broadcastEvent("node_status", global_tree.getNodesStatusJson());

    LOG_INFO("ProfileManager", "已在线切换被测集群配置档 -> " + profile_id);
    if (status_out) *status_out = 200;
    if (result_out) {
        *result_out = {
            {"ok", true},
            {"active_profile_id", profile_id},
            {"profile", prof_meta}
        };
    }
    return true;
}

bool ProfileManager::saveProfile(const nlohmann::json& payload,
                                 GlobalResourceTree& global_tree,
                                 WsPushServer& ws_server,
                                 nlohmann::json* result_out,
                                 std::string* err_out,
                                 int* status_out) {
    if (!payload.is_object()) {
        if (err_out) *err_out = "请求体须为 JSON 对象";
        if (status_out) *status_out = 400;
        return false;
    }

    const nlohmann::json& prof_in =
        (payload.contains("profile") && payload["profile"].is_object()) ? payload["profile"] : payload;
    const std::string id = prof_in.value("id", payload.value("profile_id", ""));
    if (!isSafeIdentifier(id)) {
        if (err_out) *err_out = "配置档 id 不合法（仅允许字母、数字、下划线与短横线，长度 1~64）";
        if (status_out) *status_out = 400;
        return false;
    }

    bool should_hot_reload = false;
    nlohmann::json hot_reload_cluster;
    nlohmann::json saved_meta;

    {
        std::lock_guard<std::mutex> lk(mtx_);
        auto existing_it = std::find_if(profiles_.begin(), profiles_.end(), [&](const ClusterProfileEntry& e) {
            return e.id == id;
        });
        const bool is_existing = (existing_it != profiles_.end());

        ClusterProfileEntry next_entry;
        if (is_existing) {
            next_entry = *existing_it;
        } else {
            next_entry.id = id;
            next_entry.name = id;
            next_entry.cluster_config = "configs/profiles/" + id + "/cluster_nodes.json";
            next_entry.nodes_dir = "configs/profiles/" + id + "/nodes";
            next_entry.testcase_dir = "configs/profiles/" + id + "/testcases";
            next_entry.external_tools = nlohmann::json::array();
        }

        if (prof_in.contains("name") && prof_in["name"].is_string()) {
            std::string nm = prof_in["name"].get<std::string>();
            if (!nm.empty()) next_entry.name = nm;
        }
        if (prof_in.contains("description") && prof_in["description"].is_string()) {
            next_entry.description = prof_in["description"].get<std::string>();
        }
        if (prof_in.contains("cluster_config") && prof_in["cluster_config"].is_string() &&
            !prof_in["cluster_config"].get<std::string>().empty()) {
            next_entry.cluster_config = prof_in["cluster_config"].get<std::string>();
        }
        if (prof_in.contains("nodes_dir") && prof_in["nodes_dir"].is_string() &&
            !prof_in["nodes_dir"].get<std::string>().empty()) {
            next_entry.nodes_dir = prof_in["nodes_dir"].get<std::string>();
        }
        if (prof_in.contains("testcase_dir") && prof_in["testcase_dir"].is_string() &&
            !prof_in["testcase_dir"].get<std::string>().empty()) {
            next_entry.testcase_dir = prof_in["testcase_dir"].get<std::string>();
        }
        if (prof_in.contains("external_tools") && prof_in["external_tools"].is_array()) {
            next_entry.external_tools = prof_in["external_tools"];
        } else if (payload.contains("external_tools") && payload["external_tools"].is_array()) {
            next_entry.external_tools = payload["external_tools"];
        }

        std::string cluster_abs, nodes_dir_abs, tc_abs;
        if (!resolveSafeRepoPathLocked(next_entry.cluster_config, cluster_abs, err_out) ||
            !resolveSafeRepoPathLocked(next_entry.nodes_dir, nodes_dir_abs, err_out) ||
            !resolveSafeRepoPathLocked(next_entry.testcase_dir, tc_abs, err_out)) {
            if (status_out) *status_out = 400;
            return false;
        }

        // Load existing cluster_nodes.json & nodes if editing an existing profile
        nlohmann::json base_cluster = {
            {"version", "2.0.0"},
            {"description", next_entry.description.empty() ? next_entry.name : next_entry.description},
            {"center", {
                {"host", "127.0.0.1"},
                {"http_port", 10088},
                {"ws_port", 10089},
                {"tcp_mgmt_port", 10087}
            }},
            {"assembly_presets", nlohmann::json::array()},
            {"fault_clear_action", {{"relative_command_path", "测试站组件/网络链路控制/清除全部故障"}}},
            {"metric_rules", nlohmann::json::array()},
            {"nodes", nlohmann::json::array()}
        };
        nlohmann::json existing_full_nodes = nlohmann::json::array();
        if (is_existing && fs::exists(cluster_abs)) {
            loadMergedClusterConfigLocked(*existing_it, base_cluster, &existing_full_nodes, nullptr);
            base_cluster.erase("profile_id");
            base_cluster.erase("profile_name");
        }

        const nlohmann::json& cluster_in =
            (payload.contains("cluster") && payload["cluster"].is_object()) ? payload["cluster"] : payload;

        if (cluster_in.contains("description") && cluster_in["description"].is_string() &&
            (&cluster_in != &prof_in || !payload.contains("profile"))) {
            base_cluster["description"] = cluster_in["description"];
        } else if (!next_entry.description.empty() && !is_existing) {
            base_cluster["description"] = next_entry.description;
        }
        if (cluster_in.contains("center") && cluster_in["center"].is_object()) {
            base_cluster["center"] = cluster_in["center"];
        }
        if (cluster_in.contains("assembly_presets") && cluster_in["assembly_presets"].is_array()) {
            base_cluster["assembly_presets"] = cluster_in["assembly_presets"];
        }
        if (cluster_in.contains("fault_clear_action") && cluster_in["fault_clear_action"].is_object()) {
            base_cluster["fault_clear_action"] = cluster_in["fault_clear_action"];
        }
        if (cluster_in.contains("metric_rules") && cluster_in["metric_rules"].is_array()) {
            base_cluster["metric_rules"] = cluster_in["metric_rules"];
        }

        bool has_incoming_nodes = false;
        nlohmann::json incoming_nodes = nlohmann::json::array();
        if (payload.contains("nodes") && payload["nodes"].is_array()) {
            has_incoming_nodes = true;
            incoming_nodes = payload["nodes"];
        } else if (payload.contains("cluster") && payload["cluster"].is_object() &&
                   payload["cluster"].contains("nodes") && payload["cluster"]["nodes"].is_array()) {
            has_incoming_nodes = true;
            incoming_nodes = payload["cluster"]["nodes"];
        }

        std::unordered_map<std::string, nlohmann::json> prev_nodes_by_slug;
        for (const auto& en : existing_full_nodes) {
            if (en.is_object() && en.contains("slug") && en["slug"].is_string()) {
                prev_nodes_by_slug[en["slug"].get<std::string>()] = en;
            }
        }

        const nlohmann::json& effective_nodes_input = has_incoming_nodes ? incoming_nodes : existing_full_nodes;
        std::set<std::string> seen_slugs;
        std::set<std::string> seen_names;
        nlohmann::json normalized_full_nodes = nlohmann::json::array();
        nlohmann::json cluster_summary_nodes = nlohmann::json::array();

        for (const auto& raw_node : effective_nodes_input) {
            if (!raw_node.is_object()) {
                if (err_out) *err_out = "nodes 数组元素须为 JSON 对象";
                if (status_out) *status_out = 400;
                return false;
            }
            const std::string slug = raw_node.value("slug", "");
            const std::string name = raw_node.value("name", "");
            if (!isSafeIdentifier(slug)) {
                if (err_out) *err_out = "节点 slug 不合法（仅允许字母、数字、下划线与短横线）: " + slug;
                if (status_out) *status_out = 400;
                return false;
            }
            if (name.empty()) {
                if (err_out) *err_out = "节点名称 name 不能为空 (slug=" + slug + ")";
                if (status_out) *status_out = 400;
                return false;
            }
            if (!seen_slugs.insert(slug).second) {
                if (err_out) *err_out = "节点唯一标识 slug 重复: " + slug;
                if (status_out) *status_out = 400;
                return false;
            }
            if (!seen_names.insert(name).second) {
                if (err_out) *err_out = "节点名称重复: " + name;
                if (status_out) *status_out = 400;
                return false;
            }

            nlohmann::json full_node = nlohmann::json::object();
            auto pit = prev_nodes_by_slug.find(slug);
            if (pit != prev_nodes_by_slug.end()) {
                full_node = pit->second;
            }
            for (auto it = raw_node.begin(); it != raw_node.end(); ++it) {
                full_node[it.key()] = it.value();
            }

            if (!full_node.contains("ip") || !full_node["ip"].is_string() || full_node["ip"].get<std::string>().empty()) {
                full_node["ip"] = "127.0.0.1";
            }
            if (!full_node.contains("host_ip") || !full_node["host_ip"].is_string() ||
                full_node["host_ip"].get<std::string>().empty()) {
                full_node["host_ip"] = "127.0.0.1";
            }
            if (!full_node.contains("type") || !full_node["type"].is_string() ||
                full_node["type"].get<std::string>().empty()) {
                full_node["type"] = "RPI";
            }
            if (!full_node.contains("runtime") || !full_node["runtime"].is_object()) {
                full_node["runtime"] = {{"mode", "process"}};
            } else {
                auto& rt = full_node["runtime"];
                if (rt.value("mode", "") == "docker") {
                    if (!rt.contains("container") && rt.contains("container_name")) {
                        rt["container"] = rt["container_name"];
                    }
                }
            }
            if (full_node.contains("fault_injection") && full_node["fault_injection"].is_object()) {
                const auto& fi = full_node["fault_injection"];
                const std::string fmode = fi.value("mode", "");
                if (!fmode.empty()) full_node["fault_mode"] = fmode;
                const std::string nic = fi.value("net_iface", "");
                if (!nic.empty()) full_node["fault_target_nic"] = nic;
            }
            if (!full_node.contains("center_host")) full_node["center_host"] = "127.0.0.1";
            if (!full_node.contains("center_tcp_port")) {
                full_node["center_tcp_port"] = base_cluster["center"].value("tcp_mgmt_port", 10087);
            }
            if (!full_node.contains("heartbeat_interval_ms")) full_node["heartbeat_interval_ms"] = 5000;
            if (!full_node.contains("plugin_dir")) {
                full_node["plugin_dir"] = (fs::path(repo_root_) / "backend/build").string();
            }

            normalized_full_nodes.push_back(full_node);

            // Summary entry for cluster_nodes.json
            if (pit != prev_nodes_by_slug.end() && base_cluster.contains("nodes") && base_cluster["nodes"].is_array()) {
                nlohmann::json summary_entry = nlohmann::json::object();
                for (const auto& old_sn : base_cluster["nodes"]) {
                    if (old_sn.is_object() && old_sn.value("slug", "") == slug) {
                        summary_entry = old_sn;
                        break;
                    }
                }
                if (summary_entry.empty()) summary_entry = full_node;
                for (const char* k : {"name", "slug", "ip", "host_ip", "type", "category_label",
                                      "lane_color", "role", "runtime", "plugin_so", "fault_injection",
                                      "fault_mode", "fault_target_nic", "monitored_ports"}) {
                    if (full_node.contains(k)) summary_entry[k] = full_node[k];
                }
                cluster_summary_nodes.push_back(std::move(summary_entry));
            } else {
                cluster_summary_nodes.push_back(full_node);
            }
        }

        std::error_code ec;
        fs::create_directories(nodes_dir_abs, ec);
        fs::create_directories(tc_abs, ec);

        // Write per-node files
        for (const auto& fn : normalized_full_nodes) {
            const std::string slug = fn.value("slug", "");
            fs::path nf = fs::path(nodes_dir_abs) / (slug + ".json");
            if (!writeJsonFile(nf, fn, err_out)) {
                if (status_out) *status_out = 500;
                return false;
            }
        }
        if (has_incoming_nodes && id != default_profile_id_) {
            for (const auto& [old_slug, _] : prev_nodes_by_slug) {
                if (seen_slugs.find(old_slug) == seen_slugs.end()) {
                    std::error_code rm_ec;
                    fs::remove(fs::path(nodes_dir_abs) / (old_slug + ".json"), rm_ec);
                }
            }
        }

        base_cluster["nodes"] = std::move(cluster_summary_nodes);
        if (!writeJsonFile(cluster_abs, base_cluster, err_out)) {
            if (status_out) *status_out = 500;
            return false;
        }

        if (is_existing) {
            *existing_it = next_entry;
        } else {
            profiles_.push_back(next_entry);
        }

        if (!writeProfilesRegistryLocked(err_out)) {
            if (status_out) *status_out = 500;
            return false;
        }

        saved_meta = profileToMetaJsonLocked(next_entry);
        if (id == active_profile_id_) {
            active_testcase_dir_ = tc_abs;
            if (loadMergedClusterConfigLocked(next_entry, hot_reload_cluster, nullptr, err_out)) {
                should_hot_reload = true;
            }
        }
    }

    if (should_hot_reload) {
        global_tree.reloadClusterConfigPreservingSessions(hot_reload_cluster);
        ws_server.broadcastEvent("profile_updated", {{"profile_id", id}, {"profile", saved_meta}});
        ws_server.broadcastEvent("node_status", global_tree.getNodesStatusJson());
        LOG_INFO("ProfileManager", "当前激活配置档已保存并完成内存热重载: " + id);
    }

    if (status_out) *status_out = 200;
    if (result_out) {
        *result_out = {
            {"ok", true},
            {"profile", saved_meta},
            {"hot_reloaded", should_hot_reload}
        };
    }
    return true;
}

bool ProfileManager::deleteProfile(const std::string& profile_id,
                                   bool remove_files,
                                   std::string* err_out,
                                   int* status_out) {
    if (!isSafeIdentifier(profile_id)) {
        if (err_out) *err_out = "无效的 profile_id";
        if (status_out) *status_out = 400;
        return false;
    }
    std::lock_guard<std::mutex> lk(mtx_);
    if (profile_id == default_profile_id_ || profiles_.size() <= 1) {
        if (err_out) *err_out = "禁止删除系统默认内置配置档: " + profile_id;
        if (status_out) *status_out = 400;
        return false;
    }
    if (profile_id == active_profile_id_) {
        if (err_out) *err_out = "禁止删除当前正在激活使用的配置档，请先切换至其他配置档";
        if (status_out) *status_out = 409;
        return false;
    }
    auto it = std::find_if(profiles_.begin(), profiles_.end(), [&](const ClusterProfileEntry& e) {
        return e.id == profile_id;
    });
    if (it == profiles_.end()) {
        if (err_out) *err_out = "未找到配置档: " + profile_id;
        if (status_out) *status_out = 404;
        return false;
    }

    const std::string custom_dir_rel = "configs/profiles/" + profile_id;
    profiles_.erase(it);
    if (!writeProfilesRegistryLocked(err_out)) {
        if (status_out) *status_out = 500;
        return false;
    }

    if (remove_files) {
        std::string abs_custom_dir;
        if (resolveSafeRepoPathLocked(custom_dir_rel, abs_custom_dir, nullptr)) {
            std::error_code ec;
            if (fs::exists(abs_custom_dir, ec)) {
                fs::remove_all(abs_custom_dir, ec);
            }
        }
    }
    if (status_out) *status_out = 200;
    return true;
}

}  // namespace thesis
