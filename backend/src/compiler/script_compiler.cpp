#include "compiler/script_compiler.hpp"
#include <algorithm>
#include <cctype>
#include <regex>
#include <sstream>

#ifndef NO_ANTLR4
#include <antlr4-runtime.h>
#include "DRMSCLILexer.h"
#include "DRMSCLIParser.h"
#endif

namespace thesis {

namespace {

std::string trimStr(const std::string& s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string unquoteStr(const std::string& s) {
    std::string t = trimStr(s);
    if (t.size() >= 2 && ((t.front() == '"' && t.back() == '"') || (t.front() == '\'' && t.back() == '\''))) {
        return t.substr(1, t.size() - 2);
    }
    return t;
}

nlohmann::json parseScalarToken(const std::string& tok) {
    std::string t = trimStr(tok);
    if (t.empty()) return "";
    if (t == "true") return true;
    if (t == "false") return false;
    if ((t.front() == '"' && t.back() == '"') || (t.front() == '\'' && t.back() == '\'')) {
        return unquoteStr(t);
    }
    if (t.front() == '{' || t.front() == '[') {
        try { return nlohmann::json::parse(t); } catch (...) {}
    }
    try {
        std::size_t idx = 0;
        if (t.find('.') != std::string::npos) {
            double d = std::stod(t, &idx);
            if (idx == t.size()) return d;
        } else {
            int64_t iv = std::stoll(t, &idx);
            if (idx == t.size()) return iv;
        }
    } catch (...) {
    }
    return t;
}

nlohmann::json parseLooseJsonObject(const std::string& raw, bool* ok_out = nullptr) {
    std::string t = trimStr(raw);
    if (t.empty() || t == "{}") {
        if (ok_out) *ok_out = true;
        return nlohmann::json::object();
    }
    try {
        auto j = nlohmann::json::parse(t);
        if (j.is_object()) {
            if (ok_out) *ok_out = true;
            return j;
        }
    } catch (...) {
    }
    static const std::regex bare_key_re(R"(([{\,]\s*)([A-Za-z_][A-Za-z0-9_]*)\s*:)");
    std::string normalized = std::regex_replace(t, bare_key_re, "$1\"$2\":");
    try {
        auto j = nlohmann::json::parse(normalized);
        if (j.is_object()) {
            if (ok_out) *ok_out = true;
            return j;
        }
    } catch (...) {
    }
    if (ok_out) *ok_out = false;
    return nlohmann::json::object();
}

std::vector<std::string> splitCommaList(const std::string& inside) {
    std::vector<std::string> out;
    std::stringstream ss(inside);
    std::string item;
    while (std::getline(ss, item, ',')) {
        std::string t = trimStr(item);
        if (!t.empty()) out.push_back(unquoteStr(t));
    }
    return out;
}

#ifndef NO_ANTLR4
class CollectingErrorListener : public antlr4::BaseErrorListener {
public:
    std::vector<std::string> errors;
    void syntaxError(antlr4::Recognizer*,
                     antlr4::Token*,
                     size_t line,
                     size_t charPositionInLine,
                     const std::string& msg,
                     std::exception_ptr) override {
        errors.push_back("第 " + std::to_string(line) + ":" +
                         std::to_string(charPositionInLine) + " 列语法错误: " + msg);
    }
};
#endif

}  // namespace

bool ScriptCompiler::validateDrmsStatementWithAntlr(const std::string& drms_stmt, std::string* error_out) {
#ifndef NO_ANTLR4
    std::string stmt = trimStr(drms_stmt);
    if (stmt.empty()) return false;
    if (stmt.back() != ';') stmt += ";";

    antlr4::ANTLRInputStream input(stmt);
    DRMSCLILexer lexer(&input);
    CollectingErrorListener err_listener;
    lexer.removeErrorListeners();
    lexer.addErrorListener(&err_listener);

    antlr4::CommonTokenStream tokens(&lexer);
    DRMSCLIParser parser(&tokens);
    parser.removeErrorListeners();
    parser.addErrorListener(&err_listener);

    parser.program();
    if (!err_listener.errors.empty()) {
        if (error_out) *error_out = err_listener.errors.front();
        return false;
    }
    return true;
#else
    (void)drms_stmt;
    (void)error_out;
    return true;
#endif
}

CompileResult ScriptCompiler::compileDsl(const std::string& dsl_text,
                                         const GlobalResourceTree* global_tree) {
    CompileResult res;
    res.dsl_text = dsl_text;

    std::string case_name = "未命名测试用例";
    nlohmann::json stages = {
        {"环境准备", nlohmann::json::array()},
        {"测试执行", nlohmann::json::array()},
        {"环境清理", nlohmann::json::array()}
    };
    nlohmann::json sampling_rules = nlohmann::json::array();

    std::string current_stage = "环境准备";
    int active_parallel_idx = -1;
    int active_sampling_idx = -1;
    int auto_id_seq = 1;

    auto addDiag = [&](int line_no, const std::string& sev, const std::string& msg) {
        res.diagnostics.push_back({{"line", line_no}, {"severity", sev}, {"message", msg}});
        if (sev == "error") res.ok = false;
    };

    auto checkNodeExists = [&](int line_no, const std::string& node_name) {
        if (node_name.empty()) {
            addDiag(line_no, "error", "步骤未指定受控节点名称");
            return;
        }
        if (global_tree && !global_tree->hasNodeConfigured(node_name)) {
            addDiag(line_no, "error", "节点未在集群配置中定义: [" + node_name + "]");
        } else if (global_tree && !global_tree->isNodeOnline(node_name)) {
            addDiag(line_no, "warning", "受控节点当前处于离线状态: [" + node_name + "]");
        }
    };

    auto parseSingleActionText = [&](int line_no,
                                     const std::string& step_id,
                                     const std::string& node_name,
                                     const std::string& rest_raw) -> nlohmann::json {
        checkNodeExists(line_no, node_name);
        std::string rest = trimStr(rest_raw);

        std::smatch m;
        static const std::regex wait_re(R"(^等待\s+([0-9]+)\s*(ms)?(.*)$)");
        if (std::regex_match(rest, m, wait_re)) {
            int64_t ms = std::stoll(m[1].str());
            std::string label = trimStr(unquoteStr(m[3].str()));
            return {
                {"step_id", step_id},
                {"name", label.empty() ? ("等待 " + std::to_string(ms) + "ms") : label},
                {"node_name", node_name},
                {"type", "step"},
                {"action", "wait"},
                {"duration_ms", ms}
            };
        }

        static const std::regex assert_re(
            R"(^断言\s+(\S+)\s+(==|!=|>=|<=|>|<|contains|误差<=)\s+(\S+)(?:\s+(限时|保持)\s+([0-9]+)\s*ms)?(.*)$)");
        if (std::regex_match(rest, m, assert_re)) {
            std::string path = m[1].str();
            std::string op = m[2].str();
            std::string exp_tok = m[3].str();
            std::string timing_kw = m[4].str();
            std::string timing_val = m[5].str();
            std::string custom_name = trimStr(unquoteStr(m[6].str()));

            std::string mode = "immediate";
            int64_t within_ms = 5000;
            int64_t hold_ms = 2000;
            if (timing_kw == "限时") {
                mode = "within";
                within_ms = std::stoll(timing_val);
            } else if (timing_kw == "保持") {
                mode = "hold";
                hold_ms = std::stoll(timing_val);
            }

            nlohmann::json expected_json;
            if (op == "误差<=") {
                op = "abs_diff_le";
                auto colon = exp_tok.rfind(':');
                if (colon != std::string::npos) {
                    expected_json = {
                        {"ref_path", exp_tok.substr(0, colon)},
                        {"tolerance", std::stod(exp_tok.substr(colon + 1))}
                    };
                } else {
                    expected_json = {{"ref_path", exp_tok}, {"tolerance", 25.0}};
                }
            } else {
                expected_json = parseScalarToken(exp_tok);
            }

            return {
                {"step_id", step_id},
                {"assertion_id", step_id},
                {"name", custom_name.empty() ? ("断言 " + path + " " + op + " " + exp_tok) : custom_name},
                {"node_name", node_name},
                {"type", "assertion"},
                {"mode", mode},
                {"path", path},
                {"op", op},
                {"expected", expected_json},
                {"within_ms", within_ms},
                {"hold_ms", hold_ms}
            };
        }

        static const std::regex drms_re(R"(^DRMS语句\s*:?\s*(.+)$)");
        if (std::regex_match(rest, m, drms_re)) {
            std::string stmt = trimStr(m[1].str());
            std::string antlr_err;
            if (!validateDrmsStatementWithAntlr(stmt, &antlr_err)) {
                addDiag(line_no, "error", "ANTLR4 语法校验未通过: " + antlr_err);
            }
            return {
                {"step_id", step_id},
                {"name", "DRMS语句: " + stmt.substr(0, 40)},
                {"node_name", node_name},
                {"type", "step"},
                {"action", "command"},
                {"path", "/root/" + node_name + "/CRMS业务状态/执行CRMS语句"},
                {"args", {{"sql_cmd", stmt}}},
                {"drms_statement", stmt}
            };
        }

        static const std::regex call_re("^(" "调用|注入故障" ")\\s+(\\S+)(?:\\s+(\\{.*\\}))?(?:\\s+\"([^\"]+)\")?$");
        if (std::regex_match(rest, m, call_re)) {
            std::string kw = m[1].str();
            std::string path = m[2].str();
            std::string args_raw = m[3].str();
            std::string title = m[4].str();
            bool args_ok = true;
            nlohmann::json args_obj = parseLooseJsonObject(args_raw, &args_ok);
            if (!args_ok) {
                addDiag(line_no, "error", "命令参数 JSON 格式无效: " + args_raw);
            }
            auto slash = path.rfind('/');
            std::string short_cmd = (slash != std::string::npos) ? path.substr(slash + 1) : path;
            return {
                {"step_id", step_id},
                {"name", title.empty() ? (kw + ": " + short_cmd) : title},
                {"node_name", node_name},
                {"type", "step"},
                {"action", "command"},
                {"category", kw == "注入故障" ? "fault" : "command"},
                {"path", path},
                {"args", args_obj}
            };
        }

        addDiag(line_no, "error", "无法识别的测试步骤语法: " + rest);
        return {
            {"step_id", step_id},
            {"name", rest},
            {"node_name", node_name},
            {"type", "step"},
            {"action", "wait"},
            {"duration_ms", 0}
        };
    };

    std::istringstream iss(dsl_text);
    std::string raw_line;
    int line_no = 0;

    while (std::getline(iss, raw_line)) {
        ++line_no;
        bool indented_deep = (raw_line.rfind("    ", 0) == 0 || raw_line.rfind("\t\t", 0) == 0);
        std::string line = trimStr(raw_line);
        if (line.empty() || line[0] == '#' || line.rfind("//", 0) == 0 || line.rfind("--", 0) == 0) {
            continue;
        }

        std::smatch m;
        static const std::regex case_re(R"(^用例\s+(.+)$)");
        if (std::regex_match(line, m, case_re)) {
            case_name = unquoteStr(m[1].str());
            active_parallel_idx = -1;
            active_sampling_idx = -1;
            continue;
        }

        static const std::regex stage_re(R"(^阶段\s+(环境准备|测试执行|环境清理)\s*:?\s*$)");
        if (std::regex_match(line, m, stage_re)) {
            current_stage = m[1].str();
            active_parallel_idx = -1;
            active_sampling_idx = -1;
            continue;
        }

        static const std::regex sample_hdr_re(R"(^采样\s*\[([^\]]+)\]\s*周期\s*([0-9]+)\s*ms\s*:?\s*$)");
        if (std::regex_match(line, m, sample_hdr_re)) {
            auto nodes = splitCommaList(m[1].str());
            for (const auto& nn : nodes) checkNodeExists(line_no, nn);
            int interval_ms = std::stoi(m[2].str());
            sampling_rules.push_back({
                {"stage", current_stage},
                {"nodes", nodes},
                {"interval_ms", interval_ms},
                {"paths", nlohmann::json::array()}
            });
            active_sampling_idx = static_cast<int>(sampling_rules.size()) - 1;
            active_parallel_idx = -1;
            continue;
        }

        if (active_sampling_idx >= 0 && indented_deep && line.rfind("/root/", 0) == 0) {
            sampling_rules[active_sampling_idx]["paths"].push_back(line);
            continue;
        }

        static const std::regex par_hdr_re("^并发步骤\\s+([A-Za-z0-9_-]+)(?:\\s+\"([^\"]+)\")?\\s*:?\\s*$");
        if (std::regex_match(line, m, par_hdr_re)) {
            std::string pid = m[1].str();
            std::string pname = m[2].str().empty() ? ("并发步骤组 " + pid) : m[2].str();
            stages[current_stage].push_back({
                {"step_id", pid},
                {"name", pname},
                {"type", "parallel"},
                {"branches", nlohmann::json::array()}
            });
            active_parallel_idx = static_cast<int>(stages[current_stage].size()) - 1;
            active_sampling_idx = -1;
            continue;
        }

        static const std::regex branch_re(R"(^\[([^\]]+)\]\s+(.+)$)");
        if (active_parallel_idx >= 0 && indented_deep && std::regex_match(line, m, branch_re)) {
            std::string node_name = trimStr(m[1].str());
            std::string rest = m[2].str();
            auto& par_item = stages[current_stage][active_parallel_idx];
            std::string sub_id = par_item.value("step_id", "P") + "_" +
                                 std::to_string(par_item["branches"].size() + 1);
            par_item["branches"].push_back(parseSingleActionText(line_no, sub_id, node_name, rest));
            continue;
        }

        active_parallel_idx = -1;
        active_sampling_idx = -1;

        static const std::regex step_re(R"(^步骤\s+([A-Za-z0-9_-]+)\s*\[([^\]]+)\]\s+(.+)$)");
        if (std::regex_match(line, m, step_re)) {
            std::string sid = m[1].str();
            std::string node_name = trimStr(m[2].str());
            std::string rest = m[3].str();
            stages[current_stage].push_back(parseSingleActionText(line_no, sid, node_name, rest));
            continue;
        }

        if (std::regex_match(line, m, branch_re)) {
            std::string sid = "S" + std::to_string(auto_id_seq++);
            std::string node_name = trimStr(m[1].str());
            std::string rest = m[2].str();
            stages[current_stage].push_back(parseSingleActionText(line_no, sid, node_name, rest));
            continue;
        }

        addDiag(line_no, "error", "无法解析的脚本行: " + line);
    }

    res.spec = {
        {"case_name", case_name},
        {"sampling_rules", sampling_rules},
        {"stages", stages}
    };
    res.flow_graph = buildFlowGraphFromSpec(res.spec);
    return res;
}

nlohmann::json ScriptCompiler::buildFlowGraphFromSpec(const nlohmann::json& spec) {
    nlohmann::json nodes = nlohmann::json::array();
    nlohmann::json edges = nlohmann::json::array();

    const std::vector<std::string> stage_order = {"环境准备", "测试执行", "环境清理"};
    double y = 56.0;
    const double center_x = 380.0;
    std::vector<std::string> prev_tail_ids;

    for (const auto& stg : stage_order) {
        std::string stage_hdr_id = "STAGE_" + stg;
        nodes.push_back({
            {"id", stage_hdr_id},
            {"kind", "stage_header"},
            {"stage", stg},
            {"label", "阶段：" + stg},
            {"x", center_x},
            {"y", y}
        });
        for (const auto& pid : prev_tail_ids) {
            edges.push_back({{"from", pid}, {"to", stage_hdr_id}});
        }
        prev_tail_ids = {stage_hdr_id};
        y += 78.0;

        if (!spec.contains("stages") || !spec["stages"].contains(stg)) continue;
        for (const auto& item : spec["stages"][stg]) {
            const std::string itype = item.value("type", "step");
            const std::string sid = item.value("step_id", "S");
            if (itype == "parallel" && item.contains("branches") && item["branches"].is_array() &&
                !item["branches"].empty()) {
                const auto& branches = item["branches"];
                const std::size_t n = branches.size();
                const double spacing = 220.0;
                const double start_x = center_x - spacing * static_cast<double>(n - 1) / 2.0;
                std::vector<std::string> branch_ids;
                for (std::size_t i = 0; i < n; ++i) {
                    const auto& br = branches[i];
                    std::string bid = br.value("step_id", sid + "_" + std::to_string(i + 1));
                    nodes.push_back({
                        {"id", bid},
                        {"parent_parallel_id", sid},
                        {"parent_parallel_name", item.value("name", sid)},
                        {"kind", br.value("type", "step") == "assertion" ? "assertion" :
                                 (br.value("category", "") == "fault" ? "fault" : "step")},
                        {"stage", stg},
                        {"node_name", br.value("node_name", "")},
                        {"label", br.value("name", bid)},
                        {"spec", br},
                        {"x", start_x + static_cast<double>(i) * spacing},
                        {"y", y}
                    });
                    for (const auto& pid : prev_tail_ids) {
                        edges.push_back({{"from", pid}, {"to", bid}});
                    }
                    branch_ids.push_back(bid);
                }
                prev_tail_ids = std::move(branch_ids);
                y += 92.0;
            } else {
                std::string kind = "step";
                if (itype == "assertion") kind = "assertion";
                else if (item.value("category", "") == "fault") kind = "fault";
                else if (item.value("action", "") == "wait") kind = "wait";

                nodes.push_back({
                    {"id", sid},
                    {"kind", kind},
                    {"stage", stg},
                    {"node_name", item.value("node_name", "")},
                    {"label", item.value("name", sid)},
                    {"spec", item},
                    {"x", center_x},
                    {"y", y}
                });
                for (const auto& pid : prev_tail_ids) {
                    edges.push_back({{"from", pid}, {"to", sid}});
                }
                prev_tail_ids = {sid};
                y += 84.0;
            }
        }
    }

    return {
        {"case_name", spec.value("case_name", "未命名测试用例")},
        {"sampling_rules", spec.value("sampling_rules", nlohmann::json::array())},
        {"nodes", std::move(nodes)},
        {"edges", std::move(edges)}
    };
}

CompileResult ScriptCompiler::flowGraphToDsl(const nlohmann::json& flow_graph,
                                             const GlobalResourceTree* global_tree) {
    std::ostringstream dsl;
    const std::string case_name = flow_graph.value("case_name", "未命名测试用例");
    dsl << "# 自动由可视化流程图生成的测试脚本\n";
    dsl << "用例 \"" << case_name << "\"\n\n";

    auto formatItemLine = [](const nlohmann::json& s, bool with_step_prefix) -> std::string {
        std::ostringstream ln;
        std::string sid = s.value("step_id", "S1");
        std::string node = s.value("node_name", "岸基指挥节点");
        std::string itype = s.value("type", "step");
        if (with_step_prefix) {
            ln << "  步骤 " << sid << " [" << node << "] ";
        } else {
            ln << "    [" << node << "] ";
        }

        if (itype == "assertion") {
            std::string op = s.value("op", "==");
            if (op == "abs_diff_le" && s.contains("expected") && s["expected"].is_object()) {
                ln << "断言 " << s.value("path", "") << " 误差<= "
                   << s["expected"].value("ref_path", "") << ":"
                   << s["expected"].value("tolerance", 25.0);
            } else {
                ln << "断言 " << s.value("path", "") << " " << op << " "
                   << (s.contains("expected") ? s["expected"].dump() : "true");
            }
            std::string mode = s.value("mode", "immediate");
            if (mode == "within") ln << " 限时 " << s.value("within_ms", 5000) << "ms";
            else if (mode == "hold") ln << " 保持 " << s.value("hold_ms", 2000) << "ms";
            return ln.str();
        }

        if (s.contains("drms_statement") && !s.value("drms_statement", "").empty()) {
            ln << "DRMS语句: " << s.value("drms_statement", "");
            return ln.str();
        }

        std::string action = s.value("action", "command");
        if (action == "wait") {
            ln << "等待 " << s.value("duration_ms", 1000) << "ms";
            return ln.str();
        }

        std::string kw = (s.value("category", "") == "fault") ? "注入故障" : "调用";
        ln << kw << " " << s.value("path", "") << " "
           << s.value("args", nlohmann::json::object()).dump();
        return ln.str();
    };

    const auto sampling_rules = flow_graph.value("sampling_rules", nlohmann::json::array());
    const auto all_nodes = flow_graph.value("nodes", nlohmann::json::array());
    const std::vector<std::string> stage_order = {"环境准备", "测试执行", "环境清理"};

    for (const auto& stg : stage_order) {
        dsl << "阶段 " << stg << ":\n";

        for (const auto& sr : sampling_rules) {
            if (sr.value("stage", "环境准备") != stg) continue;
            if (!sr.contains("paths") || sr["paths"].empty()) continue;
            dsl << "  采样 [";
            const auto& snodes = sr["nodes"];
            for (std::size_t i = 0; i < snodes.size(); ++i) {
                if (i > 0) dsl << ", ";
                dsl << snodes[i].get<std::string>();
            }
            dsl << "] 周期 " << sr.value("interval_ms", 500) << "ms:\n";
            for (const auto& p : sr["paths"]) {
                dsl << "    " << p.get<std::string>() << "\n";
            }
        }

        std::vector<nlohmann::json> stage_nodes;
        for (const auto& fn : all_nodes) {
            if (fn.value("stage", "") == stg && fn.value("kind", "") != "stage_header") {
                stage_nodes.push_back(fn);
            }
        }
        std::sort(stage_nodes.begin(), stage_nodes.end(), [](const nlohmann::json& a, const nlohmann::json& b) {
            double ya = a.value("y", 0.0), yb = b.value("y", 0.0);
            if (std::abs(ya - yb) > 5.0) return ya < yb;
            return a.value("x", 0.0) < b.value("x", 0.0);
        });

        std::size_t i = 0;
        while (i < stage_nodes.size()) {
            const std::string par_id = stage_nodes[i].value("parent_parallel_id", "");
            if (!par_id.empty()) {
                std::string par_name = stage_nodes[i].value("parent_parallel_name", par_id);
                dsl << "  并发步骤 " << par_id << " \"" << par_name << "\":\n";
                while (i < stage_nodes.size() && stage_nodes[i].value("parent_parallel_id", "") == par_id) {
                    dsl << formatItemLine(stage_nodes[i].value("spec", nlohmann::json::object()), false) << "\n";
                    ++i;
                }
            } else {
                dsl << formatItemLine(stage_nodes[i].value("spec", nlohmann::json::object()), true) << "\n";
                ++i;
            }
        }
        dsl << "\n";
    }

    return compileDsl(dsl.str(), global_tree);
}

}  // namespace thesis
