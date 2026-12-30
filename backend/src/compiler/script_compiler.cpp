#include "compiler/script_compiler.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include "center/assertion_evaluator.hpp"
#include "common/resource_tree.hpp"
#include "compiler/semantic_checker.hpp"
#include "compiler/stn_planner.hpp"

#ifndef NO_ANTLR4
#include <antlr4-runtime.h>
#include "DRMSCLILexer.h"
#include "DRMSCLIParser.h"
#include "TestFlowDSLLexer.h"
#include "TestFlowDSLParser.h"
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

std::string unquoteAndUnescape(const std::string& s) {
    std::string t = trimStr(s);
    if (t.size() >= 2 &&
        ((t.front() == '"' && t.back() == '"') || (t.front() == '\'' && t.back() == '\''))) {
        std::string inner = t.substr(1, t.size() - 2);
        std::string out;
        out.reserve(inner.size());
        for (std::size_t i = 0; i < inner.size(); ++i) {
            if (inner[i] == '\\' && i + 1 < inner.size()) {
                char nxt = inner[++i];
                if (nxt == 'n') out += '\n';
                else if (nxt == 't') out += '\t';
                else if (nxt == 'r') out += '\r';
                else out += nxt;
            } else {
                out += inner[i];
            }
        }
        return out;
    }
    return t;
}

std::string escapeDslString(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        if (c == '\n') {
            out += "\\n";
            continue;
        }
        if (c == '\r') continue;
        out += c;
    }
    return out;
}

std::string jsonScalarToPlainStr(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer() || v.is_number_unsigned()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
    }
    if (v.is_null()) return "null";
    return v.dump();
}

std::string formatDurationCompact(int64_t ms) {
    if (ms > 0 && ms % 1000 == 0) {
        return std::to_string(ms / 1000) + "s";
    }
    return std::to_string(ms) + "ms";
}

std::string toShortDslGlobalPath(const std::string& path) {
    if (path.rfind("/root/", 0) == 0 && path.size() > 6) {
        return path.substr(5);  // "/root/节点/..." -> "/节点/..."
    }
    return path;
}

std::string toLocalTaskPath(const std::string& path, const std::string& node_name) {
    std::string canon = ResourceTree::canonicalizeGlobalPath(path);
    if (!node_name.empty()) {
        const std::string pfx = "/root/" + node_name + "/";
        if (canon.rfind(pfx, 0) == 0) {
            return "/" + canon.substr(pfx.size());
        }
    }
    if (canon.rfind("/root/", 0) == 0) {
        std::string rest = canon.substr(6);
        auto sl = rest.find('/');
        if (sl != std::string::npos) {
            std::string after_first = rest.substr(sl);
            if (after_first.rfind("/测试站组件/", 0) == 0 || after_first.rfind("/被测软件/", 0) == 0) {
                return after_first;
            }
        }
    }
    return toShortDslGlobalPath(path);
}

std::string localizeConditionPathsForNode(const nlohmann::json& ctree,
                                          const std::string& node_name,
                                          const std::unordered_set<std::string>& non_string_params);

std::string formatDslLiteral(const nlohmann::json& v) {
    if (v.is_string()) return "\"" + escapeDslString(v.get<std::string>()) + "\"";
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer() || v.is_number_unsigned()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        std::string s = oss.str();
        if (s.find('.') == std::string::npos && s.find('e') == std::string::npos &&
            s.find('E') == std::string::npos) {
            s += ".0";
        }
        return s;
    }
    if (v.is_null()) return "null";
    if (v.is_array()) {
        std::ostringstream oss;
        oss << "[";
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << formatDslLiteral(v[i]);
        }
        oss << "]";
        return oss.str();
    }
    return v.dump();
}

bool isSingleParamRefToken(const std::string& s) {
    if (s.size() < 4 || s.rfind("${", 0) != 0 || s.back() != '}') return false;
    for (std::size_t i = 2; i + 1 < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (!(std::isalnum(c) || c == '_')) return false;
    }
    return true;
}

std::string extractExactParamName(const std::string& s) {
    if (!isSingleParamRefToken(s)) return "";
    return s.substr(2, s.size() - 3);
}

bool isReservedDslKeyword(const std::string& s) {
    static const std::unordered_set<std::string> kws = {
        "case", "role", "param", "setup", "phase", "cleanup", "budget", "target", "host",
        "subscribe", "from", "period", "start", "before", "duration", "setup_budget", "until",
        "when", "delay", "retrieve", "task", "on", "window", "after", "sync", "item",
        "exec", "with", "guard", "wait", "timeout", "assert", "within", "hold", "observe",
        "parallel", "if", "else", "optional", "abs_diff", "contains", "true", "false", "null"
    };
    return kws.count(s) > 0;
}

bool isBareIdentSafe(const std::string& s) {
    if (s.empty() || isReservedDslKeyword(s)) return false;
    if (isSingleParamRefToken(s)) return true;
    for (unsigned char c : s) {
        if (std::isspace(c) || c == ',' || c == '[' || c == ']' || c == '{' || c == '}' ||
            c == '(' || c == ')' || c == '"' || c == '\'' || c == ';' || c == ':' ||
            c == '/' || c == '=' || c == '<' || c == '>' || c == '!') {
            return false;
        }
    }
    return true;
}

std::string formatNodeOrIdentToken(const std::string& s) {
    if (isBareIdentSafe(s)) return s;
    return "\"" + escapeDslString(s) + "\"";
}

void collectReferencedReboundParamsInStr(const std::string& s,
                                         const std::unordered_set<std::string>& rebound_params,
                                         std::set<std::string>& out) {
    if (s.empty() || rebound_params.empty()) return;
    for (const auto& p : rebound_params) {
        if (p.empty()) continue;
        const std::string needle = "${" + p + "}";
        if (s.find(needle) != std::string::npos) {
            out.insert(p);
        }
    }
}

void collectReferencedReboundParamsInJson(const nlohmann::json& j,
                                          const std::unordered_set<std::string>& rebound_params,
                                          std::set<std::string>& out) {
    if (rebound_params.empty()) return;
    if (j.is_string()) {
        collectReferencedReboundParamsInStr(j.get<std::string>(), rebound_params, out);
    } else if (j.is_array()) {
        for (const auto& elem : j) {
            collectReferencedReboundParamsInJson(elem, rebound_params, out);
        }
    } else if (j.is_object()) {
        for (auto it = j.begin(); it != j.end(); ++it) {
            collectReferencedReboundParamsInStr(it.key(), rebound_params, out);
            collectReferencedReboundParamsInJson(it.value(), rebound_params, out);
        }
    }
}

std::vector<std::string> findReboundParamsInStr(const std::string& s,
                                                const std::unordered_set<std::string>& rebound_params) {
    std::set<std::string> found;
    collectReferencedReboundParamsInStr(s, rebound_params, found);
    return std::vector<std::string>(found.begin(), found.end());
}

std::vector<std::string> findReboundParamsInJson(const nlohmann::json& j,
                                                 const std::unordered_set<std::string>& rebound_params) {
    std::set<std::string> found;
    collectReferencedReboundParamsInJson(j, rebound_params, found);
    return std::vector<std::string>(found.begin(), found.end());
}

std::string formatDslJsonKey(const std::string& k) {
    bool simple = !k.empty();
    for (std::size_t i = 0; i < k.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(k[i]);
        if (i == 0) {
            if (!(std::isalpha(c) || c == '_')) {
                simple = false;
                break;
            }
        } else if (!(std::isalnum(c) || c == '_')) {
            simple = false;
            break;
        }
    }
    return simple ? k : ("\"" + escapeDslString(k) + "\"");
}

std::string formatDslJsonWithParamTypes(
    const nlohmann::json& v,
    const std::unordered_set<std::string>& non_string_params) {
    if (v.is_string()) {
        std::string pname = extractExactParamName(v.get<std::string>());
        if (!pname.empty() && non_string_params.count(pname) > 0) {
            return v.get<std::string>();
        }
        return formatDslLiteral(v);
    }
    if (v.is_array()) {
        std::ostringstream oss;
        oss << "[";
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << formatDslJsonWithParamTypes(v[i], non_string_params);
        }
        oss << "]";
        return oss.str();
    }
    if (v.is_object()) {
        std::ostringstream oss;
        oss << "{ ";
        bool first = true;
        for (auto it = v.begin(); it != v.end(); ++it) {
            if (!first) oss << ", ";
            first = false;
            oss << formatDslJsonKey(it.key()) << ": "
                << formatDslJsonWithParamTypes(it.value(), non_string_params);
        }
        oss << " }";
        return oss.str();
    }
    return formatDslLiteral(v);
}

std::string formatDslLiteralWithParamTypes(
    const nlohmann::json& v,
    const std::unordered_set<std::string>& non_string_params) {
    if (v.is_string()) {
        std::string pname = extractExactParamName(v.get<std::string>());
        if (!pname.empty() && non_string_params.count(pname) > 0) {
            return v.get<std::string>();
        }
    }
    if (v.is_array()) {
        std::ostringstream oss;
        oss << "[";
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << formatDslLiteralWithParamTypes(v[i], non_string_params);
        }
        oss << "]";
        return oss.str();
    }
    return formatDslLiteral(v);
}

std::string formatConditionTreeInternal(const nlohmann::json& ctree,
                                        const std::unordered_set<std::string>& non_string_params,
                                        const std::string& local_owner_node) {
    if (!ctree.is_object() || ctree.empty()) return "";
    const std::string kind = ctree.value("kind", "compare");
    if (kind == "logic") {
        std::string op = ctree.value("logic_op", "&&");
        const auto& left = ctree.value("left", nlohmann::json::object());
        const auto& right = ctree.value("right", nlohmann::json::object());
        std::string ls = formatConditionTreeInternal(left, non_string_params, local_owner_node);
        std::string rs = formatConditionTreeInternal(right, non_string_params, local_owner_node);
        if (op == "&&" && left.value("kind", "") == "logic" && left.value("logic_op", "") == "||") {
            ls = "(" + ls + ")";
        }
        if (op == "&&" && right.value("kind", "") == "logic" && right.value("logic_op", "") == "||") {
            rs = "(" + rs + ")";
        }
        return ls + " " + op + " " + rs;
    }

    auto fmtPath = [&](const std::string& p) -> std::string {
        if (!local_owner_node.empty()) {
            return toLocalTaskPath(p, local_owner_node);
        }
        return toShortDslGlobalPath(p);
    };

    const std::string path = fmtPath(ctree.value("path", ""));
    const std::string op = ctree.value("op", "==");
    if (op == "abs_diff_le" && ctree.contains("expected") && ctree["expected"].is_object()) {
        const nlohmann::json tol_v = ctree["expected"].contains("tolerance")
            ? ctree["expected"]["tolerance"] : nlohmann::json(25.0);
        std::ostringstream oss;
        oss << "abs_diff(" << path << ", "
            << fmtPath(ctree["expected"].value("ref_path", "")) << ") <= "
            << formatDslLiteralWithParamTypes(tol_v, non_string_params);
        return oss.str();
    }
    if (op == "abs_diff_scalar_le" && ctree.contains("expected") && ctree["expected"].is_object()) {
        const nlohmann::json tol_v = ctree["expected"].contains("tolerance")
            ? ctree["expected"]["tolerance"] : nlohmann::json(5.0);
        std::ostringstream oss;
        oss << "abs_diff(" << path << ", "
            << formatDslLiteralWithParamTypes(ctree["expected"].value("ref_value", nlohmann::json(0.0)), non_string_params)
            << ") <= "
            << formatDslLiteralWithParamTypes(tol_v, non_string_params);
        return oss.str();
    }
    const std::string disp_op = (op == "=") ? "==" : op;
    return path + " " + disp_op + " " +
           (ctree.contains("expected")
                ? formatDslLiteralWithParamTypes(ctree["expected"], non_string_params)
                : "true");
}

std::string localizeConditionPathsForNode(const nlohmann::json& ctree,
                                          const std::string& node_name,
                                          const std::unordered_set<std::string>& non_string_params) {
    return formatConditionTreeInternal(ctree, non_string_params, node_name);
}

bool parseDurationStringMs(const std::string& raw, int64_t& out_ms) {
    std::string s = trimStr(raw);
    if (s.empty()) return false;
    double scale = 1.0;
    if (s.size() > 2 && s.substr(s.size() - 2) == "ms") {
        s = s.substr(0, s.size() - 2);
        scale = 1.0;
    } else if (s.size() > 1 && s.back() == 's') {
        s = s.substr(0, s.size() - 1);
        scale = 1000.0;
    }
    try {
        std::size_t idx = 0;
        double val = std::stod(s, &idx);
        if (idx != s.size()) return false;
        out_ms = static_cast<int64_t>(std::llround(val * scale));
        return true;
    } catch (...) {
        return false;
    }
}

const nlohmann::json* findResourceInTreeJson(const nlohmann::json& subtree, const std::string& canon_path) {
    if (!subtree.is_object() || subtree.empty()) return nullptr;
    std::string base = canon_path;
    const std::string rc = ".#rowCount";
    if (base.size() > rc.size() && base.compare(base.size() - rc.size(), rc.size(), rc) == 0) {
        base = base.substr(0, base.size() - rc.size());
    }
    auto lb = base.find('[');
    if (lb != std::string::npos) base = base.substr(0, lb);

    std::vector<std::string> parts;
    std::stringstream ss(base);
    std::string seg;
    while (std::getline(ss, seg, '/')) {
        if (!seg.empty()) parts.push_back(seg);
    }
    if (parts.empty()) return nullptr;

    const nlohmann::json* cur = &subtree;
    std::size_t idx = 0;
    const std::string root_name = cur->value("resourceName", "");
    if (parts[0] == "root") {
        idx = 1;
        if (idx < parts.size() && parts[idx] == root_name) ++idx;
    } else if (parts[0] == root_name) {
        idx = 1;
    }
    for (; idx < parts.size(); ++idx) {
        if (!cur->contains("children") || !(*cur)["children"].is_array()) return nullptr;
        const nlohmann::json* nxt = nullptr;
        for (const auto& ch : (*cur)["children"]) {
            if (ch.value("resourceName", "") == parts[idx]) {
                nxt = &ch;
                break;
            }
        }
        if (!nxt) return nullptr;
        cur = nxt;
    }
    return cur;
}

bool isDataTableTargetPath(const std::string& canon_path, const GlobalResourceTree* global_tree) {
    const std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(canon_path);
    if (global_tree && !owner.empty() && owner.find("${") == std::string::npos &&
        global_tree->hasNodeConfigured(owner) && global_tree->isNodeOnline(owner)) {
        nlohmann::json tree = global_tree->getNodeTreeJson(owner);
        const nlohmann::json* target = findResourceInTreeJson(tree, canon_path);
        if (target) {
            return target->value("resourceType", "") == "DataTable";
        }
    }
    // Offline fallback: check leaf suffix ("表" in UTF-8 is \xe8\xa1\xa8, or Table/table)
    std::string base = canon_path;
    auto lb = base.find('[');
    if (lb != std::string::npos) base = base.substr(0, lb);
    auto sl = base.rfind('/');
    std::string leaf = (sl != std::string::npos) ? base.substr(sl + 1) : base;
    const std::string cjk_table = "\xe8\xa1\xa8";
    if (leaf.size() >= cjk_table.size() &&
        leaf.compare(leaf.size() - cjk_table.size(), cjk_table.size(), cjk_table) == 0) {
        return true;
    }
    if (leaf.size() >= 5) {
        std::string tail = leaf.substr(leaf.size() - 5);
        std::transform(tail.begin(), tail.end(), tail.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (tail == "table") return true;
    }
    return false;
}

std::vector<std::string> extractOrderedPhases(const nlohmann::json& obj) {
    std::vector<std::string> order;
    if (obj.contains("phase_order") && obj["phase_order"].is_array()) {
        for (const auto& p : obj["phase_order"]) {
            if (p.is_string() && !p.get<std::string>().empty()) {
                if (std::find(order.begin(), order.end(), p.get<std::string>()) == order.end()) {
                    order.push_back(p.get<std::string>());
                }
            }
        }
    }
    if (!order.empty()) return order;

    if (obj.contains("nodes") && obj["nodes"].is_array()) {
        for (const auto& fn : obj["nodes"]) {
            if (!fn.is_object()) continue;
            std::string stg = fn.value("stage", "");
            if (!stg.empty() && std::find(order.begin(), order.end(), stg) == order.end()) {
                order.push_back(stg);
            }
        }
    }
    if (!order.empty()) return order;

    order = {"环境准备", "测试执行", "环境清理"};
    if (obj.contains("stages") && obj["stages"].is_object()) {
        for (auto it = obj["stages"].begin(); it != obj["stages"].end(); ++it) {
            if (std::find(order.begin(), order.end(), it.key()) == order.end()) {
                order.push_back(it.key());
            }
        }
    }
    return order;
}

#ifndef NO_ANTLR4
struct SyntaxErrorItem {
    int line = 1;
    int column = 1;
    std::string message;
};

class CollectingErrorListener : public antlr4::BaseErrorListener {
public:
    std::vector<SyntaxErrorItem> errors;
    void syntaxError(antlr4::Recognizer*,
                     antlr4::Token*,
                     size_t line,
                     size_t charPositionInLine,
                     const std::string& msg,
                     std::exception_ptr) override {
        int ln = static_cast<int>(line);
        int col = static_cast<int>(charPositionInLine) + 1;
        errors.push_back({
            ln,
            col,
            "第 " + std::to_string(ln) + " 行第 " + std::to_string(col) + " 列语法错误: " + msg
        });
    }
};
#endif

}  // namespace

bool ScriptCompiler::validateDrmsStatementWithAntlr(const std::string& drms_stmt,
                                                    std::string* error_out,
                                                    int* err_line_out,
                                                    int* err_col_out) {
#ifndef NO_ANTLR4
    std::string stmt = trimStr(drms_stmt);
    if (stmt.empty()) {
        if (error_out) *error_out = "DRMS语句内容为空";
        return false;
    }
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
        const auto& first = err_listener.errors.front();
        if (error_out) *error_out = first.message;
        if (err_line_out) *err_line_out = first.line;
        if (err_col_out) *err_col_out = first.column;
        return false;
    }
    return true;
#else
    (void)drms_stmt;
    (void)error_out;
    (void)err_line_out;
    (void)err_col_out;
    return true;
#endif
}

std::string ScriptCompiler::formatConditionTree(const nlohmann::json& ctree) {
    return formatConditionTreeInternal(ctree, {}, "");
}

CompileResult ScriptCompiler::compileDsl(const std::string& dsl_text,
                                         const GlobalResourceTree* global_tree) {
    CompileResult res;
    res.dsl_text = dsl_text;

#ifndef NO_ANTLR4
    antlr4::ANTLRInputStream input(dsl_text);
    thesis_dsl::TestFlowDSLLexer lexer(&input);
    CollectingErrorListener syntax_errors;
    lexer.removeErrorListeners();
    lexer.addErrorListener(&syntax_errors);

    antlr4::CommonTokenStream tokens(&lexer);
    thesis_dsl::TestFlowDSLParser parser(&tokens);
    parser.removeErrorListeners();
    parser.addErrorListener(&syntax_errors);

    auto* script_ctx = parser.script();

    if (!syntax_errors.errors.empty()) {
        res.ok = false;
        for (const auto& e : syntax_errors.errors) {
            res.diagnostics.push_back({
                {"line", e.line},
                {"column", e.column},
                {"severity", "error"},
                {"message", e.message}
            });
        }
        res.spec = {
            {"case_name", "语法错误待修正"},
            {"roles", nlohmann::json::array()},
            {"parameters", nlohmann::json::array()},
            {"phase_order", {"环境准备", "测试执行", "环境清理"}},
            {"phases", nlohmann::json::array()},
            {"stage_budgets", nlohmann::json::object()},
            {"sampling_rules", nlohmann::json::array()},
            {"table_subscriptions", {
                {"*", nlohmann::json::array()},
                {"环境准备", nlohmann::json::array()},
                {"测试执行", nlohmann::json::array()},
                {"环境清理", nlohmann::json::array()}
            }},
            {"event_watchers", nlohmann::json::array()},
            {"rebind_rules", nlohmann::json::array()},
            {"stages", {
                {"环境准备", nlohmann::json::array()},
                {"测试执行", nlohmann::json::array()},
                {"环境清理", nlohmann::json::array()}
            }}
        };
        res.flow_graph = buildFlowGraphFromSpec(res.spec);
        return res;
    }

    bool suppress_diags = false;
    auto addDiag = [&](int line, int col, const std::string& sev, const std::string& msg) {
        if (suppress_diags) return;
        res.diagnostics.push_back({
            {"line", std::max(1, line)},
            {"column", std::max(1, col)},
            {"severity", sev},
            {"message", msg}
        });
        if (sev == "error") res.ok = false;
    };

    auto ctxLoc = [](antlr4::ParserRuleContext* ctx) -> std::pair<int, int> {
        if (!ctx || !ctx->getStart()) return {1, 1};
        return {
            static_cast<int>(ctx->getStart()->getLine()),
            static_cast<int>(ctx->getStart()->getCharPositionInLine()) + 1
        };
    };

    std::unordered_map<std::string, nlohmann::json> param_table;
    std::unordered_map<std::string, std::string> declared_duration_params;
    std::unordered_set<std::string> declared_roles;
    nlohmann::json role_list = nlohmann::json::array();
    nlohmann::json param_list = nlohmann::json::array();

    auto expandParamsInText = [&](const std::string& raw, int line, int col) -> std::string {
        std::string out;
        out.reserve(raw.size());
        std::size_t i = 0;
        while (i < raw.size()) {
            if (raw[i] == '$' && i + 1 < raw.size() && raw[i + 1] == '{') {
                auto close = raw.find('}', i + 2);
                if (close != std::string::npos) {
                    std::string pname = raw.substr(i + 2, close - (i + 2));
                    auto it = param_table.find(pname);
                    if (it == param_table.end()) {
                        addDiag(line, col, "error", "引用了未定义的角色或参数: ${" + pname + "}");
                        out += raw.substr(i, close - i + 1);
                    } else {
                        out += jsonScalarToPlainStr(it->second);
                    }
                    i = close + 1;
                    continue;
                }
            }
            out += raw[i++];
        }
        return out;
    };

    auto resolveParamRef = [&](const std::string& tok, int line, int col) -> nlohmann::json {
        if (tok.size() >= 4 && tok.rfind("${", 0) == 0 && tok.back() == '}') {
            std::string pname = tok.substr(2, tok.size() - 3);
            auto it = param_table.find(pname);
            if (it == param_table.end()) {
                addDiag(line, col, "error", "引用了未定义的角色或参数: " + tok);
                return tok;
            }
            return it->second;
        }
        return tok;
    };

    auto evalParamDurationLit = [&](const std::string& raw, int ln, int col) -> int64_t {
        double scale = 1.0;
        std::string ref_part = raw;
        if (raw.size() > 2 && raw.substr(raw.size() - 2) == "ms") {
            ref_part = raw.substr(0, raw.size() - 2);
            scale = 1.0;
        } else if (raw.size() > 1 && raw.back() == 's') {
            ref_part = raw.substr(0, raw.size() - 1);
            scale = 1000.0;
        }
        if (ref_part.size() >= 4 && ref_part.rfind("${", 0) == 0 && ref_part.back() == '}') {
            const std::string dname = ref_part.substr(2, ref_part.size() - 3);
            auto dit = declared_duration_params.find(dname);
            if (dit != declared_duration_params.end()) {
                addDiag(ln, col, "error",
                        "时长参数 [" + dname + "] 已声明时间单位 (" + dit->second +
                        ")，引用时请直接写作 ${" + dname + "}，禁止重复拼接单位 (" + raw + ")");
                return 0;
            }
        }
        nlohmann::json v = resolveParamRef(ref_part, ln, col);
        if (v.is_number()) {
            return static_cast<int64_t>(std::llround(v.get<double>() * scale));
        }
        int64_t parsed = 0;
        if (parseDurationStringMs(jsonScalarToPlainStr(v), parsed)) {
            return static_cast<int64_t>(std::llround(static_cast<double>(parsed) * (scale == 1000.0 ? 1000.0 : 1.0)));
        }
        addDiag(ln, col, "error", "时长参数必须为数值: " + raw);
        return 0;
    };

    auto evalLiteralValue = [&](thesis_dsl::TestFlowDSLParser::LiteralValueContext* ctx) -> nlohmann::json {
        if (!ctx) return nullptr;
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->STRING()) {
            return expandParamsInText(unquoteAndUnescape(ctx->STRING()->getText()), ln, col);
        }
        if (ctx->DURATION_LIT()) {
            int64_t ms = 0;
            parseDurationStringMs(ctx->DURATION_LIT()->getText(), ms);
            return ms;
        }
        if (ctx->PARAM_DURATION_LIT()) {
            if (suppress_diags) return ctx->PARAM_DURATION_LIT()->getText();
            return evalParamDurationLit(ctx->PARAM_DURATION_LIT()->getText(), ln, col);
        }
        if (ctx->INTEGER()) {
            try { return std::stoll(ctx->INTEGER()->getText()); } catch (...) { return 0; }
        }
        if (ctx->FLOAT()) {
            try { return std::stod(ctx->FLOAT()->getText()); } catch (...) { return 0.0; }
        }
        if (ctx->TRUE_KW()) return true;
        if (ctx->FALSE_KW()) return false;
        if (ctx->NULL_KW()) return nullptr;
        if (ctx->PARAM_REF()) {
            return resolveParamRef(ctx->PARAM_REF()->getText(), ln, col);
        }
        if (ctx->IDENT()) {
            std::string id = ctx->IDENT()->getText();
            auto it = param_table.find(id);
            if (it != param_table.end()) return it->second;
            return id;
        }
        return ctx->getText();
    };

    std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::JsonObjectContext*)> evalJsonObject;
    std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::JsonValueContext*)> evalJsonValue;

    evalJsonValue = [&](thesis_dsl::TestFlowDSLParser::JsonValueContext* ctx) -> nlohmann::json {
        if (!ctx) return nullptr;
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->STRING()) return expandParamsInText(unquoteAndUnescape(ctx->STRING()->getText()), ln, col);
        if (ctx->DURATION_LIT()) {
            int64_t ms = 0;
            parseDurationStringMs(ctx->DURATION_LIT()->getText(), ms);
            return ms;
        }
        if (ctx->PARAM_DURATION_LIT()) {
            if (suppress_diags) return ctx->PARAM_DURATION_LIT()->getText();
            return evalParamDurationLit(ctx->PARAM_DURATION_LIT()->getText(), ln, col);
        }
        if (ctx->INTEGER()) {
            try { return std::stoll(ctx->INTEGER()->getText()); } catch (...) { return 0; }
        }
        if (ctx->FLOAT()) {
            try { return std::stod(ctx->FLOAT()->getText()); } catch (...) { return 0.0; }
        }
        if (ctx->TRUE_KW()) return true;
        if (ctx->FALSE_KW()) return false;
        if (ctx->NULL_KW()) return nullptr;
        if (ctx->PARAM_REF()) return resolveParamRef(ctx->PARAM_REF()->getText(), ln, col);
        if (ctx->RESOURCE_PATH()) {
            return ResourceTree::canonicalizeGlobalPath(expandParamsInText(ctx->RESOURCE_PATH()->getText(), ln, col));
        }
        if (ctx->IDENT()) {
            std::string id = ctx->IDENT()->getText();
            auto it = param_table.find(id);
            if (it != param_table.end()) return it->second;
            return id;
        }
        if (ctx->jsonObject()) return evalJsonObject(ctx->jsonObject());
        if (ctx->jsonArray()) {
            nlohmann::json arr = nlohmann::json::array();
            for (auto* elem : ctx->jsonArray()->jsonValue()) {
                arr.push_back(evalJsonValue(elem));
            }
            return arr;
        }
        return ctx->getText();
    };

    evalJsonObject = [&](thesis_dsl::TestFlowDSLParser::JsonObjectContext* ctx) -> nlohmann::json {
        nlohmann::json obj = nlohmann::json::object();
        if (!ctx) return obj;
        for (auto* pair : ctx->jsonPair()) {
            std::string key = pair->jsonKey()->STRING()
                ? unquoteAndUnescape(pair->jsonKey()->STRING()->getText())
                : pair->jsonKey()->getText();
            obj[key] = evalJsonValue(pair->jsonValue());
        }
        return obj;
    };

    // 1. Case header
    std::string case_name = "未命名测试用例";
    std::string raw_case_name_str;
    if (auto* ch = script_ctx->caseHeader()) {
        auto [ln, col] = ctxLoc(ch);
        if (ch->STRING()) {
            raw_case_name_str = unquoteAndUnescape(ch->STRING()->getText());
        }
    }
    std::unordered_set<std::string> declared_static_params;
    std::unordered_set<std::string> all_declared_symbols;
    nlohmann::json compiled_params_snap = nlohmann::json::object();

    // 2. First pass over top-level roleDecl and paramDecl in declaration order
    for (auto* te : script_ctx->topElement()) {
        if (!te) continue;
        if (auto* rctx = te->roleDecl()) {
            auto [ln, col] = ctxLoc(rctx);
            std::string rname = rctx->IDENT()->getText();
            if (param_table.find(rname) != param_table.end()) {
                addDiag(ln, col, "error", "角色或参数 [" + rname + "] 重复声明");
                continue;
            }
            nlohmann::json val = nullptr;
            if (rctx->jsonArray()) {
                val = nlohmann::json::array();
                for (auto* elem : rctx->jsonArray()->jsonValue()) {
                    val.push_back(evalJsonValue(elem));
                }
            } else if (rctx->STRING()) {
                val = expandParamsInText(unquoteAndUnescape(rctx->STRING()->getText()), ln, col);
            }
            param_table[rname] = val;
            declared_roles.insert(rname);
            all_declared_symbols.insert(rname);
            compiled_params_snap[rname] = val;
            role_list.push_back({{"name", rname}, {"value", val}, {"_line", ln}, {"_col", col}});
            param_list.push_back({{"name", rname}, {"value", val}, {"kind", "role"}});
        } else if (auto* pctx = te->paramDecl()) {
            auto [ln, col] = ctxLoc(pctx);
            std::string pname = pctx->IDENT()->getText();
            if (param_table.find(pname) != param_table.end()) {
                addDiag(ln, col, "error", "角色或参数 [" + pname + "] 重复声明");
                continue;
            }
            nlohmann::json val = nullptr;
            std::string raw_dur;
            if (pctx->jsonArray()) {
                val = nlohmann::json::array();
                for (auto* elem : pctx->jsonArray()->jsonValue()) {
                    val.push_back(evalJsonValue(elem));
                }
            } else if (pctx->literalValue()) {
                if (pctx->literalValue()->DURATION_LIT()) {
                    raw_dur = pctx->literalValue()->DURATION_LIT()->getText();
                }
                val = evalLiteralValue(pctx->literalValue());
            }
            param_table[pname] = val;
            declared_static_params.insert(pname);
            all_declared_symbols.insert(pname);
            compiled_params_snap[pname] = val;
            nlohmann::json pobj = {{"name", pname}, {"value", val}, {"kind", "param"}};
            if (!raw_dur.empty()) {
                pobj["raw_duration"] = raw_dur;
                declared_duration_params[pname] = raw_dur;
            }
            param_list.push_back(std::move(pobj));
        }
    }

    // 3. Pre-scan all `IDENT = retrieve pathExpr` assignments anywhere in the script
    //    so downstream tasks/assertions/subscriptions retain _raw_* templates for live substitution.
    std::unordered_set<std::string> rebound_params;
    std::function<void(thesis_dsl::TestFlowDSLParser::FlowStmtContext*)> prescanFlowStmt;
    prescanFlowStmt = [&](thesis_dsl::TestFlowDSLParser::FlowStmtContext* fs) {
        if (!fs) return;
        if (auto* ra = fs->retrieveAssignStmt()) {
            if (ra->IDENT()) {
                std::string vname = ra->IDENT()->getText();
                if (!vname.empty()) {
                    rebound_params.insert(vname);
                    if (param_table.find(vname) == param_table.end()) {
                        // Allow undeclared runtime variable initialized by retrieve
                        param_table[vname] = "${" + vname + "}";
                    }
                }
            }
        } else if (auto* pb = fs->parallelBlock()) {
            for (auto* sub : pb->flowStmt()) prescanFlowStmt(sub);
        } else if (auto* ib = fs->ifBlock()) {
            for (auto* sub : ib->flowStmt()) prescanFlowStmt(sub);
            auto* ec = ib->elseClause();
            while (ec) {
                for (auto* sub : ec->flowStmt()) prescanFlowStmt(sub);
                if (ec->ifBlock()) {
                    for (auto* sub : ec->ifBlock()->flowStmt()) prescanFlowStmt(sub);
                    ec = ec->ifBlock()->elseClause();
                } else {
                    break;
                }
            }
        } else if (auto* ob = fs->optionalBlock()) {
            for (auto* sub : ob->flowStmt()) prescanFlowStmt(sub);
        }
    };

    auto prescanPhaseElements = [&](const std::vector<thesis_dsl::TestFlowDSLParser::PhaseElementContext*>& els) {
        for (auto* el : els) {
            if (!el) continue;
            if (auto* fs = el->flowStmt()) {
                prescanFlowStmt(fs);
            } else if (auto* wd = el->whenDecl()) {
                for (auto* sub : wd->flowStmt()) prescanFlowStmt(sub);
            }
        }
    };

    if (auto* ch = script_ctx->caseHeader()) {
        auto [ln, col] = ctxLoc(ch);
        if (!raw_case_name_str.empty()) {
            case_name = expandParamsInText(raw_case_name_str, ln, col);
        }
    }

    for (auto* te : script_ctx->topElement()) {
        if (!te) continue;
        if (auto* sb = te->setupBlock()) prescanPhaseElements(sb->phaseElement());
        else if (auto* pb = te->phaseBlock()) prescanPhaseElements(pb->phaseElement());
        else if (auto* cb = te->cleanupBlock()) prescanPhaseElements(cb->phaseElement());
    }
    for (const auto& rp : rebound_params) {
        if (!rp.empty()) all_declared_symbols.insert(rp);
    }

    auto withMaskedAllSymbols = [&](auto&& fn) {
        struct ParamBackup {
            bool existed = false;
            nlohmann::json old_val;
        };
        std::unordered_map<std::string, ParamBackup> saved;
        for (const auto& sym : all_declared_symbols) {
            if (sym.empty()) continue;
            auto it = param_table.find(sym);
            if (it != param_table.end()) {
                saved[sym] = {true, it->second};
            } else {
                saved[sym] = {false, nullptr};
            }
            param_table[sym] = "${" + sym + "}";
        }
        const bool prev_suppress = suppress_diags;
        suppress_diags = true;
        auto restore = [&]() {
            suppress_diags = prev_suppress;
            for (const auto& [k, bk] : saved) {
                if (bk.existed) param_table[k] = bk.old_val;
                else param_table.erase(k);
            }
        };
        try {
            fn();
        } catch (...) {
            restore();
            throw;
        }
        restore();
    };

    auto hasAnyParamPlaceholderJson = [&](const nlohmann::json& j) -> bool {
        std::set<std::string> found;
        collectReferencedReboundParamsInJson(j, all_declared_symbols, found);
        return !found.empty();
    };
    auto hasAnyParamPlaceholderStr = [&](const std::string& s) -> bool {
        return !findReboundParamsInStr(s, all_declared_symbols).empty();
    };

    auto withMaskedReboundParams = [&](auto&& fn) {
        struct ParamBackup {
            bool existed = false;
            nlohmann::json old_val;
        };
        std::unordered_map<std::string, ParamBackup> saved;
        for (const auto& rp : rebound_params) {
            if (rp.empty()) continue;
            auto it = param_table.find(rp);
            if (it != param_table.end()) {
                saved[rp] = {true, it->second};
            } else {
                saved[rp] = {false, nullptr};
            }
            param_table[rp] = "${" + rp + "}";
        }
        const bool prev_suppress = suppress_diags;
        suppress_diags = true;

        auto restore = [&]() {
            suppress_diags = prev_suppress;
            for (const auto& [k, bk] : saved) {
                if (bk.existed) {
                    param_table[k] = bk.old_val;
                } else {
                    param_table.erase(k);
                }
            }
        };

        try {
            fn();
        } catch (...) {
            restore();
            throw;
        }
        restore();
    };

    auto finalizeBoundRebindParams = [&](nlohmann::json& item,
                                         const std::initializer_list<const char*>& extra_keys = {}) {
        if (!item.is_object() || rebound_params.empty()) return;
        std::set<std::string> bound;
        for (const char* k : {"_raw_node_ref", "_raw_path", "_raw_args", "_raw_expected",
                              "_raw_condition_tree", "_raw_gate_condition_tree",
                              "_raw_stop_condition_tree", "_raw_nodes", "_raw_paths",
                              "operations"}) {
            if (item.contains(k)) {
                collectReferencedReboundParamsInJson(item[k], rebound_params, bound);
            }
        }
        for (const char* ek : extra_keys) {
            if (item.contains(ek)) {
                collectReferencedReboundParamsInJson(item[ek], rebound_params, bound);
            }
        }
        if (!bound.empty()) {
            nlohmann::json arr = nlohmann::json::array();
            for (const auto& p : bound) arr.push_back(p);
            item["_bound_rebind_params"] = std::move(arr);
        }
    };

    auto evalDurationMs = [&](thesis_dsl::TestFlowDSLParser::DurationValContext* ctx) -> int64_t {
        if (!ctx) return 0;
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->DURATION_LIT()) {
            int64_t ms = 0;
            if (!parseDurationStringMs(ctx->DURATION_LIT()->getText(), ms)) {
                addDiag(ln, col, "error", "非法时长字面量: " + ctx->DURATION_LIT()->getText());
            }
            return ms;
        }
        if (ctx->INTEGER()) {
            try { return std::stoll(ctx->INTEGER()->getText()); } catch (...) { return 0; }
        }
        if (ctx->PARAM_DURATION_LIT()) {
            return evalParamDurationLit(ctx->PARAM_DURATION_LIT()->getText(), ln, col);
        }
        if (ctx->PARAM_REF()) {
            nlohmann::json v = resolveParamRef(ctx->PARAM_REF()->getText(), ln, col);
            if (v.is_number()) return static_cast<int64_t>(std::llround(v.get<double>()));
            int64_t ms = 0;
            if (parseDurationStringMs(jsonScalarToPlainStr(v), ms)) return ms;
            addDiag(ln, col, "error", "时长参数必须为数值或时长: " + ctx->PARAM_REF()->getText());
            return 0;
        }
        if (ctx->IDENT()) {
            std::string id = ctx->IDENT()->getText();
            auto it = param_table.find(id);
            if (it == param_table.end()) {
                addDiag(ln, col, "error", "引用了未定义的时长参数: " + id);
                return 0;
            }
            if (it->second.is_number()) return static_cast<int64_t>(std::llround(it->second.get<double>()));
            int64_t ms = 0;
            if (parseDurationStringMs(jsonScalarToPlainStr(it->second), ms)) return ms;
            addDiag(ln, col, "error", "参数 [" + id + "] 不是合法的时长数值");
            return 0;
        }
        return 0;
    };

    auto rawDurationToken = [&](thesis_dsl::TestFlowDSLParser::DurationValContext* ctx) -> std::string {
        if (!ctx) return "";
        if (ctx->PARAM_DURATION_LIT() || ctx->PARAM_REF()) {
            return ctx->getText();
        }
        if (ctx->IDENT()) {
            std::string id = ctx->IDENT()->getText();
            if (all_declared_symbols.count(id) > 0) return "${" + id + "}";
        }
        return "";
    };

    auto evalScalarNumberJson = [&](thesis_dsl::TestFlowDSLParser::ScalarNumberContext* ctx) -> nlohmann::json {
        if (!ctx) return 0.0;
        if (suppress_diags) {
            if (ctx->PARAM_REF()) {
                return ctx->PARAM_REF()->getText();
            }
            if (ctx->IDENT()) {
                std::string id = ctx->IDENT()->getText();
                if (all_declared_symbols.count(id) > 0) return "${" + id + "}";
            }
        }
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->FLOAT() || ctx->INTEGER()) {
            try { return std::stod(ctx->getText()); } catch (...) { return 0.0; }
        }
        if (ctx->PARAM_REF()) {
            nlohmann::json v = resolveParamRef(ctx->PARAM_REF()->getText(), ln, col);
            if (v.is_number()) return v.get<double>();
            try { return std::stod(jsonScalarToPlainStr(v)); } catch (...) {
                addDiag(ln, col, "error", "阈值参数必须为数值: " + ctx->PARAM_REF()->getText());
                return 0.0;
            }
        }
        if (ctx->IDENT()) {
            std::string id = ctx->IDENT()->getText();
            auto it = param_table.find(id);
            if (it == param_table.end()) {
                addDiag(ln, col, "error", "引用了未定义的阈值参数: " + id);
                return 0.0;
            }
            if (it->second.is_number()) return it->second.get<double>();
            try { return std::stod(jsonScalarToPlainStr(it->second)); } catch (...) {
                addDiag(ln, col, "error", "阈值参数 [" + id + "] 必须为数值");
                return 0.0;
            }
        }
        return 0.0;
    };

    auto evalScalarNumber = [&](thesis_dsl::TestFlowDSLParser::ScalarNumberContext* ctx) -> double {
        if (!ctx) return 0.0;
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->FLOAT() || ctx->INTEGER()) {
            try { return std::stod(ctx->getText()); } catch (...) { return 0.0; }
        }
        if (ctx->PARAM_REF()) {
            nlohmann::json v = resolveParamRef(ctx->PARAM_REF()->getText(), ln, col);
            if (v.is_number()) return v.get<double>();
            try { return std::stod(jsonScalarToPlainStr(v)); } catch (...) {
                addDiag(ln, col, "error", "阈值参数必须为数值: " + ctx->PARAM_REF()->getText());
                return 0.0;
            }
        }
        if (ctx->IDENT()) {
            std::string id = ctx->IDENT()->getText();
            auto it = param_table.find(id);
            if (it == param_table.end()) {
                addDiag(ln, col, "error", "引用了未定义的阈值参数: " + id);
                return 0.0;
            }
            if (it->second.is_number()) return it->second.get<double>();
            try { return std::stod(jsonScalarToPlainStr(it->second)); } catch (...) {
                addDiag(ln, col, "error", "阈值参数 [" + id + "] 必须为数值");
                return 0.0;
            }
        }
        return 0.0;
    };

    struct ResolvedTargetMember {
        std::string node_name;
        std::string raw_ref;
        std::string list_param_name;
    };

    auto resolveNodeRefList = [&](const std::vector<thesis_dsl::TestFlowDSLParser::NodeRefContext*>& nrefs,
                                  std::vector<std::string>* out_raw_tokens = nullptr)
        -> std::vector<ResolvedTargetMember> {
        std::vector<ResolvedTargetMember> out;
        for (auto* nr : nrefs) {
            if (!nr) continue;
            auto [ln, col] = ctxLoc(nr);
            if (nr->PARAM_REF()) {
                std::string raw_tok = nr->PARAM_REF()->getText();
                if (out_raw_tokens) out_raw_tokens->push_back(raw_tok);
                std::string pname = raw_tok.substr(2, raw_tok.size() - 3);
                nlohmann::json pv = resolveParamRef(raw_tok, ln, col);
                if (pv.is_array()) {
                    if (pv.empty()) {
                        addDiag(ln, col, "error", "角色或节点列表 [" + pname + "] 不能为空数组");
                    }
                    for (const auto& elem : pv) {
                        if (!elem.is_string() || elem.get<std::string>().empty()) {
                            addDiag(ln, col, "error",
                                    "目标主机列表 [" + pname + "] 元素类型错误：必须为非空节点名称字符串");
                        } else {
                            out.push_back({elem.get<std::string>(), raw_tok, pname});
                        }
                    }
                } else if (pv.is_string() && !pv.get<std::string>().empty()) {
                    out.push_back({pv.get<std::string>(), raw_tok, ""});
                } else {
                    addDiag(ln, col, "error",
                            "目标主机引用 [" + raw_tok + "] 类型错误：必须为节点名称字符串或主机列表");
                }
            } else if (nr->STRING()) {
                std::string raw_tok = unquoteAndUnescape(nr->STRING()->getText());
                if (out_raw_tokens) out_raw_tokens->push_back(raw_tok);
                out.push_back({expandParamsInText(raw_tok, ln, col), raw_tok, ""});
            } else if (nr->IDENT()) {
                std::string id = nr->IDENT()->getText();
                auto it = param_table.find(id);
                if (it != param_table.end()) {
                    std::string raw_tok = "${" + id + "}";
                    if (out_raw_tokens) out_raw_tokens->push_back(raw_tok);
                    if (it->second.is_array()) {
                        if (it->second.empty()) {
                            addDiag(ln, col, "error", "角色或节点列表 [" + id + "] 不能为空数组");
                        }
                        for (const auto& elem : it->second) {
                            if (!elem.is_string() || elem.get<std::string>().empty()) {
                                addDiag(ln, col, "error",
                                        "目标主机列表 [" + id + "] 元素类型错误：必须为非空节点名称字符串");
                            } else {
                                out.push_back({elem.get<std::string>(), raw_tok, id});
                            }
                        }
                    } else if (it->second.is_string() && !it->second.get<std::string>().empty()) {
                        out.push_back({it->second.get<std::string>(), raw_tok, ""});
                    } else {
                        addDiag(ln, col, "error",
                                "目标主机引用 [" + id + "] 类型错误：必须为节点名称字符串或主机列表");
                    }
                } else {
                    if (out_raw_tokens) out_raw_tokens->push_back(id);
                    out.push_back({id, id, ""});
                }
            }
        }
        return out;
    };

    // Resolve global or task-local path expression into 1..N canonical /root/<node>/... paths
    auto resolvePathExprToList = [&](thesis_dsl::TestFlowDSLParser::PathExprContext* ctx,
                                     const std::string& task_local_node) -> std::vector<std::string> {
        if (!ctx) return {};
        auto [ln, col] = ctxLoc(ctx);
        std::string raw = ctx->PARAM_REF()
            ? jsonScalarToPlainStr(resolveParamRef(ctx->PARAM_REF()->getText(), ln, col))
            : ctx->getText();
        if (raw.empty()) return {};

        std::string work = raw;
        if (work.rfind("/root/", 0) == 0) {
            work = work.substr(5);  // "/root/..." -> "/..."
        }
        if (work.front() != '/') {
            return {expandParamsInText(raw, ln, col)};
        }

        auto second_slash = work.find('/', 1);
        std::string seg1 = (second_slash != std::string::npos) ? work.substr(1, second_slash - 1) : work.substr(1);
        std::string rest = (second_slash != std::string::npos) ? work.substr(second_slash) : "";

        // Inside `task on <node>`, `/测试站组件/...` and `/被测软件/...` bind directly to `task_local_node`
        if (!task_local_node.empty() && (seg1 == "测试站组件" || seg1 == "被测软件")) {
            return {"/root/" + task_local_node + "/" + seg1 + expandParamsInText(rest, ln, col)};
        }

        // List parameter in first segment: `/${PROBE_NODES}/...`
        if (isSingleParamRefToken(seg1)) {
            std::string pname = extractExactParamName(seg1);
            auto it = param_table.find(pname);
            if (it != param_table.end() && it->second.is_array()) {
                std::vector<std::string> expanded;
                std::string exp_rest = expandParamsInText(rest, ln, col);
                for (const auto& elem : it->second) {
                    expanded.push_back("/root/" + jsonScalarToPlainStr(elem) + exp_rest);
                }
                return expanded;
            }
        }

        // Inline bracket node list in first segment: `/[节点A, 节点B]/...`
        if (seg1.size() >= 2 && seg1.front() == '[' && seg1.back() == ']') {
            std::string inner = seg1.substr(1, seg1.size() - 2);
            std::stringstream ss(inner);
            std::string tok;
            std::vector<std::string> expanded;
            std::string exp_rest = expandParamsInText(rest, ln, col);
            while (std::getline(ss, tok, ',')) {
                std::string clean = unquoteAndUnescape(tok);
                if (clean.empty()) continue;
                if (isSingleParamRefToken(clean)) {
                    nlohmann::json pv = resolveParamRef(clean, ln, col);
                    if (pv.is_array()) {
                        for (const auto& el : pv) expanded.push_back("/root/" + jsonScalarToPlainStr(el) + exp_rest);
                    } else {
                        expanded.push_back("/root/" + jsonScalarToPlainStr(pv) + exp_rest);
                    }
                } else {
                    auto it = param_table.find(clean);
                    if (it != param_table.end()) {
                        if (it->second.is_array()) {
                            for (const auto& el : it->second) expanded.push_back("/root/" + jsonScalarToPlainStr(el) + exp_rest);
                        } else {
                            expanded.push_back("/root/" + jsonScalarToPlainStr(it->second) + exp_rest);
                        }
                    } else {
                        expanded.push_back("/root/" + expandParamsInText(clean, ln, col) + exp_rest);
                    }
                }
            }
            if (!expanded.empty()) return expanded;
        }

        std::string single = expandParamsInText(work, ln, col);
        return {ResourceTree::canonicalizeGlobalPath(single)};
    };

    auto evalSinglePathExpr = [&](thesis_dsl::TestFlowDSLParser::PathExprContext* ctx,
                                  const std::string& task_local_node = "") -> std::string {
        auto list = resolvePathExprToList(ctx, task_local_node);
        return list.empty() ? "" : list.front();
    };

    auto normalizeOp = [](thesis_dsl::TestFlowDSLParser::CompareOpContext* ctx) -> std::string {
        if (!ctx) return "==";
        if (ctx->CONTAINS_KW()) return "contains";
        std::string s = ctx->getText();
        if (s == "=") return "==";
        return s;
    };

    auto buildConditionTreeScoped = [&](thesis_dsl::TestFlowDSLParser::ConditionExprContext* root_ctx,
                                        const std::string& task_local_node) -> nlohmann::json {
        std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::ConditionExprContext*)> rec;
        rec = [&](thesis_dsl::TestFlowDSLParser::ConditionExprContext* ctx) -> nlohmann::json {
            if (!ctx) return nlohmann::json::object();
            if (auto* p = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondParenContext*>(ctx)) {
                return rec(p->conditionExpr());
            }
            if (auto* a = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondAndContext*>(ctx)) {
                return {
                    {"kind", "logic"},
                    {"logic_op", "&&"},
                    {"left", rec(a->conditionExpr(0))},
                    {"right", rec(a->conditionExpr(1))}
                };
            }
            if (auto* o = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondOrContext*>(ctx)) {
                return {
                    {"kind", "logic"},
                    {"logic_op", "||"},
                    {"left", rec(o->conditionExpr(0))},
                    {"right", rec(o->conditionExpr(1))}
                };
            }
            if (auto* at = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondAtomContext*>(ctx)) {
                auto* atom = at->atomicCondition();
                if (auto* diff = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondAbsDiffContext*>(atom)) {
                    auto* op0 = diff->exprOperand(0);
                    auto* op1 = diff->exprOperand(1);
                    nlohmann::json tol = evalScalarNumberJson(diff->scalarNumber());
                    if (op0 && op0->pathExpr() && op1 && op1->pathExpr()) {
                        auto lhs_list = resolvePathExprToList(op0->pathExpr(), task_local_node);
                        std::string rhs = evalSinglePathExpr(op1->pathExpr(), task_local_node);
                        if (lhs_list.empty()) lhs_list.push_back("");
                        nlohmann::json folded = nlohmann::json::object();
                        for (const auto& lp : lhs_list) {
                            nlohmann::json leaf = {
                                {"kind", "compare"},
                                {"path", lp},
                                {"op", "abs_diff_le"},
                                {"expected", {{"ref_path", rhs}, {"tolerance", tol}}}
                            };
                            folded = folded.empty()
                                ? std::move(leaf)
                                : nlohmann::json{{"kind", "logic"}, {"logic_op", "&&"}, {"left", std::move(folded)}, {"right", std::move(leaf)}};
                        }
                        return folded;
                    }
                    // Path vs scalar reference value
                    thesis_dsl::TestFlowDSLParser::PathExprContext* pside =
                        (op0 && op0->pathExpr()) ? op0->pathExpr() : ((op1 && op1->pathExpr()) ? op1->pathExpr() : nullptr);
                    thesis_dsl::TestFlowDSLParser::LiteralValueContext* lside =
                        (op1 && op1->literalValue()) ? op1->literalValue() : ((op0 && op0->literalValue()) ? op0->literalValue() : nullptr);
                    if (!pside) {
                        auto [ln, col] = ctxLoc(diff);
                        addDiag(ln, col, "error", "abs_diff(a, b) 至少需要一侧为资源树观测路径");
                        return nlohmann::json::object();
                    }
                    auto lhs_list = resolvePathExprToList(pside, task_local_node);
                    nlohmann::json ref_val = lside ? evalLiteralValue(lside) : nlohmann::json(0.0);
                    nlohmann::json folded = nlohmann::json::object();
                    for (const auto& lp : lhs_list) {
                        nlohmann::json leaf = {
                            {"kind", "compare"},
                            {"path", lp},
                            {"op", "abs_diff_scalar_le"},
                            {"expected", {{"ref_value", ref_val}, {"tolerance", tol}}}
                        };
                        folded = folded.empty()
                            ? std::move(leaf)
                            : nlohmann::json{{"kind", "logic"}, {"logic_op", "&&"}, {"left", std::move(folded)}, {"right", std::move(leaf)}};
                    }
                    return folded;
                }
                if (auto* cmp = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondCompareContext*>(atom)) {
                    auto lhs_list = resolvePathExprToList(cmp->pathExpr(), task_local_node);
                    std::string op = normalizeOp(cmp->compareOp());
                    nlohmann::json rhs = nullptr;
                    if (cmp->exprOperand()) {
                        if (cmp->exprOperand()->pathExpr()) {
                            rhs = evalSinglePathExpr(cmp->exprOperand()->pathExpr(), task_local_node);
                        } else if (cmp->exprOperand()->literalValue()) {
                            rhs = evalLiteralValue(cmp->exprOperand()->literalValue());
                        }
                    }
                    if (lhs_list.empty()) lhs_list.push_back("");
                    nlohmann::json folded = nlohmann::json::object();
                    for (const auto& lp : lhs_list) {
                        nlohmann::json leaf = {
                            {"kind", "compare"},
                            {"path", lp},
                            {"op", op},
                            {"expected", rhs}
                        };
                        folded = folded.empty()
                            ? std::move(leaf)
                            : nlohmann::json{{"kind", "logic"}, {"logic_op", "&&"}, {"left", std::move(folded)}, {"right", std::move(leaf)}};
                    }
                    return folded;
                }
            }
            return nlohmann::json::object();
        };
        return rec(root_ctx);
    };

    std::function<nlohmann::json(const nlohmann::json&)> extractFirstCompareLeaf;
    extractFirstCompareLeaf = [&](const nlohmann::json& ctree) -> nlohmann::json {
        if (!ctree.is_object()) return nlohmann::json::object();
        if (ctree.value("kind", "compare") == "compare") return ctree;
        if (ctree.contains("left")) return extractFirstCompareLeaf(ctree["left"]);
        return nlohmann::json::object();
    };

    int auto_task_seq = 1;
    int auto_assert_seq = 1;
    int auto_wait_seq = 1;
    int auto_retrieve_seq = 1;
    int auto_par_seq = 1;
    int auto_if_seq = 1;
    int auto_opt_seq = 1;
    int auto_sub_seq = 1;
    int auto_watch_seq = 1;

    struct OptionalScopeCtx {
        bool active = false;
        std::string pair_id;
        std::string test_item;
    };

    struct PhaseCompileCtx {
        std::string phase_name;
        std::string phase_kind;   // "setup" | "phase" | "cleanup"
        std::string target_mode;  // "role" | "host"
        OptionalScopeCtx opt;
    };

    auto applyOptionalScope = [](nlohmann::json& item, const OptionalScopeCtx& opt) {
        if (!opt.active || !item.is_object()) return;
        item["optional"] = true;
        if (!item.contains("pair_id") || item.value("pair_id", "").empty()) {
            item["pair_id"] = opt.pair_id;
        }
        if (!item.contains("test_item") || item.value("test_item", "").empty()) {
            item["test_item"] = opt.test_item;
        }
    };

    auto compileSingleNodeTask = [&](thesis_dsl::TestFlowDSLParser::TaskBlockContext* tb,
                                     const std::string& sid,
                                     bool is_auto_id,
                                     const std::string& member_node,
                                     const std::string& list_param_name,
                                     const std::string& raw_node_ref,
                                     bool is_template,
                                     const PhaseCompileCtx& pctx) -> nlohmann::json {
        auto [ln, col] = ctxLoc(tb);

        struct ScopedParamBackup {
            bool existed = false;
            nlohmann::json old_val;
        };
        std::unordered_map<std::string, ScopedParamBackup> backups;
        auto setTempParam = [&](const std::string& k, const nlohmann::json& v) {
            if (k.empty()) return;
            if (backups.find(k) == backups.end()) {
                auto it = param_table.find(k);
                if (it != param_table.end()) {
                    backups[k] = {true, it->second};
                } else {
                    backups[k] = {false, nullptr};
                }
            }
            param_table[k] = v;
        };

        if (is_template) {
            if (!list_param_name.empty()) {
                setTempParam(list_param_name, "${" + list_param_name + "}");
            }
            setTempParam("SELF_NODE", "${SELF_NODE}");
        } else {
            if (!list_param_name.empty()) {
                setTempParam(list_param_name, member_node);
            }
            setTempParam("SELF_NODE", member_node);
        }

        nlohmann::json ops = nlohmann::json::array();
        bool any_fault_cat = false;
        std::string first_cmd_path;
        nlohmann::json first_cmd_args = nlohmann::json::object();
        std::string first_short_cmd;

        for (auto* lop : tb->localOp()) {
            if (!lop) continue;
            auto [oln, ocol] = ctxLoc(lop);
            if (auto* wop = dynamic_cast<thesis_dsl::TestFlowDSLParser::LocalWaitOpContext*>(lop)) {
                int64_t ms = evalDurationMs(wop->durationVal());
                nlohmann::json w_op = {
                    {"_line", oln},
                    {"_col", ocol},
                    {"action", "wait"},
                    {"duration_ms", ms}
                };
                std::string tdur = rawDurationToken(wop->durationVal());
                if (!tdur.empty()) w_op["_tpl_duration"] = tdur;
                ops.push_back(std::move(w_op));
                continue;
            }
            if (auto* eop = dynamic_cast<thesis_dsl::TestFlowDSLParser::LocalExecOpContext*>(lop)) {
                std::string cmd_path = evalSinglePathExpr(eop->pathExpr(), member_node);
                nlohmann::json cmd_args = evalJsonObject(eop->jsonObject());
                auto sl = cmd_path.rfind('/');
                std::string short_cmd = (sl != std::string::npos) ? cmd_path.substr(sl + 1) : cmd_path;
                const bool is_cleanup_or_restore =
                    (short_cmd.find("清除") != std::string::npos) ||
                    (short_cmd.find("恢复") != std::string::npos);
                const bool is_fault = !is_cleanup_or_restore &&
                                      ((cmd_path.find("/网络链路控制/") != std::string::npos) ||
                                       (cmd_path.find("/故障注入控制/") != std::string::npos));
                if (is_fault) any_fault_cat = true;
                if (first_cmd_path.empty()) {
                    first_cmd_path = cmd_path;
                    first_cmd_args = cmd_args;
                    first_short_cmd = short_cmd;
                }

                // Validate embedded native resource control statement when sql_cmd argument is provided
                if (!is_template && cmd_args.contains("sql_cmd") &&
                    cmd_args["sql_cmd"].is_string() && short_cmd.find("语句") != std::string::npos) {
                    std::string antlr_err;
                    int sub_ln = 1, sub_col = 1;
                    if (!validateDrmsStatementWithAntlr(cmd_args["sql_cmd"].get<std::string>(), &antlr_err, &sub_ln, &sub_col)) {
                        addDiag(oln + sub_ln - 1, ocol + sub_col - 1, "error",
                                "内嵌 CRMS/DRMS 语句语法校验未通过: " + antlr_err);
                    }
                }

                nlohmann::json op_obj = {
                    {"_line", oln},
                    {"_col", ocol},
                    {"action", "exec"},
                    {"category", is_fault ? "fault" : "command"},
                    {"path", cmd_path},
                    {"args", cmd_args}
                };
                if (eop->GUARD_KW() && eop->conditionExpr()) {
                    nlohmann::json gtree = buildConditionTreeScoped(eop->conditionExpr(), member_node);
                    op_obj["guard_condition_tree"] = gtree;
                    op_obj["guard_condition_text"] = localizeConditionPathsForNode(gtree, member_node, {});
                }

                if (!all_declared_symbols.empty()) {
                    withMaskedAllSymbols([&]() {
                        std::string eff_tpl_node = (!raw_node_ref.empty() && hasAnyParamPlaceholderStr(raw_node_ref))
                            ? raw_node_ref
                            : member_node;
                        std::string tpl_p = evalSinglePathExpr(eop->pathExpr(), eff_tpl_node);
                        if (hasAnyParamPlaceholderStr(tpl_p)) {
                            op_obj["_tpl_path"] = tpl_p;
                        }
                        if (eop->jsonObject()) {
                            nlohmann::json tpl_a = evalJsonObject(eop->jsonObject());
                            if (hasAnyParamPlaceholderJson(tpl_a)) {
                                op_obj["_tpl_args"] = std::move(tpl_a);
                            }
                        }
                        if (eop->GUARD_KW() && eop->conditionExpr()) {
                            nlohmann::json tpl_gt = buildConditionTreeScoped(eop->conditionExpr(), eff_tpl_node);
                            if (hasAnyParamPlaceholderJson(tpl_gt)) {
                                op_obj["_tpl_guard_condition_tree"] = std::move(tpl_gt);
                            }
                        }
                    });
                }

                if (!is_template && !rebound_params.empty()) {
                    withMaskedReboundParams([&]() {
                        std::string eff_raw_node = (!raw_node_ref.empty() && !findReboundParamsInStr(raw_node_ref, rebound_params).empty())
                            ? raw_node_ref
                            : member_node;
                        std::string raw_p = evalSinglePathExpr(eop->pathExpr(), eff_raw_node);
                        if (!findReboundParamsInStr(raw_p, rebound_params).empty()) {
                            op_obj["_raw_path"] = raw_p;
                        }
                        if (eop->jsonObject()) {
                            nlohmann::json raw_a = evalJsonObject(eop->jsonObject());
                            if (!findReboundParamsInJson(raw_a, rebound_params).empty()) {
                                op_obj["_raw_args"] = std::move(raw_a);
                            }
                        }
                        if (eop->GUARD_KW() && eop->conditionExpr()) {
                            nlohmann::json raw_gt = buildConditionTreeScoped(eop->conditionExpr(), eff_raw_node);
                            if (!findReboundParamsInJson(raw_gt, rebound_params).empty()) {
                                op_obj["_raw_guard_condition_tree"] = std::move(raw_gt);
                            }
                        }
                    });
                }

                ops.push_back(std::move(op_obj));
            }
        }

        for (const auto& [k, bk] : backups) {
            if (bk.existed) param_table[k] = bk.old_val;
            else param_table.erase(k);
        }

        std::string label;
        if (ops.size() == 1 && ops[0].value("action", "") == "wait") {
            label = "节点等待 " + formatDurationCompact(ops[0].value("duration_ms", int64_t{0}));
        } else if (ops.size() <= 1) {
            label = (any_fault_cat ? "受控扰动: " : "执行: ") + first_short_cmd;
        } else {
            label = "节点任务(" + std::to_string(ops.size()) + "步): " + first_short_cmd;
        }

        nlohmann::json task_obj = {
            {"_line", ln},
            {"_col", col},
            {"step_id", sid},
            {"_auto_id", is_auto_id},
            {"name", label},
            {"node_name", member_node},
            {"type", "task"},
            {"action", (ops.size() == 1 && ops[0].value("action", "") == "wait") ? "wait" : "command"},
            {"category", any_fault_cat ? "fault" : "command"},
            {"target_mode", pctx.target_mode},
            {"operations", ops}
        };
        if (!first_cmd_path.empty()) {
            task_obj["path"] = first_cmd_path;
            task_obj["args"] = first_cmd_args;
        } else if (ops.size() == 1 && ops[0].value("action", "") == "wait") {
            task_obj["duration_ms"] = ops[0].value("duration_ms", int64_t{0});
        }
        if (ops.size() == 1 && ops[0].contains("guard_condition_tree")) {
            task_obj["gate_condition_tree"] = ops[0]["guard_condition_tree"];
            task_obj["gate_condition_text"] = ops[0].value("guard_condition_text", "");
            if (ops[0].contains("_raw_guard_condition_tree")) {
                task_obj["_raw_gate_condition_tree"] = ops[0]["_raw_guard_condition_tree"];
            }
        }
        if (ops.size() == 1) {
            if (ops[0].contains("_raw_path")) task_obj["_raw_path"] = ops[0]["_raw_path"];
            if (ops[0].contains("_raw_args")) task_obj["_raw_args"] = ops[0]["_raw_args"];
            if (ops[0].contains("_tpl_path")) task_obj["_tpl_path"] = ops[0]["_tpl_path"];
            if (ops[0].contains("_tpl_args")) task_obj["_tpl_args"] = ops[0]["_tpl_args"];
            if (ops[0].contains("_tpl_duration")) task_obj["_tpl_duration"] = ops[0]["_tpl_duration"];
            if (ops[0].contains("_tpl_guard_condition_tree")) {
                task_obj["_tpl_gate_condition_tree"] = ops[0]["_tpl_guard_condition_tree"];
            }
        }

        bool seen_tw = false, seen_sync = false, seen_item = false;
        for (auto* cl : tb->taskClause()) {
            if (!cl) continue;
            auto [cln, ccol] = ctxLoc(cl);
            if (cl->WINDOW_KW() && cl->durationVal().size() >= 2) {
                if (seen_tw && !is_template) addDiag(cln, ccol, "error", "任务 [" + sid + "] 重复声明了 window 子句");
                seen_tw = true;
                int64_t lo = evalDurationMs(cl->durationVal(0));
                int64_t hi = evalDurationMs(cl->durationVal(1));
                std::string ref_id = cl->stepId() ? cl->stepId()->getText() : "";
                nlohmann::json tw = {
                    {"at_least_ms", lo},
                    {"at_most_ms", hi},
                    {"after_step_id", ref_id}
                };
                std::string tlo = rawDurationToken(cl->durationVal(0));
                std::string thi = rawDurationToken(cl->durationVal(1));
                if (!tlo.empty()) tw["_tpl_at_least"] = tlo;
                if (!thi.empty()) tw["_tpl_at_most"] = thi;
                task_obj["time_window"] = std::move(tw);
            } else if (cl->SYNC_KW() && !cl->durationVal().empty()) {
                if (seen_sync && !is_template) addDiag(cln, ccol, "error", "任务 [" + sid + "] 重复声明了 sync 子句");
                seen_sync = true;
                task_obj["sync_tolerance_ms"] = evalDurationMs(cl->durationVal(0));
                std::string ts = rawDurationToken(cl->durationVal(0));
                if (!ts.empty()) task_obj["_tpl_sync"] = ts;
            } else if (cl->ITEM_KW() && cl->STRING()) {
                if (seen_item && !is_template) addDiag(cln, ccol, "error", "任务 [" + sid + "] 重复声明了 item 子句");
                seen_item = true;
                std::string raw_it = unquoteAndUnescape(cl->STRING()->getText());
                task_obj["test_item"] = expandParamsInText(raw_it, ln, col);
                if (hasAnyParamPlaceholderStr(raw_it)) task_obj["_tpl_item"] = raw_it;
            }
        }

        applyOptionalScope(task_obj, pctx.opt);

        if (!is_template && !raw_node_ref.empty() && hasAnyParamPlaceholderStr(raw_node_ref)) {
            task_obj["_tpl_node_ref"] = raw_node_ref;
        }

        if (!is_template && !rebound_params.empty()) {
            if (pctx.target_mode != "host" && !raw_node_ref.empty() &&
                !findReboundParamsInStr(raw_node_ref, rebound_params).empty()) {
                task_obj["_raw_node_ref"] = raw_node_ref;
            }
            finalizeBoundRebindParams(task_obj);
        }

        return task_obj;
    };

    auto compileTaskBlock = [&](thesis_dsl::TestFlowDSLParser::TaskBlockContext* tb,
                                const PhaseCompileCtx& pctx) -> nlohmann::json {
        auto [ln, col] = ctxLoc(tb);
        const bool is_auto_id = (tb->stepId() == nullptr);
        const std::string sid = is_auto_id ? ("T" + std::to_string(auto_task_seq++))
                                           : tb->stepId()->getText();

        std::vector<std::string> raw_tokens;
        auto targets = tb->nodeTarget()
            ? resolveNodeRefList(tb->nodeTarget()->nodeRef(), &raw_tokens)
            : std::vector<ResolvedTargetMember>{{"", "", ""}};
        if (targets.empty()) targets.push_back({"", "", ""});

        int64_t sync_tol_ms = -1;
        std::string sync_tpl_tok;
        for (auto* cl : tb->taskClause()) {
            if (cl && cl->SYNC_KW() && !cl->durationVal().empty()) {
                sync_tol_ms = evalDurationMs(cl->durationVal(0));
                sync_tpl_tok = rawDurationToken(cl->durationVal(0));
            }
        }

        if (targets.size() == 1) {
            const auto& single = targets.front();
            const std::string raw_tok = !raw_tokens.empty() ? raw_tokens.front() : single.raw_ref;
            return compileSingleNodeTask(tb, sid, is_auto_id, single.node_name, single.list_param_name, raw_tok, false, pctx);
        }

        // Expand multi-node target into a parallel batch item
        std::string raw_target_str;
        if (raw_tokens.size() == 1 && isSingleParamRefToken(raw_tokens[0])) {
            raw_target_str = raw_tokens[0];
        } else {
            std::ostringstream oss;
            oss << "[";
            for (std::size_t i = 0; i < raw_tokens.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << formatNodeOrIdentToken(raw_tokens[i]);
            }
            oss << "]";
            raw_target_str = oss.str();
        }

        std::string common_list_param;
        for (const auto& t : targets) {
            if (!t.list_param_name.empty()) {
                common_list_param = t.list_param_name;
                break;
            }
        }

        nlohmann::json tpl = compileSingleNodeTask(
            tb, sid, is_auto_id,
            common_list_param.empty() ? "${SELF_NODE}" : ("${" + common_list_param + "}"),
            common_list_param, "", true, pctx);
        tpl.erase("_line");
        tpl.erase("_col");

        nlohmann::json branches = nlohmann::json::array();
        for (std::size_t idx = 0; idx < targets.size(); ++idx) {
            const auto& m = targets[idx];
            const std::string b_sid = sid + "__" + std::to_string(idx + 1);
            const std::string br_raw_ref = m.list_param_name.empty() ? m.raw_ref : "";
            nlohmann::json br_item = compileSingleNodeTask(tb, b_sid, true, m.node_name, m.list_param_name, br_raw_ref, false, pctx);
            br_item["parent_step_id"] = sid;
            br_item["group_kind"] = "multi_host_task";
            branches.push_back(std::move(br_item));
        }

        nlohmann::json par_item = {
            {"_line", ln},
            {"_col", col},
            {"step_id", sid},
            {"_auto_id", is_auto_id},
            {"name", tpl.value("name", "批量任务 " + sid)},
            {"type", "parallel"},
            {"expanded_from_list", true},
            {"raw_target", raw_target_str},
            {"list_template", tpl},
            {"branches", std::move(branches)}
        };
        if (sync_tol_ms >= 0) {
            par_item["sync_tolerance_ms"] = sync_tol_ms;
            if (!sync_tpl_tok.empty()) par_item["_tpl_sync"] = sync_tpl_tok;
        }
        if (tpl.contains("time_window")) par_item["time_window"] = tpl["time_window"];
        if (tpl.contains("test_item")) par_item["test_item"] = tpl["test_item"];
        if (tpl.contains("_tpl_item")) par_item["_tpl_item"] = tpl["_tpl_item"];
        applyOptionalScope(par_item, pctx.opt);
        finalizeBoundRebindParams(par_item);
        return par_item;
    };

    std::function<void(thesis_dsl::TestFlowDSLParser::FlowStmtContext*, const PhaseCompileCtx&, nlohmann::json&)> appendFlowStmt;

    appendFlowStmt = [&](thesis_dsl::TestFlowDSLParser::FlowStmtContext* fs,
                         const PhaseCompileCtx& pctx,
                         nlohmann::json& out_arr) {
        if (!fs) return;

        if (auto* ob = fs->optionalBlock()) {
            auto [ln, col] = ctxLoc(ob);
            PhaseCompileCtx sub_ctx = pctx;
            sub_ctx.opt.active = true;
            sub_ctx.opt.pair_id = ob->stepId() ? ob->stepId()->getText()
                                               : ("OPT_" + std::to_string(auto_opt_seq++));
            sub_ctx.opt.test_item = expandParamsInText(unquoteAndUnescape(ob->STRING()->getText()), ln, col);
            for (auto* child : ob->flowStmt()) {
                appendFlowStmt(child, sub_ctx, out_arr);
            }
            return;
        }

        if (auto* ra = fs->retrieveAssignStmt()) {
            auto [ln, col] = ctxLoc(ra);
            std::string sid = "RET_" + std::to_string(auto_retrieve_seq++);
            std::string tvar = ra->IDENT()->getText();
            if (declared_static_params.count(tvar) > 0) {
                addDiag(ln, col, "error",
                        "禁止使用 retrieve 覆盖静态常量参数 [" + tvar + "]，运行期动态绑定变量须声明为 role");
            } else if (declared_roles.count(tvar) == 0) {
                addDiag(ln, col, "error",
                        "retrieve 目标变量 [" + tvar + "] 未在脚本头部声明为 role");
            }
            std::string spath = evalSinglePathExpr(ra->pathExpr(), "");
            std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(spath);
            const bool is_role = (declared_roles.count(tvar) > 0);

            nlohmann::json robj = {
                {"_line", ln},
                {"_col", col},
                {"step_id", sid},
                {"_auto_id", true},
                {"name", tvar + " = retrieve " + toShortDslGlobalPath(spath)},
                {"node_name", owner},
                {"type", "retrieve_assign"},
                {"action", "retrieve"},
                {"target_var", tvar},
                {"is_role", is_role},
                {"target_mode", pctx.target_mode},
                {"path", spath}
            };
            if (!all_declared_symbols.empty()) {
                withMaskedAllSymbols([&]() {
                    std::string tpl_p = evalSinglePathExpr(ra->pathExpr(), "");
                    if (hasAnyParamPlaceholderStr(tpl_p)) robj["_tpl_path"] = tpl_p;
                });
            }
            if (!rebound_params.empty()) {
                withMaskedReboundParams([&]() {
                    std::string raw_p = evalSinglePathExpr(ra->pathExpr(), "");
                    if (!findReboundParamsInStr(raw_p, rebound_params).empty()) {
                        robj["_raw_path"] = raw_p;
                    }
                });
                finalizeBoundRebindParams(robj);
            }
            applyOptionalScope(robj, pctx.opt);
            out_arr.push_back(std::move(robj));
            return;
        }

        if (auto* tb = fs->taskBlock()) {
            out_arr.push_back(compileTaskBlock(tb, pctx));
            return;
        }

        if (auto* as = fs->assertStmt()) {
            auto [ln, col] = ctxLoc(as);
            const bool is_auto_id = (as->stepId() == nullptr);
            const std::string sid = is_auto_id ? ("A" + std::to_string(auto_assert_seq++))
                                               : as->stepId()->getText();
            nlohmann::json ctree = buildConditionTreeScoped(as->conditionExpr(), "");
            nlohmann::json first_leaf = extractFirstCompareLeaf(ctree);
            std::string cond_text = formatConditionTree(ctree);
            std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(first_leaf.value("path", ""));

            bool has_within = false;
            bool has_hold = false;
            bool has_observe = false;
            bool has_after = false;
            bool has_item = false;
            int64_t within_ms = 0;
            int64_t hold_ms = 0;
            int64_t ext_obs_ms = 0;
            std::string after_step_id;
            std::string explicit_item;
            std::string tpl_within, tpl_hold, tpl_observe, tpl_item;

            for (auto* cl : as->assertClause()) {
                if (!cl) continue;
                auto [cln, ccol] = ctxLoc(cl);
                if (cl->AFTER_KW() && cl->stepId()) {
                    if (has_after) addDiag(cln, ccol, "error", "断言 [" + sid + "] 重复声明了 after 时间参考子句");
                    has_after = true;
                    after_step_id = cl->stepId()->getText();
                } else if (cl->WITHIN_KW() && cl->durationVal()) {
                    if (has_within) addDiag(cln, ccol, "error", "断言 [" + sid + "] 重复声明了 within 子句");
                    has_within = true;
                    within_ms = evalDurationMs(cl->durationVal());
                    tpl_within = rawDurationToken(cl->durationVal());
                } else if (cl->HOLD_KW() && cl->durationVal()) {
                    if (has_hold) addDiag(cln, ccol, "error", "断言 [" + sid + "] 重复声明了 hold 子句");
                    has_hold = true;
                    hold_ms = evalDurationMs(cl->durationVal());
                    tpl_hold = rawDurationToken(cl->durationVal());
                } else if (cl->OBSERVE_KW() && cl->durationVal()) {
                    if (has_observe) addDiag(cln, ccol, "error", "断言 [" + sid + "] 重复声明了 observe 子句");
                    has_observe = true;
                    ext_obs_ms = evalDurationMs(cl->durationVal());
                    tpl_observe = rawDurationToken(cl->durationVal());
                } else if (cl->ITEM_KW() && cl->STRING()) {
                    if (has_item) addDiag(cln, ccol, "error", "断言 [" + sid + "] 重复声明了 item 子句");
                    has_item = true;
                    std::string raw_it = unquoteAndUnescape(cl->STRING()->getText());
                    explicit_item = expandParamsInText(raw_it, ln, col);
                    if (hasAnyParamPlaceholderStr(raw_it)) tpl_item = raw_it;
                }
            }
            if (has_observe && !has_within) {
                addDiag(ln, col, "error", "断言 [" + sid + "] 声明 observe 扩展观察期时必须同时指定 within 业务截止时限");
            }
            if (has_after && !has_within) {
                addDiag(ln, col, "error", "断言 [" + sid + "] 声明 after 时间参考事件时必须同时指定 within 业务截止时限");
            }

            std::string mode = "immediate";
            if (has_within && has_hold) {
                mode = "within_hold";
            } else if (has_within) {
                mode = "within";
            } else if (has_hold) {
                mode = "hold";
            }

            nlohmann::json aobj = {
                {"_line", ln},
                {"_col", col},
                {"step_id", sid},
                {"_auto_id", is_auto_id},
                {"assertion_id", sid},
                {"name", !explicit_item.empty() ? ("断言: " + explicit_item) : ("断言 " + cond_text)},
                {"node_name", owner},
                {"type", "assertion"},
                {"mode", mode},
                {"condition_tree", ctree},
                {"condition_text", cond_text},
                {"path", first_leaf.value("path", "")},
                {"op", first_leaf.value("op", "==")},
                {"expected", first_leaf.value("expected", nlohmann::json(true))},
                {"within_ms", within_ms},
                {"hold_ms", hold_ms}
            };
            if (!after_step_id.empty()) {
                aobj["after_step_id"] = after_step_id;
            }
            if (ext_obs_ms > 0) {
                aobj["extended_observe_ms"] = ext_obs_ms;
            }
            if (!explicit_item.empty()) {
                aobj["test_item"] = explicit_item;
                aobj["_explicit_item"] = true;
            }
            if (!tpl_within.empty()) aobj["_tpl_within"] = tpl_within;
            if (!tpl_hold.empty()) aobj["_tpl_hold"] = tpl_hold;
            if (!tpl_observe.empty()) aobj["_tpl_observe"] = tpl_observe;
            if (!tpl_item.empty()) aobj["_tpl_item"] = tpl_item;

            applyOptionalScope(aobj, pctx.opt);

            if (!all_declared_symbols.empty()) {
                withMaskedAllSymbols([&]() {
                    nlohmann::json tpl_ctree = buildConditionTreeScoped(as->conditionExpr(), "");
                    if (hasAnyParamPlaceholderJson(tpl_ctree)) {
                        aobj["_tpl_condition_tree"] = tpl_ctree;
                        nlohmann::json tpl_leaf = extractFirstCompareLeaf(tpl_ctree);
                        std::string tlp = tpl_leaf.value("path", "");
                        if (hasAnyParamPlaceholderStr(tlp)) aobj["_tpl_path"] = tlp;
                    }
                });
            }

            if (!rebound_params.empty()) {
                withMaskedReboundParams([&]() {
                    nlohmann::json raw_ctree = buildConditionTreeScoped(as->conditionExpr(), "");
                    if (!findReboundParamsInJson(raw_ctree, rebound_params).empty()) {
                        aobj["_raw_condition_tree"] = raw_ctree;
                        aobj["_raw_condition_text"] = formatConditionTree(raw_ctree);
                        nlohmann::json raw_leaf = extractFirstCompareLeaf(raw_ctree);
                        std::string rlp = raw_leaf.value("path", "");
                        if (!findReboundParamsInStr(rlp, rebound_params).empty()) {
                            aobj["_raw_path"] = rlp;
                        }
                    }
                });
                finalizeBoundRebindParams(aobj);
            }
            out_arr.push_back(std::move(aobj));
            return;
        }

        if (auto* ws = fs->waitStmt()) {
            auto [ln, col] = ctxLoc(ws);
            if (auto* wf = dynamic_cast<thesis_dsl::TestFlowDSLParser::WaitFixedStmtContext*>(ws)) {
                const bool is_auto_id = (wf->stepId() == nullptr);
                const std::string sid = is_auto_id ? ("W" + std::to_string(auto_wait_seq++))
                                                   : wf->stepId()->getText();
                int64_t ms = evalDurationMs(wf->durationVal());
                nlohmann::json wobj = {
                    {"_line", ln},
                    {"_col", col},
                    {"step_id", sid},
                    {"_auto_id", is_auto_id},
                    {"name", "等待 " + formatDurationCompact(ms)},
                    {"node_name", ""},
                    {"type", "wait"},
                    {"action", "wait"},
                    {"duration_ms", ms}
                };
                std::string tdur = rawDurationToken(wf->durationVal());
                if (!tdur.empty()) wobj["_tpl_duration"] = tdur;
                applyOptionalScope(wobj, pctx.opt);
                out_arr.push_back(std::move(wobj));
                return;
            }
            if (auto* wc = dynamic_cast<thesis_dsl::TestFlowDSLParser::WaitCondStmtContext*>(ws)) {
                const bool is_auto_id = (wc->stepId() == nullptr);
                const std::string sid = is_auto_id ? ("W" + std::to_string(auto_wait_seq++))
                                                   : wc->stepId()->getText();
                nlohmann::json ctree = buildConditionTreeScoped(wc->conditionExpr(), "");
                nlohmann::json first_leaf = extractFirstCompareLeaf(ctree);
                std::string cond_text = formatConditionTree(ctree);
                std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(first_leaf.value("path", ""));
                int64_t tmo = wc->durationVal() ? evalDurationMs(wc->durationVal()) : 30000;

                nlohmann::json wobj = {
                    {"_line", ln},
                    {"_col", col},
                    {"step_id", sid},
                    {"_auto_id", is_auto_id},
                    {"name", "等待 (" + cond_text + ")"},
                    {"node_name", owner},
                    {"type", "wait"},
                    {"action", "wait_until"},
                    {"condition_tree", ctree},
                    {"condition_text", cond_text},
                    {"path", first_leaf.value("path", "")},
                    {"op", first_leaf.value("op", "==")},
                    {"expected", first_leaf.value("expected", nlohmann::json(true))},
                    {"timeout_ms", tmo}
                };
                if (wc->durationVal()) {
                    std::string ttmo = rawDurationToken(wc->durationVal());
                    if (!ttmo.empty()) wobj["_tpl_timeout"] = ttmo;
                }
                applyOptionalScope(wobj, pctx.opt);
                if (!all_declared_symbols.empty()) {
                    withMaskedAllSymbols([&]() {
                        nlohmann::json tpl_ctree = buildConditionTreeScoped(wc->conditionExpr(), "");
                        if (hasAnyParamPlaceholderJson(tpl_ctree)) {
                            wobj["_tpl_condition_tree"] = tpl_ctree;
                            nlohmann::json tpl_leaf = extractFirstCompareLeaf(tpl_ctree);
                            std::string tlp = tpl_leaf.value("path", "");
                            if (hasAnyParamPlaceholderStr(tlp)) wobj["_tpl_path"] = tlp;
                        }
                    });
                }
                if (!rebound_params.empty()) {
                    withMaskedReboundParams([&]() {
                        nlohmann::json raw_ctree = buildConditionTreeScoped(wc->conditionExpr(), "");
                        if (!findReboundParamsInJson(raw_ctree, rebound_params).empty()) {
                            wobj["_raw_condition_tree"] = raw_ctree;
                            wobj["_raw_condition_text"] = formatConditionTree(raw_ctree);
                            nlohmann::json raw_leaf = extractFirstCompareLeaf(raw_ctree);
                            std::string rlp = raw_leaf.value("path", "");
                            if (!findReboundParamsInStr(rlp, rebound_params).empty()) {
                                wobj["_raw_path"] = rlp;
                            }
                        }
                    });
                    finalizeBoundRebindParams(wobj);
                }
                out_arr.push_back(std::move(wobj));
                return;
            }
        }

        if (auto* pb = fs->parallelBlock()) {
            auto [ln, col] = ctxLoc(pb);
            const bool is_auto_id = (pb->stepId() == nullptr);
            const std::string pid = is_auto_id ? ("P" + std::to_string(auto_par_seq++))
                                               : pb->stepId()->getText();
            const std::string pname = pb->STRING()
                ? expandParamsInText(unquoteAndUnescape(pb->STRING()->getText()), ln, col)
                : ("并发块 " + pid);

            nlohmann::json raw_children = nlohmann::json::array();
            for (auto* sub : pb->flowStmt()) {
                appendFlowStmt(sub, pctx, raw_children);
            }
            nlohmann::json branches = nlohmann::json::array();
            for (auto& ch : raw_children) {
                if (ch.value("type", "") == "parallel" && ch.value("expanded_from_list", false) &&
                    ch.contains("branches") && ch["branches"].is_array()) {
                    for (auto& sub_b : ch["branches"]) {
                        sub_b["_expanded_from_task"] = ch.value("step_id", "");
                        sub_b["parent_step_id"] = pid;
                        sub_b["group_kind"] = "parallel_group";
                        branches.push_back(std::move(sub_b));
                    }
                } else {
                    ch["parent_step_id"] = pid;
                    ch["group_kind"] = "parallel_group";
                    branches.push_back(std::move(ch));
                }
            }

            nlohmann::json pobj = {
                {"_line", ln},
                {"_col", col},
                {"step_id", pid},
                {"_auto_id", is_auto_id},
                {"name", pname},
                {"type", "parallel"},
                {"branches", std::move(branches)}
            };
            bool p_seen_sync = false, p_seen_win = false, p_seen_item = false;
            for (auto* cl : pb->parallelClause()) {
                if (!cl) continue;
                auto [cln, ccol] = ctxLoc(cl);
                if (cl->SYNC_KW() && !cl->durationVal().empty()) {
                    if (p_seen_sync) addDiag(cln, ccol, "error", "并发块 [" + pid + "] 重复声明了 sync 子句");
                    p_seen_sync = true;
                    pobj["sync_tolerance_ms"] = evalDurationMs(cl->durationVal(0));
                    std::string ts = rawDurationToken(cl->durationVal(0));
                    if (!ts.empty()) pobj["_tpl_sync"] = ts;
                } else if (cl->WINDOW_KW() && cl->durationVal().size() >= 2) {
                    if (p_seen_win) addDiag(cln, ccol, "error", "并发块 [" + pid + "] 重复声明了 window 子句");
                    p_seen_win = true;
                    int64_t lo = evalDurationMs(cl->durationVal(0));
                    int64_t hi = evalDurationMs(cl->durationVal(1));
                    std::string ref_id = cl->stepId() ? cl->stepId()->getText() : "";
                    nlohmann::json tw = {{"at_least_ms", lo}, {"at_most_ms", hi}, {"after_step_id", ref_id}};
                    std::string tlo = rawDurationToken(cl->durationVal(0));
                    std::string thi = rawDurationToken(cl->durationVal(1));
                    if (!tlo.empty()) tw["_tpl_at_least"] = tlo;
                    if (!thi.empty()) tw["_tpl_at_most"] = thi;
                    pobj["time_window"] = std::move(tw);
                } else if (cl->ITEM_KW() && cl->STRING()) {
                    if (p_seen_item) addDiag(cln, ccol, "error", "并发块 [" + pid + "] 重复声明了 item 子句");
                    p_seen_item = true;
                    std::string raw_it = unquoteAndUnescape(cl->STRING()->getText());
                    pobj["test_item"] = expandParamsInText(raw_it, ln, col);
                    if (hasAnyParamPlaceholderStr(raw_it)) pobj["_tpl_item"] = raw_it;
                }
            }
            applyOptionalScope(pobj, pctx.opt);
            finalizeBoundRebindParams(pobj);
            out_arr.push_back(std::move(pobj));
            return;
        }

        if (auto* ib = fs->ifBlock()) {
            std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::IfBlockContext*)> compileIf;
            compileIf = [&](thesis_dsl::TestFlowDSLParser::IfBlockContext* ictx) -> nlohmann::json {
                auto [ln, col] = ctxLoc(ictx);
                const bool is_auto_id = (ictx->stepId() == nullptr);
                const std::string sid = is_auto_id ? ("IF_" + std::to_string(auto_if_seq++))
                                                   : ictx->stepId()->getText();
                nlohmann::json ctree = buildConditionTreeScoped(ictx->conditionExpr(), "");
                nlohmann::json first_leaf = extractFirstCompareLeaf(ctree);
                std::string cond_text = formatConditionTree(ctree);
                std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(first_leaf.value("path", ""));

                nlohmann::json then_items = nlohmann::json::array();
                for (auto* sub : ictx->flowStmt()) {
                    appendFlowStmt(sub, pctx, then_items);
                }

                nlohmann::json else_items = nlohmann::json::array();
                if (auto* ec = ictx->elseClause()) {
                    if (ec->ifBlock()) {
                        else_items.push_back(compileIf(ec->ifBlock()));
                    } else {
                        for (auto* sub : ec->flowStmt()) {
                            appendFlowStmt(sub, pctx, else_items);
                        }
                    }
                }

                nlohmann::json if_obj = {
                    {"_line", ln},
                    {"_col", col},
                    {"step_id", sid},
                    {"_auto_id", is_auto_id},
                    {"name", "if (" + cond_text + ")"},
                    {"node_name", owner},
                    {"type", "if_branch"},
                    {"condition_tree", ctree},
                    {"condition_text", cond_text},
                    {"path", first_leaf.value("path", "")},
                    {"op", first_leaf.value("op", "==")},
                    {"expected", first_leaf.value("expected", nlohmann::json(true))},
                    {"then_items", std::move(then_items)},
                    {"else_items", std::move(else_items)}
                };
                if (!all_declared_symbols.empty()) {
                    withMaskedAllSymbols([&]() {
                        nlohmann::json tpl_ctree = buildConditionTreeScoped(ictx->conditionExpr(), "");
                        if (hasAnyParamPlaceholderJson(tpl_ctree)) {
                            if_obj["_tpl_condition_tree"] = tpl_ctree;
                        }
                    });
                }
                if (!rebound_params.empty()) {
                    withMaskedReboundParams([&]() {
                        nlohmann::json raw_ctree = buildConditionTreeScoped(ictx->conditionExpr(), "");
                        if (!findReboundParamsInJson(raw_ctree, rebound_params).empty()) {
                            if_obj["_raw_condition_tree"] = raw_ctree;
                            if_obj["_raw_condition_text"] = formatConditionTree(raw_ctree);
                        }
                    });
                    finalizeBoundRebindParams(if_obj);
                }
                return if_obj;
            };
            out_arr.push_back(compileIf(ib));
            return;
        }
    };

    nlohmann::json phase_order = nlohmann::json::array();
    nlohmann::json phases_meta = nlohmann::json::array();
    nlohmann::json stages = nlohmann::json::object();
    nlohmann::json stage_budgets = nlohmann::json::object();
    nlohmann::json sampling_rules = nlohmann::json::array();
    nlohmann::json table_subscriptions = nlohmann::json::object();
    table_subscriptions["*"] = nlohmann::json::array();
    nlohmann::json subscriptions_v2 = nlohmann::json::array();
    nlohmann::json event_watchers = nlohmann::json::array();

    auto compileSubscribeDecl = [&](thesis_dsl::TestFlowDSLParser::SubscribeDeclContext* sub,
                                    const std::string& scope_stage) {
        if (!sub || !sub->subscribeTargets()) return;
        auto [ln, col] = ctxLoc(sub);
        const bool has_explicit_id = (sub->stepId() != nullptr);
        const std::string base_sub_id = has_explicit_id ? sub->stepId()->getText()
                                                        : ("SUB_" + std::to_string(auto_sub_seq++));

        int64_t period_ms = 100;
        int64_t lead_ms = 0;
        std::string anchor_step_id;
        int64_t cover_ms = 0;
        int64_t setup_budget_ms = 200;
        bool has_window = false;
        nlohmann::json tw_obj = nlohmann::json::object();
        nlohmann::json stop_ctree = nlohmann::json::object();
        std::string stop_ctext;
        thesis_dsl::TestFlowDSLParser::ConditionExprContext* stop_cond_ctx = nullptr;

        std::string tpl_period, tpl_lead, tpl_cover, tpl_setup_budget;
        bool s_seen_p = false, s_seen_st = false, s_seen_d = false, s_seen_sb = false, s_seen_w = false, s_seen_u = false;
        for (auto* cl : sub->subClause()) {
            if (!cl) continue;
            auto [cln, ccol] = ctxLoc(cl);
            if (cl->PERIOD_KW() && !cl->durationVal().empty()) {
                if (s_seen_p) addDiag(cln, ccol, "error", "订阅 [" + base_sub_id + "] 重复声明了 period 子句");
                s_seen_p = true;
                period_ms = evalDurationMs(cl->durationVal(0));
                tpl_period = rawDurationToken(cl->durationVal(0));
            } else if (cl->START_KW() && !cl->durationVal().empty()) {
                if (s_seen_st) addDiag(cln, ccol, "error", "订阅 [" + base_sub_id + "] 重复声明了 start...before 子句");
                s_seen_st = true;
                lead_ms = evalDurationMs(cl->durationVal(0));
                tpl_lead = rawDurationToken(cl->durationVal(0));
                if (cl->stepId()) anchor_step_id = cl->stepId()->getText();
            } else if (cl->DURATION_KW() && !cl->durationVal().empty()) {
                if (s_seen_d) addDiag(cln, ccol, "error", "订阅 [" + base_sub_id + "] 重复声明了 duration 子句");
                s_seen_d = true;
                cover_ms = evalDurationMs(cl->durationVal(0));
                tpl_cover = rawDurationToken(cl->durationVal(0));
            } else if (cl->SETUP_BUDGET_KW() && !cl->durationVal().empty()) {
                if (s_seen_sb) addDiag(cln, ccol, "error", "订阅 [" + base_sub_id + "] 重复声明了 setup_budget 子句");
                s_seen_sb = true;
                setup_budget_ms = evalDurationMs(cl->durationVal(0));
                tpl_setup_budget = rawDurationToken(cl->durationVal(0));
            } else if (cl->WINDOW_KW() && cl->durationVal().size() >= 2) {
                if (s_seen_w) addDiag(cln, ccol, "error", "订阅 [" + base_sub_id + "] 重复声明了 window 子句");
                s_seen_w = true;
                has_window = true;
                tw_obj = {
                    {"at_least_ms", evalDurationMs(cl->durationVal(0))},
                    {"at_most_ms", evalDurationMs(cl->durationVal(1))},
                    {"after_step_id", cl->stepId() ? cl->stepId()->getText() : ""}
                };
                std::string tlo = rawDurationToken(cl->durationVal(0));
                std::string thi = rawDurationToken(cl->durationVal(1));
                if (!tlo.empty()) tw_obj["_tpl_at_least"] = tlo;
                if (!thi.empty()) tw_obj["_tpl_at_most"] = thi;
            } else if (cl->UNTIL_KW() && cl->conditionExpr()) {
                if (s_seen_u) addDiag(cln, ccol, "error", "订阅 [" + base_sub_id + "] 重复声明了 until 子句");
                s_seen_u = true;
                stop_cond_ctx = cl->conditionExpr();
                stop_ctree = buildConditionTreeScoped(stop_cond_ctx, "");
                stop_ctext = formatConditionTree(stop_ctree);
            }
        }

        std::vector<std::string> resolved_paths;
        nlohmann::json raw_target_paths = nlohmann::json::array();
        for (auto* pe : sub->subscribeTargets()->pathExpr()) {
            if (!pe) continue;
            raw_target_paths.push_back(toShortDslGlobalPath(pe->getText()));
            for (const auto& p : resolvePathExprToList(pe, "")) {
                if (!p.empty()) resolved_paths.push_back(p);
            }
        }

        std::vector<std::string> masked_paths;
        if (!rebound_params.empty()) {
            withMaskedReboundParams([&]() {
                for (auto* pe : sub->subscribeTargets()->pathExpr()) {
                    if (!pe) continue;
                    for (const auto& p : resolvePathExprToList(pe, "")) {
                        if (!p.empty()) masked_paths.push_back(p);
                    }
                }
            });
        }

        // Preserve round-trip v2 declaration metadata
        nlohmann::json v2_rec = {
            {"_line", ln},
            {"_col", col},
            {"sub_id", has_explicit_id ? base_sub_id : ""},
            {"stage", scope_stage},
            {"raw_paths", raw_target_paths},
            {"period_ms", period_ms},
            {"lead_ms", lead_ms},
            {"anchor_step_id", anchor_step_id},
            {"cover_ms", cover_ms},
            {"setup_budget_ms", setup_budget_ms},
            {"stop_condition_tree", stop_ctree},
            {"stop_condition_text", stop_ctext}
        };
        if (has_window) v2_rec["time_window"] = tw_obj;
        if (!tpl_period.empty()) v2_rec["_tpl_period"] = tpl_period;
        if (!tpl_lead.empty()) v2_rec["_tpl_lead"] = tpl_lead;
        if (!tpl_cover.empty()) v2_rec["_tpl_cover"] = tpl_cover;
        if (!tpl_setup_budget.empty()) v2_rec["_tpl_setup_budget"] = tpl_setup_budget;
        if (stop_cond_ctx && !all_declared_symbols.empty()) {
            withMaskedAllSymbols([&]() {
                nlohmann::json tpl_stop = buildConditionTreeScoped(stop_cond_ctx, "");
                if (hasAnyParamPlaceholderJson(tpl_stop)) v2_rec["_tpl_stop_condition_tree"] = tpl_stop;
            });
        }
        subscriptions_v2.push_back(std::move(v2_rec));

        std::vector<std::string> attr_paths;
        std::vector<std::string> attr_raw_paths;
        std::vector<std::pair<std::string, std::string>> table_paths;  // (expanded, masked_or_expanded)

        for (std::size_t i = 0; i < resolved_paths.size(); ++i) {
            const std::string& p = resolved_paths[i];
            const std::string& mp = (i < masked_paths.size()) ? masked_paths[i] : p;
            if (isDataTableTargetPath(p, global_tree)) {
                table_paths.emplace_back(p, mp);
            } else {
                attr_paths.push_back(p);
                attr_raw_paths.push_back(mp);
            }
        }

        if (!attr_paths.empty()) {
            std::vector<std::string> nodes;
            nlohmann::json raw_nodes = nlohmann::json::array();
            for (const auto& ap : attr_paths) {
                std::string ow = AssertionEvaluator::extractOwnerNodeFromPath(ap);
                if (!ow.empty() && std::find(nodes.begin(), nodes.end(), ow) == nodes.end()) {
                    nodes.push_back(ow);
                }
            }
            for (const auto& mp : attr_raw_paths) {
                std::string mow = AssertionEvaluator::extractOwnerNodeFromPath(mp);
                if (!mow.empty()) {
                    bool dup = false;
                    for (const auto& ex : raw_nodes) {
                        if (ex.is_string() && ex.get<std::string>() == mow) { dup = true; break; }
                    }
                    if (!dup) raw_nodes.push_back(mow);
                }
            }

            nlohmann::json sr_obj = {
                {"_line", ln},
                {"_col", col},
                {"stage", scope_stage},
                {"cross_phase", scope_stage == "*"},
                {"nodes", nodes},
                {"interval_ms", std::max<int64_t>(50, period_ms)},
                {"paths", attr_paths},
                {"lead_ms", lead_ms},
                {"anchor_step_id", anchor_step_id},
                {"cover_ms", cover_ms},
                {"stop_condition_tree", stop_ctree},
                {"stop_condition_text", stop_ctext}
            };
            if (has_window) sr_obj["time_window"] = tw_obj;
            if (!rebound_params.empty()) {
                std::set<std::string> sr_bound;
                collectReferencedReboundParamsInJson(raw_nodes, rebound_params, sr_bound);
                collectReferencedReboundParamsInJson(attr_raw_paths, rebound_params, sr_bound);
                if (!sr_bound.empty()) {
                    nlohmann::json barr = nlohmann::json::array();
                    for (const auto& bp : sr_bound) barr.push_back(bp);
                    sr_obj["_bound_rebind_params"] = std::move(barr);
                    sr_obj["_raw_nodes"] = std::move(raw_nodes);
                    sr_obj["_raw_paths"] = attr_raw_paths;
                }
            }
            sampling_rules.push_back(std::move(sr_obj));
        }

        if (!table_subscriptions.contains(scope_stage)) {
            table_subscriptions[scope_stage] = nlohmann::json::array();
        }

        for (std::size_t ti = 0; ti < table_paths.size(); ++ti) {
            const std::string& tp = table_paths[ti].first;
            const std::string& mtp = table_paths[ti].second;
            const std::string sub_id = (table_paths.size() == 1)
                ? base_sub_id
                : (base_sub_id + "_" + std::to_string(ti + 1));
            const std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(tp);
            const std::string raw_owner = AssertionEvaluator::extractOwnerNodeFromPath(mtp);

            nlohmann::json sub_obj = {
                {"_line", ln},
                {"_col", col},
                {"line", ln},
                {"column", col},
                {"sub_id", sub_id},
                {"stage", scope_stage},
                {"cross_phase", scope_stage == "*"},
                {"nodes", owner.empty() ? nlohmann::json::array() : nlohmann::json::array({owner})},
                {"raw_nodes", raw_owner.empty() ? nlohmann::json::array() : nlohmann::json::array({raw_owner})},
                {"table_path", tp},
                {"raw_table_path", mtp},
                {"per_node_paths", owner.empty() ? nlohmann::json::object() : nlohmann::json::object({{owner, tp}})},
                {"lead_ms", lead_ms},
                {"anchor_step_id", anchor_step_id},
                {"cover_ms", cover_ms},
                {"poll_interval_ms", period_ms},
                {"setup_budget_ms", setup_budget_ms},
                {"stop_condition_tree", stop_ctree},
                {"stop_condition_text", stop_ctext}
            };
            if (has_window) sub_obj["time_window"] = tw_obj;

            if (!rebound_params.empty()) {
                if (stop_cond_ctx) {
                    withMaskedReboundParams([&]() {
                        nlohmann::json raw_stop = buildConditionTreeScoped(stop_cond_ctx, "");
                        if (!findReboundParamsInJson(raw_stop, rebound_params).empty()) {
                            sub_obj["_raw_stop_condition_tree"] = raw_stop;
                            sub_obj["_raw_stop_condition_text"] = formatConditionTree(raw_stop);
                        }
                    });
                }
                finalizeBoundRebindParams(sub_obj, {"raw_nodes", "raw_table_path"});
            }
            table_subscriptions[scope_stage].push_back(std::move(sub_obj));
        }
    };

    auto compilePhaseContainer = [&](const std::string& pname,
                                     const std::string& pkind,
                                     const std::vector<thesis_dsl::TestFlowDSLParser::PhaseClauseContext*>& clauses,
                                     const std::vector<thesis_dsl::TestFlowDSLParser::PhaseElementContext*>& elems,
                                     int ln,
                                     int col) {
        for (const auto& existing : phase_order) {
            if (existing.is_string() && existing.get<std::string>() == pname) {
                addDiag(ln, col, "error", "阶段 [" + pname + "] 重复定义");
                return;
            }
        }

        std::string target_mode = "role";
        int64_t budget_ms = -1;
        std::string tpl_budget;
        bool seen_budget = false, seen_target = false;
        for (auto* cl : clauses) {
            if (!cl) continue;
            auto [cln, ccol] = ctxLoc(cl);
            if (cl->BUDGET_KW() && cl->durationVal()) {
                if (seen_budget) addDiag(cln, ccol, "error", "阶段 [" + pname + "] 重复声明了 budget 子句");
                seen_budget = true;
                budget_ms = evalDurationMs(cl->durationVal());
                tpl_budget = rawDurationToken(cl->durationVal());
            } else if (cl->TARGET_KW()) {
                if (seen_target) addDiag(cln, ccol, "error", "阶段 [" + pname + "] 重复声明了 target 子句");
                seen_target = true;
                target_mode = cl->HOST_KW() ? "host" : "role";
            }
        }

        phase_order.push_back(pname);
        nlohmann::json pmeta = {
            {"name", pname},
            {"kind", pkind},
            {"target_mode", target_mode}
        };
        if (budget_ms > 0) {
            stage_budgets[pname] = budget_ms;
            pmeta["budget_ms"] = budget_ms;
            if (!tpl_budget.empty()) pmeta["_tpl_budget"] = tpl_budget;
        }
        phases_meta.push_back(std::move(pmeta));

        if (!stages.contains(pname)) stages[pname] = nlohmann::json::array();
        if (!table_subscriptions.contains(pname)) table_subscriptions[pname] = nlohmann::json::array();

        PhaseCompileCtx pctx{pname, pkind, target_mode, OptionalScopeCtx{}};
        for (auto* el : elems) {
            if (!el) continue;
            if (auto* sub = el->subscribeDecl()) {
                compileSubscribeDecl(sub, pname);
            } else if (auto* wd = el->whenDecl()) {
                auto [wln, wcol] = ctxLoc(wd);
                const bool is_auto_wid = (wd->stepId() == nullptr);
                const std::string wid = is_auto_wid ? ("WATCH_" + std::to_string(auto_watch_seq++))
                                                    : wd->stepId()->getText();
                nlohmann::json ctree = buildConditionTreeScoped(wd->conditionExpr(), "");
                nlohmann::json first_leaf = extractFirstCompareLeaf(ctree);
                std::string cond_text = formatConditionTree(ctree);
                int64_t delay_ms = wd->durationVal() ? evalDurationMs(wd->durationVal()) : 0;

                nlohmann::json actions = nlohmann::json::array();
                for (auto* sub_fs : wd->flowStmt()) {
                    appendFlowStmt(sub_fs, pctx, actions);
                }

                nlohmann::json ew_obj = {
                    {"_line", wln},
                    {"_col", wcol},
                    {"watcher_id", wid},
                    {"_auto_id", is_auto_wid},
                    {"stage", pname},
                    {"condition_tree", ctree},
                    {"condition_text", cond_text},
                    {"path", first_leaf.value("path", "")},
                    {"op", first_leaf.value("op", "==")},
                    {"expected", first_leaf.value("expected", nlohmann::json(true))},
                    {"delay_ms", delay_ms},
                    {"max_triggers", 1},
                    {"actions", std::move(actions)}
                };
                if (wd->durationVal()) {
                    std::string td = rawDurationToken(wd->durationVal());
                    if (!td.empty()) ew_obj["_tpl_delay"] = td;
                }
                if (!all_declared_symbols.empty()) {
                    withMaskedAllSymbols([&]() {
                        nlohmann::json tpl_ctree = buildConditionTreeScoped(wd->conditionExpr(), "");
                        if (hasAnyParamPlaceholderJson(tpl_ctree)) ew_obj["_tpl_condition_tree"] = tpl_ctree;
                    });
                }
                if (!rebound_params.empty()) {
                    withMaskedReboundParams([&]() {
                        nlohmann::json raw_ctree = buildConditionTreeScoped(wd->conditionExpr(), "");
                        if (!findReboundParamsInJson(raw_ctree, rebound_params).empty()) {
                            ew_obj["_raw_condition_tree"] = raw_ctree;
                            ew_obj["_raw_condition_text"] = formatConditionTree(raw_ctree);
                        }
                    });
                    finalizeBoundRebindParams(ew_obj);
                }
                event_watchers.push_back(std::move(ew_obj));
            } else if (auto* fs = el->flowStmt()) {
                appendFlowStmt(fs, pctx, stages[pname]);
            }
        }
    };

    bool has_setup = false;
    bool has_business_phase = false;
    bool has_cleanup = false;

    for (auto* te : script_ctx->topElement()) {
        if (!te) continue;
        if (auto* top_sub = te->subscribeDecl()) {
            compileSubscribeDecl(top_sub, "*");
        } else if (auto* sb = te->setupBlock()) {
            auto [ln, col] = ctxLoc(sb);
            if (has_setup) {
                addDiag(ln, col, "error", "一个测试用例最多只能声明一个 setup 阶段");
                continue;
            }
            if (has_business_phase || has_cleanup) {
                addDiag(ln, col, "error", "setup 阶段必须声明在业务 phase 与 cleanup 之前");
            }
            has_setup = true;
            compilePhaseContainer("环境准备", "setup", sb->phaseClause(), sb->phaseElement(), ln, col);
        } else if (auto* pb = te->phaseBlock()) {
            auto [ln, col] = ctxLoc(pb);
            if (has_cleanup) {
                addDiag(ln, col, "error", "业务 phase 阶段必须声明在 cleanup 之前");
            }
            std::string pname = expandParamsInText(unquoteAndUnescape(pb->STRING()->getText()), ln, col);
            if (pname.empty()) {
                addDiag(ln, col, "error", "phase 阶段名称不能为空");
                pname = "测试执行";
            }
            if (pname == "环境准备" || pname == "环境清理") {
                addDiag(ln, col, "error", "业务 phase 名称不可与保留阶段名 [" + pname + "] 冲突，请直接使用 setup / cleanup");
            }
            has_business_phase = true;
            compilePhaseContainer(pname, "phase", pb->phaseClause(), pb->phaseElement(), ln, col);
        } else if (auto* cb = te->cleanupBlock()) {
            auto [ln, col] = ctxLoc(cb);
            if (has_cleanup) {
                addDiag(ln, col, "error", "一个测试用例最多只能声明一个 cleanup 阶段");
                continue;
            }
            has_cleanup = true;
            compilePhaseContainer("环境清理", "cleanup", cb->phaseClause(), cb->phaseElement(), ln, col);
        }
    }

    std::size_t total_phase_items = 0;
    for (auto it = stages.begin(); it != stages.end(); ++it) {
        if (it.value().is_array()) total_phase_items += it.value().size();
    }
    if (phase_order.empty() ||
        (total_phase_items == 0 && subscriptions_v2.empty() && event_watchers.empty())) {
        addDiag(1, 1, "error", "测试脚本为空或未定义任何有效的测试阶段与测试操作");
    }

    // Ensure standard keys exist in stages / table_subscriptions for consumers checking them
    for (const char* std_key : {"环境准备", "测试执行", "环境清理"}) {
        if (!stages.contains(std_key)) stages[std_key] = nlohmann::json::array();
        if (!table_subscriptions.contains(std_key)) table_subscriptions[std_key] = nlohmann::json::array();
    }

    res.spec = {
        {"case_name", case_name},
        {"_compiled_params", compiled_params_snap},
        {"roles", std::move(role_list)},
        {"parameters", std::move(param_list)},
        {"phase_order", std::move(phase_order)},
        {"phases", std::move(phases_meta)},
        {"stage_budgets", std::move(stage_budgets)},
        {"sampling_rules", std::move(sampling_rules)},
        {"table_subscriptions", std::move(table_subscriptions)},
        {"subscriptions_v2", std::move(subscriptions_v2)},
        {"event_watchers", std::move(event_watchers)},
        {"rebind_rules", nlohmann::json::array()},
        {"stages", std::move(stages)}
    };

    if (!SemanticChecker::validate(res.spec, global_tree, res.diagnostics)) {
        res.ok = false;
    }

    StnSolveResult stn_res = StnPlanner::solveSpec(res.spec, global_tree);
    res.stn_plan = std::move(stn_res.plan_json);
    for (auto& d : stn_res.diagnostics) {
        if (d.value("severity", "") == "error") {
            res.ok = false;
        }
        res.diagnostics.push_back(std::move(d));
    }

    res.flow_graph = buildFlowGraphFromSpec(res.spec);
    return res;
#else
    (void)global_tree;
    res.ok = false;
    res.diagnostics.push_back({
        {"line", 1},
        {"column", 1},
        {"severity", "error"},
        {"message", "后端编译时未链接 ANTLR4 C++ 运行时，无法解析 TestFlowDSL"}
    });
    return res;
#endif
}

nlohmann::json ScriptCompiler::buildFlowGraphFromSpec(const nlohmann::json& spec) {
    nlohmann::json nodes = nlohmann::json::array();
    nlohmann::json edges = nlohmann::json::array();

    struct PendingEdge {
        std::string from;
        std::string label;
    };

    auto pushEdge = [&](const PendingEdge& pe, const std::string& to_id) {
        if (pe.label.empty()) {
            edges.push_back({{"from", pe.from}, {"to", to_id}});
        } else {
            edges.push_back({{"from", pe.from}, {"to", to_id}, {"label", pe.label}});
        }
    };

    auto classifyItemKind = [](const nlohmann::json& item) -> std::string {
        const std::string itype = item.value("type", "task");
        if (itype == "assertion") return "assertion";
        if (itype == "retrieve_assign") return "retrieve";
        if (itype == "wait" || item.value("action", "") == "wait" || item.value("action", "") == "wait_until") {
            return "wait";
        }
        if (item.value("category", "") == "fault") return "fault";
        return "step";
    };

    std::function<std::vector<PendingEdge>(
        const nlohmann::json&,
        const std::string&,
        double,
        double&,
        const std::vector<PendingEdge>&,
        const std::string&,
        const std::string&,
        int)> layoutItems;

    layoutItems = [&](const nlohmann::json& items,
                      const std::string& stg,
                      double center_x,
                      double& y,
                      const std::vector<PendingEdge>& incoming,
                      const std::string& parent_if_id,
                      const std::string& parent_if_branch,
                      int depth) -> std::vector<PendingEdge> {
        std::vector<PendingEdge> prev_tails = incoming;
        if (!items.is_array()) return prev_tails;

        for (const auto& item : items) {
            const std::string itype = item.value("type", "task");
            const std::string sid = item.value("step_id", "T");

            if (itype == "parallel" && item.contains("branches") && item["branches"].is_array() &&
                !item["branches"].empty()) {
                const auto& branches = item["branches"];
                const std::size_t n = branches.size();
                const double spacing = (depth > 0) ? 175.0 : 220.0;
                const double start_x = center_x - spacing * static_cast<double>(n - 1) / 2.0;
                nlohmann::json par_meta = nlohmann::json::object();
                for (const char* mk : {"sync_tolerance_ms", "_tpl_sync", "time_window", "test_item",
                                       "_tpl_item", "optional", "pair_id", "_auto_id", "_bound_rebind_params",
                                       "expanded_from_list", "raw_target", "list_template"}) {
                    if (item.contains(mk)) {
                        par_meta[mk] = item[mk];
                    }
                }
                if (item.value("expanded_from_list", false)) {
                    par_meta["expected_branch_count"] = n;
                }

                std::vector<PendingEdge> branch_tails;
                for (std::size_t i = 0; i < n; ++i) {
                    const auto& br = branches[i];
                    std::string bid = br.value("step_id", sid + "_" + std::to_string(i + 1));
                    std::string bkind = classifyItemKind(br);

                    nlohmann::json fnode = {
                        {"id", bid},
                        {"parent_parallel_id", sid},
                        {"parent_parallel_name", item.value("name", sid)},
                        {"kind", bkind},
                        {"stage", stg},
                        {"node_name", br.value("node_name", "")},
                        {"label", br.value("name", bid)},
                        {"spec", br},
                        {"x", start_x + static_cast<double>(i) * spacing},
                        {"y", y}
                    };
                    if (!par_meta.empty()) {
                        fnode["parent_parallel_meta"] = par_meta;
                    }
                    if (!parent_if_id.empty()) {
                        fnode["parent_if_id"] = parent_if_id;
                        fnode["parent_if_branch"] = parent_if_branch;
                    }
                    nodes.push_back(std::move(fnode));
                    for (const auto& pe : prev_tails) {
                        pushEdge(pe, bid);
                    }
                    branch_tails.push_back({bid, ""});
                }
                prev_tails = std::move(branch_tails);
                y += 92.0;
                continue;
            }

            if (itype == "if_branch") {
                std::string cond_text = item.value("condition_text", "");
                if (cond_text.empty() && item.contains("condition_tree")) {
                    cond_text = formatConditionTree(item["condition_tree"]);
                }
                nlohmann::json cond_spec = item;
                cond_spec.erase("then_items");
                cond_spec.erase("else_items");

                const std::string join_id = "JOIN_" + sid;
                nlohmann::json cnode = {
                    {"id", sid},
                    {"kind", "condition"},
                    {"stage", stg},
                    {"node_name", item.value("node_name", "")},
                    {"label", cond_text.empty() ? item.value("name", sid) : cond_text},
                    {"join_id", join_id},
                    {"spec", std::move(cond_spec)},
                    {"x", center_x},
                    {"y", y}
                };
                if (!parent_if_id.empty()) {
                    cnode["parent_if_id"] = parent_if_id;
                    cnode["parent_if_branch"] = parent_if_branch;
                }
                nodes.push_back(std::move(cnode));
                for (const auto& pe : prev_tails) {
                    pushEdge(pe, sid);
                }
                y += 90.0;

                const double branch_offset = std::max(120.0, 200.0 / static_cast<double>(depth + 1));
                double then_y = y;
                double else_y = y;

                auto then_tails = layoutItems(
                    item.value("then_items", nlohmann::json::array()),
                    stg,
                    center_x - branch_offset,
                    then_y,
                    {{sid, "满足"}},
                    sid,
                    "then",
                    depth + 1);

                auto else_tails = layoutItems(
                    item.value("else_items", nlohmann::json::array()),
                    stg,
                    center_x + branch_offset,
                    else_y,
                    {{sid, "不满足"}},
                    sid,
                    "else",
                    depth + 1);

                y = std::max(then_y, else_y);
                if (y == then_y && y == else_y &&
                    item.value("then_items", nlohmann::json::array()).empty() &&
                    item.value("else_items", nlohmann::json::array()).empty()) {
                    y += 40.0;
                }

                nlohmann::json jnode = {
                    {"id", join_id},
                    {"kind", "join"},
                    {"stage", stg},
                    {"condition_id", sid},
                    {"node_name", ""},
                    {"label", "汇合 (" + sid + ")"},
                    {"x", center_x},
                    {"y", y}
                };
                if (!parent_if_id.empty()) {
                    jnode["parent_if_id"] = parent_if_id;
                    jnode["parent_if_branch"] = parent_if_branch;
                }
                nodes.push_back(std::move(jnode));

                for (const auto& pe : then_tails) pushEdge(pe, join_id);
                for (const auto& pe : else_tails) pushEdge(pe, join_id);

                prev_tails = {{join_id, ""}};
                y += 78.0;
                continue;
            }

            std::string kind = classifyItemKind(item);
            nlohmann::json snode = {
                {"id", sid},
                {"kind", kind},
                {"stage", stg},
                {"node_name", item.value("node_name", "")},
                {"label", item.value("name", sid)},
                {"spec", item},
                {"x", center_x},
                {"y", y}
            };
            if (!parent_if_id.empty()) {
                snode["parent_if_id"] = parent_if_id;
                snode["parent_if_branch"] = parent_if_branch;
            }
            nodes.push_back(std::move(snode));
            for (const auto& pe : prev_tails) {
                pushEdge(pe, sid);
            }
            prev_tails = {{sid, ""}};
            y += 84.0;
        }
        return prev_tails;
    };

    const std::vector<std::string> stage_order = extractOrderedPhases(spec);
    double y = 56.0;
    const double center_x = 420.0;
    std::vector<PendingEdge> prev_tails;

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
        for (const auto& pe : prev_tails) {
            pushEdge(pe, stage_hdr_id);
        }
        prev_tails = {{stage_hdr_id, ""}};
        y += 78.0;

        if (spec.contains("stages") && spec["stages"].contains(stg)) {
            prev_tails = layoutItems(spec["stages"][stg], stg, center_x, y, prev_tails, "", "", 0);
        }
    }

    return {
        {"case_name", spec.value("case_name", "未命名测试用例")},
        {"_compiled_params", spec.value("_compiled_params", nlohmann::json::object())},
        {"roles", spec.value("roles", nlohmann::json::array())},
        {"parameters", spec.value("parameters", nlohmann::json::array())},
        {"phase_order", stage_order},
        {"phases", spec.value("phases", nlohmann::json::array())},
        {"stage_budgets", spec.value("stage_budgets", nlohmann::json::object())},
        {"sampling_rules", spec.value("sampling_rules", nlohmann::json::array())},
        {"table_subscriptions", spec.value("table_subscriptions", nlohmann::json::object())},
        {"subscriptions_v2", spec.value("subscriptions_v2", nlohmann::json::array())},
        {"event_watchers", spec.value("event_watchers", nlohmann::json::array())},
        {"rebind_rules", spec.value("rebind_rules", nlohmann::json::array())},
        {"nodes", std::move(nodes)},
        {"edges", std::move(edges)}
    };
}

CompileResult ScriptCompiler::flowGraphToDsl(const nlohmann::json& flow_graph,
                                             const GlobalResourceTree* global_tree) {
    std::ostringstream dsl;
    CompileResult edits;
    auto editDiagnostic = [&](const nlohmann::json& spec, const std::string& severity, const std::string& msg) {
        if (severity == "error") edits.ok = false;
        edits.diagnostics.push_back({{"line", spec.value("_line", 1)}, {"column", spec.value("_col", 1)},
                                     {"severity", severity}, {"message", msg}});
    };
    const std::string case_name = flow_graph.value("case_name", "未命名测试用例");
    dsl << "-- 自动由可视化流程图生成的正式测试编排脚本 (.tdsl)\n";
    dsl << "case \"" << escapeDslString(case_name) << "\"\n";

    std::unordered_set<std::string> non_string_params;
    std::unordered_set<std::string> role_names;
    std::unordered_map<std::string, nlohmann::json> fg_param_map;

    if (flow_graph.contains("roles") && flow_graph["roles"].is_array()) {
        for (const auto& r : flow_graph["roles"]) {
            if (r.is_object() && !r.value("name", "").empty()) {
                role_names.insert(r.value("name", ""));
            }
        }
    }

    bool emitted_any_decl = false;
    if (flow_graph.contains("parameters") && flow_graph["parameters"].is_array()) {
        for (const auto& p : flow_graph["parameters"]) {
            if (!p.is_object()) continue;
            std::string pname = p.value("name", "");
            if (pname.empty() || !p.contains("value")) continue;
            fg_param_map[pname] = p["value"];
            const bool is_role = (p.value("kind", "") == "role") || (role_names.count(pname) > 0);
            if (!p["value"].is_string()) {
                non_string_params.insert(pname);
            }
            if (is_role) {
                dsl << "role  " << pname << " = " << formatDslLiteral(p["value"]) << "\n";
            } else if (p.contains("raw_duration") && p["raw_duration"].is_string() &&
                       !p["raw_duration"].get<std::string>().empty()) {
                dsl << "param " << pname << " = " << p["raw_duration"].get<std::string>() << "\n";
            } else {
                dsl << "param " << pname << " = " << formatDslLiteral(p["value"]) << "\n";
            }
            emitted_any_decl = true;
        }
    } else if (flow_graph.contains("roles") && flow_graph["roles"].is_array()) {
        for (const auto& r : flow_graph["roles"]) {
            std::string rname = r.value("name", "");
            if (!rname.empty() && r.contains("value")) {
                dsl << "role  " << rname << " = " << formatDslLiteral(r["value"]) << "\n";
                fg_param_map[rname] = r["value"];
                emitted_any_decl = true;
            }
        }
    }
    if (emitted_any_decl) dsl << "\n";

    // Collect all IDs referenced as temporal anchors so auto-generated IDs are only printed when needed
    std::unordered_set<std::string> referenced_anchor_ids;
    auto scanAnchorRefs = [&](const nlohmann::json& j) {
        std::function<void(const nlohmann::json&)> walk = [&](const nlohmann::json& cur) {
            if (!cur.is_object()) {
                if (cur.is_array()) {
                    for (const auto& el : cur) walk(el);
                }
                return;
            }
            if (cur.contains("anchor_step_id") && cur["anchor_step_id"].is_string()) {
                std::string a = cur["anchor_step_id"].get<std::string>();
                if (!a.empty()) referenced_anchor_ids.insert(a);
            }
            if (cur.contains("after_step_id") && cur["after_step_id"].is_string()) {
                std::string a = cur["after_step_id"].get<std::string>();
                if (!a.empty()) referenced_anchor_ids.insert(a);
            }
            for (auto it = cur.begin(); it != cur.end(); ++it) {
                if (it.value().is_object() || it.value().is_array()) walk(it.value());
            }
        };
        walk(j);
    };
    scanAnchorRefs(flow_graph);

    auto shouldEmitId = [&](const nlohmann::json& spec_obj, const std::string& fallback_id) -> std::string {
        std::string sid = spec_obj.value("step_id", fallback_id);
        if (sid.empty()) return "";
        const bool is_auto = spec_obj.value("_auto_id", false);
        if (!is_auto || referenced_anchor_ids.count(sid) > 0) {
            return sid;
        }
        return "";
    };

    auto expandStrWithFgParams = [&](const std::string& raw) -> std::string {
        if (fg_param_map.empty()) return raw;
        std::string out;
        out.reserve(raw.size());
        std::size_t i = 0;
        while (i < raw.size()) {
            if (raw[i] == '$' && i + 1 < raw.size() && raw[i + 1] == '{') {
                auto close = raw.find('}', i + 2);
                if (close != std::string::npos) {
                    std::string pname = raw.substr(i + 2, close - (i + 2));
                    auto it = fg_param_map.find(pname);
                    if (it != fg_param_map.end()) {
                        out += jsonScalarToPlainStr(it->second);
                    } else {
                        out += raw.substr(i, close - i + 1);
                    }
                    i = close + 1;
                    continue;
                }
            }
            out += raw[i++];
        }
        return out;
    };

    std::function<nlohmann::json(const nlohmann::json&)> expandJsonWithFgParams;
    expandJsonWithFgParams = [&](const nlohmann::json& v) -> nlohmann::json {
        if (fg_param_map.empty()) return v;
        if (v.is_string()) {
            std::string s = v.get<std::string>();
            std::string exact = extractExactParamName(s);
            if (!exact.empty()) {
                auto it = fg_param_map.find(exact);
                if (it != fg_param_map.end()) return it->second;
            }
            return expandStrWithFgParams(s);
        }
        if (v.is_array()) {
            nlohmann::json arr = nlohmann::json::array();
            for (const auto& el : v) arr.push_back(expandJsonWithFgParams(el));
            return arr;
        }
        if (v.is_object()) {
            nlohmann::json obj = nlohmann::json::object();
            for (auto it = v.begin(); it != v.end(); ++it) {
                obj[expandStrWithFgParams(it.key())] = expandJsonWithFgParams(it.value());
            }
            return obj;
        }
        return v;
    };

    auto shouldUseRawStr = [&](const nlohmann::json& s,
                               const char* raw_key,
                               const char* expanded_key) -> bool {
        if (!s.contains(raw_key) || !s[raw_key].is_string() ||
            s[raw_key].get<std::string>().empty()) {
            return false;
        }
        if (fg_param_map.empty() || !s.contains(expanded_key) || !s[expanded_key].is_string()) {
            return true;
        }
        return ResourceTree::canonicalizeGlobalPath(expandStrWithFgParams(s[raw_key].get<std::string>())) ==
               ResourceTree::canonicalizeGlobalPath(s[expanded_key].get<std::string>());
    };

    auto shouldUseRawJson = [&](const nlohmann::json& s,
                                const char* raw_key,
                                const char* expanded_key) -> bool {
        if (!s.contains(raw_key)) return false;
        if (fg_param_map.empty() || !s.contains(expanded_key)) return true;
        return expandJsonWithFgParams(s[raw_key]) == s[expanded_key];
    };

    std::unordered_map<std::string, nlohmann::json> snap_param_map = fg_param_map;
    if (flow_graph.contains("_compiled_params") && flow_graph["_compiled_params"].is_object() &&
        !flow_graph["_compiled_params"].empty()) {
        snap_param_map.clear();
        for (auto it = flow_graph["_compiled_params"].begin(); it != flow_graph["_compiled_params"].end(); ++it) {
            snap_param_map[it.key()] = it.value();
        }
    }

    auto expandStrWithSnap = [&](const std::string& raw) -> std::string {
        if (snap_param_map.empty()) return raw;
        std::string out;
        out.reserve(raw.size());
        std::size_t i = 0;
        while (i < raw.size()) {
            if (raw[i] == '$' && i + 1 < raw.size() && raw[i + 1] == '{') {
                auto close = raw.find('}', i + 2);
                if (close != std::string::npos) {
                    std::string pname = raw.substr(i + 2, close - (i + 2));
                    auto it = snap_param_map.find(pname);
                    if (it != snap_param_map.end()) {
                        out += jsonScalarToPlainStr(it->second);
                    } else {
                        out += raw.substr(i, close - i + 1);
                    }
                    i = close + 1;
                    continue;
                }
            }
            out += raw[i++];
        }
        return out;
    };

    std::function<nlohmann::json(const nlohmann::json&)> expandJsonWithSnap;
    expandJsonWithSnap = [&](const nlohmann::json& v) -> nlohmann::json {
        if (snap_param_map.empty()) return v;
        if (v.is_string()) {
            std::string s = v.get<std::string>();
            std::string exact = extractExactParamName(s);
            if (!exact.empty()) {
                auto it = snap_param_map.find(exact);
                if (it != snap_param_map.end()) return it->second;
            }
            if (s.size() > 5 && s[0] == '$' && s[1] == '{') {
                auto close = s.find('}');
                if (close != std::string::npos && close + 1 < s.size()) {
                    std::string unit = s.substr(close + 1);
                    std::string pname = s.substr(2, close - 2);
                    auto it = snap_param_map.find(pname);
                    if (it != snap_param_map.end() && it->second.is_number()) {
                        double num = it->second.get<double>();
                        if (unit == "s") return static_cast<int64_t>(std::llround(num * 1000.0));
                        if (unit == "ms") return static_cast<int64_t>(std::llround(num));
                    }
                }
            }
            return expandStrWithSnap(s);
        }
        if (v.is_array()) {
            nlohmann::json arr = nlohmann::json::array();
            for (const auto& el : v) arr.push_back(expandJsonWithSnap(el));
            return arr;
        }
        if (v.is_object()) {
            nlohmann::json obj = nlohmann::json::object();
            for (auto it = v.begin(); it != v.end(); ++it) {
                obj[expandStrWithSnap(it.key())] = expandJsonWithSnap(it.value());
            }
            return obj;
        }
        return v;
    };

    auto evalTplDurationWithSnap = [&](const std::string& tok, int64_t& out_ms) -> bool {
        if (tok.empty()) return false;
        std::string exact = extractExactParamName(tok);
        if (!exact.empty()) {
            auto it = snap_param_map.find(exact);
            if (it == snap_param_map.end()) return false;
            if (it->second.is_number()) {
                out_ms = static_cast<int64_t>(std::llround(it->second.get<double>()));
                return true;
            }
            return parseDurationStringMs(jsonScalarToPlainStr(it->second), out_ms);
        }
        if (tok.size() > 4 && tok[0] == '$' && tok[1] == '{') {
            auto close = tok.find('}');
            if (close != std::string::npos && close + 1 < tok.size()) {
                std::string pname = tok.substr(2, close - 2);
                std::string unit = tok.substr(close + 1);
                auto it = snap_param_map.find(pname);
                if (it != snap_param_map.end() && it->second.is_number()) {
                    double d = it->second.get<double>();
                    if (unit == "s") { out_ms = static_cast<int64_t>(std::llround(d * 1000.0)); return true; }
                    if (unit == "ms") { out_ms = static_cast<int64_t>(std::llround(d)); return true; }
                }
            }
        }
        return parseDurationStringMs(tok, out_ms);
    };

    auto fmtDurOrTpl = [&](const nlohmann::json& obj, const char* tpl_key, int64_t ms_val) -> std::string {
        if (obj.contains(tpl_key) && obj[tpl_key].is_string() && !obj[tpl_key].get<std::string>().empty()) {
            const std::string tok = obj[tpl_key].get<std::string>();
            int64_t snap_ms = 0;
            if (snap_param_map.empty() || (evalTplDurationWithSnap(tok, snap_ms) && snap_ms == ms_val)) {
                return tok;
            }
        }
        return formatDurationCompact(ms_val);
    };

    auto fmtStrOrTpl = [&](const nlohmann::json& obj, const char* tpl_key, const char* exp_key, bool is_path) -> std::string {
        if (obj.contains(tpl_key) && obj[tpl_key].is_string() && !obj[tpl_key].get<std::string>().empty()) {
            const std::string raw = obj[tpl_key].get<std::string>();
            if (snap_param_map.empty() || !obj.contains(exp_key) || !obj[exp_key].is_string()) {
                return raw;
            }
            const std::string exp = obj[exp_key].get<std::string>();
            if (is_path) {
                if (raw.find("${SELF_NODE}") != std::string::npos) return raw;
                if (ResourceTree::canonicalizeGlobalPath(expandStrWithSnap(raw)) ==
                    ResourceTree::canonicalizeGlobalPath(exp)) {
                    return raw;
                }
            } else if (expandStrWithSnap(raw) == exp) {
                return raw;
            }
        }
        return shouldUseRawStr(obj, "_raw_path", exp_key)
            ? obj["_raw_path"].get<std::string>()
            : obj.value(exp_key, "");
    };

    auto shouldUseTplJson = [&](const nlohmann::json& obj, const char* tpl_key, const char* exp_key) -> bool {
        if (!obj.contains(tpl_key)) return false;
        if (snap_param_map.empty() || !obj.contains(exp_key)) return true;
        return expandJsonWithSnap(obj[tpl_key]) == obj[exp_key];
    };

    std::function<nlohmann::json(const nlohmann::json&, const nlohmann::json&)> mergeTplWithConcreteJson =
        [&](const nlohmann::json& tpl_v, const nlohmann::json& exp_v) -> nlohmann::json {
            if (snap_param_map.empty()) return tpl_v;
            if (expandJsonWithSnap(tpl_v) == exp_v) return tpl_v;
            if (tpl_v.is_object() && exp_v.is_object()) {
                nlohmann::json merged = nlohmann::json::object();
                for (auto it = exp_v.begin(); it != exp_v.end(); ++it) {
                    if (tpl_v.contains(it.key())) {
                        merged[it.key()] = mergeTplWithConcreteJson(tpl_v[it.key()], it.value());
                    } else {
                        merged[it.key()] = it.value();
                    }
                }
                return merged;
            }
            if (tpl_v.is_array() && exp_v.is_array() && tpl_v.size() == exp_v.size()) {
                nlohmann::json arr = nlohmann::json::array();
                for (std::size_t i = 0; i < exp_v.size(); ++i) {
                    arr.push_back(mergeTplWithConcreteJson(tpl_v[i], exp_v[i]));
                }
                return arr;
            }
            return exp_v;
        };

    auto emitSubscriptionsForStage = [&](const std::string& scope_stg, int indent_spaces) {
        const std::string pad(static_cast<std::size_t>(indent_spaces), ' ');
        if (flow_graph.contains("subscriptions_v2") && flow_graph["subscriptions_v2"].is_array() &&
            !flow_graph["subscriptions_v2"].empty()) {
            for (const auto& sv : flow_graph["subscriptions_v2"]) {
                if (!sv.is_object() || sv.value("stage", "") != scope_stg) continue;
                const auto rpaths = sv.value("raw_paths", nlohmann::json::array());
                if (!rpaths.is_array() || rpaths.empty()) continue;
                dsl << pad << "subscribe";
                std::string sid = sv.value("sub_id", "");
                if (!sid.empty()) dsl << " " << sid;
                if (rpaths.size() == 1) {
                    dsl << " from " << toShortDslGlobalPath(rpaths[0].get<std::string>());
                } else {
                    dsl << " from {\n";
                    for (std::size_t i = 0; i < rpaths.size(); ++i) {
                        dsl << pad << "  " << toShortDslGlobalPath(rpaths[i].get<std::string>());
                        if (i + 1 < rpaths.size()) dsl << ",";
                        dsl << "\n";
                    }
                    dsl << pad << "}";
                }
                std::vector<std::string> clauses;
                clauses.push_back("period " + fmtDurOrTpl(sv, "_tpl_period", sv.value("period_ms", int64_t{100})));
                if (sv.contains("time_window") && sv["time_window"].is_object()) {
                    const auto& tw = sv["time_window"];
                    std::string tws = "window [" + fmtDurOrTpl(tw, "_tpl_at_least", tw.value("at_least_ms", int64_t{0})) +
                                      ", " + fmtDurOrTpl(tw, "_tpl_at_most", tw.value("at_most_ms", int64_t{0})) + "]";
                    if (!tw.value("after_step_id", "").empty()) tws += " after " + tw.value("after_step_id", "");
                    clauses.push_back(std::move(tws));
                }
                if (!sv.value("anchor_step_id", "").empty()) {
                    clauses.push_back("start " + fmtDurOrTpl(sv, "_tpl_lead", sv.value("lead_ms", int64_t{0})) +
                                      " before " + sv.value("anchor_step_id", ""));
                }
                if (sv.value("cover_ms", int64_t{0}) > 0 || sv.contains("_tpl_cover")) {
                    clauses.push_back("duration " + fmtDurOrTpl(sv, "_tpl_cover", sv.value("cover_ms", int64_t{0})));
                }
                if (sv.value("setup_budget_ms", int64_t{200}) != 200 || sv.contains("_tpl_setup_budget")) {
                    clauses.push_back("setup_budget " + fmtDurOrTpl(sv, "_tpl_setup_budget", sv.value("setup_budget_ms", int64_t{200})));
                }
                if (sv.contains("_tpl_stop_condition_tree") && sv["_tpl_stop_condition_tree"].is_object() &&
                    !sv["_tpl_stop_condition_tree"].empty()) {
                    clauses.push_back("until (" + formatConditionTreeInternal(sv["_tpl_stop_condition_tree"], non_string_params, "") + ")");
                } else if (sv.contains("stop_condition_tree") && sv["stop_condition_tree"].is_object() &&
                    !sv["stop_condition_tree"].empty()) {
                    clauses.push_back("until (" + formatConditionTreeInternal(sv["stop_condition_tree"], non_string_params, "") + ")");
                } else if (!sv.value("stop_condition_text", "").empty()) {
                    clauses.push_back("until (" + sv.value("stop_condition_text", "") + ")");
                }
                for (std::size_t ci = 0; ci < clauses.size(); ++ci) {
                    dsl << (ci == 0 ? " " : ", ") << clauses[ci];
                }
                dsl << "\n";
            }
            return;
        }

        // Fallback when converting specs without subscriptions_v2
        const auto sampling_rules = flow_graph.value("sampling_rules", nlohmann::json::array());
        for (const auto& sr : sampling_rules) {
            if (!sr.is_object() || sr.value("stage", "环境准备") != scope_stg) continue;
            const auto& spaths = (sr.contains("_raw_paths") && sr["_raw_paths"].is_array() && !sr["_raw_paths"].empty())
                ? sr["_raw_paths"]
                : sr.value("paths", nlohmann::json::array());
            if (!spaths.is_array() || spaths.empty()) continue;
            dsl << pad << "subscribe from {\n";
            for (std::size_t i = 0; i < spaths.size(); ++i) {
                dsl << pad << "  " << toShortDslGlobalPath(spaths[i].get<std::string>());
                if (i + 1 < spaths.size()) dsl << ",";
                dsl << "\n";
            }
            dsl << pad << "} period " << formatDurationCompact(sr.value("interval_ms", int64_t{500})) << "\n";
        }

        const auto table_subs = flow_graph.value("table_subscriptions", nlohmann::json::object());
        if (table_subs.is_object() && table_subs.contains(scope_stg) && table_subs[scope_stg].is_array()) {
            for (const auto& sub : table_subs[scope_stg]) {
                if (!sub.is_object()) continue;
                std::string rtpath = sub.value("raw_table_path", "");
                if (rtpath.empty()) rtpath = sub.value("table_path", "");
                if (rtpath.empty()) continue;
                dsl << pad << "subscribe";
                std::string sub_id = sub.value("sub_id", "");
                if (!sub_id.empty()) dsl << " " << sub_id;
                dsl << " from " << toShortDslGlobalPath(rtpath);

                std::vector<std::string> clauses;
                clauses.push_back("period " + formatDurationCompact(sub.value("poll_interval_ms", int64_t{100})));
                if (sub.contains("time_window") && sub["time_window"].is_object()) {
                    const auto& tw = sub["time_window"];
                    std::string tws = "window [" + formatDurationCompact(tw.value("at_least_ms", int64_t{0})) +
                                      ", " + formatDurationCompact(tw.value("at_most_ms", int64_t{0})) + "]";
                    if (!tw.value("after_step_id", "").empty()) tws += " after " + tw.value("after_step_id", "");
                    clauses.push_back(std::move(tws));
                }
                if (!sub.value("anchor_step_id", "").empty()) {
                    clauses.push_back("start " + formatDurationCompact(sub.value("lead_ms", int64_t{0})) +
                                      " before " + sub.value("anchor_step_id", ""));
                }
                if (sub.value("cover_ms", int64_t{0}) > 0) {
                    clauses.push_back("duration " + formatDurationCompact(sub.value("cover_ms", int64_t{0})));
                }
                if (sub.value("setup_budget_ms", int64_t{200}) != 200) {
                    clauses.push_back("setup_budget " + formatDurationCompact(sub.value("setup_budget_ms", int64_t{200})));
                }
                if (sub.contains("_raw_stop_condition_tree") && sub["_raw_stop_condition_tree"].is_object() &&
                    !sub["_raw_stop_condition_tree"].empty()) {
                    clauses.push_back("until (" + formatConditionTreeInternal(sub["_raw_stop_condition_tree"], non_string_params, "") + ")");
                } else if (sub.contains("stop_condition_tree") && sub["stop_condition_tree"].is_object() &&
                           !sub["stop_condition_tree"].empty()) {
                    clauses.push_back("until (" + formatConditionTreeInternal(sub["stop_condition_tree"], non_string_params, "") + ")");
                } else if (!sub.value("stop_condition_text", "").empty()) {
                    clauses.push_back("until (" + sub.value("stop_condition_text", "") + ")");
                }
                for (std::size_t ci = 0; ci < clauses.size(); ++ci) {
                    dsl << (ci == 0 ? " " : ", ") << clauses[ci];
                }
                dsl << "\n";
            }
        }
    };

    auto extractConditionString = [&](const nlohmann::json& s, const std::string& local_node = "") -> std::string {
        const bool prefer_text = s.value("_prefer_condition_text", false);
        if (!prefer_text && s.contains("_tpl_condition_tree") && s["_tpl_condition_tree"].is_object() &&
            !s["_tpl_condition_tree"].empty()) {
            return formatConditionTreeInternal(s["_tpl_condition_tree"], non_string_params, local_node);
        }
        if (!prefer_text && s.contains("_raw_condition_tree") && s["_raw_condition_tree"].is_object() &&
            !s["_raw_condition_tree"].empty()) {
            return formatConditionTreeInternal(s["_raw_condition_tree"], non_string_params, local_node);
        }
        if (!prefer_text && s.contains("_raw_condition_text") && s["_raw_condition_text"].is_string() &&
            !s["_raw_condition_text"].get<std::string>().empty()) {
            return s["_raw_condition_text"].get<std::string>();
        }
        if (!prefer_text && s.contains("condition_tree") && s["condition_tree"].is_object() &&
            !s["condition_tree"].empty()) {
            return formatConditionTreeInternal(s["condition_tree"], non_string_params, local_node);
        }
        if (s.contains("condition_text") && s["condition_text"].is_string() &&
            !s["condition_text"].get<std::string>().empty()) {
            return s["condition_text"].get<std::string>();
        }
        const std::string eff_path = shouldUseRawStr(s, "_raw_path", "path")
            ? s["_raw_path"].get<std::string>()
            : s.value("path", "");
        std::string fmt_p = local_node.empty() ? toShortDslGlobalPath(eff_path) : toLocalTaskPath(eff_path, local_node);
        std::string op = s.value("op", "==");
        if (op == "abs_diff_le" && s.contains("expected") && s["expected"].is_object()) {
            return "abs_diff(" + fmt_p + ", " +
                   toShortDslGlobalPath(s["expected"].value("ref_path", "")) + ") <= " +
                   formatDslLiteral(s["expected"].value("tolerance", 25.0));
        }
        if (op == "abs_diff_scalar_le" && s.contains("expected") && s["expected"].is_object()) {
            return "abs_diff(" + fmt_p + ", " +
                   formatDslLiteralWithParamTypes(s["expected"].value("ref_value", nlohmann::json(0.0)), non_string_params) +
                   ") <= " + formatDslLiteral(s["expected"].value("tolerance", 5.0));
        }
        return fmt_p + " " + op + " " +
               (s.contains("expected") ? formatDslLiteralWithParamTypes(s["expected"], non_string_params) : "true");
    };

    auto formatItemBlock = [&](const nlohmann::json& s,
                               int indent_spaces,
                               const std::string& target_override = "",
                               bool suppress_item_clause = false) -> std::string {
        const std::string pad(static_cast<std::size_t>(indent_spaces), ' ');
        const std::string itype = s.value("type", "task");
        const std::string action = s.value("action", "command");
        const std::string emit_id = shouldEmitId(s, "");

        if (itype == "retrieve_assign") {
            const std::string p = fmtStrOrTpl(s, "_tpl_path", "path", true);
            return pad + s.value("target_var", "ROLE_VAR") + " = retrieve " + toShortDslGlobalPath(p);
        }

        if (itype == "assertion") {
            std::ostringstream oss;
            oss << pad << "assert";
            if (!emit_id.empty()) oss << " " << emit_id;
            oss << " (" << extractConditionString(s) << ")";

            std::vector<std::string> clauses;
            if (!s.value("after_step_id", "").empty()) {
                clauses.push_back("after " + s.value("after_step_id", ""));
            }
            const std::string mode = s.value("mode", "immediate");
            if (mode == "within" || mode == "within_hold") {
                clauses.push_back("within " + fmtDurOrTpl(s, "_tpl_within", s.value("within_ms", int64_t{5000})));
            }
            if (mode == "hold" || mode == "within_hold") {
                clauses.push_back("hold " + fmtDurOrTpl(s, "_tpl_hold", s.value("hold_ms", int64_t{2000})));
            }
            if (s.value("extended_observe_ms", int64_t{0}) > 0 || s.contains("_tpl_observe")) {
                clauses.push_back("observe " + fmtDurOrTpl(s, "_tpl_observe", s.value("extended_observe_ms", int64_t{0})));
            }
            if (!suppress_item_clause && s.value("_explicit_item", true) &&
                s.contains("test_item") && s["test_item"].is_string() &&
                !s["test_item"].get<std::string>().empty()) {
                std::string it_str = fmtStrOrTpl(s, "_tpl_item", "test_item", false);
                clauses.push_back("item \"" + escapeDslString(it_str) + "\"");
            }
            for (std::size_t ci = 0; ci < clauses.size(); ++ci) {
                oss << (ci == 0 ? " " : ", ") << clauses[ci];
            }
            return oss.str();
        }

        // Center wait / wait_until (when not bound as a node task with operations)
        if ((itype == "wait" || action == "wait_until" ||
             (action == "wait" && (!s.contains("operations") || !s["operations"].is_array() || s["operations"].empty()))) &&
            target_override.empty()) {
            std::ostringstream oss;
            oss << pad << "wait";
            if (!emit_id.empty()) oss << " " << emit_id;
            if (action == "wait_until") {
                oss << " (" << extractConditionString(s) << ") timeout "
                    << fmtDurOrTpl(s, "_tpl_timeout", s.value("timeout_ms", int64_t{10000}));
            } else {
                oss << " " << fmtDurOrTpl(s, "_tpl_duration", s.value("duration_ms", int64_t{1000}));
            }
            return oss.str();
        }

        // L2 task on <target> { localOp+ }
        std::string node_for_local = s.value("node_name", "");
        std::string node_tok = target_override;
        if (!target_override.empty() && s.value("node_name", "").find("${") != std::string::npos) {
            node_for_local = s.value("node_name", "");
        }
        if (node_tok.empty()) {
            std::string tpl_nref = fmtStrOrTpl(s, "_tpl_node_ref", "node_name", false);
            if (!tpl_nref.empty() && tpl_nref != s.value("node_name", "")) {
                node_tok = formatNodeOrIdentToken(tpl_nref);
                node_for_local = tpl_nref;
            } else if (shouldUseRawStr(s, "_raw_node_ref", "node_name")) {
                node_tok = formatNodeOrIdentToken(s["_raw_node_ref"].get<std::string>());
                node_for_local = s["_raw_node_ref"].get<std::string>();
            } else {
                if (node_for_local.empty() && s.contains("path") && s["path"].is_string()) {
                    node_for_local = AssertionEvaluator::extractOwnerNodeFromPath(s["path"].get<std::string>());
                }
                if (node_for_local.empty() && global_tree) {
                    auto configured = global_tree->listConfiguredNodeNames();
                    if (!configured.empty()) node_for_local = configured.front();
                }
                if (node_for_local.empty()) node_for_local = "默认受控节点";
                node_tok = formatNodeOrIdentToken(node_for_local);
            }
        }

        std::ostringstream oss;
        oss << pad << "task";
        if (!emit_id.empty()) oss << " " << emit_id;
        oss << " on " << node_tok;

        std::vector<std::string> tclauses;
        if (s.contains("time_window") && s["time_window"].is_object()) {
            const auto& tw = s["time_window"];
            std::string tws = "window [" + fmtDurOrTpl(tw, "_tpl_at_least", tw.value("at_least_ms", int64_t{0})) +
                              ", " + fmtDurOrTpl(tw, "_tpl_at_most", tw.value("at_most_ms", int64_t{0})) + "]";
            if (!tw.value("after_step_id", "").empty()) tws += " after " + tw.value("after_step_id", "");
            tclauses.push_back(std::move(tws));
        }
        if (s.contains("sync_tolerance_ms") && s["sync_tolerance_ms"].is_number()) {
            tclauses.push_back("sync <= " + fmtDurOrTpl(s, "_tpl_sync", s["sync_tolerance_ms"].get<int64_t>()));
        }
        if (!suppress_item_clause && s.contains("test_item") && s["test_item"].is_string() &&
            !s["test_item"].get<std::string>().empty()) {
            std::string it_str = fmtStrOrTpl(s, "_tpl_item", "test_item", false);
            tclauses.push_back("item \"" + escapeDslString(it_str) + "\"");
        }
        for (std::size_t ci = 0; ci < tclauses.size(); ++ci) {
            oss << (ci == 0 ? " " : ", ") << tclauses[ci];
        }
        oss << " {\n";

        auto emitSingleExecLine = [&](const nlohmann::json& op_obj, const std::string& owner_hint) {
            if (op_obj.value("action", "exec") == "wait") {
                oss << pad << "  wait " << fmtDurOrTpl(op_obj, "_tpl_duration", op_obj.value("duration_ms", int64_t{1000})) << "\n";
                return;
            }
            std::string raw_or_exp_p = fmtStrOrTpl(op_obj, "_tpl_path", "path", true);
            std::string local_p = toLocalTaskPath(raw_or_exp_p, owner_hint);
            oss << pad << "  exec " << local_p;

            nlohmann::json merged_args_storage;
            if (op_obj.contains("_tpl_args") && op_obj["_tpl_args"].is_object()) {
                if (op_obj.contains("args") && op_obj["args"].is_object()) {
                    merged_args_storage = mergeTplWithConcreteJson(op_obj["_tpl_args"], op_obj["args"]);
                } else {
                    merged_args_storage = op_obj["_tpl_args"];
                }
            } else if (op_obj.contains("_raw_args") && op_obj["_raw_args"].is_object() &&
                       shouldUseRawJson(op_obj, "_raw_args", "args")) {
                merged_args_storage = op_obj["_raw_args"];
            } else {
                merged_args_storage = op_obj.value("args", nlohmann::json::object());
            }
            const nlohmann::json& args_ref = merged_args_storage;
            if (args_ref.is_object() && !args_ref.empty()) {
                oss << " with " << formatDslJsonWithParamTypes(args_ref, non_string_params);
            }

            if (op_obj.contains("_tpl_guard_condition_tree") && op_obj["_tpl_guard_condition_tree"].is_object() &&
                !op_obj["_tpl_guard_condition_tree"].empty()) {
                oss << ", guard ("
                    << localizeConditionPathsForNode(op_obj["_tpl_guard_condition_tree"], owner_hint, non_string_params)
                    << ")";
            } else if (op_obj.contains("_raw_guard_condition_tree") && op_obj["_raw_guard_condition_tree"].is_object() &&
                !op_obj["_raw_guard_condition_tree"].empty()) {
                oss << ", guard ("
                    << localizeConditionPathsForNode(op_obj["_raw_guard_condition_tree"], owner_hint, non_string_params)
                    << ")";
            } else if (op_obj.contains("guard_condition_tree") && op_obj["guard_condition_tree"].is_object() &&
                       !op_obj["guard_condition_tree"].empty()) {
                oss << ", guard ("
                    << localizeConditionPathsForNode(op_obj["guard_condition_tree"], owner_hint, non_string_params)
                    << ")";
            } else if (op_obj.contains("gate_condition_tree") && op_obj["gate_condition_tree"].is_object() &&
                       !op_obj["gate_condition_tree"].empty()) {
                oss << ", guard ("
                    << localizeConditionPathsForNode(op_obj["gate_condition_tree"], owner_hint, non_string_params)
                    << ")";
            } else if (!op_obj.value("guard_condition_text", "").empty()) {
                oss << ", guard (" << op_obj.value("guard_condition_text", "") << ")";
            } else if (!op_obj.value("gate_condition_text", "").empty()) {
                oss << ", guard (" << op_obj.value("gate_condition_text", "") << ")";
            }
            oss << "\n";
        };

        if (s.contains("operations") && s["operations"].is_array() && !s["operations"].empty()) {
            for (const auto& op_obj : s["operations"]) {
                if (op_obj.is_object()) {
                    emitSingleExecLine(op_obj, node_for_local);
                }
            }
        } else {
            emitSingleExecLine(s, node_for_local);
        }

        oss << pad << "}";
        return oss.str();
    };

    // Emit top-level cross-phase subscriptions ("*")
    emitSubscriptionsForStage("*", 0);
    if (flow_graph.contains("subscriptions_v2") && flow_graph["subscriptions_v2"].is_array()) {
        for (const auto& sv : flow_graph["subscriptions_v2"]) {
            if (sv.is_object() && sv.value("stage", "") == "*") {
                dsl << "\n";
                break;
            }
        }
    } else if (flow_graph.contains("table_subscriptions") && flow_graph["table_subscriptions"].is_object() &&
               flow_graph["table_subscriptions"].contains("*") &&
               !flow_graph["table_subscriptions"]["*"].empty()) {
        dsl << "\n";
    }

    const auto stage_budgets = flow_graph.value("stage_budgets", nlohmann::json::object());
    const auto event_watchers = flow_graph.value("event_watchers", nlohmann::json::array());
    const auto all_nodes = flow_graph.value("nodes", nlohmann::json::array());
    const std::vector<std::string> stage_order = extractOrderedPhases(flow_graph);

    std::unordered_map<std::string, nlohmann::json> phase_meta_by_name;
    if (flow_graph.contains("phases") && flow_graph["phases"].is_array()) {
        for (const auto& pm : flow_graph["phases"]) {
            if (pm.is_object() && !pm.value("name", "").empty()) {
                phase_meta_by_name[pm.value("name", "")] = pm;
            }
        }
    }

    for (const auto& stg : stage_order) {
        std::string pkind = "phase";
        std::string target_mode = "role";
        auto pmit = phase_meta_by_name.find(stg);
        if (pmit != phase_meta_by_name.end()) {
            pkind = pmit->second.value("kind", "phase");
            target_mode = pmit->second.value("target_mode", "role");
        } else if (stg == "环境准备") {
            pkind = "setup";
        } else if (stg == "环境清理") {
            pkind = "cleanup";
        }

        if (pkind == "setup") {
            dsl << "setup";
        } else if (pkind == "cleanup") {
            dsl << "cleanup";
        } else {
            dsl << "phase \"" << escapeDslString(stg) << "\"";
        }

        std::vector<std::string> pclauses;
        if (stage_budgets.is_object() && stage_budgets.contains(stg) && stage_budgets[stg].is_number()) {
            nlohmann::json pm_obj = (pmit != phase_meta_by_name.end()) ? pmit->second : nlohmann::json::object();
            pclauses.push_back("budget " + fmtDurOrTpl(pm_obj, "_tpl_budget", stage_budgets[stg].get<int64_t>()));
        }
        if (target_mode == "host") {
            pclauses.push_back("target host");
        }
        for (std::size_t ci = 0; ci < pclauses.size(); ++ci) {
            dsl << (ci == 0 ? " " : ", ") << pclauses[ci];
        }
        dsl << " {\n";

        emitSubscriptionsForStage(stg, 2);

        for (const auto& ew : event_watchers) {
            if (!ew.is_object() || ew.value("stage", "测试执行") != stg) continue;
            std::string wid = ew.value("_auto_id", false) ? "" : ew.value("watcher_id", "");
            if (!wid.empty() && referenced_anchor_ids.count(wid) == 0 && ew.value("_auto_id", false)) {
                wid.clear();
            }
            dsl << "  when";
            if (!wid.empty()) dsl << " " << wid;
            dsl << " (" << extractConditionString(ew) << ")";
            if (ew.value("delay_ms", int64_t{0}) > 0 || ew.contains("_tpl_delay")) {
                dsl << ", delay " << fmtDurOrTpl(ew, "_tpl_delay", ew.value("delay_ms", int64_t{0}));
            }
            dsl << " {\n";
            for (const auto& act : ew.value("actions", nlohmann::json::array())) {
                if (!act.is_object()) continue;
                dsl << formatItemBlock(act, 4) << "\n";
            }
            dsl << "  }\n";
        }

        std::vector<nlohmann::json> stage_nodes;
        for (const auto& fn : all_nodes) {
            std::string fkind = fn.value("kind", "");
            if (fn.value("stage", "") == stg && fkind != "stage_header" && fkind != "join") {
                stage_nodes.push_back(fn);
            }
        }

        auto collectScopeNodes = [&](const std::string& p_if_id,
                                     const std::string& p_branch) -> std::vector<nlohmann::json> {
            std::vector<nlohmann::json> scoped;
            for (const auto& fn : stage_nodes) {
                if (fn.value("parent_if_id", "") == p_if_id &&
                    fn.value("parent_if_branch", "") == p_branch) {
                    scoped.push_back(fn);
                }
            }
            std::sort(scoped.begin(), scoped.end(), [](const nlohmann::json& a, const nlohmann::json& b) {
                double ya = a.value("y", 0.0), yb = b.value("y", 0.0);
                if (std::abs(ya - yb) > 5.0) return ya < yb;
                return a.value("x", 0.0) < b.value("x", 0.0);
            });
            return scoped;
        };

        std::function<void(const std::string&, const std::string&, int)> emitScope;
        emitScope = [&](const std::string& p_if_id, const std::string& p_branch, int indent) {
            auto scoped = collectScopeNodes(p_if_id, p_branch);
            const std::string pad(static_cast<std::size_t>(indent), ' ');
            std::size_t i = 0;

            auto emitSingleFlowNode = [&](const nlohmann::json& fn_item, int cur_indent, bool in_opt_block) {
                const std::string cpad(static_cast<std::size_t>(cur_indent), ' ');
                if (fn_item.value("kind", "") == "condition" ||
                    fn_item.value("spec", nlohmann::json::object()).value("type", "") == "if_branch") {
                    const std::string cid = fn_item.value("id", "IF_1");
                    const auto cspec = fn_item.value("spec", nlohmann::json::object());
                    std::string emit_cid = shouldEmitId(cspec, cid);
                    dsl << cpad << "if";
                    if (!emit_cid.empty()) dsl << " " << emit_cid;
                    dsl << " (" << extractConditionString(cspec) << ") {\n";
                    emitScope(cid, "then", cur_indent + 2);
                    dsl << cpad << "}";
                    auto else_children = collectScopeNodes(cid, "else");
                    if (!else_children.empty()) {
                        dsl << " else {\n";
                        emitScope(cid, "else", cur_indent + 2);
                        dsl << cpad << "}";
                    }
                    dsl << "\n";
                    return;
                }

                nlohmann::json sspec = fn_item.value("spec", nlohmann::json::object());
                if (!sspec.contains("step_id")) sspec["step_id"] = fn_item.value("id", "T1");
                if (fn_item.contains("node_name") && fn_item["node_name"].is_string()) {
                    if (!sspec.contains("node_name")) {
                        sspec["node_name"] = fn_item["node_name"];
                    } else if (sspec["node_name"].is_string() && fn_item["node_name"] != sspec["node_name"]) {
                        sspec["node_name"] = fn_item["node_name"];
                        sspec.erase("_raw_node_ref");
                        sspec.erase("_tpl_node_ref");
                    }
                }
                dsl << formatItemBlock(sspec, cur_indent, "", in_opt_block) << "\n";
            };

            while (i < scoped.size()) {
                const auto& fn = scoped[i];
                const auto fspec = fn.value("spec", nlohmann::json::object());

                // Group consecutive optional items sharing the same pair_id / test_item into `optional "..." { ... }`
                if (fn.value("parent_parallel_id", "").empty() && fspec.value("optional", false)) {
                    const std::string opt_pair = fspec.value("pair_id", "");
                    const std::string opt_item = fspec.value("test_item", opt_pair.empty() ? "可选测试项" : opt_pair);
                    dsl << pad << "optional \"" << escapeDslString(opt_item) << "\" {\n";
                    while (i < scoped.size()) {
                        const auto& cur_fn = scoped[i];
                        if (!cur_fn.value("parent_parallel_id", "").empty()) break;
                        const auto cur_sp = cur_fn.value("spec", nlohmann::json::object());
                        if (!cur_sp.value("optional", false)) break;
                        if (!opt_pair.empty() && cur_sp.value("pair_id", "") != opt_pair) break;
                        if (opt_pair.empty() && cur_sp.value("test_item", "") != opt_item) break;
                        emitSingleFlowNode(cur_fn, indent + 2, true);
                        ++i;
                    }
                    dsl << pad << "}\n";
                    continue;
                }

                const std::string par_id = fn.value("parent_parallel_id", "");
                if (!par_id.empty()) {
                    nlohmann::json par_meta = fn.value("parent_parallel_meta", nlohmann::json::object());
                    std::vector<nlohmann::json> par_group_nodes;
                    while (i < scoped.size() && scoped[i].value("parent_parallel_id", "") == par_id) {
                        par_group_nodes.push_back(scoped[i]);
                        ++i;
                    }

                    const bool batch = par_meta.value("expanded_from_list", false);
                    const auto original = par_meta.value("list_template", nlohmann::json::object());
                    bool branches_isomorphic = !par_group_nodes.empty();
                    std::vector<std::string> actual_hosts;
                    std::unordered_set<std::string> unique_hosts;
                    std::string ref_iso;
                    for (std::size_t bi = 0; bi < par_group_nodes.size(); ++bi) {
                        auto& branch = par_group_nodes[bi];
                        auto& bsp = branch["spec"];
                        // A single command has two editable representations. Use the
                        // original template to identify which side changed.
                        if (bsp.contains("operations") && bsp["operations"].is_array() &&
                            bsp["operations"].size() == 1 && bsp["operations"][0].is_object()) {
                            auto& op = bsp["operations"][0];
                            for (const char* field : {"args", "path", "duration_ms"}) {
                                if (!bsp.contains(field) || !op.contains(field) || bsp[field] == op[field]) continue;
                                auto unchanged = [&](const nlohmann::json& obj) {
                                    if (!original.contains(field)) return false;
                                    if (std::string(field) == "path") {
                                        return toLocalTaskPath(obj.value("path", ""), bsp.value("node_name", "")) ==
                                               toLocalTaskPath(original.value("path", ""), original.value("node_name", ""));
                                    }
                                    return original[field] == obj[field];
                                };
                                if (unchanged(bsp)) bsp[field] = op[field];
                                else if (unchanged(op)) op[field] = bsp[field];
                                else editDiagnostic(bsp, "error", "分支 [" + branch.value("id", "") +
                                    "] 顶层与 operations[0] 的 " + field + " 修改冲突，请统一后再转换");
                            }
                        }
                        std::string bnode = par_group_nodes[bi].value("node_name", bsp.value("node_name", ""));
                        if (bnode.empty()) {
                            bnode = AssertionEvaluator::extractOwnerNodeFromPath(bsp.value("path", ""));
                        }
                        actual_hosts.push_back(bnode);
                        if (bnode.empty()) branches_isomorphic = false;
                        if (!batch) continue;
                        if (!unique_hosts.insert(bnode).second) {
                            editDiagnostic(bsp, "error", "批量任务 [" + par_id + "] 目标主机重复 [" + bnode + "]");
                        }
                        const auto bid = branch.value("id", "");
                        if (bid != bsp.value("step_id", "") || bid.rfind(par_id + "__", 0) != 0 ||
                            referenced_anchor_ids.count(bid)) {
                            editDiagnostic(bsp, "error", "请先将批量任务 [" + par_id +
                                "] 拆分为显式 parallel，再重命名或引用分支 [" + bid + "]");
                        }
                        if (bsp.value("optional", false) != par_meta.value("optional", false)) {
                            editDiagnostic(bsp, "error", "批量任务 [" + par_id + "] 的分支可选性不一致，请显式拆分");
                        }
                        // Compare exactly what the DSL writer emits, normalizing only
                        // the target. Command argument keys and values remain intact.
                        auto rendered = formatItemBlock(bsp, 0, "SELF");
                        if (bi == 0) ref_iso = std::move(rendered);
                        else if (rendered != ref_iso) branches_isomorphic = false;
                    }

                    std::string emit_raw_target = par_meta.value("raw_target", "");
                    bool can_emit_list_task =
                        par_meta.value("expanded_from_list", false) &&
                        branches_isomorphic &&
                        !emit_raw_target.empty();

                    if (can_emit_list_task) {
                        // Verify whether actual_hosts still match a referenced ${ROLE} list
                        std::string role_ref_name = extractExactParamName(emit_raw_target);
                        if (role_ref_name.empty() && emit_raw_target.front() != '[' &&
                            snap_param_map.count(emit_raw_target) > 0 &&
                            snap_param_map[emit_raw_target].is_array()) {
                            role_ref_name = emit_raw_target;
                        }
                        bool role_hosts_match = false;
                        if (!role_ref_name.empty()) {
                            if (snap_param_map.count(role_ref_name) > 0 &&
                                snap_param_map[role_ref_name].is_array()) {
                                std::vector<std::string> role_hosts;
                                for (const auto& el : snap_param_map[role_ref_name]) {
                                    role_hosts.push_back(jsonScalarToPlainStr(el));
                                }
                                role_hosts_match = (role_hosts == actual_hosts);
                            } else {
                                role_hosts_match = (par_meta.value("expected_branch_count", std::size_t{0}) ==
                                                    actual_hosts.size());
                            }
                        }
                        if (!role_ref_name.empty() && !role_hosts_match) {
                            editDiagnostic(par_group_nodes.front()["spec"], "warning",
                                "任务 [" + par_id + "] 的主机列表已改变，其他引用角色 [" + role_ref_name +
                                "] 的断言和订阅仍按原角色展开，请核对覆盖范围");
                            // Host membership changed from ${ROLE} (added/removed/replaced host) while staying isomorphic
                            if (actual_hosts.size() >= 2) {
                                std::ostringstream hoss;
                                hoss << "[";
                                for (std::size_t hi = 0; hi < actual_hosts.size(); ++hi) {
                                    if (hi > 0) hoss << ", ";
                                    hoss << formatNodeOrIdentToken(actual_hosts[hi]);
                                }
                                hoss << "]";
                                emit_raw_target = hoss.str();
                            } else if (actual_hosts.size() == 1) {
                                emit_raw_target = formatNodeOrIdentToken(actual_hosts[0]);
                            } else {
                                can_emit_list_task = false;
                            }
                        } else if (role_ref_name.empty()) {
                            // Literal host list [A, B, ...]: always reflect current actual_hosts!
                            if (actual_hosts.size() >= 2) {
                                std::ostringstream hoss;
                                hoss << "[";
                                for (std::size_t hi = 0; hi < actual_hosts.size(); ++hi) {
                                    if (hi > 0) hoss << ", ";
                                    hoss << formatNodeOrIdentToken(actual_hosts[hi]);
                                }
                                hoss << "]";
                                emit_raw_target = hoss.str();
                            } else if (actual_hosts.size() == 1) {
                                emit_raw_target = formatNodeOrIdentToken(actual_hosts[0]);
                            } else {
                                can_emit_list_task = false;
                            }
                        }
                    }

                    if (can_emit_list_task) {
                        // Emit from the CURRENT branch[0] spec (not stale list_template!) so batch edits are preserved!
                        nlohmann::json tpl = par_group_nodes.front()["spec"];
                        if (!actual_hosts.empty() && !actual_hosts[0].empty()) {
                            tpl["node_name"] = actual_hosts[0];
                        }
                        tpl["step_id"] = par_id;
                        tpl["_auto_id"] = par_meta.value("_auto_id", false);
                        if (par_meta.contains("sync_tolerance_ms") && actual_hosts.size() >= 2) {
                            tpl["sync_tolerance_ms"] = par_meta["sync_tolerance_ms"];
                            if (par_meta.contains("_tpl_sync")) tpl["_tpl_sync"] = par_meta["_tpl_sync"];
                        } else {
                            tpl.erase("sync_tolerance_ms");
                            tpl.erase("_tpl_sync");
                        }
                        // Preserve branch-wide edits if group metadata is still at its original value.
                        for (const char* key : {"time_window", "test_item", "_tpl_item"}) {
                            if (par_meta.contains(key) && (!original.contains(key) || par_meta[key] != original[key])) {
                                tpl[key] = par_meta[key];
                            }
                        }
                        const bool opt_wrap = par_meta.value("optional", false);
                        if (opt_wrap) {
                            std::string oitem = par_meta.value("test_item", "可选批量任务");
                            dsl << pad << "optional \"" << escapeDslString(oitem) << "\" {\n"
                                << formatItemBlock(tpl, indent + 2, emit_raw_target, true) << "\n"
                                << pad << "}\n";
                        } else {
                            dsl << formatItemBlock(tpl, indent, emit_raw_target, false) << "\n";
                        }
                        continue;
                    }

                    std::string emit_pid = par_meta.value("_auto_id", true) && referenced_anchor_ids.count(par_id) == 0
                        ? ""
                        : par_id;
                    dsl << pad << "parallel";
                    if (!emit_pid.empty()) dsl << " " << emit_pid;
                    std::vector<std::string> par_clauses;
                    if (par_meta.contains("sync_tolerance_ms") && par_meta["sync_tolerance_ms"].is_number()) {
                        par_clauses.push_back("sync <= " + fmtDurOrTpl(par_meta, "_tpl_sync", par_meta["sync_tolerance_ms"].get<int64_t>()));
                    }
                    if (par_meta.contains("time_window") && par_meta["time_window"].is_object()) {
                        const auto& tw = par_meta["time_window"];
                        std::string tws = "window [" + fmtDurOrTpl(tw, "_tpl_at_least", tw.value("at_least_ms", int64_t{0})) +
                                          ", " + fmtDurOrTpl(tw, "_tpl_at_most", tw.value("at_most_ms", int64_t{0})) + "]";
                        if (!tw.value("after_step_id", "").empty()) tws += " after " + tw.value("after_step_id", "");
                        par_clauses.push_back(std::move(tws));
                    }
                    if (par_meta.contains("test_item") && par_meta["test_item"].is_string() &&
                        !par_meta["test_item"].get<std::string>().empty()) {
                        std::string it_str = fmtStrOrTpl(par_meta, "_tpl_item", "test_item", false);
                        par_clauses.push_back("item \"" + escapeDslString(it_str) + "\"");
                    }
                    for (std::size_t ci = 0; ci < par_clauses.size(); ++ci) {
                        dsl << (ci == 0 ? " " : ", ") << par_clauses[ci];
                    }
                    dsl << " {\n";
                    for (const auto& pgn : par_group_nodes) {
                        nlohmann::json bspec = pgn.value("spec", nlohmann::json::object());
                        if (!bspec.contains("step_id")) bspec["step_id"] = pgn.value("id", "P_1");
                        if (pgn.contains("node_name") && pgn["node_name"].is_string()) {
                            if (!bspec.contains("node_name")) {
                                bspec["node_name"] = pgn["node_name"];
                            } else if (bspec["node_name"].is_string() && pgn["node_name"] != bspec["node_name"]) {
                                bspec["node_name"] = pgn["node_name"];
                                bspec.erase("_raw_node_ref");
                                bspec.erase("_tpl_node_ref");
                            }
                        }
                        dsl << formatItemBlock(bspec, indent + 2) << "\n";
                    }
                    dsl << pad << "}\n";
                    continue;
                }

                emitSingleFlowNode(fn, indent, false);
                ++i;
            }
        };

        emitScope("", "", 2);
        dsl << "}\n\n";
    }

    if (!edits.ok) {
        edits.flow_graph = flow_graph;
        return edits;
    }
    auto result = compileDsl(dsl.str(), global_tree);
    result.diagnostics.insert(result.diagnostics.end(), edits.diagnostics.begin(), edits.diagnostics.end());
    return result;
}

}  // namespace thesis
