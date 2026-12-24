#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <httplib.h>
#include "center/center_tcp_server.hpp"
#include "center/global_resource_tree.hpp"
#include "center/profile_manager.hpp"
#include "center/sqlite_store.hpp"
#include "center/stage_scheduler.hpp"
#include "center/step_controller.hpp"
#include "center/task_dispatcher.hpp"
#include "center/ws_push_server.hpp"

namespace thesis {

class HttpApiServer {
public:
    HttpApiServer(const std::string& testcase_dir,
                  ProfileManager& profile_mgr,
                  WsPushServer& ws_server,
                  CenterTcpServer& tcp_server,
                  GlobalResourceTree& global_tree,
                  TaskDispatcher& dispatcher,
                  StepController& step_ctrl,
                  StageScheduler& scheduler,
                  SqliteStore& store);
    ~HttpApiServer();

    bool start(const std::string& host, uint16_t port);
    void stop();

private:
    void registerRoutes();
    std::string currentTestcaseDir() const;

    std::string testcase_dir_;
    ProfileManager& profile_mgr_;
    WsPushServer& ws_server_;
    CenterTcpServer& tcp_server_;
    GlobalResourceTree& global_tree_;
    TaskDispatcher& dispatcher_;
    StepController& step_ctrl_;
    StageScheduler& scheduler_;
    SqliteStore& store_;

    httplib::Server server_;
    std::thread worker_;
    std::atomic<bool> running_{false};
};

}  // namespace thesis
