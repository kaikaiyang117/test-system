#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"

namespace thesis {

class PacketReplayDriver {
public:
    using PostReplayHook = std::function<void()>;

    PacketReplayDriver(nlohmann::json node_config, ResourceTree& tree);
    ~PacketReplayDriver();

    void setPostReplayHook(PostReplayHook hook) { post_replay_hook_ = std::move(hook); }
    void initialize();
    void shutdown();

private:
    bool containsForbiddenTruth(const nlohmann::json& j) const;
    CommandResult executeLocalPacketReplay(const nlohmann::json& args);

    nlohmann::json cfg_;
    ResourceTree& tree_;
    std::string node_name_;
    std::string repo_root_;
    std::string host_ip_ = "127.0.0.1";
    int replay_port_ = 0;
    bool enabled_ = true;
    std::string input_ctrl_path_;
    std::string business_base_path_;
    std::vector<std::string> forbidden_truth_keys_;
    PostReplayHook post_replay_hook_;
    std::atomic<bool> shutting_down_{false};
};

}  // namespace thesis
