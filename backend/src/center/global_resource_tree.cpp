#include "center/global_resource_tree.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <sstream>
#include <filesystem>
#include "common/resource_descriptor_loader.hpp"
#include "common/resource_tree.hpp"
#include "common/time_utils.hpp"

namespace thesis {

namespace {

nlohmann::json mergeSubtreeSummarySafe(const nlohmann::json& prev_tree,
                                       const nlohmann::json& next_tree) {
    if (!prev_tree.is_object() || prev_tree.empty() || !next_tree.is_object()) {
        return next_tree;
    }

    std::unordered_map<std::string, const nlohmann::json*> cached_tables;
    std::unordered_map<std::string, const nlohmann::json*> cached_commands;
    std::function<void(const nlohmann::json&)> collect = [&](const nlohmann::json& j) {
        if (!j.is_object()) return;
        const std::string rtype = j.value("resourceType", "");
        if (rtype == "DataTable" &&
            j.contains("rows") && j["rows"].is_array() &&
            j.contains("path") && j["path"].is_string()) {
            cached_tables[j["path"].get<std::string>()] = &j;
        } else if (rtype == "Command" &&
                   j.contains("paramDefs") &&
                   j.contains("path") && j["path"].is_string()) {
            cached_commands[j["path"].get<std::string>()] = &j;
        }
        if (j.contains("children") && j["children"].is_array()) {
            for (const auto& ch : j["children"]) {
                collect(ch);
            }
        }
    };
    collect(prev_tree);
    if (cached_tables.empty() && cached_commands.empty()) {
        return next_tree;
    }

    nlohmann::json merged = next_tree;
    std::function<void(nlohmann::json&)> apply = [&](nlohmann::json& j) {
        if (!j.is_object()) return;
        const std::string rtype = j.value("resourceType", "");
        if (rtype == "DataTable" &&
            j.value("summaryOnly", false) && !j.contains("rows")) {
            std::string p = j.value("path", "");
            auto it = cached_tables.find(p);
            if (it != cached_tables.end()) {
                const nlohmann::json* prev_dt = it->second;
                const uint64_t next_cur = j.value("latestCursor", uint64_t{0});
                const uint64_t prev_cur = prev_dt->value("latestCursor", uint64_t{0});
                if (next_cur > 0 && next_cur == prev_cur) {
                    j["rows"] = (*prev_dt)["rows"];
                    j["summaryOnly"] = false;
                }
            }
        } else if (rtype == "Command" &&
                   j.value("summaryOnly", false) && !j.contains("paramDefs")) {
            std::string p = j.value("path", "");
            auto it = cached_commands.find(p);
            if (it != cached_commands.end()) {
                const nlohmann::json* prev_cmd = it->second;
                for (const char* k : {"params", "paramDefs", "description", "lockPrefixes", "sideEffect", "precondition", "timeout_ms"}) {
                    if (prev_cmd->contains(k)) {
                        j[k] = (*prev_cmd)[k];
                    }
                }
                j.erase("summaryOnly");
            }
        }
        if (j.contains("children") && j["children"].is_array()) {
            for (auto& ch : j["children"]) {
                apply(ch);
            }
        }
    };
    apply(merged);
    return merged;
}

double computeClockResidualBoundMs(const ManagedNodeEntry& e) {
    if (e.clock_residual_override_ms >= 0.0) {
        return e.clock_residual_override_ms;
    }
    const double eff_offset = std::max(std::fabs(e.clock_offset_ms), e.max_abs_clock_offset_ms);
    return std::round((eff_offset + 0.5 * std::max(0.0, e.rtt_ms)) * 100.0) / 100.0;
}

void applyTemporalBoundsToEntry(ManagedNodeEntry& entry, const nlohmann::json& j) {
    if (!j.is_object()) return;
    if (j.value("reset", false)) {
        entry.obs_lag_bound_ms = entry.config_obs_lag_bound_ms;
        entry.clock_residual_override_ms = entry.config_clock_residual_override_ms;
        entry.clock_skew_tolerance_ms = entry.config_clock_skew_tolerance_ms;
        entry.has_custom_skew_tolerance = entry.config_has_custom_skew_tolerance;
        entry.force_clock_drift_exceeded = false;
    }
    if (j.contains("clock_residual_bound_ms")) {
        if (j["clock_residual_bound_ms"].is_null()) {
            entry.clock_residual_override_ms = -1.0;
        } else if (j["clock_residual_bound_ms"].is_number()) {
            const double val = j["clock_residual_bound_ms"].get<double>();
            entry.clock_residual_override_ms = (val >= 0.0) ? val : -1.0;
        }
    } else if (j.contains("simulated_clock_offset_ms") && j["simulated_clock_offset_ms"].is_number()) {
        entry.clock_residual_override_ms = std::fabs(j["simulated_clock_offset_ms"].get<double>());
    }
    if (j.contains("obs_lag_bound_ms") && j["obs_lag_bound_ms"].is_number()) {
        entry.obs_lag_bound_ms = std::max(0.0, j["obs_lag_bound_ms"].get<double>());
    }
    if (j.contains("clock_skew_tolerance_ms")) {
        if (j["clock_skew_tolerance_ms"].is_null()) {
            entry.clock_skew_tolerance_ms = entry.config_clock_skew_tolerance_ms;
            entry.has_custom_skew_tolerance = entry.config_has_custom_skew_tolerance;
        } else if (j["clock_skew_tolerance_ms"].is_number()) {
            entry.clock_skew_tolerance_ms = j["clock_skew_tolerance_ms"].get<double>();
            entry.has_custom_skew_tolerance = true;
        }
    }
    if (j.contains("force_clock_drift_exceeded") && j["force_clock_drift_exceeded"].is_boolean()) {
        entry.force_clock_drift_exceeded = j["force_clock_drift_exceeded"].get<bool>();
    }
}

nlohmann::json buildOfflineNodeSkeletonJson(const nlohmann::json& cfg) {
    if (!cfg.is_object()) return nlohmann::json::object();
    const std::string node_name = cfg.value("name", "");
    if (node_name.empty()) return nlohmann::json::object();

    ResourceTree tree(node_name);
    tree.ensureObject("/root/" + node_name);

    const bool is_sim = (cfg.value("type", "") == "SIM");
    const std::string host_base = is_sim
        ? ("/root/" + node_name + "/测试站组件/宿主运行状态")
        : ("/root/" + node_name + "/被测软件/宿主与进程状态");
    const std::string sw_ctrl = "/root/" + node_name + "/测试站组件/软件运行控制";

    // 1. ProcessHostDriver built-in paths
    tree.registerAttribute(host_base + "/节点类型", "String", cfg.value("type", "RPI"), true);
    tree.registerAttribute(host_base + "/节点职责", "String", cfg.value("role", ""), true);
    tree.registerAttribute(host_base + "/主机CPU占用率", "Double", 0.0, true);
    tree.registerAttribute(host_base + "/主机内存占用率", "Double", 0.0, true);
    tree.registerAttribute(host_base + "/主机可用内存MB", "Int", 0, true);

    std::string rt_mode = "none";
    std::string crms_cont = cfg.value("crms_container", "");
    std::string redis_cont = cfg.value("redis_container", "");
    nlohmann::json aux_cfg = nlohmann::json::object();
    if (cfg.contains("auxiliary_service") && cfg["auxiliary_service"].is_object()) {
        aux_cfg = cfg["auxiliary_service"];
    }
    if (cfg.contains("runtime") && cfg["runtime"].is_object()) {
        const auto& rt = cfg["runtime"];
        rt_mode = rt.value("mode", rt_mode);
        if (crms_cont.empty()) crms_cont = rt.value("container", "");
        if (redis_cont.empty()) redis_cont = rt.value("aux_container", "");
        if (aux_cfg.empty() && rt.contains("auxiliary_service") && rt["auxiliary_service"].is_object()) {
            aux_cfg = rt["auxiliary_service"];
        }
    } else if (!crms_cont.empty()) {
        rt_mode = "docker";
    }

    auto noop = [](const nlohmann::json&) -> CommandResult { return {true, "offline_skeleton", {}}; };

    if (rt_mode == "docker" && !crms_cont.empty()) {
        tree.registerAttribute(host_base + "/业务容器名称", "String", crms_cont, true);
        tree.registerAttribute(host_base + "/业务容器运行状态", "String", "offline", true);
        tree.registerAttribute(host_base + "/业务进程状态", "String", "offline", true);
        tree.registerAttribute(host_base + "/业务容器CPU占用率", "Double", 0.0, true);
        tree.registerAttribute(host_base + "/业务容器内存占用MB", "Double", 0.0, true);
        tree.registerCommand(sw_ctrl + "/启动业务容器", {}, noop, "启动业务容器", {host_base}, 30000, "idempotent");
        tree.registerCommand(sw_ctrl + "/停止业务容器", {}, noop, "停止业务容器", {host_base}, 30000, "idempotent");
        tree.registerCommand(sw_ctrl + "/重启业务容器", {}, noop, "重启业务容器", {host_base}, 30000, "idempotent");
        if (!redis_cont.empty()) {
            tree.registerAttribute(host_base + "/Redis容器运行状态", "String", "offline", true);
            tree.registerCommand(sw_ctrl + "/清空节点Redis缓存", {}, noop, "清空Redis缓存", {host_base}, 30000, "idempotent");
        }
    } else if (rt_mode == "systemd" || rt_mode == "process") {
        tree.registerAttribute(host_base + "/业务进程名称", "String", node_name, true);
        tree.registerAttribute(host_base + "/业务进程状态", "String", "offline", true);
        tree.registerAttribute(host_base + "/业务容器运行状态", "String", "offline", true);
        tree.registerAttribute(host_base + "/业务进程CPU占用率", "Double", 0.0, true);
        tree.registerAttribute(host_base + "/业务进程内存占用MB", "Double", 0.0, true);
        tree.registerAttribute(host_base + "/业务容器CPU占用率", "Double", 0.0, true);
        tree.registerAttribute(host_base + "/业务容器内存占用MB", "Double", 0.0, true);
        tree.registerCommand(sw_ctrl + "/启动业务进程", {}, noop, "启动业务进程", {host_base}, 30000, "idempotent");
        tree.registerCommand(sw_ctrl + "/停止业务进程", {}, noop, "停止业务进程", {host_base}, 30000, "idempotent");
        tree.registerCommand(sw_ctrl + "/重启业务进程", {}, noop, "重启业务进程", {host_base}, 30000, "idempotent");
    }
    tree.registerAttribute(host_base + "/核心宿主进程PID", "Int", 0, true);
    tree.registerAttribute(host_base + "/最近重启前核心进程PID", "Int", 0, true);
    if (!aux_cfg.value("process_match", "").empty() || !aux_cfg.value("restart_cmd", "").empty()) {
        tree.registerAttribute(host_base + "/外围附属服务PID", "Int", 0, true);
        tree.registerCommand(sw_ctrl + "/重启外围附属服务", {}, noop, "重启外围附属服务", {host_base}, 30000, "idempotent");
    }

    // 2. HttpPortDriver built-in paths
    const std::string port_base = is_sim
        ? ("/root/" + node_name + "/测试站组件/端口与接口状态")
        : ("/root/" + node_name + "/被测软件/端口与接口状态");
    const std::string input_ctrl = "/root/" + node_name + "/测试站组件/测试输入控制";
    const std::pair<const char*, const char*> std_ports[] = {
        {"cli_port", "CLI端口可达"},
        {"interop_port", "互操作端口可达"},
        {"rest_port", "内核查询端口可达"},
        {"sim_port", "仿真适配端口"},
        {"webview_http_port", "显控HTTP端口可达"},
        {"webview_ws_port", "显控WS端口可达"}
    };
    for (const auto& [pk, pattr] : std_ports) {
        if (cfg.value(pk, 0) > 0) {
            tree.registerAttribute(port_base + "/" + pattr, "Bool", false, true);
        }
    }
    if (cfg.contains("monitored_ports") && cfg["monitored_ports"].is_array()) {
        for (const auto& mp : cfg["monitored_ports"]) {
            if (!mp.is_object()) continue;
            std::string attr = mp.value("attr", mp.value("name", ""));
            if (mp.value("port", 0) > 0 && !attr.empty()) {
                tree.registerAttribute(port_base + "/" + attr, "Bool", false, true);
            }
        }
    }
    tree.registerAttribute(port_base + "/在线端口计数", "Int", 0, true);
    tree.registerDataTable(port_base + "/端口检测汇总表", {
        {"端口名称", "String"}, {"端口号", "Int"}, {"可达状态", "String"}, {"响应耗时ms", "Double"}
    });
    tree.registerCommand(
        input_ctrl + "/检测TCP端口",
        {{"host", "String", "127.0.0.1", ""}, {"port", "Int", 8080, ""}, {"timeout_ms", "Int", 500, ""}},
        noop, "检测TCP端口", {input_ctrl + "/检测TCP端口"}, 10000, "readonly");
    tree.registerCommand(
        input_ctrl + "/请求HTTP状态接口",
        {{"host", "String", "127.0.0.1", ""}, {"port", "Int", 8080, ""}, {"path", "String", "/", ""}},
        noop, "请求HTTP状态接口", {input_ctrl + "/请求HTTP状态接口"}, 10000, "readonly");

    // 3. PacketReplayDriver built-in paths
    if (cfg.value("enable_packet_replay", !is_sim)) {
        tree.registerAttribute(input_ctrl + "/最近回放总帧数", "Int", 0, true);
        tree.registerAttribute(input_ctrl + "/最近回放首帧源端时刻ms", "Int", 0, true);
        tree.registerAttribute(input_ctrl + "/最近回放末帧源端时刻ms", "Int", 0, true);
        tree.registerDataTable(input_ctrl + "/回放帧写入记录表", {
            {"frame_idx", "Int"}, {"sim_time_ms", "Int"}, {"source_write_epoch_ms", "Int"},
            {"packet_count", "Int"}, {"target_channel", "String"}
        });
        tree.registerCommand(
            input_ctrl + "/加载并同步回放本地数据包",
            {{"dataset_path", "String", "", ""}, {"interval_ms", "Int", 1000, ""},
             {"target_input_table", "String", "", ""}, {"max_frames", "Int", 0, ""}},
            noop, "加载并同步回放本地数据包", {input_ctrl + "/加载并同步回放本地数据包"}, 180000, "non_idempotent");
    }

    // 4. FaultInjectionDriver built-in paths
    const std::string fault_base = "/root/" + node_name + "/测试站组件/网络链路控制";
    tree.registerAttribute(fault_base + "/当前激活故障数", "Int", 0, true);
    tree.registerAttribute(fault_base + "/网卡故障规则状态", "String", "正常", true);
    tree.registerDataTable(fault_base + "/激活故障表", {
        {"故障编号", "String"}, {"故障类型", "String"}, {"故障描述", "String"}, {"剩余恢复毫秒", "Int"}
    });
    if (!is_sim) {
        tree.registerCommand(
            fault_base + "/注入网卡延迟与丢包",
            {{"delay_ms", "Int", 150, ""}, {"jitter_ms", "Int", 20, ""}, {"loss_pct", "Double", 10.0, ""},
             {"peer_node", "String", "", ""}, {"peer_ip", "String", "", ""}, {"duration_ms", "Int", 15000, ""}},
            noop, "注入网卡延迟与丢包", {fault_base}, 30000, "reversible_pair");
        tree.registerCommand(
            fault_base + "/注入网卡完全断连",
            {{"peer_node", "String", "", ""}, {"peer_ip", "String", "", ""}, {"duration_ms", "Int", 10000, ""}},
            noop, "注入网卡完全断连", {fault_base}, 30000, "reversible_pair");
        if (rt_mode == "docker" && !crms_cont.empty()) {
            tree.registerCommand(
                fault_base + "/暂停业务容器进程",
                {{"duration_ms", "Int", 8000, ""}},
                noop, "暂停业务容器进程", {host_base}, 30000, "reversible_pair");
            tree.registerCommand(
                fault_base + "/恢复业务容器进程", {},
                noop, "恢复业务容器进程", {host_base}, 30000, "idempotent");
        } else if (rt_mode == "systemd" || rt_mode == "process") {
            tree.registerCommand(
                fault_base + "/暂停业务进程",
                {{"duration_ms", "Int", 8000, ""}},
                noop, "暂停业务进程", {host_base}, 30000, "reversible_pair");
            tree.registerCommand(
                fault_base + "/恢复业务进程", {},
                noop, "恢复业务进程", {host_base}, 30000, "idempotent");
        }
    }
    tree.registerCommand(fault_base + "/清除全部故障", {}, noop, "清除全部故障", {fault_base}, 30000, "idempotent");

    // 5. ScheduledTaskRunner built-in paths
    const std::string exec_rec_base = "/root/" + node_name + "/测试站组件/指令执行记录";
    tree.registerAttribute(exec_rec_base + "/预分发冻结分片数", "Int", 0, true);
    tree.registerAttribute(exec_rec_base + "/预分发待执行分片数", "Int", 0, true);

    // 6. Mount two-level descriptors (sut_subtrees & station_subtrees)
    if (ResourceDescriptorLoader::hasTwoLevelDescriptors(cfg)) {
        std::string cfg_path = cfg.value("_node_config_path", "");
        if (cfg_path.empty()) {
            std::error_code ec;
            std::filesystem::path fallback = std::filesystem::current_path(ec) / "configs" / "nodes" /
                                             (cfg.value("slug", "node") + ".json");
            if (std::filesystem::exists(fallback, ec)) {
                cfg_path = fallback.string();
            }
        }
        auto report = ResourceDescriptorLoader::loadAndValidate(cfg, cfg_path);
        if (report.ok) {
            (void)ResourceDescriptorLoader::mountValidatedResources(report, tree, [&noop](const ResolvedResourceDecl&) -> CommandHandler { return noop; });
        }
    }

    return tree.toFrontendJson("/root", true);
}

}  // namespace

void GlobalResourceTree::loadClusterConfig(const nlohmann::json& cluster_cfg) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    raw_cluster_cfg_ = cluster_cfg;
    ordered_names_.clear();
    nodes_.clear();
    const bool has_cluster_tol =
        cluster_cfg.contains("clock_skew_tolerance_ms") && cluster_cfg["clock_skew_tolerance_ms"].is_number();
    const double cluster_tol = has_cluster_tol ? cluster_cfg["clock_skew_tolerance_ms"].get<double>() : 50.0;
    const double cluster_obs_lag =
        (cluster_cfg.contains("obs_lag_bound_ms") && cluster_cfg["obs_lag_bound_ms"].is_number())
            ? std::max(0.0, cluster_cfg["obs_lag_bound_ms"].get<double>())
            : 100.0;

    if (cluster_cfg.contains("nodes") && cluster_cfg["nodes"].is_array()) {
        for (const auto& item : cluster_cfg["nodes"]) {
            ManagedNodeEntry entry;
            entry.config = item;
            entry.name = item.value("name", "");
            entry.slug = item.value("slug", "");
            entry.type = item.value("type", "RPI");
            entry.role = item.value("role", "");
            entry.ip = item.value("ip", "127.0.0.1");
            if (item.contains("clock_skew_tolerance_ms") && item["clock_skew_tolerance_ms"].is_number()) {
                entry.clock_skew_tolerance_ms = item["clock_skew_tolerance_ms"].get<double>();
                entry.has_custom_skew_tolerance = true;
            } else {
                entry.clock_skew_tolerance_ms = cluster_tol;
                entry.has_custom_skew_tolerance = has_cluster_tol;
            }
            if (item.contains("obs_lag_bound_ms") && item["obs_lag_bound_ms"].is_number()) {
                entry.obs_lag_bound_ms = std::max(0.0, item["obs_lag_bound_ms"].get<double>());
            } else {
                entry.obs_lag_bound_ms = cluster_obs_lag;
            }
            if (item.contains("clock_residual_bound_ms") && item["clock_residual_bound_ms"].is_number()) {
                const double val = item["clock_residual_bound_ms"].get<double>();
                entry.clock_residual_override_ms = (val >= 0.0) ? val : -1.0;
            } else if (item.contains("simulated_clock_offset_ms") && item["simulated_clock_offset_ms"].is_number()) {
                entry.clock_residual_override_ms = std::fabs(item["simulated_clock_offset_ms"].get<double>());
            }
            entry.config_obs_lag_bound_ms = entry.obs_lag_bound_ms;
            entry.config_clock_residual_override_ms = entry.clock_residual_override_ms;
            entry.config_clock_skew_tolerance_ms = entry.clock_skew_tolerance_ms;
            entry.config_has_custom_skew_tolerance = entry.has_custom_skew_tolerance;

            if (entry.subtree.empty()) {
                entry.subtree = buildOfflineNodeSkeletonJson(entry.config);
            }
            if (!entry.name.empty()) {
                ordered_names_.push_back(entry.name);
                nodes_[entry.name] = std::move(entry);
            }
        }
    }
}

void GlobalResourceTree::reloadClusterConfigPreservingSessions(const nlohmann::json& cluster_cfg) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    std::unordered_map<std::string, ManagedNodeEntry> old_nodes = std::move(nodes_);
    raw_cluster_cfg_ = cluster_cfg;
    ordered_names_.clear();
    nodes_.clear();

    const bool has_cluster_tol =
        cluster_cfg.contains("clock_skew_tolerance_ms") && cluster_cfg["clock_skew_tolerance_ms"].is_number();
    const double cluster_tol = has_cluster_tol ? cluster_cfg["clock_skew_tolerance_ms"].get<double>() : 50.0;
    const double cluster_obs_lag =
        (cluster_cfg.contains("obs_lag_bound_ms") && cluster_cfg["obs_lag_bound_ms"].is_number())
            ? std::max(0.0, cluster_cfg["obs_lag_bound_ms"].get<double>())
            : 100.0;

    if (cluster_cfg.contains("nodes") && cluster_cfg["nodes"].is_array()) {
        for (const auto& item : cluster_cfg["nodes"]) {
            ManagedNodeEntry entry;
            entry.config = item;
            entry.name = item.value("name", "");
            entry.slug = item.value("slug", "");
            entry.type = item.value("type", "RPI");
            entry.role = item.value("role", "");
            entry.ip = item.value("ip", "127.0.0.1");
            if (item.contains("clock_skew_tolerance_ms") && item["clock_skew_tolerance_ms"].is_number()) {
                entry.clock_skew_tolerance_ms = item["clock_skew_tolerance_ms"].get<double>();
                entry.has_custom_skew_tolerance = true;
            } else {
                entry.clock_skew_tolerance_ms = cluster_tol;
                entry.has_custom_skew_tolerance = has_cluster_tol;
            }
            if (item.contains("obs_lag_bound_ms") && item["obs_lag_bound_ms"].is_number()) {
                entry.obs_lag_bound_ms = std::max(0.0, item["obs_lag_bound_ms"].get<double>());
            } else {
                entry.obs_lag_bound_ms = cluster_obs_lag;
            }
            if (item.contains("clock_residual_bound_ms") && item["clock_residual_bound_ms"].is_number()) {
                const double val = item["clock_residual_bound_ms"].get<double>();
                entry.clock_residual_override_ms = (val >= 0.0) ? val : -1.0;
            } else if (item.contains("simulated_clock_offset_ms") && item["simulated_clock_offset_ms"].is_number()) {
                entry.clock_residual_override_ms = std::fabs(item["simulated_clock_offset_ms"].get<double>());
            }
            entry.config_obs_lag_bound_ms = entry.obs_lag_bound_ms;
            entry.config_clock_residual_override_ms = entry.clock_residual_override_ms;
            entry.config_clock_skew_tolerance_ms = entry.clock_skew_tolerance_ms;
            entry.config_has_custom_skew_tolerance = entry.has_custom_skew_tolerance;

            auto old_it = old_nodes.find(entry.name);
            if (old_it != old_nodes.end()) {
                entry.online = old_it->second.online;
                entry.last_heartbeat_ms = old_it->second.last_heartbeat_ms;
                entry.last_tree_update_epoch_ms = old_it->second.last_tree_update_epoch_ms;
                entry.last_tree_source_epoch_ms = old_it->second.last_tree_source_epoch_ms;
                entry.remote_endpoint = old_it->second.remote_endpoint;
                entry.subtree = std::move(old_it->second.subtree);
                entry.host_metrics = std::move(old_it->second.host_metrics);
                entry.clock_offset_ms = old_it->second.clock_offset_ms;
                entry.rtt_ms = old_it->second.rtt_ms;
                entry.clock_sync_count = old_it->second.clock_sync_count;
                entry.recent_offsets_ms = std::move(old_it->second.recent_offsets_ms);
                entry.recent_rtts_ms = std::move(old_it->second.recent_rtts_ms);
                entry.max_abs_clock_offset_ms = old_it->second.max_abs_clock_offset_ms;
            }

            if (entry.subtree.empty()) {
                entry.subtree = buildOfflineNodeSkeletonJson(entry.config);
            }
            if (!entry.name.empty()) {
                ordered_names_.push_back(entry.name);
                nodes_[entry.name] = std::move(entry);
            }
        }
    }
}

void GlobalResourceTree::setActiveProfileId(const std::string& profile_id) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    active_profile_id_ = profile_id;
}

std::string GlobalResourceTree::activeProfileId() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    return active_profile_id_;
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
    if (payload.contains("clock_skew_tolerance_ms") && payload["clock_skew_tolerance_ms"].is_number()) {
        entry.clock_skew_tolerance_ms = payload["clock_skew_tolerance_ms"].get<double>();
        entry.has_custom_skew_tolerance = true;
        entry.config_clock_skew_tolerance_ms = entry.clock_skew_tolerance_ms;
        entry.config_has_custom_skew_tolerance = true;
    }
    if (payload.contains("obs_lag_bound_ms") && payload["obs_lag_bound_ms"].is_number()) {
        entry.obs_lag_bound_ms = std::max(0.0, payload["obs_lag_bound_ms"].get<double>());
        entry.config_obs_lag_bound_ms = entry.obs_lag_bound_ms;
    }
    if (payload.contains("clock_residual_bound_ms") && payload["clock_residual_bound_ms"].is_number()) {
        const double val = payload["clock_residual_bound_ms"].get<double>();
        entry.clock_residual_override_ms = (val >= 0.0) ? val : -1.0;
        entry.config_clock_residual_override_ms = entry.clock_residual_override_ms;
    } else if (payload.contains("simulated_clock_offset_ms") && payload["simulated_clock_offset_ms"].is_number() &&
               entry.clock_residual_override_ms < 0.0) {
        const double sim_off = std::fabs(payload["simulated_clock_offset_ms"].get<double>());
        if (sim_off > 0.0) {
            entry.clock_residual_override_ms = sim_off;
            entry.config_clock_residual_override_ms = sim_off;
        }
    }
    entry.online = true;
    entry.remote_endpoint = remote_endpoint;
    entry.last_heartbeat_ms = nowEpochMs();
    entry.clock_offset_ms = 0.0;
    entry.rtt_ms = 0.0;
    entry.clock_sync_count = 0;
    entry.max_abs_clock_offset_ms = 0.0;
    entry.recent_offsets_ms.clear();
    entry.recent_rtts_ms.clear();
    if (payload.contains("tree") && payload["tree"].is_object()) {
        entry.subtree = payload["tree"];
        entry.last_tree_update_epoch_ms = entry.last_heartbeat_ms;
        entry.last_tree_source_epoch_ms = payload.value(
            "timestamp_ms", payload.value("node_send_ms", entry.last_tree_update_epoch_ms));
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
        it->second.subtree = mergeSubtreeSummarySafe(it->second.subtree, payload["tree"]);
        it->second.last_tree_update_epoch_ms = it->second.last_heartbeat_ms;
        it->second.last_tree_source_epoch_ms = payload.value(
            "timestamp_ms", payload.value("node_send_ms", it->second.last_tree_update_epoch_ms));
    }
    if (payload.contains("host_metrics") && payload["host_metrics"].is_object()) {
        it->second.host_metrics = payload["host_metrics"];
    }
}

void GlobalResourceTree::updateNodeClockSync(const std::string& node_name,
                                             int64_t t1_ms,
                                             int64_t t2_ms,
                                             int64_t t3_ms,
                                             int64_t t4_ms) {
    if (t1_ms <= 0 || t2_ms <= 0 || t3_ms <= 0 || t4_ms <= 0) return;

    double rtt = static_cast<double>((t4_ms - t1_ms) - (t3_ms - t2_ms));
    if (rtt < 0.0) rtt = 0.0;

    // 4-timestamp NTP formula:
    //   theta_center_minus_node = ((t2 - t1) + (t3 - t4)) / 2
    //   theta_node_minus_center = -theta_center_minus_node = ((t1 - t2) + (t4 - t3)) / 2
    // Storing Node-relative-to-Center clock offset so Center timestamp = Node timestamp - clock_offset_ms.
    const double ntp_theta =
        (static_cast<double>(t2_ms - t1_ms) + static_cast<double>(t3_ms - t4_ms)) / 2.0;
    const double node_offset_ms = -ntp_theta;

    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end()) return;
    auto& entry = it->second;

    constexpr std::size_t kSlidingWindow = 5;
    entry.recent_offsets_ms.push_back(node_offset_ms);
    if (entry.recent_offsets_ms.size() > kSlidingWindow) {
        entry.recent_offsets_ms.pop_front();
    }
    entry.recent_rtts_ms.push_back(rtt);
    if (entry.recent_rtts_ms.size() > kSlidingWindow) {
        entry.recent_rtts_ms.pop_front();
    }

    double sum_off = std::accumulate(entry.recent_offsets_ms.begin(), entry.recent_offsets_ms.end(), 0.0);
    double sum_rtt = std::accumulate(entry.recent_rtts_ms.begin(), entry.recent_rtts_ms.end(), 0.0);
    double mean_off = sum_off / static_cast<double>(entry.recent_offsets_ms.size());
    double mean_rtt = sum_rtt / static_cast<double>(entry.recent_rtts_ms.size());

    entry.clock_offset_ms = std::round(mean_off * 100.0) / 100.0;
    if (std::fabs(entry.clock_offset_ms) < 1e-9) entry.clock_offset_ms = 0.0;
    entry.rtt_ms = std::round(mean_rtt * 100.0) / 100.0;
    ++entry.clock_sync_count;

    const double abs_off = std::fabs(entry.clock_offset_ms);
    if (abs_off > entry.max_abs_clock_offset_ms) {
        entry.max_abs_clock_offset_ms = abs_off;
    }
}

double GlobalResourceTree::getNodeClockOffsetMs(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end()) return 0.0;
    return it->second.clock_offset_ms;
}

double GlobalResourceTree::getNodeRttMs(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end()) return 0.0;
    return it->second.rtt_ms;
}

double GlobalResourceTree::getNodeMaxAbsClockOffsetMs(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end()) return 0.0;
    return it->second.max_abs_clock_offset_ms;
}

double GlobalResourceTree::getNodeClockResidualBoundMs(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end()) return 0.0;
    return computeClockResidualBoundMs(it->second);
}

double GlobalResourceTree::getNodeObsLagBoundMs(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end()) return 100.0;
    return it->second.obs_lag_bound_ms;
}

void GlobalResourceTree::setNodeTemporalBoundsOverride(const std::string& node_name, const nlohmann::json& ov) {
    if (!ov.is_object()) return;
    std::unique_lock<std::shared_mutex> lk(mtx_);
    if (ov.contains("nodes") && ov["nodes"].is_object()) {
        for (auto it = ov["nodes"].begin(); it != ov["nodes"].end(); ++it) {
            auto nit = nodes_.find(it.key());
            if (nit != nodes_.end() && it.value().is_object()) {
                applyTemporalBoundsToEntry(nit->second, it.value());
            }
        }
    }
    if (node_name.empty() || node_name == "*" || node_name == "ALL") {
        const bool has_top_fields =
            ov.contains("reset") ||
            ov.contains("clock_residual_bound_ms") ||
            ov.contains("simulated_clock_offset_ms") ||
            ov.contains("obs_lag_bound_ms") ||
            ov.contains("clock_skew_tolerance_ms") ||
            ov.contains("force_clock_drift_exceeded");
        if (has_top_fields) {
            for (auto& [_, entry] : nodes_) {
                applyTemporalBoundsToEntry(entry, ov);
            }
        }
    } else {
        auto it = nodes_.find(node_name);
        if (it != nodes_.end()) {
            applyTemporalBoundsToEntry(it->second, ov);
        }
    }
}

void GlobalResourceTree::clearTemporalBoundsOverrides() {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    for (auto& [_, entry] : nodes_) {
        entry.obs_lag_bound_ms = entry.config_obs_lag_bound_ms;
        entry.clock_residual_override_ms = entry.config_clock_residual_override_ms;
        entry.clock_skew_tolerance_ms = entry.config_clock_skew_tolerance_ms;
        entry.has_custom_skew_tolerance = entry.config_has_custom_skew_tolerance;
        entry.force_clock_drift_exceeded = false;
    }
}

void GlobalResourceTree::resetRunClockStats() {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    for (auto& [_, entry] : nodes_) {
        entry.max_abs_clock_offset_ms = entry.online ? std::fabs(entry.clock_offset_ms) : 0.0;
    }
}

double GlobalResourceTree::getMaxAbsClockSkewMs() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    double peak = 0.0;
    for (const auto& [_, entry] : nodes_) {
        if (entry.max_abs_clock_offset_ms > peak) {
            peak = entry.max_abs_clock_offset_ms;
        }
        if (entry.clock_residual_override_ms > peak) {
            peak = entry.clock_residual_override_ms;
        }
    }
    return peak;
}

bool GlobalResourceTree::isClockDriftExceeded(double default_tol_ms) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    for (const auto& [_, entry] : nodes_) {
        if (entry.force_clock_drift_exceeded) {
            return true;
        }
        const double tol = entry.has_custom_skew_tolerance ? entry.clock_skew_tolerance_ms : default_tol_ms;
        if (tol > 0.0) {
            if (entry.max_abs_clock_offset_ms > tol) {
                return true;
            }
            if ((entry.has_custom_skew_tolerance || entry.clock_residual_override_ms >= 0.0) &&
                computeClockResidualBoundMs(entry) > tol) {
                return true;
            }
        }
    }
    return false;
}

bool GlobalResourceTree::isSimStepSyncOk() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    for (const auto& name : ordered_names_) {
        const auto& e = nodes_.at(name);
        const bool is_sim_node = (e.type == "SIM") ||
            (e.config.is_object() && e.config.value("plugin_so", "").find("sim_replay") != std::string::npos);
        if (!is_sim_node || e.subtree.empty()) continue;

        std::optional<nlohmann::json> val;
        const std::string ctrl_sub = e.config.is_object() ? e.config.value("control_subtree", "") : "";
        if (!ctrl_sub.empty()) {
            val = ResourceTree::queryFrontendTreeJson(
                e.subtree, "/root/" + e.name + "/" + ctrl_sub + "/等速步进同步正常");
        }
        if (!val.has_value()) {
            std::function<void(const nlohmann::json&)> findAttr = [&](const nlohmann::json& j) {
                if (val.has_value() || !j.is_object()) return;
                if (j.value("resourceType", "") == "Attribute" &&
                    j.value("resourceName", "") == "等速步进同步正常" &&
                    j.contains("data") && j["data"].is_object() && j["data"].contains("value")) {
                    val = j["data"]["value"];
                    return;
                }
                if (j.contains("children") && j["children"].is_array()) {
                    for (const auto& ch : j["children"]) findAttr(ch);
                }
            };
            findAttr(e.subtree);
        }
        if (val.has_value()) {
            if (val->is_boolean() && !val->get<bool>()) return false;
            if (val->is_number() && val->get<double>() == 0.0) return false;
            if (val->is_string()) {
                const std::string s = val->get<std::string>();
                if (s == "false" || s == "0") return false;
            }
        }
    }
    return true;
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
            {"category_label", e.config.is_object() ? e.config.value("category_label", "") : ""},
            {"lane_color", e.config.is_object() ? e.config.value("lane_color", "") : ""},
            {"online", e.online},
            {"last_heartbeat_ms", e.last_heartbeat_ms},
            {"clock_offset_ms", e.clock_offset_ms},
            {"max_abs_clock_offset_ms", e.max_abs_clock_offset_ms},
            {"clock_skew_tolerance_ms", e.clock_skew_tolerance_ms},
            {"clock_residual_bound_ms", computeClockResidualBoundMs(e)},
            {"obs_lag_bound_ms", e.obs_lag_bound_ms},
            {"force_clock_drift_exceeded", e.force_clock_drift_exceeded},
            {"rtt_ms", e.rtt_ms},
            {"clock_sync_count", e.clock_sync_count},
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
    // Extract /root/<节点名>/... (supports shorthand /<节点名>/...)
    std::string q = ResourceTree::canonicalizeGlobalPath(query);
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

nlohmann::json GlobalResourceTree::getCommandMetadata(const std::string& raw_path) const {
    std::string path = ResourceTree::canonicalizeGlobalPath(raw_path);
    if (path.rfind("/root/", 0) != 0) return nlohmann::json::object();
    std::string rest = path.substr(6);
    auto slash = rest.find('/');
    std::string node_name = (slash == std::string::npos) ? rest : rest.substr(0, slash);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end() || it->second.subtree.empty()) return nlohmann::json::object();

    std::vector<std::string> parts;
    std::stringstream ss(path);
    std::string seg;
    while (std::getline(ss, seg, '/')) {
        if (!seg.empty()) parts.push_back(seg);
    }
    const nlohmann::json* cur = &it->second.subtree;
    std::size_t start_idx = (!parts.empty() && parts[0] == "root") ? 1 : 0;
    for (std::size_t i = start_idx; i < parts.size(); ++i) {
        if (!cur->contains("children") || !(*cur)["children"].is_array()) return nlohmann::json::object();
        const nlohmann::json* next = nullptr;
        for (const auto& ch : (*cur)["children"]) {
            if (ch.value("resourceName", "") == parts[i]) {
                next = &ch;
                break;
            }
        }
        if (!next) return nlohmann::json::object();
        cur = next;
    }
    if (cur->value("resourceType", "") != "Command") return nlohmann::json::object();
    return *cur;
}

std::string GlobalResourceTree::getNodeBusinessIp(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it != nodes_.end()) return it->second.ip;
    for (const auto& [_, e] : nodes_) {
        if (e.slug == node_name) return e.ip;
    }
    return "";
}

std::optional<int> GlobalResourceTree::getCommandTimeoutMs(const std::string& raw_path) const {
    std::string path = ResourceTree::canonicalizeGlobalPath(raw_path);
    if (path.rfind("/root/", 0) != 0) return std::nullopt;
    std::string rest = path.substr(6);
    auto slash = rest.find('/');
    std::string node_name = (slash == std::string::npos) ? rest : rest.substr(0, slash);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it == nodes_.end() || it->second.subtree.empty()) return std::nullopt;

    std::vector<std::string> parts;
    std::stringstream ss(path);
    std::string seg;
    while (std::getline(ss, seg, '/')) {
        if (!seg.empty()) parts.push_back(seg);
    }
    const nlohmann::json* cur = &it->second.subtree;
    std::size_t start_idx = (!parts.empty() && parts[0] == "root") ? 1 : 0;
    for (std::size_t i = start_idx; i < parts.size(); ++i) {
        if (!cur->contains("children") || !(*cur)["children"].is_array()) return std::nullopt;
        const nlohmann::json* next = nullptr;
        for (const auto& ch : (*cur)["children"]) {
            if (ch.value("resourceName", "") == parts[i]) {
                next = &ch;
                break;
            }
        }
        if (!next) return std::nullopt;
        cur = next;
    }
    if (cur->value("resourceType", "") == "Command" && cur->contains("timeout_ms") && (*cur)["timeout_ms"].is_number_integer()) {
        int tmo = (*cur)["timeout_ms"].get<int>();
        if (tmo > 0) return tmo;
    }
    return std::nullopt;
}

std::string GlobalResourceTree::resolveNativeCommandPath(const std::string& node_name) const {
    if (node_name.empty()) return "";
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    if (it != nodes_.end()) {
        // 1. Search live reported subtree for a Command accepting sql_cmd parameter
        if (!it->second.subtree.empty()) {
            std::string found;
            std::function<void(const nlohmann::json&)> walk = [&](const nlohmann::json& j) {
                if (!found.empty() || !j.is_object()) return;
                if (j.value("resourceType", "") == "Command") {
                    bool has_sql_param = false;
                    if (j.contains("params") && j["params"].is_object() && j["params"].contains("sql_cmd")) {
                        has_sql_param = true;
                    }
                    if (!has_sql_param && j.contains("paramDefs") && j["paramDefs"].is_array()) {
                        for (const auto& p : j["paramDefs"]) {
                            if (p.is_object() && p.value("name", "") == "sql_cmd") {
                                has_sql_param = true;
                                break;
                            }
                        }
                    }
                    if (has_sql_param && j.contains("path") && j["path"].is_string()) {
                        found = j["path"].get<std::string>();
                        return;
                    }
                }
                if (j.contains("children") && j["children"].is_array()) {
                    for (const auto& ch : j["children"]) walk(ch);
                }
            };
            walk(it->second.subtree);
            if (!found.empty()) return found;
        }
        // 2. Check node config business_subtree / native_stmt_command
        const auto& cfg = it->second.config;
        if (cfg.is_object()) {
            std::string sub = cfg.value("business_subtree", "");
            std::string cmd = cfg.value("native_stmt_command", "");
            if (!sub.empty() && !cmd.empty()) {
                return "/root/" + node_name + "/" + sub + "/" + cmd;
            }
        }
    }
    return "/root/" + node_name + "/业务状态/执行原生语句";
}

int64_t GlobalResourceTree::getNodeLastTreeUpdateEpochMs(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    return (it != nodes_.end()) ? it->second.last_tree_update_epoch_ms : 0;
}

int64_t GlobalResourceTree::getNodeLastTreeSourceEpochMs(const std::string& node_name) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = nodes_.find(node_name);
    return (it != nodes_.end()) ? it->second.last_tree_source_epoch_ms : 0;
}

std::vector<std::string> GlobalResourceTree::listConfiguredNodeNames() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    return ordered_names_;
}

}  // namespace thesis
