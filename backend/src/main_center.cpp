#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <csignal>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <nlohmann/json.hpp>

#include "center/assertion_evaluator.hpp"
#include "center/center_tcp_server.hpp"
#include "center/global_resource_tree.hpp"
#include "center/http_api_server.hpp"
#include "center/profile_manager.hpp"
#include "center/sample_aggregator.hpp"
#include "center/sqlite_store.hpp"
#include "center/stage_scheduler.hpp"
#include "center/step_controller.hpp"
#include "center/task_dispatcher.hpp"
#include "center/ws_push_server.hpp"
#include "common/logger.hpp"
#include "common/path_resolver.hpp"

namespace {
std::atomic<bool> g_shutdown{false};
void onSignal(int) { g_shutdown.store(true); }
}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    const std::string boot_root = thesis::PathResolver::detectRepoRoot();
    std::string cfg_path = thesis::PathResolver::resolvePath("configs/center.json", boot_root);
    std::string requested_profile_id;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "--config" || arg == "-c") && i + 1 < argc) {
            cfg_path = argv[++i];
        } else if (arg == "--profile" && i + 1 < argc) {
            requested_profile_id = argv[++i];
        } else if (arg.rfind("--profile=", 0) == 0) {
            requested_profile_id = arg.substr(10);
        }
    }

    std::ifstream ifs(cfg_path);
    if (!ifs.is_open()) {
        std::cerr << "无法打开中心配置文件: " << cfg_path << "\n";
        return 2;
    }
    nlohmann::json center_cfg = nlohmann::json::parse(ifs);
    const std::string repo_root = thesis::PathResolver::detectRepoRoot(cfg_path);
    thesis::PathResolver::expandJsonTokensInPlace(center_cfg, repo_root);

    const std::string raw_cluster = center_cfg.value("cluster_config_path", "");
    const std::string cluster_cfg_path = raw_cluster.empty()
        ? ""
        : thesis::PathResolver::resolvePath(raw_cluster, repo_root);
    const std::string testcase_dir = thesis::PathResolver::resolvePath(
        center_cfg.value("testcase_dir", ""), repo_root, "testcases");
    std::string profiles_cfg_path = center_cfg.value("profiles_config_path", "");
    if (!profiles_cfg_path.empty()) {
        profiles_cfg_path = thesis::PathResolver::resolvePath(profiles_cfg_path, repo_root);
    } else if (!requested_profile_id.empty()) {
        auto candidate = std::filesystem::path(cfg_path).parent_path() / "profiles.json";
        if (std::filesystem::exists(candidate)) {
            profiles_cfg_path = candidate.string();
        }
    }

    const std::string db_path = thesis::PathResolver::resolvePath(
        center_cfg.value("sqlite_db_path", ""), repo_root, "runtime/test_records.db");
    std::filesystem::create_directories(std::filesystem::path(db_path).parent_path());

    const std::string lock_path = db_path + ".lock";
    int lock_fd = ::open(lock_path.c_str(), O_CREAT | O_RDWR, 0644);
    if (lock_fd >= 0) {
        if (::flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
            std::cerr << "已有 test_center 实例正在运行 (lock=" << lock_path << ")，拒绝重复启动!\n";
            ::close(lock_fd);
            return 3;
        }
    }

    thesis::SqliteStore store;
    if (!store.open(db_path)) {
        return 1;
    }

    thesis::GlobalResourceTree global_tree;
    thesis::ProfileManager profile_mgr;
    std::string prof_err;
    if (!profiles_cfg_path.empty() && std::filesystem::exists(profiles_cfg_path)) {
        if (!profile_mgr.initializeFromProfilesFile(profiles_cfg_path, requested_profile_id, global_tree, &prof_err)) {
            std::cerr << "加载被测集群配置档失败: " << prof_err << "\n";
            return 2;
        }
    } else {
        if (!profile_mgr.initializeStandalone(cluster_cfg_path, testcase_dir, global_tree, &prof_err)) {
            std::cerr << "加载集群节点清单文件失败: " << prof_err << "\n";
            return 2;
        }
    }

    thesis::WsPushServer ws_server;
    uint16_t ws_port = static_cast<uint16_t>(center_cfg.value("ws_port", 10089));
    if (!ws_server.start(ws_port)) {
        return 1;
    }

    thesis::SampleAggregator sample_agg(store, ws_server, &global_tree);

    thesis::CenterTcpServer tcp_server(global_tree, ws_server);
    tcp_server.setHeartbeatTreeMode(center_cfg.value("heartbeat_tree_mode", "summary_only"));
    if (center_cfg.contains("mgmt_jitter_min_ms") || center_cfg.contains("mgmt_jitter_max_ms")) {
        tcp_server.setSimulatedDownlinkJitterMs(
            center_cfg.value("mgmt_jitter_min_ms", 0),
            center_cfg.value("mgmt_jitter_max_ms", 0));
    }

    thesis::TaskDispatcher dispatcher(tcp_server, global_tree, ws_server);
    thesis::StepController step_ctrl(ws_server);
    thesis::AssertionEvaluator assertion_eval(global_tree, dispatcher);
    thesis::StageScheduler scheduler(dispatcher, step_ctrl, assertion_eval, sample_agg, store, ws_server);

    tcp_server.setSampleBatchCallback([&](const std::string& node_name, const nlohmann::json& payload) {
        sample_agg.onNodeSampleBatch(node_name, payload);
    });
    tcp_server.setStepResultCallback([&](const std::string& node_name, const nlohmann::json& payload) {
        scheduler.onPredispatchStepResult(node_name, payload);
    });
    tcp_server.setEventReadyCallback([&](const std::string& node_name, const nlohmann::json& payload) {
        scheduler.onEventReadyNotify(node_name, payload);
    });
    tcp_server.setTableDeltaCallback([&](const std::string& node_name, const nlohmann::json& payload) {
        scheduler.onTableDeltaBatch(node_name, payload);
    });

    uint16_t tcp_port = static_cast<uint16_t>(center_cfg.value("tcp_mgmt_port", 10087));
    int64_t hb_timeout = center_cfg.value("heartbeat_timeout_ms", 15000);
    if (!tcp_server.start(tcp_port, hb_timeout)) {
        return 1;
    }

    thesis::HttpApiServer http_server(
        testcase_dir, profile_mgr, ws_server, tcp_server, global_tree, dispatcher, step_ctrl, scheduler, store);
    uint16_t http_port = static_cast<uint16_t>(center_cfg.value("http_port", 10088));
    std::string host = center_cfg.value("center_host", "0.0.0.0");
    http_server.start(host, http_port);

    LOG_INFO("test_center",
             "中心控制节点已全部就绪 (HTTP=" + std::to_string(http_port) +
             ", WS=" + std::to_string(ws_port) +
             ", TCP=" + std::to_string(tcp_port) + ")");

    while (!g_shutdown.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }

    LOG_INFO("test_center", "正在优雅关闭中心控制节点...");
    scheduler.cancelActiveRun();
    http_server.stop();
    tcp_server.stop();
    ws_server.stop();
    store.close();
    if (lock_fd >= 0) {
        ::flock(lock_fd, LOCK_UN);
        ::close(lock_fd);
    }
    return 0;
}
