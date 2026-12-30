#include "center/http_api_server.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include "center/layered_verdict_engine.hpp"
#include "common/logger.hpp"
#include "common/path_resolver.hpp"
#include "node/drivers/http_port_driver.hpp"
#include "common/time_utils.hpp"
#include "compiler/script_compiler.hpp"
#include "compiler/semantic_checker.hpp"
#include "compiler/stn_planner.hpp"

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

int parseIntParam(const httplib::Request& req, const std::string& key, int default_val) {
    if (!req.has_param(key)) return default_val;
    try {
        return std::stoi(req.get_param_value(key));
    } catch (...) {
        return default_val;
    }
}

int64_t parseInt64Param(const httplib::Request& req, const std::string& key, int64_t default_val) {
    if (!req.has_param(key)) return default_val;
    try {
        return std::stoll(req.get_param_value(key));
    } catch (...) {
        return default_val;
    }
}

}  // namespace

HttpApiServer::HttpApiServer(const std::string& testcase_dir,
                             ProfileManager& profile_mgr,
                             WsPushServer& ws_server,
                             CenterTcpServer& tcp_server,
                             GlobalResourceTree& global_tree,
                             TaskDispatcher& dispatcher,
                             StepController& step_ctrl,
                             StageScheduler& scheduler,
                             SqliteStore& store)
    : testcase_dir_(testcase_dir),
      profile_mgr_(profile_mgr),
      ws_server_(ws_server),
      tcp_server_(tcp_server),
      global_tree_(global_tree),
      dispatcher_(dispatcher),
      step_ctrl_(step_ctrl),
      scheduler_(scheduler),
      store_(store) {
    registerRoutes();
}

std::string HttpApiServer::currentTestcaseDir() const {
    const std::string dynamic_dir = profile_mgr_.activeTestcaseDir();
    return dynamic_dir.empty() ? testcase_dir_ : dynamic_dir;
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
            {"running_test", scheduler_.isRunning()},
            {"active_profile_id", profile_mgr_.activeProfileId()}
        });
    });

    server_.Get("/api/profiles", [this](const httplib::Request&, httplib::Response& res) {
        sendJson(res, profile_mgr_.listProfilesJson());
    });

    server_.Get("/api/profiles/detail", [this](const httplib::Request& req, httplib::Response& res) {
        const std::string pid = req.has_param("profile_id")
            ? req.get_param_value("profile_id")
            : (req.has_param("id") ? req.get_param_value("id") : "");
        std::string err;
        int status = 200;
        auto out = profile_mgr_.getProfileDetailJson(pid, &err, &status);
        if (out.empty()) {
            sendJson(res, {{"ok", false}, {"error", err}}, status);
            return;
        }
        sendJson(res, out, status);
    });

    server_.Post("/api/profiles/activate", [this](const httplib::Request& req, httplib::Response& res) {
        if (scheduler_.isRunning()) {
            sendJson(res, {{"ok", false}, {"error", "当前有测试正在运行，禁止在线切换被测集群配置档"}}, 409);
            return;
        }
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "请求体 JSON 格式错误"}}, 400);
            return;
        }
        const std::string pid = body.value("profile_id", body.value("id", ""));
        if (pid.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 profile_id 参数"}}, 400);
            return;
        }
        nlohmann::json out;
        std::string err;
        int status = 200;
        if (!profile_mgr_.activateProfile(pid, tcp_server_, global_tree_, ws_server_, &out, &err, &status)) {
            sendJson(res, {{"ok", false}, {"error", err}}, status);
            return;
        }
        sendJson(res, out, 200);
    });

    server_.Post("/api/profiles/save", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "请求体 JSON 格式错误"}}, 400);
            return;
        }
        nlohmann::json out;
        std::string err;
        int status = 200;
        if (!profile_mgr_.saveProfile(body, global_tree_, ws_server_, &out, &err, &status)) {
            sendJson(res, {{"ok", false}, {"error", err}}, status);
            return;
        }
        sendJson(res, out, 200);
    });

    server_.Post("/api/profiles/delete", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "请求体 JSON 格式错误"}}, 400);
            return;
        }
        const std::string pid = body.value("profile_id", body.value("id", ""));
        const bool remove_files = body.value("remove_files", false);
        std::string err;
        int status = 200;
        if (!profile_mgr_.deleteProfile(pid, remove_files, &err, &status)) {
            sendJson(res, {{"ok", false}, {"error", err}}, status);
            return;
        }
        sendJson(res, {{"ok", true}, {"deleted_profile_id", pid}}, 200);
    });

    server_.Get("/api/cluster", [this](const httplib::Request&, httplib::Response& res) {
        sendJson(res, {
            {"ok", true},
            {"active_profile_id", profile_mgr_.activeProfileId()},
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
            {"active_profile_id", profile_mgr_.activeProfileId()},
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

    server_.Get("/api/tree/table", [this](const httplib::Request& req, httplib::Response& res) {
        std::string node_name = req.has_param("node")
            ? req.get_param_value("node")
            : (req.has_param("node_name") ? req.get_param_value("node_name") : "");
        std::string table_path = req.has_param("path")
            ? req.get_param_value("path")
            : (req.has_param("table_path") ? req.get_param_value("table_path") : "");
        if (node_name.empty() && !table_path.empty()) {
            node_name = AssertionEvaluator::extractOwnerNodeFromPath(table_path);
        }
        if (node_name.empty() || table_path.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 node 或 path 参数"}}, 400);
            return;
        }
        const int limit = std::max(1, parseIntParam(req, "limit", 100));
        const int64_t after_cursor = std::max<int64_t>(0, parseInt64Param(req, "after_cursor", 0));
        auto out = dispatcher_.queryNodeTableRows(node_name, table_path, limit, after_cursor);
        sendJson(res, out);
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
        const std::string tc_dir = currentTestcaseDir();
        if (fs::exists(tc_dir)) {
            for (const auto& entry : fs::directory_iterator(tc_dir)) {
                if (!entry.is_regular_file()) continue;
                if (entry.path().extension() == ".tdsl") {
                    std::string stem = entry.path().stem().string();
                    std::string case_name;
                    fs::path flow_path = fs::path(tc_dir) / (stem + ".flow.json");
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
        sendJson(res, {
            {"ok", true},
            {"active_profile_id", profile_mgr_.activeProfileId()},
            {"testcase_dir", tc_dir},
            {"testcases", list}
        });
    });

    server_.Get("/api/testcases/detail", [this](const httplib::Request& req, httplib::Response& res) {
        std::string id = sanitizeFilename(req.get_param_value("id"));
        if (id.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 id 参数"}}, 400);
            return;
        }
        const std::string tc_dir = currentTestcaseDir();
        fs::path tdsl_path = fs::path(tc_dir) / (id + ".tdsl");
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
        const std::string tc_dir = currentTestcaseDir();
        fs::create_directories(tc_dir);
        auto compiled = ScriptCompiler::compileDsl(dsl_text, &global_tree_);
        {
            std::ofstream ofs(fs::path(tc_dir) / (id + ".tdsl"));
            ofs << dsl_text;
        }
        {
            std::ofstream ofs(fs::path(tc_dir) / (id + ".flow.json"));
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

    server_.Post("/api/compiler/plan-preview", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }

        if (body.contains("subgraph") && body["subgraph"].is_object()) {
            auto stn_res = StnPlanner::solveSubgraph(body["subgraph"]);
            sendJson(res, {
                {"ok", stn_res.feasible},
                {"feasible", stn_res.feasible},
                {"diagnostics", stn_res.diagnostics},
                {"stn_plan", stn_res.plan_json},
                {"solve_time_ms", stn_res.solve_time_ms}
            });
            return;
        }

        if (body.contains("dsl_text") && body["dsl_text"].is_string()) {
            auto compiled = ScriptCompiler::compileDsl(body["dsl_text"].get<std::string>(), &global_tree_);
            auto out = compiled.toJson();
            out["feasible"] = compiled.ok;
            sendJson(res, out);
            return;
        }

        if (body.contains("spec") && body["spec"].is_object()) {
            auto stn_res = StnPlanner::solveSpec(body["spec"], &global_tree_);
            sendJson(res, {
                {"ok", stn_res.feasible},
                {"feasible", stn_res.feasible},
                {"diagnostics", stn_res.diagnostics},
                {"stn_plan", stn_res.plan_json},
                {"solve_time_ms", stn_res.solve_time_ms}
            });
            return;
        }

        if (body.contains("flow_graph") && body["flow_graph"].is_object()) {
            auto compiled = ScriptCompiler::flowGraphToDsl(body["flow_graph"], &global_tree_);
            auto out = compiled.toJson();
            out["feasible"] = compiled.ok;
            sendJson(res, out);
            return;
        }

        sendJson(res, {{"ok", false}, {"error", "需提供 dsl_text、spec 或 subgraph"}}, 400);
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
        const bool from_raw_spec =
            !(body.contains("dsl_text") && body["dsl_text"].is_string()) &&
            !(body.contains("flow_graph") && body["flow_graph"].is_object()) &&
            ((body.contains("spec") && body["spec"].is_object()) ||
             (body.contains("compiled_spec") && body["compiled_spec"].is_object()));

        if (body.contains("dsl_text") && body["dsl_text"].is_string()) {
            compiled = ScriptCompiler::compileDsl(body["dsl_text"].get<std::string>(), &global_tree_);
        } else if (body.contains("flow_graph") && body["flow_graph"].is_object()) {
            compiled = ScriptCompiler::flowGraphToDsl(body["flow_graph"], &global_tree_);
        } else if (from_raw_spec) {
            compiled.spec = body.contains("spec") ? body["spec"] : body["compiled_spec"];
            compiled.dsl_text = body.value("dsl_source", "");
            if (!SemanticChecker::validate(compiled.spec, &global_tree_, compiled.diagnostics, true)) {
                compiled.ok = false;
            }
            auto stn_res = StnPlanner::solveSpec(compiled.spec, &global_tree_);
            compiled.stn_plan = stn_res.plan_json;
            for (const auto& d : stn_res.diagnostics) {
                compiled.diagnostics.push_back(d);
                if (d.is_object() && d.value("severity", "") == "error") {
                    compiled.ok = false;
                }
            }
            if (!stn_res.feasible) compiled.ok = false;
        } else {
            sendJson(res, {{"ok", false}, {"error", "需提供 dsl_text、flow_graph 或 spec"}}, 400);
            return;
        }

        // Enforce unified pretest online & static resource check when compileDsl / flowGraphToDsl ran in edit mode
        if (!from_raw_spec && compiled.ok) {
            std::vector<nlohmann::json> pretest_diags;
            if (!SemanticChecker::validate(compiled.spec, &global_tree_, pretest_diags, true)) {
                compiled.ok = false;
                for (const auto& d : pretest_diags) {
                    if (d.is_object() && d.value("severity", "") == "error") {
                        compiled.diagnostics.push_back(d);
                    }
                }
            }
        }

        if (!compiled.ok) {
            sendJson(res, {
                {"ok", false},
                {"error", "测试脚本检查未通过，请先修正语法、节点配置或时间约束冲突错误"},
                {"diagnostics", compiled.diagnostics},
                {"stn_plan", compiled.stn_plan}
            }, 400);
            return;
        }

        compiled.spec["stn_plan"] = compiled.stn_plan;
        compiled.spec["profile_id"] = profile_mgr_.activeProfileId();

        if (body.contains("dispatch_mode") && body["dispatch_mode"].is_string()) {
            const std::string dm = body["dispatch_mode"].get<std::string>();
            compiled.spec["dispatch_mode"] = (dm == "central_rpc") ? "central_rpc" : "predispatch";
        }
        if (body.contains("predispatch_lead_ms") && body["predispatch_lead_ms"].is_number()) {
            compiled.spec["predispatch_lead_ms"] = body["predispatch_lead_ms"].get<int64_t>();
        }
        if (body.contains("verdict_mode") && body["verdict_mode"].is_string()) {
            compiled.spec["verdict_mode"] = body["verdict_mode"].get<std::string>();
        }
        if (body.contains("enforce_temporal_verdict") && body["enforce_temporal_verdict"].is_boolean()) {
            compiled.spec["enforce_temporal_verdict"] = body["enforce_temporal_verdict"].get<bool>();
        }
        if (body.contains("clock_skew_tolerance_ms") && body["clock_skew_tolerance_ms"].is_number()) {
            compiled.spec["clock_skew_tolerance_ms"] = body["clock_skew_tolerance_ms"].get<double>();
        }
        if (body.contains("parameters") && body["parameters"].is_object()) {
            if (!compiled.spec.contains("parameters") || !compiled.spec["parameters"].is_object()) {
                compiled.spec["parameters"] = nlohmann::json::object();
            }
            for (auto it = body["parameters"].begin(); it != body["parameters"].end(); ++it) {
                compiled.spec["parameters"][it.key()] = it.value();
            }
        }
        if (body.contains("mgmt_jitter_min_ms") || body.contains("mgmt_jitter_max_ms")) {
            const int jmin = body.value("mgmt_jitter_min_ms", tcp_server_.simulatedJitterMinMs());
            const int jmax = body.value("mgmt_jitter_max_ms", tcp_server_.simulatedJitterMaxMs());
            tcp_server_.setSimulatedDownlinkJitterMs(jmin, jmax);
            compiled.spec["mgmt_jitter_min_ms"] = tcp_server_.simulatedJitterMinMs();
            compiled.spec["mgmt_jitter_max_ms"] = tcp_server_.simulatedJitterMaxMs();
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
        int limit = parseIntParam(req, "limit", 50);
        std::string pid = req.has_param("profile_id")
            ? req.get_param_value("profile_id")
            : profile_mgr_.activeProfileId();
        sendJson(res, {
            {"ok", true},
            {"profile_id", pid},
            {"runs", store_.listRuns(limit, pid)}
        });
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
        int limit = parseIntParam(req, "limit", 6000);
        sendJson(res, {
            {"ok", true},
            {"run_id", run_id},
            {"samples", store_.queryRunSamples(run_id, node_name, metric_path, limit)}
        });
    });

    auto handleTableWindowQuery = [this](const std::string& run_id,
                                         const httplib::Request& req,
                                         httplib::Response& res) {
        if (run_id.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 run_id 参数"}}, 400);
            return;
        }
        const std::string sub_id = req.has_param("sub_id") ? req.get_param_value("sub_id") : "";
        const int snapshot_seq = parseIntParam(req, "snapshot_seq", 0);
        const std::string node_name = req.has_param("node_name")
            ? req.get_param_value("node_name")
            : (req.has_param("node") ? req.get_param_value("node") : "");
        const std::string table_path = req.has_param("table_path")
            ? req.get_param_value("table_path")
            : (req.has_param("path") ? req.get_param_value("path") : "");
        const int limit = std::max(1, parseIntParam(req, "limit", 5000));
        sendJson(res, {
            {"ok", true},
            {"run_id", run_id},
            {"rows", store_.queryTableWindowRows(run_id, sub_id, snapshot_seq, node_name, table_path, limit)}
        });
    };

    server_.Get("/api/runs/table-window-rows", [handleTableWindowQuery](const httplib::Request& req, httplib::Response& res) {
        handleTableWindowQuery(req.has_param("run_id") ? req.get_param_value("run_id") : "", req, res);
    });

    server_.Get(R"(/api/runs/([^/]+)/table-window-rows)", [handleTableWindowQuery](const httplib::Request& req, httplib::Response& res) {
        std::string run_id = (req.matches.size() > 1) ? std::string(req.matches[1]) : "";
        handleTableWindowQuery(run_id, req, res);
    });

    server_.Get("/api/runs/test-item-outcomes", [this](const httplib::Request& req, httplib::Response& res) {
        std::string run_id = req.has_param("run_id") ? req.get_param_value("run_id") : "";
        if (run_id.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 run_id 参数"}}, 400);
            return;
        }
        sendJson(res, {
            {"ok", true},
            {"run_id", run_id},
            {"outcomes", store_.queryTestItemOutcomes(run_id)}
        });
    });

    server_.Get(R"(/api/runs/([^/]+)/test-item-outcomes)", [this](const httplib::Request& req, httplib::Response& res) {
        std::string run_id = (req.matches.size() > 1) ? std::string(req.matches[1]) : "";
        if (run_id.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 run_id 参数"}}, 400);
            return;
        }
        sendJson(res, {
            {"ok", true},
            {"run_id", run_id},
            {"outcomes", store_.queryTestItemOutcomes(run_id)}
        });
    });

    server_.Get(R"(/api/runs/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        std::string run_id = (req.matches.size() > 1) ? std::string(req.matches[1]) : "";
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

    // Management-plane traffic statistics, heartbeat summary mode & simulated downlink jitter controls
    server_.Post("/api/admin/heartbeat-mode", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = req.body.empty() ? nlohmann::json::object() : nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        const std::string mode = body.value("mode", "");
        if (mode != "summary_only" && mode != "full") {
            sendJson(res, {{"ok", false}, {"error", "mode 须为 summary_only 或 full"}}, 400);
            return;
        }
        tcp_server_.setHeartbeatTreeMode(mode);
        if (body.value("reset_stats", false)) {
            tcp_server_.resetTrafficStats();
        }
        auto stats = tcp_server_.getTrafficStatsJson();
        sendJson(res, {
            {"ok", true},
            {"heartbeat_tree_mode", tcp_server_.heartbeatTreeMode()},
            {"traffic_stats", stats}
        });
    });

    server_.Get("/api/admin/traffic-stats", [this](const httplib::Request&, httplib::Response& res) {
        auto stats = tcp_server_.getTrafficStatsJson();
        stats["ok"] = true;
        stats["heartbeat_tree_mode"] = tcp_server_.heartbeatTreeMode();
        sendJson(res, stats);
    });

    server_.Post("/api/admin/mgmt-jitter", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = req.body.empty() ? nlohmann::json::object() : nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        const int min_ms = body.value("min_ms", 0);
        const int max_ms = body.value("max_ms", 0);
        tcp_server_.setSimulatedDownlinkJitterMs(min_ms, max_ms);
        sendJson(res, {
            {"ok", true},
            {"min_ms", tcp_server_.simulatedJitterMinMs()},
            {"max_ms", tcp_server_.simulatedJitterMaxMs()}
        });
    });

    server_.Post("/api/verdict/evaluate", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = req.body.empty() ? nlohmann::json::object() : nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }

        if (body.is_array()) {
            auto out = LayeredVerdictEngine::evaluateBatchComparison(body);
            if (out.is_object() && !out.contains("ok")) {
                out["ok"] = true;
            }
            sendJson(res, out);
            return;
        }

        if (body.is_object() && body.contains("samples") && body["samples"].is_array()) {
            auto out = LayeredVerdictEngine::evaluateBatchComparison(body["samples"]);
            if (out.is_object() && !out.contains("ok")) {
                out["ok"] = true;
            }
            sendJson(res, out);
            return;
        }

        if (!body.is_object()) {
            sendJson(res, {{"ok", false}, {"error", "请求体须为单个样本对象或包含 samples 数组的对象"}}, 400);
            return;
        }

        const nlohmann::json& sample =
            (body.contains("sample") && body["sample"].is_object()) ? body["sample"] : body;
        sendJson(res, {
            {"ok", true},
            {"layered_3d", LayeredVerdictEngine::evaluateItemSample(sample)},
            {"single_point_baseline", LayeredVerdictEngine::evaluateSinglePointBaseline(sample)}
        });
    });

    server_.Post("/api/dynamic/replan", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = req.body.empty() ? nlohmann::json::object() : nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        auto out = scheduler_.dynamicCoordinator().applyDynamicTakeover(body);
        sendJson(res, out);
    });


    // ---- Subtree Module Catalog & Remote Node Provisioning & Live Node Probe ----
    server_.Get("/api/subtrees", [this](const httplib::Request& req, httplib::Response& res) {
        const std::string repo_root = PathResolver::detectRepoRoot();
        const std::string pid = req.has_param("profile_id")
            ? req.get_param_value("profile_id")
            : profile_mgr_.activeProfileId();

        std::vector<std::pair<fs::path, std::string>> scan_dirs;
        scan_dirs.emplace_back(fs::path(repo_root) / "configs" / "subtrees", "subtrees/");
        if (!pid.empty()) {
            fs::path prof_sub = fs::path(repo_root) / "configs" / "profiles" / pid / "subtrees";
            std::error_code ec;
            if (fs::is_directory(prof_sub, ec)) {
                scan_dirs.emplace_back(prof_sub, "subtrees/");
            }
        }

        nlohmann::json items = nlohmann::json::array();
        std::set<std::string> seen_ids;
        for (const auto& [dir_p, prefix] : scan_dirs) {
            std::error_code ec;
            if (!fs::is_directory(dir_p, ec)) continue;
            std::vector<fs::path> files;
            for (const auto& ent : fs::directory_iterator(dir_p, ec)) {
                if (ent.is_regular_file() && ent.path().filename().string().find(".subtree.json") != std::string::npos) {
                    files.push_back(ent.path());
                }
            }
            std::sort(files.begin(), files.end());
            for (const auto& fp : files) {
                try {
                    std::ifstream ifs(fp);
                    auto doc = nlohmann::json::parse(ifs);
                    if (!doc.is_object()) continue;
                    std::string sid = doc.value("subtree_id", fp.stem().string());
                    std::string ref_path = prefix + fp.filename().string();
                    if (!seen_ids.insert(sid + "@" + fp.string()).second) continue;
                    std::string def_mount = doc.value("default_mount", "");
                    std::string domain = (def_mount.rfind("测试站组件", 0) == 0) ? "station" : "sut";
                    int attr_cnt = 0, tbl_cnt = 0, cmd_cnt = 0;
                    std::set<std::string> handlers;
                    if (doc.contains("resources") && doc["resources"].is_array()) {
                        for (const auto& r : doc["resources"]) {
                            if (!r.is_object()) continue;
                            std::string k = r.value("kind", "Attribute");
                            if (k == "Command") ++cmd_cnt;
                            else if (k == "DataTable" || k == "Table") ++tbl_cnt;
                            else ++attr_cnt;
                            if (r.contains("binding") && r["binding"].is_object()) {
                                std::string h = r["binding"].value("handler", "");
                                if (!h.empty()) handlers.insert(h);
                            }
                        }
                    }
                    items.push_back({
                        {"subtree_id", sid},
                        {"ref", ref_path},
                        {"filename", fp.filename().string()},
                        {"default_mount", def_mount},
                        {"domain", domain},
                        {"service_name", doc.value("service_name", "")},
                        {"description", doc.value("description", "")},
                        {"attr_count", attr_cnt},
                        {"table_count", tbl_cnt},
                        {"cmd_count", cmd_cnt},
                        {"handlers", handlers},
                        {"resources", doc.value("resources", nlohmann::json::array())}
                    });
                } catch (...) {}
            }
        }
        sendJson(res, {{"ok", true}, {"profile_id", pid}, {"subtrees", items}});
    });

    server_.Get("/api/cluster/node-descriptor", [this](const httplib::Request& req, httplib::Response& res) {
        const std::string target = req.has_param("name") ? req.get_param_value("name") : "";
        if (target.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少参数 name"}}, 400);
            return;
        }
        std::string err;
        int st_code = 200;
        const std::string pid = profile_mgr_.activeProfileId();
        auto detail = profile_mgr_.getProfileDetailJson(pid, &err, &st_code);
        if (detail.empty()) {
            sendJson(res, {{"ok", false}, {"error", err}}, st_code);
            return;
        }
        const std::string repo_root = PathResolver::detectRepoRoot();
        nlohmann::json matched;
        if (detail.contains("nodes") && detail["nodes"].is_array()) {
            for (const auto& nd : detail["nodes"]) {
                if (!nd.is_object()) continue;
                if (nd.value("name", "") == target || nd.value("slug", "") == target) {
                    matched = nd;
                    break;
                }
            }
        }
        if (matched.is_null()) {
            sendJson(res, {{"ok", false}, {"error", "未在当前配置档找到节点: " + target}}, 404);
            return;
        }

        auto embedSubtrees = [&](const std::string& key) {
            if (!matched.contains(key) || !matched[key].is_array()) return;
            nlohmann::json out_arr = nlohmann::json::array();
            for (const auto& ent : matched[key]) {
                std::string ref_s = ent.is_string() ? ent.get<std::string>() : (ent.is_object() ? ent.value("ref", "") : "");
                if (ref_s.empty()) {
                    out_arr.push_back(ent);
                    continue;
                }
                std::vector<fs::path> cands = {
                    fs::path(repo_root) / "configs" / "profiles" / pid / ref_s,
                    fs::path(repo_root) / "configs" / ref_s
                };
                bool loaded = false;
                for (const auto& cp : cands) {
                    std::error_code ec;
                    if (fs::is_regular_file(cp, ec)) {
                        try {
                            std::ifstream ifs(cp);
                            auto sdoc = nlohmann::json::parse(ifs);
                            if (ent.is_object()) {
                                if (ent.contains("mount_under")) sdoc["mount_under"] = ent["mount_under"];
                                if (ent.contains("service_name")) sdoc["service_name"] = ent["service_name"];
                                if (ent.contains("extra_resources") && sdoc.contains("resources") && sdoc["resources"].is_array()) {
                                    for (const auto& er : ent["extra_resources"]) sdoc["resources"].push_back(er);
                                }
                            }
                            out_arr.push_back(std::move(sdoc));
                            loaded = true;
                            break;
                        } catch (...) {}
                    }
                }
                if (!loaded) out_arr.push_back(ent);
            }
            matched[key] = std::move(out_arr);
        };
        embedSubtrees("sut_subtrees");
        embedSubtrees("station_subtrees");

        sendJson(res, {{"ok", true}, {"profile_id", pid}, {"node_descriptor", matched}});
    });

    server_.Post("/api/cluster/probe-node", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = req.body.empty() ? nlohmann::json::object() : nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        const std::string node_name = body.value("node_name", "");
        if (node_name.empty()) {
            sendJson(res, {{"ok", false}, {"error", "缺少 node_name"}}, 400);
            return;
        }

        nlohmann::json node_info = nlohmann::json::object();
        bool is_online = false;
        for (const auto& n : global_tree_.getNodesStatusJson()) {
            if (n.is_object() && n.value("name", "") == node_name) {
                node_info = n;
                is_online = n.value("online", false);
                break;
            }
        }
        const int64_t t0 = nowSteadyMs();
        if (is_online) {
            dispatcher_.refreshNodeSnapshot(node_name);
        }
        const int64_t probe_ms = nowSteadyMs() - t0;

        int sut_attrs = 0, sut_tables = 0, station_cmds = 0;
        auto countTree = [&](auto& self, const nlohmann::json& tnode, const std::string& cur_p) -> void {
            if (!tnode.is_object()) return;
            std::string p = tnode.value("path", cur_p);
            std::string rt = tnode.value("resourceType", "");
            const bool in_sut = (p.find("/被测软件/") != std::string::npos);
            const bool in_st = (p.find("/测试站组件/") != std::string::npos);
            if (rt == "Attribute" && in_sut) ++sut_attrs;
            else if ((rt == "DataTable" || rt == "StatusDataTable" || rt == "AppendOnlyDataTable") && in_sut) ++sut_tables;
            else if (rt == "Command" && in_st) ++station_cmds;
            if (tnode.contains("children") && tnode["children"].is_array()) {
                for (const auto& ch : tnode["children"]) self(self, ch, p);
            }
        };
        if (is_online) {
            auto subtree = global_tree_.getNodeTreeJson(node_name);
            countTree(countTree, subtree, "");
        }

        nlohmann::json port_checks = nlohmann::json::array();
        if (body.contains("ports") && body["ports"].is_array()) {
            const std::string def_h = body.value("host_ip", "127.0.0.1");
            for (const auto& pitem : body["ports"]) {
                if (!pitem.is_object()) continue;
                int prt = pitem.value("port", 0);
                if (prt <= 0) continue;
                std::string ph = pitem.value("host", def_h);
                bool reach = HttpPortDriver::probeTcpPort(ph, prt, 350);
                port_checks.push_back({
                    {"label", pitem.value("label", "端口 " + std::to_string(prt))},
                    {"host", ph},
                    {"port", prt},
                    {"reachable", reach}
                });
            }
        }

        sendJson(res, {
            {"ok", true},
            {"node_name", node_name},
            {"online", is_online},
            {"probe_latency_ms", probe_ms},
            {"rtt_ms", node_info.value("rtt_ms", 0.0)},
            {"clock_offset_ms", node_info.value("clock_offset_ms", 0.0)},
            {"sut_attr_count", sut_attrs},
            {"sut_table_count", sut_tables},
            {"station_cmd_count", station_cmds},
            {"port_checks", port_checks},
            {"node_status", node_info}
        });
    });

    server_.Post("/api/admin/clock-bounds", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = req.body.empty() ? nlohmann::json::object() : nlohmann::json::parse(req.body);
        } catch (...) {
            sendJson(res, {{"ok", false}, {"error", "JSON 解析失败"}}, 400);
            return;
        }
        if (body.value("reset", false) && body.value("node_name", "").empty()) {
            global_tree_.clearTemporalBoundsOverrides();
        } else {
            global_tree_.setNodeTemporalBoundsOverride(body.value("node_name", ""), body);
        }
        sendJson(res, {
            {"ok", true},
            {"clock_drift_exceeded", global_tree_.isClockDriftExceeded()},
            {"sim_step_sync_ok", global_tree_.isSimStepSyncOk()},
            {"nodes", global_tree_.getNodesStatusJson()}
        });
    });
}

}  // namespace thesis
