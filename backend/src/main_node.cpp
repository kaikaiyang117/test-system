#include <dlfcn.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <csignal>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <nlohmann/json.hpp>

#include "common/logger.hpp"
#include "common/path_resolver.hpp"
#include <httplib.h>
#include "common/resource_descriptor_loader.hpp"
#include "common/resource_tree.hpp"
#include "common/time_utils.hpp"
#include "node/drivers/fault_injection_driver.hpp"
#include "node/drivers/packet_replay_driver.hpp"
#include "node/drivers/http_port_driver.hpp"
#include "node/drivers/process_host_driver.hpp"
#include "node/fault_recovery_timer.hpp"
#include "node/local_step_executor.hpp"
#include "node/node_tcp_client.hpp"
#include "node/periodic_sampler.hpp"
#include "node/scheduled_task_runner.hpp"
#include "node/table_window_subscriber.hpp"
#include "plugin/extension_plugin.hpp"
#include "protocol/mgmt_protocol.hpp"

namespace {
std::atomic<bool> g_shutdown{false};

void onSignal(int) {
    g_shutdown.store(true);
}
}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    std::string config_path;
    std::string remote_node_id;
    std::string remote_center_http = "127.0.0.1:10088";
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "--config" || arg == "-c") && i + 1 < argc) {
            config_path = argv[++i];
        } else if (arg == "--name" && i + 1 < argc) {
            remote_node_id = argv[++i];
        } else if (arg == "--center-http" && i + 1 < argc) {
            remote_center_http = argv[++i];
        }
    }
    if (config_path.empty() && remote_node_id.empty()) {
        std::cerr << "用法: test_node --config <node_config.json> | --name <node_slug_or_name> [--center-http <host:port>]\n";
        return 2;
    }

    nlohmann::json cfg;
    const std::string repo_root = thesis::PathResolver::detectRepoRoot(config_path);
    if (!config_path.empty()) {
        std::ifstream ifs(config_path);
        if (!ifs.is_open()) {
            std::cerr << "无法打开节点配置文件: " << config_path << "\n";
            return 2;
        }
        cfg = nlohmann::json::parse(ifs);
        cfg["_config_file_path"] = config_path;
    } else {
        std::string chost = remote_center_http;
        int cport = 10088;
        auto colon = chost.rfind(':');
        if (colon != std::string::npos) {
            try { cport = std::stoi(chost.substr(colon + 1)); } catch (...) {}
            chost = chost.substr(0, colon);
        }
        httplib::Client cli(chost, cport);
        cli.set_connection_timeout(3, 0);
        cli.set_read_timeout(5, 0);
        auto urlEncode = [](const std::string& s) {
            std::ostringstream enc;
            const char* hex = "0123456789ABCDEF";
            for (unsigned char c : s) {
                if (std::isalnum(c) || c == '-' || c == '_' || c == '.') enc << static_cast<char>(c);
                else enc << '%' << hex[(c >> 4) & 0xF] << hex[c & 0xF];
            }
            return enc.str();
        };
        std::string qpath = "/api/cluster/node-descriptor?name=" + urlEncode(remote_node_id);
        auto res = cli.Get(qpath.c_str());
        if (!res || res->status != 200) {
            std::cerr << "无法从中心端拉取远端节点配置描述 (" << remote_center_http << qpath << ")\n";
            return 2;
        }
        auto resp_doc = nlohmann::json::parse(res->body);
        if (!resp_doc.value("ok", false) || !resp_doc.contains("node_descriptor")) {
            std::cerr << "中心端返回节点配置描述错误: " << resp_doc.value("error", "unknown") << "\n";
            return 2;
        }
        cfg = resp_doc["node_descriptor"];
        if (!cfg.contains("center_host")) cfg["center_host"] = chost;
    }
    thesis::PathResolver::normalizeNodeConfigPaths(cfg, repo_root);
    if (thesis::ResourceDescriptorLoader::hasTwoLevelDescriptors(cfg)) {
        auto preflight = thesis::ResourceDescriptorLoader::loadAndValidate(cfg, config_path);
        if (!preflight.ok) {
            std::cerr << "资源描述文件合规规则校验失败 (" << config_path << "):\n";
            for (const auto& e : preflight.errors) {
                std::cerr << "  - " << e << "\n";
            }
            return 4;
        }
    }
    if (!cfg.contains("peer_node_ips")) {
        namespace fs = std::filesystem;
        fs::path cdir = fs::path(config_path).parent_path();
        std::vector<fs::path> candidates = {cdir / "cluster_nodes.json", cdir.parent_path() / "cluster_nodes.json"};
        for (const auto& cp : candidates) {
            std::error_code ec;
            if (fs::exists(cp, ec)) {
                try {
                    std::ifstream cifs(cp);
                    nlohmann::json cdoc = nlohmann::json::parse(cifs);
                    if (cdoc.contains("nodes") && cdoc["nodes"].is_array()) {
                        nlohmann::json pmap = nlohmann::json::object();
                        for (const auto& item : cdoc["nodes"]) {
                            if (!item.is_object()) continue;
                            std::string ip = item.value("ip", "");
                            std::string nm = item.value("name", "");
                            std::string sl = item.value("slug", "");
                            if (!ip.empty() && !nm.empty()) pmap[nm] = ip;
                            if (!ip.empty() && !sl.empty()) pmap[sl] = ip;
                        }
                        cfg["peer_node_ips"] = std::move(pmap);
                        break;
                    }
                } catch (...) {}
            }
        }
    }
    const std::string node_name = cfg.value("name", "unknown_node");
    std::string lock_key = cfg.value("slug", "");
    if (lock_key.empty()) {
        lock_key = node_name;
    }
    for (char& ch : lock_key) {
        if (ch == '/' || ch == '\\' || ch == ' ' || ch == '\t' || ch == ':') {
            ch = '_';
        }
    }
    const std::string lock_path = cfg.value("lock_file", "/tmp/thesis_test_node_" + lock_key + ".lock");
    int instance_lock_fd = ::open(lock_path.c_str(), O_CREAT | O_RDWR, 0666);
    if (instance_lock_fd < 0) {
        std::cerr << "无法创建单实例锁文件 (" << lock_path << ")\n";
        return 3;
    }
    if (::flock(instance_lock_fd, LOCK_EX | LOCK_NB) != 0) {
        std::cerr << "检测到同标识 test_node 实例已在运行，获取单实例锁失败: " << lock_path << "\n";
        ::close(instance_lock_fd);
        return 3;
    }
    {
        std::string pid_line = std::to_string(::getpid()) + "\n";
        if (::ftruncate(instance_lock_fd, 0) == 0) {
            auto written = ::write(instance_lock_fd, pid_line.data(), pid_line.size());
            (void)written;
        }
    }

    LOG_INFO("test_node", "正在启动节点测试执行服务: " + node_name);

    struct DlHandleGuard {
        void* handle = nullptr;
        ~DlHandleGuard() {
            if (handle) {
                ::dlclose(handle);
            }
        }
    } plugin_dl_guard;

    thesis::ResourceTree tree(node_name);
    tree.ensureObject("/root/" + node_name);

    thesis::FaultRecoveryTimer fault_timer;
    fault_timer.start();

    thesis::ProcessHostDriver proc_driver(cfg, tree);
    proc_driver.initialize();

    thesis::HttpPortDriver port_driver(cfg, tree);
    port_driver.initialize();

    thesis::FaultInjectionDriver fault_driver(cfg, tree, fault_timer);
    fault_driver.initialize();

    thesis::PacketReplayDriver replay_driver(cfg, tree);
    replay_driver.initialize();

    void* plugin_handle = nullptr;
    std::unique_ptr<thesis::ITestExtensionPlugin> ext_plugin;
    const std::string plugin_so = cfg.value("plugin_so", "");
    const std::string plugin_dir = cfg.value("plugin_dir", ".");
    if (!plugin_so.empty()) {
        std::string so_path = plugin_dir + "/" + plugin_so;
        plugin_handle = ::dlopen(so_path.c_str(), RTLD_NOW | RTLD_LOCAL);
        plugin_dl_guard.handle = plugin_handle;
        if (!plugin_handle) {
            LOG_ERROR("test_node:" + node_name,
                      std::string("加载扩展动态库失败 (") + so_path + "): " + ::dlerror());
        } else {
            auto factory = reinterpret_cast<thesis::CreateExtensionPluginFn>(
                ::dlsym(plugin_handle, "create_test_extension_plugin"));
            if (factory) {
                ext_plugin.reset(factory());
                if (ext_plugin && ext_plugin->initialize(cfg, tree)) {
                    LOG_INFO("test_node:" + node_name,
                             "已加载扩展动态库: " + ext_plugin->pluginName() + " (" + plugin_so + ")");
                }
            }
        }
    }

    std::mutex io_refresh_mtx;
    std::atomic<int64_t> last_io_refresh_ms{0};
    std::atomic<int64_t> last_port_refresh_ms{0};
    const int64_t min_io_refresh_ms = std::max<int64_t>(50, cfg.value("driver_poll_interval_ms", 80));
    const int64_t min_port_refresh_ms = std::max<int64_t>(160, cfg.value("port_poll_interval_ms", 320));

    // Fast in-memory + throttled non-blocking I/O driver refresh so injected SUT faults never stall management plane
    auto refreshDriversFast = [&](bool allow_io_wait) {
        fault_driver.refreshFaultStatus();
        const int64_t now_st = thesis::nowSteadyMs();
        if (!allow_io_wait && now_st - last_io_refresh_ms.load() < min_io_refresh_ms) {
            return;
        }
        if (allow_io_wait) {
            std::lock_guard<std::mutex> lk(io_refresh_mtx);
            const int64_t cur_ms = thesis::nowSteadyMs();
            if (cur_ms - last_port_refresh_ms.load() >= min_port_refresh_ms) {
                port_driver.refreshPorts();
                last_port_refresh_ms.store(thesis::nowSteadyMs());
            }
            if (cur_ms - last_io_refresh_ms.load() >= min_io_refresh_ms) {
                if (ext_plugin) ext_plugin->pollRefresh(tree);
                last_io_refresh_ms.store(thesis::nowSteadyMs());
            }
        } else {
            std::unique_lock<std::mutex> lk(io_refresh_mtx, std::try_to_lock);
            if (lk.owns_lock()) {
                const int64_t cur_ms = thesis::nowSteadyMs();
                if (cur_ms - last_port_refresh_ms.load() >= min_port_refresh_ms) {
                    port_driver.refreshPorts();
                    last_port_refresh_ms.store(thesis::nowSteadyMs());
                }
                if (ext_plugin) ext_plugin->pollRefresh(tree);
                last_io_refresh_ms.store(thesis::nowSteadyMs());
            }
        }
        fault_driver.refreshFaultStatus();
    };

    thesis::NodeTcpClient tcp_client(cfg, tree);
    thesis::PeriodicSampler sampler(node_name, tree, tcp_client);
    sampler.setPreSampleRefresh([&]() { refreshDriversFast(false); });
    sampler.start();

    thesis::LocalStepExecutor executor(node_name, tree, fault_timer);
    executor.setRefreshHook([&]() { refreshDriversFast(false); });

    thesis::TableWindowSubscriber table_sub(node_name, tree, tcp_client);
    table_sub.setPrePollRefresh([&]() { refreshDriversFast(false); });
    table_sub.start();

    thesis::ScheduledTaskRunner task_runner(node_name, cfg, tree, tcp_client, executor);
    task_runner.setRefreshHook([&]() { refreshDriversFast(false); });
    task_runner.start();

    tcp_client.setPreHeartbeatHook([&]() -> nlohmann::json {
        refreshDriversFast(false);
        return proc_driver.collectHostMetrics();
    });

    tcp_client.setDownlinkHandler([&](const std::string& type,
                                      const std::string& req_id,
                                      const nlohmann::json& payload) {
        if (type == thesis::proto::MSG_FORWARD_MANUAL) {
            const std::string path = payload.value("path", "");
            const nlohmann::json args = payload.value("args", nlohmann::json::object());
            auto res = tree.invokeCommand(path, args);
            fault_driver.refreshFaultStatus();
            tree.refreshDynamicAttributes();
            nlohmann::json out = res.toJson();
            out["node_name"] = node_name;
            out["path"] = path;
            out["updated_subtree"] = tree.toFrontendJson("/root", true);
            tcp_client.sendUplink(thesis::proto::MSG_CMD_RESULT, out, req_id);
            return;
        }
        if (type == thesis::proto::MSG_EXEC_STEPS) {
            uint64_t rev = 0;
            if (payload.contains("plan_revision") &&
                (payload["plan_revision"].is_number_unsigned() || payload["plan_revision"].is_number_integer())) {
                int64_t r = payload["plan_revision"].get<int64_t>();
                rev = r > 0 ? static_cast<uint64_t>(r) : 0;
            }
            const std::string stg = payload.value("stage", "");
            if (stg == "sync" && (rev == 0 || rev >= executor.minAcceptedRevision())) {
                refreshDriversFast(true);
            }
            auto res = executor.executeStepsPayload(payload);
            if (!res.value("expired", false)) {
                fault_driver.refreshFaultStatus();
                tree.refreshDynamicAttributes();
                const bool include_rows = (stg == "sync") || (tcp_client.heartbeatTreeMode() == "full");
                res["updated_subtree"] = tree.toFrontendJson("/root", include_rows);
            }
            tcp_client.sendUplink(thesis::proto::MSG_STEP_RESULT, res, req_id);
            return;
        }
        if (type == thesis::proto::MSG_LOAD_SHARD) {
            auto ack = task_runner.handleLoadShard(payload);
            tcp_client.sendUplink(thesis::proto::MSG_LOAD_SHARD_ACK, ack, req_id);
            return;
        }
        if (type == thesis::proto::MSG_START_REF_TIME) {
            task_runner.handleStartRefTime(payload);
            if (!req_id.empty()) {
                tcp_client.sendUplink(thesis::proto::MSG_CMD_RESULT, {{"ok", true}}, req_id);
            }
            return;
        }
        if (type == thesis::proto::MSG_CANCEL_SHARD) {
            auto ack = task_runner.handleCancelShard(payload);
            tcp_client.sendUplink(thesis::proto::MSG_CANCEL_SHARD_ACK, ack, req_id);
            return;
        }
        if (type == thesis::proto::MSG_EVENT_READY_NOTIFY) {
            task_runner.handleEventReadyNotify(payload);
            return;
        }
        if (type == thesis::proto::MSG_TABLE_WINDOW_CTRL) {
            if (payload.value("enable", true)) {
                refreshDriversFast(false);
            }
            auto ack = table_sub.handleControl(payload);
            tcp_client.sendUplink(thesis::proto::MSG_CMD_RESULT, ack, req_id);
            return;
        }
        if (type == thesis::proto::MSG_QUERY_TABLE_ROWS) {
            refreshDriversFast(true);
            const std::string tpath = payload.value("table_path", "");
            const std::size_t lim = static_cast<std::size_t>(std::max(1, payload.value("limit", 100)));
            const uint64_t after_c = static_cast<uint64_t>(
                std::max<int64_t>(0, payload.value("after_cursor", int64_t{0})));
            auto out = tree.querySingleTableJson(tpath, lim, after_c);
            out["node_name"] = node_name;
            tcp_client.sendUplink(thesis::proto::MSG_QUERY_TABLE_ROWS_ACK, out, req_id);
            return;
        }
        if (type == thesis::proto::MSG_CONFIG_SAMPLING) {
            sampler.configure(payload);
            tcp_client.sendUplink(thesis::proto::MSG_CMD_RESULT, {{"ok", true}}, req_id);
            return;
        }
        if (type == thesis::proto::MSG_CANCEL_TASK) {
            bool recover = payload.value("recover_faults", true);
            uint64_t rev = 0;
            if (payload.contains("plan_revision") &&
                (payload["plan_revision"].is_number_unsigned() || payload["plan_revision"].is_number_integer())) {
                int64_t r = payload["plan_revision"].get<int64_t>();
                rev = r > 0 ? static_cast<uint64_t>(r) : 0;
            }
            executor.cancelActiveExecution(recover, rev);
            task_runner.cancelAllForRun(rev);
            table_sub.stopAllForRun();
            sampler.stopSampling();
            fault_driver.refreshFaultStatus();
            tcp_client.sendUplink(thesis::proto::MSG_CMD_RESULT,
                                  {
                                      {"ok", true},
                                      {"plan_revision", rev},
                                      {"min_accepted_revision", executor.minAcceptedRevision()},
                                      {"message", "已取消当前运行任务"}
                                  },
                                  req_id);
            return;
        }
    });

    tcp_client.start();

    while (!g_shutdown.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }

    LOG_INFO("test_node:" + node_name, "正在停止服务并自动恢复全部未到期故障...");
    task_runner.stop();
    table_sub.stop();
    sampler.stop();
    tcp_client.stop();
    replay_driver.shutdown();
    fault_timer.stop();
    if (ext_plugin) {
        ext_plugin->shutdown();
        ext_plugin.reset();
    }
    return 0;
}
