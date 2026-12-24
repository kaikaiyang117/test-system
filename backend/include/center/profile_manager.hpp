#pragma once

#include <mutex>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/center_tcp_server.hpp"
#include "center/global_resource_tree.hpp"
#include "center/ws_push_server.hpp"

namespace thesis {

struct ClusterProfileEntry {
    std::string id;
    std::string name;
    std::string description;
    std::string cluster_config;
    std::string nodes_dir;
    std::string testcase_dir;
    nlohmann::json external_tools = nlohmann::json::array();
};

class ProfileManager {
public:
    ProfileManager() = default;

    static bool isSafeIdentifier(const std::string& s);

    bool initializeFromProfilesFile(const std::string& profiles_json_path,
                                    const std::string& requested_profile_id,
                                    GlobalResourceTree& global_tree,
                                    std::string* err_out = nullptr);

    bool initializeStandalone(const std::string& cluster_cfg_path,
                              const std::string& testcase_dir,
                              GlobalResourceTree& global_tree,
                              std::string* err_out = nullptr);

    std::string activeProfileId() const;
    std::string defaultProfileId() const;
    std::string activeTestcaseDir() const;

    nlohmann::json listProfilesJson() const;
    nlohmann::json getProfileDetailJson(const std::string& profile_id,
                                        std::string* err_out = nullptr,
                                        int* status_out = nullptr) const;

    bool activateProfile(const std::string& profile_id,
                         CenterTcpServer& tcp_server,
                         GlobalResourceTree& global_tree,
                         WsPushServer& ws_server,
                         nlohmann::json* result_out = nullptr,
                         std::string* err_out = nullptr,
                         int* status_out = nullptr);

    bool saveProfile(const nlohmann::json& payload,
                     GlobalResourceTree& global_tree,
                     WsPushServer& ws_server,
                     nlohmann::json* result_out = nullptr,
                     std::string* err_out = nullptr,
                     int* status_out = nullptr);

    bool deleteProfile(const std::string& profile_id,
                       bool remove_files,
                       std::string* err_out = nullptr,
                       int* status_out = nullptr);

private:
    bool resolveSafeRepoPathLocked(const std::string& rel_or_abs,
                                   std::string& abs_out,
                                   std::string* err_out) const;

    bool loadMergedClusterConfigLocked(const ClusterProfileEntry& prof,
                                       nlohmann::json& merged_cluster_out,
                                       nlohmann::json* full_nodes_out,
                                       std::string* err_out) const;

    int countProfileNodesLocked(const ClusterProfileEntry& prof) const;
    bool writeProfilesRegistryLocked(std::string* err_out) const;
    nlohmann::json profileToMetaJsonLocked(const ClusterProfileEntry& p) const;

    mutable std::mutex mtx_;
    bool standalone_mode_ = false;
    std::string repo_root_;
    std::string profiles_json_path_;
    std::string default_profile_id_ = "maritime-crms-8node";
    std::string active_profile_id_ = "maritime-crms-8node";
    std::string active_testcase_dir_;
    std::vector<ClusterProfileEntry> profiles_;
};

}  // namespace thesis
