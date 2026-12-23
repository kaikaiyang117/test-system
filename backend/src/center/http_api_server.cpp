#include "center/http_api_server.hpp"
#include <filesystem>
#include <fstream>
#include <set>
#include "common/logger.hpp"
#include "common/time_utils.hpp"
#include "compiler/script_compiler.hpp"

namespace fs = std::filesystem;

namespace thesis {

namespace {

void sendJson(httplib::Response& res, const nlohmann::json& body, int status = 200) {
    res.status = status;
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
    res.set_content(body.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace),
                    "application/json; charset=utf-8");
}

std::string sanitizeFilename(const std::string& name) {
    std::string out;
    for (char c : name) {
        if (c == '/' || c == '\\' || c == ':') continue;
        out += c;
    }
    return out;
}

}  // namespace

HttpApiServer::HttpApiServer(const std::string& testcase_dir,
                             GlobalResourceTree& global_tree,
                             TaskDispatcher& dispatcher,
                             StepController& step_ctrl,
                             StageScheduler& scheduler,
                             SqliteStore& store)
    : testcase_dir_(testcase_dir),
      global_tree_(global_tree),
      dispatcher_(dispatcher),
      step_ctrl_(step_ctrl),
      scheduler_(scheduler),
      store_(store) {
    registerRoutes();
}

HttpApiServer::~HttpApiServer() {
    stop();
}

bool HttpApiServer::start(const std::string& host, uint16_t port) {
    if (running_.exchange(true)) return true;
    worker_ = std::thread([this, host, port]() {
        LOG_INFO("HttpApiServer", "中心 HTTP 接口服务已启动: http://" + host + ":" + std::to_string(port));
        if (!server_.listen(host.c_str(), port)) {
            LOG_ERROR("HttpApiServer", "监听 HTTP 端口失败: " + std::to_string(port));
            running_.store(false);
        }
    });
    return true;
}

void HttpApiServer::stop() {
    if (!running_.exchange(false)) return;
    server_.stop();
    if (worker_.joinable()) worker_.join();
}

void HttpApiServer::registerRoutes() {
    server_.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.status = 204;
    });

    server_.Get("/api/health", [this](const httplib::Request&, httplib::Response& res) {
        sendJson(res, {
            {"ok", true},
            {"service", "test_center"},
            {"timestamp_ms", nowEpochMs()},
            {"running_test", scheduler_.isRunning()}
        });
    });

    server_.Get("/api/cluster", [this](const httplib::Request&, httplib::Response& res) {
        sendJson(res, {
            {"ok", true},
            {"config", global_tree_.getClusterConfigJson()},
            {"nodes", global_tree_.getNodesStatusJson()}
        });
    });

    server_.Get("/api/status", [this](const httplib::Request&, httplib::Response& res) {
        auto nodes = global_tree_.getNodesStatusJson();
        int online_cnt = 0;
        for (const auto& n : nodes) {
            if (n.value("online", false)) ++online_cnt;
        }
        sendJson(res, {
            {"ok", true},
            {"online_count", online_cnt},
            {"total_count", nodes.size()},
            {"nodes", nodes},
            {"active_run", scheduler_.activeRunSnapshot()}
        });
    });

    server_.Get("/api/tree", [this](const httplib::Request& req, httplib::Response& res) {
        if (req.has_param("node")) {
            std::string node_name = req.get_param_value("node");
            if (req.has_param("refresh") && req.get_param_value("refresh") == "1") {
                dispatcher_.refreshNodeSnapshot(node_name);
            }
            sendJson(res, global_tree_.getNodeTreeJson(node_name));
            return;
        }
        sendJson(res, global_tree_.getGlobalTreeJson());
    });

    server_.Get("/api/agents/callHistory", [this](const httplib::Request& req, httplib::Response& res) {
        std::string path = req.has_param("path") ? req.get_param_value("path") : "";
        int limit = req.has_param("limit") ? std::stoi(req.get_param_value("limit")) : 60;
        auto recs = global_tree_.queryHistory(path, static_cast<std::size_t>(std::max(1, limit)));
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& r : recs) arr.push_back(r.toJson());
        sendJson(res, {{"ok", true}, {"history", arr}});
    });

    server_.Post("/api/manual/command", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "请求体 JSON 格式错误"}}, 400);
            return;
        }
        std::string path = body.value("path", "");
        std::string node_name = body.value("node_name", "");
        if (node_name.empty()) {
            node_name = AssertionEvaluator::extractOwnerNodeFromPath(path);
        }
        nlohmann::json args = body.value("args", nlohmann::json::object());
        int default_tmo = global_tree_.getCommandTimeoutMs(path).value_or(30000);
        int timeout_ms = body.value("timeout_ms", default_tmo);
        if (timeout_ms <= 0) timeout_ms = default_tmo;
        auto out = dispatcher_.forwardManualCommand(node_name, path, args, timeout_ms);
        sendJson(res, out);
    });

    // Test case files management
    server_.Get("/api/testcases", [this](const httplib::Request&, httplib::Response& res) {
        nlohmann::json list = nlohmann::json::array();
        if (fs::exists(testcase_dir_)) {
            for (const auto& entry : fs::directory_iterator(testcase_dir_)) {
                if (!entry.is_regular_file()) continue;
                if (entry.path().extension() == ".tdsl") {
                    std::string stem = entry.path().stem().string();
                    std::string case_name;
                    fs::path flow_path = fs::path(testcase_dir_) / (stem + ".flow.json");
                    if (fs::exists(flow_path)) {
                        try {
                            std::ifstream ffs(flow_path);
                            auto fj = nlohmann::json::parse(ffs);
                            case_name = fj.value("case_name", "");
                        } catch (...) {
                        }
                    }
                    if (case_name.empty()) {
                        std::ifstream tfs(entry.path());
                        std::string line;
                        while (std::getline(tfs, line)) {
                            auto q1 = line.find('"');
                            auto q2 = (q1 != std::string::npos) ? line.find('"', q1 + 1) : std::string::npos;
                            if (line.find("用例") != std::string::npos && q1 != std::string::npos && q2 != std::string::npos) {
                                case_name = line.substr(q1 + 1, q2 - q1 - 1);
                                break;
                            }
                        }
                    }
                    list.push_back({
                        {"id", stem},
                        {"filename", entry.path().filename().string()},
                        {"case_name", case_name}
                    });
                }
            }
        }
        sendJson(res, {{"ok", true}, {"testcases", list}});
    });

    server_.Get("/api/testcases/detail", [this](const httplib::Request& req, httplib::Response& res) {
        std::string id = sanitizeFilename(req.get_param_value("id"));
        if (id.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 id 参数"}}, 400);
            return;
        }
        fs::path tdsl_path = fs::path(testcase_dir_) / (id + ".tdsl");
        if (!fs::exists(tdsl_path)) {
            sendJson(res, {{"ok", false}, {"error", "未找到测试脚本: " + id}}, 404);
            return;
        }
        std::ifstream ifs(tdsl_path);
        std::string dsl((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        auto compiled = ScriptCompiler::compileDsl(dsl, &global_tree_);
        sendJson(res, {
            {"ok", true},
            {"id", id},
            {"dsl_text", dsl},
            {"compile", compiled.toJson()}
        });
    });

    server_.Post("/api/testcases/save", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        std::string id = sanitizeFilename(body.value("id", ""));
        std::string dsl_text = body.value("dsl_text", "");
        if (id.empty() || dsl_text.empty()) {
            sendJson(res, {{"ok", false}, {"error", "id 与 dsl_text 不能为空"}}, 400);
            return;
        }
        fs::create_directories(testcase_dir_);
        auto compiled = ScriptCompiler::compileDsl(dsl_text, &global_tree_);
        {
            std::ofstream ofs(fs::path(testcase_dir_) / (id + ".tdsl"));
            ofs << dsl_text;
        }
        {
            std::ofstream ofs(fs::path(testcase_dir_) / (id + ".flow.json"));
            ofs << compiled.flow_graph.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
        }
        sendJson(res, {{"ok", true}, {"id", id}, {"compile", compiled.toJson()}});
    });

    // Bidirectional Script <-> Flowchart Compiler endpoints
    server_.Post("/api/compiler/parse", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        auto compiled = ScriptCompiler::compileDsl(body.value("dsl_text", ""), &global_tree_);
        sendJson(res, compiled.toJson());
    });

    server_.Post("/api/compiler/to-dsl", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        nlohmann::json fg = body.contains("flow_graph") ? body["flow_graph"] : body;
        auto compiled = ScriptCompiler::flowGraphToDsl(fg, &global_tree_);
        sendJson(res, compiled.toJson());
    });

    // Test Run execution & single-step debug control
    server_.Post("/api/runs/start", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }

        CompileResult compiled;
        if (body.contains("dsl_text") && body["dsl_text"].is_string()) {
            compiled = ScriptCompiler::compileDsl(body["dsl_text"].get<std::string>(), &global_tree_);
        } else if (body.contains("flow_graph") && body["flow_graph"].is_object()) {
            compiled = ScriptCompiler::flowGraphToDsl(body["flow_graph"], &global_tree_);
        } else {
            sendJson(res, {{"ok", false}, {"error", "需提供 dsl_text 或 flow_graph"}}, 400);
            return;
        }

        if (!compiled.ok) {
            sendJson(res, {
                {"ok", false},
                {"error", "测试脚本检查未通过，请先修正语法或节点配置错误"},
                {"diagnostics", compiled.diagnostics}
            }, 400);
            return;
        }

        bool single_step = body.value("single_step", false);
        std::set<std::string> bps;
        if (body.contains("breakpoints") && body["breakpoints"].is_array()) {
            for (const auto& b : body["breakpoints"]) {
                if (b.is_string()) bps.insert(b.get<std::string>());
            }
        }

        auto start_res = scheduler_.startRun(compiled.spec, compiled.dsl_text, single_step, bps);
        sendJson(res, start_res, start_res.value("ok", false) ? 200 : 409);
    });

    server_.Post("/api/runs/cancel", [this](const httplib::Request&, httplib::Response& res) {
        bool ok = scheduler_.cancelActiveRun();
        sendJson(res, {{"ok", ok}, {"message", ok ? "已发送取消与环境清理指令" : "当前无运行中的测试"}});
    });

    server_.Get("/api/runs/active", [this](const httplib::Request&, httplib::Response& res) {
        sendJson(res, {{"ok", true}, {"active_run", scheduler_.activeRunSnapshot()}});
    });

    server_.Post("/api/debug/control", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        std::string action = body.value("action", "");
        if (action == "enable_step") step_ctrl_.setStepMode(true);
        else if (action == "disable_step") step_ctrl_.setStepMode(false);
        else if (action == "pause") step_ctrl_.requestPause();
        else if (action == "step_next") step_ctrl_.stepNext();
        else if (action == "resume") step_ctrl_.resumeContinuous();
        else if (action == "set_breakpoints" && body.contains("breakpoints") && body["breakpoints"].is_array()) {
            std::set<std::string> bps;
            for (const auto& b : body["breakpoints"]) {
                if (b.is_string()) bps.insert(b.get<std::string>());
            }
            step_ctrl_.setBreakpoints(bps);
        }
        sendJson(res, {{"ok", true}, {"debug", step_ctrl_.statusJson()}});
    });

    // SQLite Historical Test Reports & Multi-Node Sample Curves
    server_.Get("/api/runs", [this](const httplib::Request& req, httplib::Response& res) {
        int limit = req.has_param("limit") ? std::stoi(req.get_param_value("limit")) : 50;
        sendJson(res, {{"ok", true}, {"runs", store_.listRuns(limit)}});
    });

    server_.Get("/api/runs/detail", [this](const httplib::Request& req, httplib::Response& res) {
        std::string run_id = req.get_param_value("run_id");
        if (run_id.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 run_id 参数"}}, 400);
            return;
        }
        auto detail = store_.getRunDetail(run_id);
        if (detail.empty()) {
            sendJson(res, {{"ok", false}, {"error", "未找到测试运行记录: " + run_id}}, 404);
            return;
        }
        detail["ok"] = true;
        sendJson(res, detail);
    });

    server_.Get("/api/runs/samples", [this](const httplib::Request& req, httplib::Response& res) {
        std::string run_id = req.get_param_value("run_id");
        if (run_id.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 run_id 参数"}}, 400);
            return;
        }
        std::string node_name = req.has_param("node_name") ? req.get_param_value("node_name") : "";
        std::string metric_path = req.has_param("metric_path") ? req.get_param_value("metric_path") : "";
        int limit = req.has_param("limit") ? std::stoi(req.get_param_value("limit")) : 6000;
        sendJson(res, {
            {"ok", true},
            {"run_id", run_id},
            {"samples", store_.queryRunSamples(run_id, node_name, metric_path, limit)}
        });
    });
}

}  // namespace thesis
