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
    if (t.size() >= 2 && ((t.front() == '"' && t.back() == '"') || (t.front() == '\'' && t.back() == '\''))) {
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
        if (c == '\n') { out += "\\n"; continue; }
        if (c == '\r') continue;
        out += c;
    }
    return out;
}

std::string utf8SafeTruncate(const std::string& s, std::size_t max_bytes) {
    if (s.size() <= max_bytes) return s;
    std::size_t end = max_bytes;
    while (end > 0 && (static_cast<unsigned char>(s[end]) & 0xC0) == 0x80) {
        --end;
    }
    return s.substr(0, end);
}

std::string jsonScalarToPlainStr(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
    }
    if (v.is_null()) return "null";
    return v.dump();
}

std::string formatDslLiteral(const nlohmann::json& v) {
    if (v.is_string()) return "\"" + escapeDslString(v.get<std::string>()) + "\"";
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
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

bool isBareTokenSafe(const std::string& s) {
    if (s.empty()) return false;
    if (isSingleParamRefToken(s)) return true;
    for (unsigned char c : s) {
        if (std::isspace(c) || c == ',' || c == '[' || c == ']' || c == '{' || c == '}' ||
            c == '(' || c == ')' || c == '"' || c == '\'' || c == ';' || c == ':') {
            return false;
        }
    }
    return true;
}

std::string formatNodeOrIdentToken(const std::string& s) {
    if (isBareTokenSafe(s)) return s;
    return "\"" + escapeDslString(s) + "\"";
}

std::string formatPathToken(const std::string& s) {
    if (s.rfind("/root/", 0) == 0) {
        bool has_ws_or_quote = false;
        for (unsigned char c : s) {
            if (std::isspace(c) || c == '"' || c == '\'' || c == ';') {
                has_ws_or_quote = true;
                break;
            }
        }
        if (!has_ws_or_quote) return s;
    }
    if (isSingleParamRefToken(s)) return s;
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

std::string formatDslJsonWithParamTypes(
    const nlohmann::json& v,
    const std::unordered_set<std::string>& non_string_params) {
    if (non_string_params.empty()) return v.dump();
    if (v.is_string()) {
        std::string pname = extractExactParamName(v.get<std::string>());
        if (!pname.empty() && non_string_params.count(pname) > 0) {
            return v.get<std::string>();
        }
        return v.dump();
    }
    if (v.is_array()) {
        std::ostringstream oss;
        oss << "[";
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i > 0) oss << ",";
            oss << formatDslJsonWithParamTypes(v[i], non_string_params);
        }
        oss << "]";
        return oss.str();
    }
    if (v.is_object()) {
        std::ostringstream oss;
        oss << "{";
        bool first = true;
        for (auto it = v.begin(); it != v.end(); ++it) {
            if (!first) oss << ",";
            first = false;
            oss << nlohmann::json(it.key()).dump() << ":"
                << formatDslJsonWithParamTypes(it.value(), non_string_params);
        }
        oss << "}";
        return oss.str();
    }
    return v.dump();
}

std::string formatDslLiteralWithParamTypes(
    const nlohmann::json& v,
    const std::unordered_set<std::string>& non_string_params) {
    if (v.is_string() && !non_string_params.empty()) {
        std::string pname = extractExactParamName(v.get<std::string>());
        if (!pname.empty() && non_string_params.count(pname) > 0) {
            return v.get<std::string>();
        }
    }
    if (v.is_array() && !non_string_params.empty()) {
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

std::string formatConditionTreeWithParamTypes(
    const nlohmann::json& ctree,
    const std::unordered_set<std::string>& non_string_params) {
    if (non_string_params.empty()) return ScriptCompiler::formatConditionTree(ctree);
    if (!ctree.is_object() || ctree.empty()) return "";
    const std::string kind = ctree.value("kind", "compare");
    if (kind == "logic") {
        std::string op = ctree.value("logic_op", "&&");
        const auto& left = ctree.value("left", nlohmann::json::object());
        const auto& right = ctree.value("right", nlohmann::json::object());
        std::string ls = formatConditionTreeWithParamTypes(left, non_string_params);
        std::string rs = formatConditionTreeWithParamTypes(right, non_string_params);
        if (op == "&&" && left.value("kind", "") == "logic" && left.value("logic_op", "") == "||") {
            ls = "(" + ls + ")";
        }
        if (op == "&&" && right.value("kind", "") == "logic" && right.value("logic_op", "") == "||") {
            rs = "(" + rs + ")";
        }
        return ls + " " + op + " " + rs;
    }

    const std::string path = ctree.value("path", "");
    const std::string op = ctree.value("op", "==");
    if (op == "abs_diff_le" && ctree.contains("expected") && ctree["expected"].is_object()) {
        std::ostringstream oss;
        oss << path << " 误差<= "
            << ctree["expected"].value("ref_path", "") << ":"
            << ctree["expected"].value("tolerance", 25.0);
        return oss.str();
    }
    const std::string disp_op = (op == "=") ? "==" : op;
    return path + " " + disp_op + " " +
           (ctree.contains("expected")
                ? formatDslLiteralWithParamTypes(ctree["expected"], non_string_params)
                : "true");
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
    if (!ctree.is_object() || ctree.empty()) return "";
    const std::string kind = ctree.value("kind", "compare");
    if (kind == "logic") {
        std::string op = ctree.value("logic_op", "&&");
        const auto& left = ctree.value("left", nlohmann::json::object());
        const auto& right = ctree.value("right", nlohmann::json::object());
        std::string ls = formatConditionTree(left);
        std::string rs = formatConditionTree(right);
        if (op == "&&" && left.value("kind", "") == "logic" && left.value("logic_op", "") == "||") {
            ls = "(" + ls + ")";
        }
        if (op == "&&" && right.value("kind", "") == "logic" && right.value("logic_op", "") == "||") {
            rs = "(" + rs + ")";
        }
        return ls + " " + op + " " + rs;
    }

    const std::string path = ctree.value("path", "");
    const std::string op = ctree.value("op", "==");
    if (op == "abs_diff_le" && ctree.contains("expected") && ctree["expected"].is_object()) {
        std::ostringstream oss;
        oss << path << " 误差<= "
            << ctree["expected"].value("ref_path", "") << ":"
            << ctree["expected"].value("tolerance", 25.0);
        return oss.str();
    }
    const std::string disp_op = (op == "=") ? "==" : op;
    return path + " " + disp_op + " " +
           (ctree.contains("expected") ? formatDslLiteral(ctree["expected"]) : "true");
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
            {"parameters", nlohmann::json::array()},
            {"stage_budgets", nlohmann::json::object()},
            {"sampling_rules", nlohmann::json::array()},
            {"table_subscriptions", {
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
                        addDiag(line, col, "error", "引用了未定义的参数: ${" + pname + "}");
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
                addDiag(line, col, "error", "引用了未定义的参数: " + tok);
                return tok;
            }
            return it->second;
        }
        return tok;
    };

    auto evalLiteralValue = [&](thesis_dsl::TestFlowDSLParser::LiteralValueContext* ctx) -> nlohmann::json {
        if (!ctx) return nullptr;
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->STRING()) {
            return expandParamsInText(unquoteAndUnescape(ctx->STRING()->getText()), ln, col);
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
        if (ctx->DURATION_MS()) {
            std::string s = ctx->DURATION_MS()->getText();
            return std::stoll(s.substr(0, s.size() - 2));
        }
        if (ctx->PARAM_DURATION_MS()) {
            std::string s = ctx->PARAM_DURATION_MS()->getText();
            nlohmann::json v = resolveParamRef(s.substr(0, s.size() - 2), ln, col);
            if (v.is_number()) return v.get<int64_t>();
            try { return std::stoll(jsonScalarToPlainStr(v)); } catch (...) {
                addDiag(ln, col, "error", "时长参数必须为数值: " + s);
                return 0;
            }
        }
        if (ctx->RESOURCE_PATH()) {
            return expandParamsInText(ctx->RESOURCE_PATH()->getText(), ln, col);
        }
        if (ctx->IDENT()) {
            return ctx->IDENT()->getText();
        }
        return ctx->getText();
    };

    std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::JsonObjectContext*)> evalJsonObject;
    std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::JsonValueContext*)> evalJsonValue;

    evalJsonValue = [&](thesis_dsl::TestFlowDSLParser::JsonValueContext* ctx) -> nlohmann::json {
        if (!ctx) return nullptr;
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->STRING()) return expandParamsInText(unquoteAndUnescape(ctx->STRING()->getText()), ln, col);
        if (ctx->INTEGER()) return std::stoll(ctx->INTEGER()->getText());
        if (ctx->FLOAT()) return std::stod(ctx->FLOAT()->getText());
        if (ctx->TRUE_KW()) return true;
        if (ctx->FALSE_KW()) return false;
        if (ctx->NULL_KW()) return nullptr;
        if (ctx->PARAM_REF()) return resolveParamRef(ctx->PARAM_REF()->getText(), ln, col);
        if (ctx->DURATION_MS()) {
            std::string s = ctx->DURATION_MS()->getText();
            return std::stoll(s.substr(0, s.size() - 2));
        }
        if (ctx->PARAM_DURATION_MS()) {
            std::string s = ctx->PARAM_DURATION_MS()->getText();
            nlohmann::json v = resolveParamRef(s.substr(0, s.size() - 2), ln, col);
            if (v.is_number()) return v.get<int64_t>();
            try { return std::stoll(jsonScalarToPlainStr(v)); } catch (...) { return 0; }
        }
        if (ctx->RESOURCE_PATH()) return expandParamsInText(ctx->RESOURCE_PATH()->getText(), ln, col);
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

    auto evalTextValue = [&](thesis_dsl::TestFlowDSLParser::TextValueContext* tv, int ln, int col) -> std::string {
        if (!tv) return "";
        if (tv->STRING()) return expandParamsInText(unquoteAndUnescape(tv->STRING()->getText()), ln, col);
        if (tv->PARAM_REF()) return jsonScalarToPlainStr(resolveParamRef(tv->PARAM_REF()->getText(), ln, col));
        return tv->getText();
    };

    // 1. Parse parameter declarations first so ${param} (scalar or array) works everywhere below
    for (auto* pctx : script_ctx->paramDecl()) {
        auto [ln, col] = ctxLoc(pctx);
        std::string pname = pctx->IDENT()->getText();
        if (param_table.find(pname) != param_table.end()) {
            addDiag(ln, col, "error", "参数 [" + pname + "] 重复声明");
            continue;
        }
        nlohmann::json val = nullptr;
        if (pctx->jsonArray()) {
            val = nlohmann::json::array();
            for (auto* elem : pctx->jsonArray()->jsonValue()) {
                val.push_back(evalJsonValue(elem));
            }
        } else {
            val = evalLiteralValue(pctx->literalValue());
        }
        param_table[pname] = val;
        param_list.push_back({{"name", pname}, {"value", val}});
    }

    // 2. Case header
    std::string case_name = "未命名测试用例";
    if (auto* ch = script_ctx->caseHeader()) {
        auto [ln, col] = ctxLoc(ch);
        case_name = evalTextValue(ch->textValue(), ln, col);
    }

    // 3. Pre-scan dynamic rebind declarations so items referencing rebound parameters
    //    retain raw ${<param>} templates alongside snapshot_seq=1 expanded fields.
    std::unordered_set<std::string> rebound_params;
    for (auto* sb : script_ctx->stageBlock()) {
        if (!sb) continue;
        for (auto* el : sb->stageElement()) {
            if (!el) continue;
            if (auto* rb = el->rebindDecl()) {
                if (rb->IDENT()) {
                    std::string rp = rb->IDENT()->getText();
                    if (!rp.empty()) rebound_params.insert(rp);
                }
            }
        }
    }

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
                              "_raw_drms_statement", "_raw_condition_tree",
                              "_raw_gate_condition_tree", "_raw_stop_condition_tree",
                              "_raw_nodes", "_raw_paths"}) {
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
        if (ctx->DURATION_MS()) {
            std::string s = ctx->DURATION_MS()->getText();
            return std::stoll(s.substr(0, s.size() - 2));
        }
        if (ctx->INTEGER()) {
            return std::stoll(ctx->INTEGER()->getText());
        }
        if (ctx->PARAM_DURATION_MS()) {
            std::string s = ctx->PARAM_DURATION_MS()->getText();
            nlohmann::json v = resolveParamRef(s.substr(0, s.size() - 2), ln, col);
            if (v.is_number()) return v.get<int64_t>();
            try { return std::stoll(jsonScalarToPlainStr(v)); } catch (...) {
                addDiag(ln, col, "error", "时长参数必须为整数毫秒: " + s);
                return 0;
            }
        }
        if (ctx->PARAM_REF()) {
            nlohmann::json v = resolveParamRef(ctx->PARAM_REF()->getText(), ln, col);
            if (v.is_number()) return v.get<int64_t>();
            try { return std::stoll(jsonScalarToPlainStr(v)); } catch (...) {
                addDiag(ln, col, "error", "时长参数必须为整数毫秒: " + ctx->PARAM_REF()->getText());
                return 0;
            }
        }
        return 0;
    };

    auto evalScalarNumber = [&](thesis_dsl::TestFlowDSLParser::ScalarNumberContext* ctx) -> double {
        if (!ctx) return 0.0;
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->FLOAT() || ctx->INTEGER()) {
            return std::stod(ctx->getText());
        }
        if (ctx->PARAM_REF()) {
            nlohmann::json v = resolveParamRef(ctx->PARAM_REF()->getText(), ln, col);
            if (v.is_number()) return v.get<double>();
            try { return std::stod(jsonScalarToPlainStr(v)); } catch (...) {
                addDiag(ln, col, "error", "阈值参数必须为数值: " + ctx->PARAM_REF()->getText());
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
            std::string raw_tok = nr->STRING() ? unquoteAndUnescape(nr->getText()) : nr->getText();
            if (out_raw_tokens) out_raw_tokens->push_back(raw_tok);
            if (nr->PARAM_REF()) {
                std::string pname = raw_tok.substr(2, raw_tok.size() - 3);
                nlohmann::json pv = resolveParamRef(raw_tok, ln, col);
                if (pv.is_array()) {
                    if (pv.empty()) {
                        addDiag(ln, col, "error", "节点列表参数 [" + pname + "] 不能为空数组");
                    }
                    for (const auto& elem : pv) {
                        out.push_back({jsonScalarToPlainStr(elem), raw_tok, pname});
                    }
                } else {
                    out.push_back({jsonScalarToPlainStr(pv), raw_tok, ""});
                }
            } else if (nr->STRING()) {
                out.push_back({expandParamsInText(raw_tok, ln, col), raw_tok, ""});
            } else {
                out.push_back({raw_tok, raw_tok, ""});
            }
        }
        return out;
    };

    auto evalPathExpr = [&](thesis_dsl::TestFlowDSLParser::PathExprContext* ctx) -> std::string {
        if (!ctx) return "";
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->STRING()) return expandParamsInText(unquoteAndUnescape(ctx->STRING()->getText()), ln, col);
        if (ctx->PARAM_REF()) return jsonScalarToPlainStr(resolveParamRef(ctx->PARAM_REF()->getText(), ln, col));
        return expandParamsInText(ctx->getText(), ln, col);
    };

    auto normalizeOp = [](thesis_dsl::TestFlowDSLParser::CompareOpContext* ctx) -> std::string {
        if (!ctx) return "==";
        if (ctx->CONTAINS_KW()) return "contains";
        std::string s = ctx->getText();
        if (s == "=") return "==";
        return s;
    };

    std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::ConditionExprContext*)> buildConditionTree;
    buildConditionTree = [&](thesis_dsl::TestFlowDSLParser::ConditionExprContext* ctx) -> nlohmann::json {
        if (auto* p = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondParenContext*>(ctx)) {
            return buildConditionTree(p->conditionExpr());
        }
        if (auto* a = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondAndContext*>(ctx)) {
            return {
                {"kind", "logic"},
                {"logic_op", "&&"},
                {"left", buildConditionTree(a->conditionExpr(0))},
                {"right", buildConditionTree(a->conditionExpr(1))}
            };
        }
        if (auto* o = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondOrContext*>(ctx)) {
            return {
                {"kind", "logic"},
                {"logic_op", "||"},
                {"left", buildConditionTree(o->conditionExpr(0))},
                {"right", buildConditionTree(o->conditionExpr(1))}
            };
        }
        if (auto* at = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondAtomContext*>(ctx)) {
            auto* atom = at->atomicCondition();
            if (auto* diff = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondAbsDiffContext*>(atom)) {
                std::string lhs = evalPathExpr(diff->pathExpr(0));
                std::string rhs = evalPathExpr(diff->pathExpr(1));
                double tol = evalScalarNumber(diff->scalarNumber());
                return {
                    {"kind", "compare"},
                    {"path", lhs},
                    {"op", "abs_diff_le"},
                    {"expected", {{"ref_path", rhs}, {"tolerance", tol}}}
                };
            }
            if (auto* cmp = dynamic_cast<thesis_dsl::TestFlowDSLParser::CondCompareContext*>(atom)) {
                std::string lhs = evalPathExpr(cmp->pathExpr());
                std::string op = normalizeOp(cmp->compareOp());
                nlohmann::json rhs = evalLiteralValue(cmp->literalValue());
                return {
                    {"kind", "compare"},
                    {"path", lhs},
                    {"op", op},
                    {"expected", rhs}
                };
            }
        }
        return nlohmann::json::object();
    };

    std::function<nlohmann::json(const nlohmann::json&)> extractFirstCompareLeaf;
    extractFirstCompareLeaf = [&](const nlohmann::json& ctree) -> nlohmann::json {
        if (!ctree.is_object()) return nlohmann::json::object();
        if (ctree.value("kind", "compare") == "compare") return ctree;
        if (ctree.contains("left")) return extractFirstCompareLeaf(ctree["left"]);
        return nlohmann::json::object();
    };

    auto attachTimeWindow = [&](nlohmann::json& item,
                                thesis_dsl::TestFlowDSLParser::TimeWindowClauseContext* tw) {
        if (!tw) return;
        int64_t lo = evalDurationMs(tw->durationVal(0));
        int64_t hi = evalDurationMs(tw->durationVal(1));
        std::string ref_step = tw->stepId() ? tw->stepId()->getText() : "";
        item["time_window"] = {
            {"at_least_ms", lo},
            {"at_most_ms", hi},
            {"after_step_id", ref_step}
        };
    };

    auto attachStepModifiers = [&](nlohmann::json& item,
                                   const std::vector<thesis_dsl::TestFlowDSLParser::StepModifierContext*>& mods,
                                   bool attach_rebind_raw = true) {
        for (auto* m : mods) {
            if (!m) continue;
            auto [mln, mcol] = ctxLoc(m);
            if (m->TEST_ITEM_KW()) {
                item["test_item"] = evalTextValue(m->textValue(), mln, mcol);
            } else if (m->OPTIONAL_KW()) {
                item["optional"] = true;
            } else if (m->SIDE_EFFECT_KW()) {
                item["side_effect"] = evalTextValue(m->textValue(), mln, mcol);
            } else if (m->PAIR_KW()) {
                item["pair_id"] = evalTextValue(m->textValue(), mln, mcol);
            } else if (m->GATE_KW() && m->conditionExpr()) {
                nlohmann::json gtree = buildConditionTree(m->conditionExpr());
                item["gate_condition_tree"] = gtree;
                item["gate_condition_text"] = formatConditionTree(gtree);
                if (!rebound_params.empty() && attach_rebind_raw) {
                    withMaskedReboundParams([&]() {
                        nlohmann::json raw_gtree = buildConditionTree(m->conditionExpr());
                        if (!findReboundParamsInJson(raw_gtree, rebound_params).empty()) {
                            item["_raw_gate_condition_tree"] = raw_gtree;
                            item["_raw_gate_condition_text"] = formatConditionTree(raw_gtree);
                        }
                    });
                }
            }
        }
    };

    auto compileActionBody = [&](int line,
                                 int col,
                                 const std::string& step_id,
                                 const std::string& node_name,
                                 thesis_dsl::TestFlowDSLParser::TimeWindowClauseContext* tw_ctx,
                                 thesis_dsl::TestFlowDSLParser::ActionBodyContext* act,
                                 bool validate_drms = true) -> nlohmann::json {
        nlohmann::json out;
        if (auto* c = act->callAction()) {
            std::string path = evalPathExpr(c->pathExpr());
            nlohmann::json args = evalJsonObject(c->jsonObject());
            std::string custom = c->STRING() ? expandParamsInText(unquoteAndUnescape(c->STRING()->getText()), line, col) : "";
            auto slash = path.rfind('/');
            std::string short_cmd = (slash != std::string::npos) ? path.substr(slash + 1) : path;
            out = {
                {"_line", line},
                {"_col", col},
                {"step_id", step_id},
                {"name", custom.empty() ? ("调用: " + short_cmd) : custom},
                {"node_name", node_name},
                {"type", "step"},
                {"action", "command"},
                {"category", "command"},
                {"path", path},
                {"args", args}
            };
            if (!rebound_params.empty() && validate_drms) {
                withMaskedReboundParams([&]() {
                    std::string raw_path = evalPathExpr(c->pathExpr());
                    if (!findReboundParamsInStr(raw_path, rebound_params).empty()) {
                        out["_raw_path"] = raw_path;
                    }
                    if (c->jsonObject()) {
                        nlohmann::json raw_args = evalJsonObject(c->jsonObject());
                        if (!findReboundParamsInJson(raw_args, rebound_params).empty()) {
                            out["_raw_args"] = std::move(raw_args);
                        }
                    }
                });
            }
        } else if (auto* f = act->faultAction()) {
            std::string path = evalPathExpr(f->pathExpr());
            nlohmann::json args = evalJsonObject(f->jsonObject());
            std::string custom = f->STRING() ? expandParamsInText(unquoteAndUnescape(f->STRING()->getText()), line, col) : "";
            auto slash = path.rfind('/');
            std::string short_cmd = (slash != std::string::npos) ? path.substr(slash + 1) : path;
            out = {
                {"_line", line},
                {"_col", col},
                {"step_id", step_id},
                {"name", custom.empty() ? ("注入故障: " + short_cmd) : custom},
                {"node_name", node_name},
                {"type", "step"},
                {"action", "command"},
                {"category", "fault"},
                {"path", path},
                {"args", args}
            };
            if (!rebound_params.empty() && validate_drms) {
                withMaskedReboundParams([&]() {
                    std::string raw_path = evalPathExpr(f->pathExpr());
                    if (!findReboundParamsInStr(raw_path, rebound_params).empty()) {
                        out["_raw_path"] = raw_path;
                    }
                    if (f->jsonObject()) {
                        nlohmann::json raw_args = evalJsonObject(f->jsonObject());
                        if (!findReboundParamsInJson(raw_args, rebound_params).empty()) {
                            out["_raw_args"] = std::move(raw_args);
                        }
                    }
                });
            }
        } else if (auto* w = act->waitAction()) {
            int64_t ms = evalDurationMs(w->durationVal());
            std::string custom = w->STRING() ? expandParamsInText(unquoteAndUnescape(w->STRING()->getText()), line, col) : "";
            out = {
                {"_line", line},
                {"_col", col},
                {"step_id", step_id},
                {"name", custom.empty() ? ("等待 " + std::to_string(ms) + "ms") : custom},
                {"node_name", node_name},
                {"type", "step"},
                {"action", "wait"},
                {"duration_ms", ms}
            };
        } else if (auto* wu = act->waitUntilAction()) {
            std::string path = evalPathExpr(wu->pathExpr());
            std::string op = normalizeOp(wu->compareOp());
            nlohmann::json exp_val = evalLiteralValue(wu->literalValue());
            int64_t tmo = evalDurationMs(wu->durationVal());
            std::string custom = wu->STRING() ? expandParamsInText(unquoteAndUnescape(wu->STRING()->getText()), line, col) : "";
            out = {
                {"_line", line},
                {"_col", col},
                {"step_id", step_id},
                {"name", custom.empty() ? ("等待直到 " + path + " " + op + " " + formatDslLiteral(exp_val)) : custom},
                {"node_name", node_name},
                {"type", "step"},
                {"action", "wait_until"},
                {"path", path},
                {"op", op},
                {"expected", exp_val},
                {"timeout_ms", tmo}
            };
            if (!rebound_params.empty() && validate_drms) {
                withMaskedReboundParams([&]() {
                    std::string raw_path = evalPathExpr(wu->pathExpr());
                    if (!findReboundParamsInStr(raw_path, rebound_params).empty()) {
                        out["_raw_path"] = raw_path;
                    }
                    nlohmann::json raw_exp = evalLiteralValue(wu->literalValue());
                    if (!findReboundParamsInJson(raw_exp, rebound_params).empty()) {
                        out["_raw_expected"] = std::move(raw_exp);
                    }
                });
            }
        } else if (auto* d = act->drmsAction()) {
            std::string raw_unexpanded_stmt;
            if (d->DRMS_RAW_STMT()) {
                std::string raw = d->DRMS_RAW_STMT()->getText();
                auto colon_pos = raw.find(':');
                raw_unexpanded_stmt = trimStr(colon_pos != std::string::npos ? raw.substr(colon_pos + 1) : raw);
                if (raw_unexpanded_stmt.size() >= 2 &&
                    ((raw_unexpanded_stmt.front() == '"' && raw_unexpanded_stmt.back() == '"') ||
                     (raw_unexpanded_stmt.front() == '\'' && raw_unexpanded_stmt.back() == '\''))) {
                    raw_unexpanded_stmt = unquoteAndUnescape(raw_unexpanded_stmt);
                }
            } else if (d->STRING()) {
                raw_unexpanded_stmt = unquoteAndUnescape(d->STRING()->getText());
            }
            std::string stmt = trimStr(expandParamsInText(raw_unexpanded_stmt, line, col));

            if (validate_drms) {
                std::string antlr_err;
                int sub_ln = 1, sub_col = 1;
                if (!validateDrmsStatementWithAntlr(stmt, &antlr_err, &sub_ln, &sub_col)) {
                    addDiag(line + sub_ln - 1, col + sub_col - 1, "error",
                            "内嵌 DRMS 语句 ANTLR4 语法校验未通过: " + antlr_err);
                }
            }
            std::string native_cmd_path = global_tree
                ? global_tree->resolveNativeCommandPath(node_name)
                : ("/root/" + node_name + "/CRMS业务状态/执行CRMS语句");
            out = {
                {"_line", line},
                {"_col", col},
                {"step_id", step_id},
                {"name", "DRMS语句: " + utf8SafeTruncate(stmt, 60)},
                {"node_name", node_name},
                {"type", "step"},
                {"action", "command"},
                {"category", "command"},
                {"path", native_cmd_path},
                {"args", {{"sql_cmd", stmt}}},
                {"drms_statement", stmt}
            };
            if (!rebound_params.empty() && validate_drms) {
                withMaskedReboundParams([&]() {
                    std::string raw_stmt = trimStr(expandParamsInText(raw_unexpanded_stmt, line, col));
                    if (!findReboundParamsInStr(raw_stmt, rebound_params).empty()) {
                        out["_raw_drms_statement"] = raw_stmt;
                    }
                });
            }
        } else if (auto* a = act->assertAction()) {
            nlohmann::json ctree = buildConditionTree(a->conditionExpr());
            nlohmann::json first_leaf = extractFirstCompareLeaf(ctree);
            std::string cond_text = formatConditionTree(ctree);

            std::string mode = "immediate";
            int64_t within_ms = 5000;
            int64_t hold_ms = 2000;
            if (auto* tm = a->assertTiming()) {
                if (tm->WITHIN_KW()) {
                    mode = "within";
                    within_ms = evalDurationMs(tm->durationVal());
                } else if (tm->HOLD_KW()) {
                    mode = "hold";
                    hold_ms = evalDurationMs(tm->durationVal());
                }
            }
            int64_t ext_obs_ms = 0;
            if (auto* ob = a->observeClause()) {
                ext_obs_ms = evalDurationMs(ob->durationVal());
            }
            std::string custom = a->STRING() ? expandParamsInText(unquoteAndUnescape(a->STRING()->getText()), line, col) : "";

            out = {
                {"_line", line},
                {"_col", col},
                {"step_id", step_id},
                {"assertion_id", step_id},
                {"name", custom.empty() ? ("断言 " + cond_text) : custom},
                {"node_name", node_name},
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
            if (ext_obs_ms > 0) {
                out["extended_observe_ms"] = ext_obs_ms;
            }
            if (!rebound_params.empty() && validate_drms) {
                withMaskedReboundParams([&]() {
                    nlohmann::json raw_ctree = buildConditionTree(a->conditionExpr());
                    if (!findReboundParamsInJson(raw_ctree, rebound_params).empty()) {
                        out["_raw_condition_tree"] = raw_ctree;
                        out["_raw_condition_text"] = formatConditionTree(raw_ctree);
                        nlohmann::json raw_first_leaf = extractFirstCompareLeaf(raw_ctree);
                        std::string raw_leaf_path = raw_first_leaf.value("path", "");
                        if (!findReboundParamsInStr(raw_leaf_path, rebound_params).empty()) {
                            out["_raw_path"] = raw_leaf_path;
                        }
                    }
                });
            }
        }
        attachTimeWindow(out, tw_ctx);
        return out;
    };

    int auto_if_seq = 1;
    int auto_watch_seq = 1;

    std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::StageItemContext*)> compileStageItem;
    std::function<nlohmann::json(thesis_dsl::TestFlowDSLParser::IfBlockContext*)> compileIfBlock;

    compileIfBlock = [&](thesis_dsl::TestFlowDSLParser::IfBlockContext* if_ctx) -> nlohmann::json {
        auto [ln, col] = ctxLoc(if_ctx);
        std::string sid = if_ctx->stepId() ? if_ctx->stepId()->getText()
                                           : ("IF_" + std::to_string(auto_if_seq++));
        nlohmann::json ctree = buildConditionTree(if_ctx->conditionExpr());
        nlohmann::json first_leaf = extractFirstCompareLeaf(ctree);
        std::string cond_text = formatConditionTree(ctree);
        std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(first_leaf.value("path", ""));

        nlohmann::json then_items = nlohmann::json::array();
        for (auto* sub : if_ctx->stageItem()) {
            then_items.push_back(compileStageItem(sub));
        }

        nlohmann::json else_items = nlohmann::json::array();
        if (auto* ec = if_ctx->elseClause()) {
            if (ec->ifBlock()) {
                else_items.push_back(compileIfBlock(ec->ifBlock()));
            } else {
                for (auto* sub : ec->stageItem()) {
                    else_items.push_back(compileStageItem(sub));
                }
            }
        }

        nlohmann::json if_obj = {
            {"_line", ln},
            {"_col", col},
            {"step_id", sid},
            {"name", "如果 (" + cond_text + ")"},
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
        if (!rebound_params.empty()) {
            withMaskedReboundParams([&]() {
                nlohmann::json raw_ctree = buildConditionTree(if_ctx->conditionExpr());
                if (!findReboundParamsInJson(raw_ctree, rebound_params).empty()) {
                    if_obj["_raw_condition_tree"] = raw_ctree;
                    if_obj["_raw_condition_text"] = formatConditionTree(raw_ctree);
                    nlohmann::json raw_first_leaf = extractFirstCompareLeaf(raw_ctree);
                    std::string raw_leaf_path = raw_first_leaf.value("path", "");
                    if (!findReboundParamsInStr(raw_leaf_path, rebound_params).empty()) {
                        if_obj["_raw_path"] = raw_leaf_path;
                    }
                }
            });
            finalizeBoundRebindParams(if_obj);
        }
        return if_obj;
    };

    auto compileTargetStepOrBatch = [&](int ln,
                                        int col,
                                        const std::string& sid,
                                        thesis_dsl::TestFlowDSLParser::BracketTargetContext* bt,
                                        const std::vector<thesis_dsl::TestFlowDSLParser::TimeWindowClauseContext*>& tw_list,
                                        const std::vector<thesis_dsl::TestFlowDSLParser::StepModifierContext*>& mods,
                                        thesis_dsl::TestFlowDSLParser::ActionBodyContext* act) -> nlohmann::json {
        auto* tw_ctx = tw_list.empty() ? nullptr : tw_list.back();
        std::vector<std::string> raw_tokens;
        auto targets = bt ? resolveNodeRefList(bt->nodeRef(), &raw_tokens)
                          : std::vector<ResolvedTargetMember>{{"", "", ""}};
        if (targets.empty()) {
            targets.push_back({"", "", ""});
        }

        auto runScopedCompile = [&](const std::string& branch_sid,
                                    const std::string& member_node,
                                    const std::string& list_param_name,
                                    const std::string& raw_node_ref,
                                    bool is_template) -> nlohmann::json {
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
                if (param_table.find("SELF_NODE") == param_table.end() || !list_param_name.empty() || targets.size() >= 2) {
                    setTempParam("SELF_NODE", member_node);
                }
            }

            nlohmann::json step_obj = compileActionBody(ln, col, branch_sid, member_node, tw_ctx, act, !is_template);
            attachStepModifiers(step_obj, mods, !is_template);

            for (const auto& [k, bk] : backups) {
                if (bk.existed) {
                    param_table[k] = bk.old_val;
                } else {
                    param_table.erase(k);
                }
            }

            if (!is_template && !rebound_params.empty()) {
                if (!raw_node_ref.empty() && !findReboundParamsInStr(raw_node_ref, rebound_params).empty()) {
                    step_obj["_raw_node_ref"] = raw_node_ref;
                }
                finalizeBoundRebindParams(step_obj);
            }
            return step_obj;
        };

        if (targets.size() == 1) {
            const auto& single = targets.front();
            const std::string raw_node_tok = !raw_tokens.empty() ? raw_tokens.front() : single.raw_ref;
            return runScopedCompile(sid, single.node_name, single.list_param_name, raw_node_tok, false);
        }

        // Expand N >= 2 target nodes into a parallel batch item
        std::ostringstream raw_target_oss;
        raw_target_oss << "[";
        for (std::size_t i = 0; i < raw_tokens.size(); ++i) {
            if (i > 0) raw_target_oss << ", ";
            raw_target_oss << formatNodeOrIdentToken(raw_tokens[i]);
        }
        raw_target_oss << "]";
        const std::string raw_target_str = raw_target_oss.str();

        std::string common_list_param;
        for (const auto& t : targets) {
            if (!t.list_param_name.empty()) {
                common_list_param = t.list_param_name;
                break;
            }
        }

        nlohmann::json tpl_step = runScopedCompile(sid, common_list_param.empty() ? "${SELF_NODE}" : ("${" + common_list_param + "}"),
                                                   common_list_param, "", true);
        tpl_step.erase("_line");
        tpl_step.erase("_col");

        nlohmann::json branches = nlohmann::json::array();
        for (std::size_t idx = 0; idx < targets.size(); ++idx) {
            const auto& m = targets[idx];
            const std::string b_sid = sid + "__" + std::to_string(idx + 1);
            const std::string branch_raw_ref = m.list_param_name.empty() ? m.raw_ref : "";
            branches.push_back(runScopedCompile(b_sid, m.node_name, m.list_param_name, branch_raw_ref, false));
        }

        nlohmann::json par_item = {
            {"_line", ln},
            {"_col", col},
            {"step_id", sid},
            {"name", tpl_step.value("name", "批量并发 " + sid)},
            {"type", "parallel"},
            {"expanded_from_list", true},
            {"raw_target", raw_target_str},
            {"list_template", tpl_step},
            {"branches", std::move(branches)}
        };
        attachStepModifiers(par_item, mods);
        finalizeBoundRebindParams(par_item);
        return par_item;
    };

    compileStageItem = [&](thesis_dsl::TestFlowDSLParser::StageItemContext* item_ctx) -> nlohmann::json {
        if (auto* st = item_ctx->stepStmt()) {
            auto [ln, col] = ctxLoc(st);
            std::string sid = st->stepId()->getText();
            return compileTargetStepOrBatch(ln, col, sid, st->bracketTarget(),
                                            st->timeWindowClause(), st->stepModifier(), st->actionBody());
        }
        if (auto* par = item_ctx->parallelBlock()) {
            auto [ln, col] = ctxLoc(par);
            std::string pid = par->stepId()->getText();
            std::string pname = par->STRING()
                ? expandParamsInText(unquoteAndUnescape(par->STRING()->getText()), ln, col)
                : ("并发块 " + pid);
            nlohmann::json branches = nlohmann::json::array();
            int sub_idx = 1;
            auto appendBranchOrFlatten = [&](nlohmann::json compiled_br) {
                if (compiled_br.value("type", "") == "parallel" &&
                    compiled_br.value("expanded_from_list", false) &&
                    compiled_br.contains("branches") && compiled_br["branches"].is_array()) {
                    for (auto& sub_b : compiled_br["branches"]) {
                        branches.push_back(std::move(sub_b));
                    }
                } else {
                    branches.push_back(std::move(compiled_br));
                }
            };
            for (auto* pi : par->parallelItem()) {
                if (auto* st = pi->stepStmt()) {
                    auto [bln, bcol] = ctxLoc(st);
                    std::string bid = st->stepId()->getText();
                    appendBranchOrFlatten(compileTargetStepOrBatch(
                        bln, bcol, bid, st->bracketTarget(),
                        st->timeWindowClause(), st->stepModifier(), st->actionBody()));
                } else if (auto* lb = pi->legacyBranchStmt()) {
                    auto [bln, bcol] = ctxLoc(lb);
                    std::string bid = pid + "_" + std::to_string(sub_idx++);
                    appendBranchOrFlatten(compileTargetStepOrBatch(
                        bln, bcol, bid, lb->bracketTarget(),
                        lb->timeWindowClause(), lb->stepModifier(), lb->actionBody()));
                }
            }
            for (auto* lb : par->legacyBranchStmt()) {
                auto [bln, bcol] = ctxLoc(lb);
                std::string bid = pid + "_" + std::to_string(sub_idx++);
                appendBranchOrFlatten(compileTargetStepOrBatch(
                    bln, bcol, bid, lb->bracketTarget(),
                    lb->timeWindowClause(), lb->stepModifier(), lb->actionBody()));
            }
            nlohmann::json par_obj = {
                {"_line", ln},
                {"_col", col},
                {"step_id", pid},
                {"name", pname},
                {"type", "parallel"},
                {"branches", std::move(branches)}
            };
            if (!par->durationVal().empty()) {
                par_obj["sync_tolerance_ms"] = evalDurationMs(par->durationVal().back());
            }
            attachStepModifiers(par_obj, par->stepModifier());
            finalizeBoundRebindParams(par_obj);
            return par_obj;
        }
        if (auto* if_ctx = item_ctx->ifBlock()) {
            return compileIfBlock(if_ctx);
        }
        return nlohmann::json::object();
    };

    nlohmann::json stages = {
        {"环境准备", nlohmann::json::array()},
        {"测试执行", nlohmann::json::array()},
        {"环境清理", nlohmann::json::array()}
    };
    nlohmann::json stage_budgets = nlohmann::json::object();
    nlohmann::json sampling_rules = nlohmann::json::array();
    nlohmann::json table_subscriptions = {
        {"环境准备", nlohmann::json::array()},
        {"测试执行", nlohmann::json::array()},
        {"环境清理", nlohmann::json::array()}
    };
    nlohmann::json event_watchers = nlohmann::json::array();
    nlohmann::json rebind_rules = nlohmann::json::array();

    for (auto* sb : script_ctx->stageBlock()) {
        std::string stg = sb->stageName()->getText();
        if (sb->BUDGET_KW() && sb->durationVal()) {
            stage_budgets[stg] = evalDurationMs(sb->durationVal());
        }
        for (auto* el : sb->stageElement()) {
            if (auto* sd = el->sampleDecl()) {
                auto [ln, col] = ctxLoc(sd);
                std::vector<std::string> raw_sample_nodes;
                std::vector<std::string> nodes;
                for (const auto& m : resolveNodeRefList(sd->nodeList()->nodeRef(), &raw_sample_nodes)) {
                    nodes.push_back(m.node_name);
                }
                int64_t iv = evalDurationMs(sd->durationVal());
                nlohmann::json paths = nlohmann::json::array();
                for (auto* rp : sd->RESOURCE_PATH()) {
                    paths.push_back(expandParamsInText(rp->getText(), ln, col));
                }
                nlohmann::json sr_obj = {
                    {"_line", ln},
                    {"_col", col},
                    {"stage", stg},
                    {"nodes", nodes},
                    {"interval_ms", iv},
                    {"paths", std::move(paths)}
                };
                if (!rebound_params.empty()) {
                    nlohmann::json masked_nodes = nlohmann::json::array();
                    nlohmann::json masked_paths = nlohmann::json::array();
                    withMaskedReboundParams([&]() {
                        for (const auto& m : resolveNodeRefList(sd->nodeList()->nodeRef())) {
                            masked_nodes.push_back(m.node_name);
                        }
                        for (auto* rp : sd->RESOURCE_PATH()) {
                            masked_paths.push_back(expandParamsInText(rp->getText(), ln, col));
                        }
                    });
                    std::set<std::string> sr_bound;
                    for (const auto& rn : raw_sample_nodes) {
                        collectReferencedReboundParamsInStr(rn, rebound_params, sr_bound);
                    }
                    collectReferencedReboundParamsInJson(masked_nodes, rebound_params, sr_bound);
                    collectReferencedReboundParamsInJson(masked_paths, rebound_params, sr_bound);
                    if (!sr_bound.empty()) {
                        nlohmann::json b_arr = nlohmann::json::array();
                        for (const auto& p : sr_bound) b_arr.push_back(p);
                        sr_obj["_bound_rebind_params"] = std::move(b_arr);
                        sr_obj["_raw_nodes"] = std::move(masked_nodes);
                        sr_obj["_raw_paths"] = std::move(masked_paths);
                    }
                }
                sampling_rules.push_back(std::move(sr_obj));
            } else if (auto* sub = el->tableSubscribeDecl()) {
                auto [ln, col] = ctxLoc(sub);
                std::string sub_id = sub->stepId()->getText();
                std::vector<std::string> raw_nodes;
                auto resolved_members = resolveNodeRefList(sub->nodeList()->nodeRef(), &raw_nodes);
                std::vector<std::string> nodes;
                for (const auto& m : resolved_members) {
                    nodes.push_back(m.node_name);
                }

                std::string raw_table_path = sub->pathExpr()->STRING()
                    ? unquoteAndUnescape(sub->pathExpr()->STRING()->getText())
                    : sub->pathExpr()->getText();

                nlohmann::json per_node_paths = nlohmann::json::object();
                std::string first_resolved_path;
                for (const auto& m : resolved_members) {
                    bool had_lp = false;
                    nlohmann::json old_lp;
                    if (!m.list_param_name.empty()) {
                        auto it = param_table.find(m.list_param_name);
                        if (it != param_table.end()) {
                            had_lp = true;
                            old_lp = it->second;
                        }
                        param_table[m.list_param_name] = m.node_name;
                    }
                    bool had_self = (param_table.find("SELF_NODE") != param_table.end());
                    nlohmann::json old_self = had_self ? param_table["SELF_NODE"] : nlohmann::json(nullptr);
                    param_table["SELF_NODE"] = m.node_name;

                    std::string rpath = evalPathExpr(sub->pathExpr());
                    per_node_paths[m.node_name] = rpath;
                    if (first_resolved_path.empty()) first_resolved_path = rpath;

                    if (!m.list_param_name.empty()) {
                        if (had_lp) param_table[m.list_param_name] = old_lp;
                        else param_table.erase(m.list_param_name);
                    }
                    if (had_self) param_table["SELF_NODE"] = old_self;
                    else param_table.erase("SELF_NODE");
                }
                if (first_resolved_path.empty()) {
                    first_resolved_path = evalPathExpr(sub->pathExpr());
                }

                int64_t lead_ms = 0;
                std::string anchor_step_id;
                int64_t cover_ms = 0;
                int64_t poll_interval_ms = 100;
                int64_t setup_budget_ms = 200;
                nlohmann::json stop_ctree = nlohmann::json::object();
                std::string stop_ctext;
                thesis_dsl::TestFlowDSLParser::TimeWindowClauseContext* sub_tw = nullptr;
                thesis_dsl::TestFlowDSLParser::ConditionExprContext* stop_cond_ctx = nullptr;

                for (auto* cl : sub->tableSubscribeClause()) {
                    if (cl->timeWindowClause()) {
                        sub_tw = cl->timeWindowClause();
                    } else if (cl->LEAD_KW()) {
                        lead_ms = evalDurationMs(cl->durationVal());
                        if (cl->stepId()) anchor_step_id = cl->stepId()->getText();
                    } else if (cl->COVER_KW()) {
                        cover_ms = evalDurationMs(cl->durationVal());
                    } else if (cl->PERIOD_KW()) {
                        poll_interval_ms = evalDurationMs(cl->durationVal());
                    } else if (cl->BUDGET_KW()) {
                        setup_budget_ms = evalDurationMs(cl->durationVal());
                    } else if (cl->UNTIL_COND_KW() && cl->conditionExpr()) {
                        stop_cond_ctx = cl->conditionExpr();
                        stop_ctree = buildConditionTree(stop_cond_ctx);
                        stop_ctext = formatConditionTree(stop_ctree);
                    }
                }

                nlohmann::json sub_obj = {
                    {"_line", ln},
                    {"_col", col},
                    {"line", ln},
                    {"column", col},
                    {"sub_id", sub_id},
                    {"stage", stg},
                    {"nodes", nodes},
                    {"raw_nodes", raw_nodes},
                    {"table_path", first_resolved_path},
                    {"raw_table_path", raw_table_path},
                    {"per_node_paths", std::move(per_node_paths)},
                    {"lead_ms", lead_ms},
                    {"anchor_step_id", anchor_step_id},
                    {"cover_ms", cover_ms},
                    {"poll_interval_ms", poll_interval_ms},
                    {"setup_budget_ms", setup_budget_ms},
                    {"stop_condition_tree", std::move(stop_ctree)},
                    {"stop_condition_text", stop_ctext}
                };
                attachTimeWindow(sub_obj, sub_tw);
                if (!rebound_params.empty()) {
                    if (stop_cond_ctx) {
                        withMaskedReboundParams([&]() {
                            nlohmann::json raw_stop_ctree = buildConditionTree(stop_cond_ctx);
                            if (!findReboundParamsInJson(raw_stop_ctree, rebound_params).empty()) {
                                sub_obj["_raw_stop_condition_tree"] = raw_stop_ctree;
                                sub_obj["_raw_stop_condition_text"] = formatConditionTree(raw_stop_ctree);
                            }
                        });
                    }
                    finalizeBoundRebindParams(sub_obj, {"raw_nodes", "raw_table_path"});
                }
                table_subscriptions[stg].push_back(std::move(sub_obj));
            } else if (auto* rb = el->rebindDecl()) {
                auto [ln, col] = ctxLoc(rb);
                std::string rule_id = rb->stepId()->getText();
                const auto all_conds = rb->conditionExpr();
                nlohmann::json trig_tree = !all_conds.empty()
                    ? buildConditionTree(all_conds[0])
                    : nlohmann::json::object();
                std::string trig_text = formatConditionTree(trig_tree);
                std::string target_param = rb->IDENT()->getText();
                std::string source_query = evalPathExpr(rb->pathExpr());

                // Preserve ${target_param} as a runtime placeholder inside readiness_checks
                bool had_tp = (param_table.find(target_param) != param_table.end());
                nlohmann::json old_tp = had_tp ? param_table[target_param] : nlohmann::json(nullptr);
                param_table[target_param] = "${" + target_param + "}";

                nlohmann::json readiness_checks = nlohmann::json::array();
                for (std::size_t ci = 1; ci < all_conds.size(); ++ci) {
                    nlohmann::json rc_tree = buildConditionTree(all_conds[ci]);
                    readiness_checks.push_back({
                        {"condition_tree", rc_tree},
                        {"condition_text", formatConditionTree(rc_tree)}
                    });
                }

                if (had_tp) {
                    param_table[target_param] = old_tp;
                } else {
                    param_table.erase(target_param);
                }

                rebind_rules.push_back({
                    {"_line", ln},
                    {"_col", col},
                    {"line", ln},
                    {"column", col},
                    {"rule_id", rule_id},
                    {"stage", stg},
                    {"trigger_condition_tree", std::move(trig_tree)},
                    {"trigger_condition_text", trig_text},
                    {"target_param", target_param},
                    {"source_query", source_query},
                    {"readiness_checks", std::move(readiness_checks)}
                });
            } else if (auto* ew = el->eventWatcherDecl()) {
                auto [ln, col] = ctxLoc(ew);
                std::string wid = ew->stepId() ? ew->stepId()->getText()
                                               : ("WATCH_" + std::to_string(auto_watch_seq++));
                nlohmann::json ctree = buildConditionTree(ew->conditionExpr());
                nlohmann::json first_leaf = extractFirstCompareLeaf(ctree);
                std::string cond_text = formatConditionTree(ctree);
                int64_t delay_ms = ew->durationVal() ? evalDurationMs(ew->durationVal()) : 0;

                nlohmann::json raw_ew_ctree = nlohmann::json::object();
                nlohmann::json raw_ew_first_leaf = nlohmann::json::object();
                if (!rebound_params.empty()) {
                    withMaskedReboundParams([&]() {
                        raw_ew_ctree = buildConditionTree(ew->conditionExpr());
                        raw_ew_first_leaf = extractFirstCompareLeaf(raw_ew_ctree);
                    });
                }

                nlohmann::json actions = nlohmann::json::array();
                if (ew->actionBody()) {
                    if (ew->bracketTarget()) {
                        nlohmann::json act_item = compileTargetStepOrBatch(
                            ln, col, wid + "_ACT", ew->bracketTarget(), {}, {}, ew->actionBody());
                        actions.push_back(std::move(act_item));
                    } else {
                        std::string nn;
                        std::string raw_nn;
                        if (ew->actionBody()->drmsAction() || ew->actionBody()->waitAction()) {
                            nn = AssertionEvaluator::extractOwnerNodeFromPath(first_leaf.value("path", ""));
                            if (!rebound_params.empty()) {
                                raw_nn = AssertionEvaluator::extractOwnerNodeFromPath(
                                    raw_ew_first_leaf.value("path", ""));
                            }
                        }
                        nlohmann::json act_item = compileActionBody(ln, col, wid + "_ACT", nn, nullptr, ew->actionBody());
                        if (nn.empty()) {
                            std::string inferred = AssertionEvaluator::extractOwnerNodeFromPath(act_item.value("path", ""));
                            if (!inferred.empty()) {
                                act_item["node_name"] = inferred;
                            }
                            if (!rebound_params.empty() && act_item.contains("_raw_path") &&
                                act_item["_raw_path"].is_string()) {
                                raw_nn = AssertionEvaluator::extractOwnerNodeFromPath(
                                    act_item["_raw_path"].get<std::string>());
                            }
                        }
                        if (!rebound_params.empty()) {
                            if (!raw_nn.empty() && !findReboundParamsInStr(raw_nn, rebound_params).empty()) {
                                act_item["_raw_node_ref"] = raw_nn;
                            }
                            finalizeBoundRebindParams(act_item);
                        }
                        actions.push_back(std::move(act_item));
                    }
                } else {
                    for (auto* si : ew->stageItem()) {
                        actions.push_back(compileStageItem(si));
                    }
                }
                nlohmann::json ew_obj = {
                    {"_line", ln},
                    {"_col", col},
                    {"watcher_id", wid},
                    {"stage", stg},
                    {"condition_tree", ctree},
                    {"condition_text", cond_text},
                    {"path", first_leaf.value("path", "")},
                    {"op", first_leaf.value("op", "==")},
                    {"expected", first_leaf.value("expected", nlohmann::json(true))},
                    {"delay_ms", delay_ms},
                    {"max_triggers", 1},
                    {"actions", std::move(actions)}
                };
                if (!rebound_params.empty() && !findReboundParamsInJson(raw_ew_ctree, rebound_params).empty()) {
                    ew_obj["_raw_condition_tree"] = raw_ew_ctree;
                    ew_obj["_raw_condition_text"] = formatConditionTree(raw_ew_ctree);
                    std::string raw_leaf_path = raw_ew_first_leaf.value("path", "");
                    if (!findReboundParamsInStr(raw_leaf_path, rebound_params).empty()) {
                        ew_obj["_raw_path"] = raw_leaf_path;
                    }
                    finalizeBoundRebindParams(ew_obj);
                }
                event_watchers.push_back(std::move(ew_obj));
            } else if (auto* si = el->stageItem()) {
                stages[stg].push_back(compileStageItem(si));
            }
        }
    }

    res.spec = {
        {"case_name", case_name},
        {"parameters", std::move(param_list)},
        {"stage_budgets", std::move(stage_budgets)},
        {"sampling_rules", std::move(sampling_rules)},
        {"table_subscriptions", std::move(table_subscriptions)},
        {"event_watchers", std::move(event_watchers)},
        {"rebind_rules", std::move(rebind_rules)},
        {"stages", std::move(stages)}
    };

    // Run pre-test SemanticChecker (node existence, resource tree path permissions, fault duration bounds, unique IDs)
    if (!SemanticChecker::validate(res.spec, global_tree, res.diagnostics)) {
        res.ok = false;
    }

    // Run static STN temporal constraint solver & same-host concurrent subtree lock scan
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
            const std::string itype = item.value("type", "step");
            const std::string sid = item.value("step_id", "S");

            if (itype == "parallel" && item.contains("branches") && item["branches"].is_array() &&
                !item["branches"].empty()) {
                const auto& branches = item["branches"];
                const std::size_t n = branches.size();
                const double spacing = (depth > 0) ? 175.0 : 220.0;
                const double start_x = center_x - spacing * static_cast<double>(n - 1) / 2.0;
                nlohmann::json par_meta = nlohmann::json::object();
                for (const char* mk : {"sync_tolerance_ms", "test_item", "optional", "side_effect",
                                       "pair_id", "gate_condition_tree", "gate_condition_text",
                                       "_raw_gate_condition_tree", "_raw_gate_condition_text",
                                       "_bound_rebind_params",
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
                    std::string bkind = "step";
                    if (br.value("type", "step") == "assertion") bkind = "assertion";
                    else if (br.value("category", "") == "fault") bkind = "fault";
                    else if (br.value("action", "") == "wait" || br.value("action", "") == "wait_until") bkind = "wait";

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

            std::string kind = "step";
            if (itype == "assertion") kind = "assertion";
            else if (item.value("category", "") == "fault") kind = "fault";
            else if (item.value("action", "") == "wait" || item.value("action", "") == "wait_until") kind = "wait";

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

    const std::vector<std::string> stage_order = {"环境准备", "测试执行", "环境清理"};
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
        {"parameters", spec.value("parameters", nlohmann::json::array())},
        {"stage_budgets", spec.value("stage_budgets", nlohmann::json::object())},
        {"sampling_rules", spec.value("sampling_rules", nlohmann::json::array())},
        {"table_subscriptions", spec.value("table_subscriptions", nlohmann::json::object())},
        {"event_watchers", spec.value("event_watchers", nlohmann::json::array())},
        {"rebind_rules", spec.value("rebind_rules", nlohmann::json::array())},
        {"nodes", std::move(nodes)},
        {"edges", std::move(edges)}
    };
}

CompileResult ScriptCompiler::flowGraphToDsl(const nlohmann::json& flow_graph,
                                             const GlobalResourceTree* global_tree) {
    std::ostringstream dsl;
    const std::string case_name = flow_graph.value("case_name", "未命名测试用例");
    dsl << "# 自动由可视化流程图生成的正式测试流程脚本 (.tdsl)\n";
    dsl << "用例 \"" << escapeDslString(case_name) << "\"\n";

    std::unordered_set<std::string> non_string_params;
    std::unordered_map<std::string, nlohmann::json> fg_param_map;
    if (flow_graph.contains("parameters") && flow_graph["parameters"].is_array() &&
        !flow_graph["parameters"].empty()) {
        for (const auto& p : flow_graph["parameters"]) {
            std::string pname = p.value("name", "");
            if (!pname.empty() && p.contains("value")) {
                dsl << "参数 " << pname << " = " << formatDslLiteral(p["value"]) << "\n";
                fg_param_map[pname] = p["value"];
                if (!p["value"].is_string()) {
                    non_string_params.insert(pname);
                }
            }
        }
    }
    dsl << "\n";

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
        return expandStrWithFgParams(s[raw_key].get<std::string>()) ==
               s[expanded_key].get<std::string>();
    };

    auto shouldUseRawJson = [&](const nlohmann::json& s,
                                const char* raw_key,
                                const char* expanded_key) -> bool {
        if (!s.contains(raw_key)) return false;
        if (fg_param_map.empty() || !s.contains(expanded_key)) return true;
        return expandJsonWithFgParams(s[raw_key]) == s[expanded_key];
    };

    auto formatTimeWindow = [](const nlohmann::json& s) -> std::string {
        if (!s.contains("time_window") || !s["time_window"].is_object()) return "";
        const auto& tw = s["time_window"];
        std::ostringstream oss;
        oss << "时间窗口 [" << tw.value("at_least_ms", 0) << "ms, "
            << tw.value("at_most_ms", 0) << "ms]";
        std::string ref_id = tw.value("after_step_id", "");
        if (!ref_id.empty()) oss << " 相对 " << ref_id;
        oss << " ";
        return oss.str();
    };

    auto formatStepActionOnly = [&](const nlohmann::json& s) -> std::string {
        std::ostringstream ln;
        const std::string itype = s.value("type", "step");

        if (itype == "assertion") {
            const bool prefer_cond_text = s.contains("_prefer_condition_text") &&
                                          s["_prefer_condition_text"].is_boolean() &&
                                          s["_prefer_condition_text"].get<bool>();
            std::string cond_str;
            if (!prefer_cond_text && s.contains("_raw_condition_tree") &&
                s["_raw_condition_tree"].is_object() && !s["_raw_condition_tree"].empty()) {
                cond_str = formatConditionTreeWithParamTypes(s["_raw_condition_tree"], non_string_params);
            } else if (!prefer_cond_text && s.contains("_raw_condition_text") &&
                       s["_raw_condition_text"].is_string() &&
                       !s["_raw_condition_text"].get<std::string>().empty()) {
                cond_str = s["_raw_condition_text"].get<std::string>();
            } else if (s.contains("condition_tree") && s["condition_tree"].is_object() &&
                       !s["condition_tree"].empty() && !prefer_cond_text) {
                cond_str = formatConditionTree(s["condition_tree"]);
            } else if (s.contains("condition_text") && s["condition_text"].is_string() &&
                       !s["condition_text"].get<std::string>().empty()) {
                cond_str = s["condition_text"].get<std::string>();
            } else {
                const std::string eff_path =
                    (s.contains("_raw_path") && s["_raw_path"].is_string() &&
                     !s["_raw_path"].get<std::string>().empty())
                        ? s["_raw_path"].get<std::string>()
                        : s.value("path", "");
                std::string op = s.value("op", "==");
                if (op == "abs_diff_le" && s.contains("expected") && s["expected"].is_object()) {
                    cond_str = eff_path + " 误差<= " +
                               s["expected"].value("ref_path", "") + ":" +
                               std::to_string(s["expected"].value("tolerance", 25.0));
                } else {
                    cond_str = eff_path + " " + op + " " +
                               (s.contains("expected") ? formatDslLiteral(s["expected"]) : "true");
                }
            }
            ln << "断言 " << cond_str;
            std::string mode = s.value("mode", "immediate");
            if (mode == "within") ln << " 限时 " << s.value("within_ms", 5000) << "ms";
            else if (mode == "hold") ln << " 保持 " << s.value("hold_ms", 2000) << "ms";
            if (s.value("extended_observe_ms", 0) > 0) {
                ln << " 扩展观察 " << s.value("extended_observe_ms", 0) << "ms";
            }
            return ln.str();
        }

        const std::string eff_drms_stmt =
            shouldUseRawStr(s, "_raw_drms_statement", "drms_statement")
                ? s["_raw_drms_statement"].get<std::string>()
                : s.value("drms_statement", "");
        if (!eff_drms_stmt.empty()) {
            ln << "DRMS语句 \"" << escapeDslString(eff_drms_stmt) << "\"";
            return ln.str();
        }

        const std::string action = s.value("action", "command");
        if (action == "wait") {
            ln << "等待 " << s.value("duration_ms", 1000) << "ms";
            return ln.str();
        }
        if (action == "wait_until") {
            const std::string p_tok = shouldUseRawStr(s, "_raw_path", "path")
                ? formatPathToken(s["_raw_path"].get<std::string>())
                : s.value("path", "");
            const std::string exp_tok = shouldUseRawJson(s, "_raw_expected", "expected")
                ? formatDslLiteralWithParamTypes(s["_raw_expected"], non_string_params)
                : (s.contains("expected") ? formatDslLiteral(s["expected"]) : "1");
            ln << "等待直到 " << p_tok << " "
               << s.value("op", "==") << " "
               << exp_tok
               << " 超时 " << s.value("timeout_ms", 10000) << "ms";
            return ln.str();
        }

        const std::string kw = (s.value("category", "") == "fault") ? "注入故障" : "调用";
        const std::string p_tok = shouldUseRawStr(s, "_raw_path", "path")
            ? formatPathToken(s["_raw_path"].get<std::string>())
            : s.value("path", "");
        const std::string args_tok =
            (s.contains("_raw_args") && s["_raw_args"].is_object() &&
             shouldUseRawJson(s, "_raw_args", "args"))
                ? formatDslJsonWithParamTypes(s["_raw_args"], non_string_params)
                : s.value("args", nlohmann::json::object()).dump();
        ln << kw << " " << p_tok << " " << args_tok;
        return ln.str();
    };

    auto formatStepModifiers = [&](const nlohmann::json& s) -> std::string {
        if (!s.is_object()) return "";
        std::ostringstream oss;
        if (s.contains("test_item") && s["test_item"].is_string() && !s["test_item"].get<std::string>().empty()) {
            oss << " 测试项 \"" << escapeDslString(s["test_item"].get<std::string>()) << "\"";
        }
        if (s.value("optional", false)) {
            oss << " 可选";
        }
        if (s.contains("side_effect") && s["side_effect"].is_string() && !s["side_effect"].get<std::string>().empty()) {
            oss << " 副作用 " << formatNodeOrIdentToken(s["side_effect"].get<std::string>());
        }
        if (s.contains("pair_id") && s["pair_id"].is_string() && !s["pair_id"].get<std::string>().empty()) {
            oss << " 配对 \"" << escapeDslString(s["pair_id"].get<std::string>()) << "\"";
        }
        if (s.contains("_raw_gate_condition_tree") && s["_raw_gate_condition_tree"].is_object() &&
            !s["_raw_gate_condition_tree"].empty()) {
            oss << " 门控 (" << formatConditionTreeWithParamTypes(s["_raw_gate_condition_tree"], non_string_params) << ")";
        } else if (s.contains("_raw_gate_condition_text") && s["_raw_gate_condition_text"].is_string() &&
                   !s["_raw_gate_condition_text"].get<std::string>().empty()) {
            oss << " 门控 (" << s["_raw_gate_condition_text"].get<std::string>() << ")";
        } else if (s.contains("gate_condition_tree") && s["gate_condition_tree"].is_object() &&
                   !s["gate_condition_tree"].empty()) {
            oss << " 门控 (" << formatConditionTree(s["gate_condition_tree"]) << ")";
        } else if (s.contains("gate_condition_text") && s["gate_condition_text"].is_string() &&
                   !s["gate_condition_text"].get<std::string>().empty()) {
            oss << " 门控 (" << s["gate_condition_text"].get<std::string>() << ")";
        }
        return oss.str();
    };

    auto formatStepLine = [&](const nlohmann::json& s, int indent_spaces) -> std::string {
        std::string pad(static_cast<std::size_t>(indent_spaces), ' ');
        std::string sid = (s.contains("step_id") && s["step_id"].is_string()) ? s["step_id"].get<std::string>() : "";
        if (sid.empty()) sid = "S1";
        std::string node_tok;
        if (shouldUseRawStr(s, "_raw_node_ref", "node_name")) {
            node_tok = formatNodeOrIdentToken(s["_raw_node_ref"].get<std::string>());
        } else {
            std::string node = (s.contains("node_name") && s["node_name"].is_string()) ? s["node_name"].get<std::string>() : "";
            if (node.empty() && s.contains("path") && s["path"].is_string()) {
                node = AssertionEvaluator::extractOwnerNodeFromPath(s["path"].get<std::string>());
            }
            if (node.empty()) {
                if (global_tree) {
                    auto configured = global_tree->listConfiguredNodeNames();
                    if (!configured.empty()) node = configured.front();
                }
                if (node.empty()) node = "node_1";
            }
            node_tok = node;
        }
        return pad + "步骤 " + sid + " [" + node_tok + "] " + formatTimeWindow(s) +
               formatStepActionOnly(s) + formatStepModifiers(s);
    };

    const auto stage_budgets = flow_graph.value("stage_budgets", nlohmann::json::object());
    const auto sampling_rules = flow_graph.value("sampling_rules", nlohmann::json::array());
    const auto table_subscriptions = flow_graph.value("table_subscriptions", nlohmann::json::object());
    const auto event_watchers = flow_graph.value("event_watchers", nlohmann::json::array());
    const auto rebind_rules = flow_graph.value("rebind_rules", nlohmann::json::array());
    const auto all_nodes = flow_graph.value("nodes", nlohmann::json::array());
    const std::vector<std::string> stage_order = {"环境准备", "测试执行", "环境清理"};

    for (const auto& stg : stage_order) {
        dsl << "阶段 " << stg;
        if (stage_budgets.is_object() && stage_budgets.contains(stg) && stage_budgets[stg].is_number()) {
            dsl << " 上限 " << stage_budgets[stg].get<int64_t>() << "ms";
        }
        dsl << " {\n";

        for (const auto& sr : sampling_rules) {
            if (sr.value("stage", "环境准备") != stg) continue;
            const auto& spaths = (sr.contains("_raw_paths") && sr["_raw_paths"].is_array() &&
                                  !sr["_raw_paths"].empty())
                ? sr["_raw_paths"]
                : (sr.contains("paths") ? sr["paths"] : nlohmann::json::array());
            if (spaths.empty()) continue;
            dsl << "  采样 [";
            const auto& snodes = (sr.contains("_raw_nodes") && sr["_raw_nodes"].is_array() &&
                                  !sr["_raw_nodes"].empty())
                ? sr["_raw_nodes"]
                : (sr.contains("nodes") ? sr["nodes"] : nlohmann::json::array());
            for (std::size_t i = 0; i < snodes.size(); ++i) {
                if (i > 0) dsl << ", ";
                dsl << formatNodeOrIdentToken(snodes[i].get<std::string>());
            }
            dsl << "] 周期 " << sr.value("interval_ms", 500) << "ms {\n";
            for (const auto& p : spaths) {
                dsl << "    " << p.get<std::string>() << "\n";
            }
            dsl << "  }\n";
        }

        if (table_subscriptions.is_object() && table_subscriptions.contains(stg) &&
            table_subscriptions[stg].is_array()) {
            for (const auto& sub : table_subscriptions[stg]) {
                if (!sub.is_object()) continue;
                dsl << "  订阅 " << sub.value("sub_id", "SUB_1") << " [";
                const auto rnodes = (sub.contains("raw_nodes") && sub["raw_nodes"].is_array() &&
                                     !sub["raw_nodes"].empty())
                    ? sub["raw_nodes"]
                    : sub.value("nodes", nlohmann::json::array());
                for (std::size_t ni = 0; ni < rnodes.size(); ++ni) {
                    if (ni > 0) dsl << ", ";
                    dsl << formatNodeOrIdentToken(rnodes[ni].get<std::string>());
                }
                std::string rtpath = sub.value("raw_table_path", "");
                if (rtpath.empty()) rtpath = sub.value("table_path", "/root/node_1/状态/数据表");
                dsl << "] " << formatPathToken(rtpath);

                if (sub.contains("time_window") && sub["time_window"].is_object()) {
                    std::string tws = formatTimeWindow(sub);
                    if (!tws.empty() && tws.back() == ' ') tws.pop_back();
                    dsl << " " << tws;
                }
                int64_t lead_ms = sub.value("lead_ms", int64_t{0});
                std::string anchor_id = sub.value("anchor_step_id", "");
                if (lead_ms > 0 || !anchor_id.empty()) {
                    dsl << " 提前量 " << lead_ms << "ms";
                    if (!anchor_id.empty()) dsl << " 相对 " << anchor_id;
                }
                if (sub.value("cover_ms", int64_t{0}) > 0) {
                    dsl << " 覆盖 " << sub.value("cover_ms", int64_t{0}) << "ms";
                }
                dsl << " 周期 " << sub.value("poll_interval_ms", int64_t{100}) << "ms";
                if (sub.value("setup_budget_ms", int64_t{200}) != 200) {
                    dsl << " 上限 " << sub.value("setup_budget_ms", int64_t{200}) << "ms";
                }
                if (sub.contains("_raw_stop_condition_tree") && sub["_raw_stop_condition_tree"].is_object() &&
                    !sub["_raw_stop_condition_tree"].empty()) {
                    dsl << " 收束直到 " << formatConditionTreeWithParamTypes(sub["_raw_stop_condition_tree"], non_string_params);
                } else if (sub.contains("_raw_stop_condition_text") && sub["_raw_stop_condition_text"].is_string() &&
                           !sub["_raw_stop_condition_text"].get<std::string>().empty()) {
                    dsl << " 收束直到 " << sub["_raw_stop_condition_text"].get<std::string>();
                } else if (sub.contains("stop_condition_tree") && sub["stop_condition_tree"].is_object() &&
                           !sub["stop_condition_tree"].empty()) {
                    dsl << " 收束直到 " << formatConditionTree(sub["stop_condition_tree"]);
                } else if (sub.contains("stop_condition_text") && sub["stop_condition_text"].is_string() &&
                           !sub["stop_condition_text"].get<std::string>().empty()) {
                    dsl << " 收束直到 " << sub["stop_condition_text"].get<std::string>();
                }
                dsl << "\n";
            }
        }

        if (rebind_rules.is_array()) {
            for (const auto& rb : rebind_rules) {
                if (!rb.is_object()) continue;
                if (rb.value("stage", "测试执行") != stg) continue;
                std::string rid = rb.value("rule_id", "RB_1");
                std::string trig_str;
                if (rb.contains("trigger_condition_tree") && rb["trigger_condition_tree"].is_object() &&
                    !rb["trigger_condition_tree"].empty()) {
                    trig_str = formatConditionTree(rb["trigger_condition_tree"]);
                } else {
                    trig_str = rb.value("trigger_condition_text", "");
                }
                dsl << "  重绑定 " << rid << " 当 (" << trig_str << ") 参数 "
                    << rb.value("target_param", "TARGET_NODE") << " = "
                    << formatPathToken(rb.value("source_query", ""));
                if (rb.contains("readiness_checks") && rb["readiness_checks"].is_array() &&
                    !rb["readiness_checks"].empty()) {
                    dsl << " 就绪核验 { ";
                    const auto& rcs = rb["readiness_checks"];
                    for (std::size_t ri = 0; ri < rcs.size(); ++ri) {
                        if (ri > 0) dsl << ", ";
                        const auto& rc = rcs[ri];
                        if (rc.is_object() && rc.contains("condition_tree") &&
                            rc["condition_tree"].is_object() && !rc["condition_tree"].empty()) {
                            dsl << formatConditionTree(rc["condition_tree"]);
                        } else if (rc.is_object()) {
                            dsl << rc.value("condition_text", "");
                        }
                    }
                    dsl << " }";
                }
                dsl << "\n";
            }
        }

        for (const auto& ew : event_watchers) {
            if (!ew.is_object()) continue;
            if (ew.value("stage", "测试执行") != stg) continue;
            std::string wid = (ew.contains("watcher_id") && ew["watcher_id"].is_string() &&
                               !ew["watcher_id"].get<std::string>().empty())
                ? ew["watcher_id"].get<std::string>()
                : "W1";
            const bool prefer_cond_text = ew.contains("_prefer_condition_text") &&
                                          ew["_prefer_condition_text"].is_boolean() &&
                                          ew["_prefer_condition_text"].get<bool>();
            std::string cstr;
            if (!prefer_cond_text && ew.contains("_raw_condition_tree") &&
                ew["_raw_condition_tree"].is_object() && !ew["_raw_condition_tree"].empty()) {
                cstr = formatConditionTreeWithParamTypes(ew["_raw_condition_tree"], non_string_params);
            } else if (!prefer_cond_text && ew.contains("_raw_condition_text") &&
                       ew["_raw_condition_text"].is_string() &&
                       !ew["_raw_condition_text"].get<std::string>().empty()) {
                cstr = ew["_raw_condition_text"].get<std::string>();
            } else if (ew.contains("condition_tree") && ew["condition_tree"].is_object() &&
                       !ew["condition_tree"].empty() && !prefer_cond_text) {
                cstr = formatConditionTree(ew["condition_tree"]);
            } else if (ew.contains("condition_text") && ew["condition_text"].is_string()) {
                cstr = ew["condition_text"].get<std::string>();
            }
            if (cstr.empty() && ew.contains("path") && ew["path"].is_string() &&
                !ew["path"].get<std::string>().empty()) {
                std::string op = (ew.contains("op") && ew["op"].is_string()) ? ew["op"].get<std::string>() : "==";
                if (op == "abs_diff_le" && ew.contains("expected") && ew["expected"].is_object()) {
                    cstr = ew["path"].get<std::string>() + " 误差<= " +
                           ew["expected"].value("ref_path", "") + ":" +
                           jsonScalarToPlainStr(ew["expected"].value("tolerance", 25.0));
                } else {
                    cstr = ew["path"].get<std::string>() + " " + op + " " +
                           (ew.contains("expected") ? formatDslLiteral(ew["expected"]) : "1");
                }
            }
            dsl << "  当 " << wid << " (" << cstr << ")";
            int64_t delay_ms = (ew.contains("delay_ms") && ew["delay_ms"].is_number())
                ? ew["delay_ms"].get<int64_t>()
                : 0;
            if (delay_ms > 0) {
                dsl << " 延迟 " << delay_ms << "ms";
            }
            dsl << " {\n";
            int act_idx = 1;
            const auto acts = (ew.contains("actions") && ew["actions"].is_array())
                ? ew["actions"]
                : nlohmann::json::array();
            for (const auto& raw_act : acts) {
                if (!raw_act.is_object()) continue;
                nlohmann::json act = raw_act;
                if (!act.contains("step_id") || !act["step_id"].is_string() ||
                    act["step_id"].get<std::string>().empty()) {
                    act["step_id"] = (acts.size() == 1)
                        ? (wid + "_ACT")
                        : (wid + "_ACT_" + std::to_string(act_idx));
                }
                ++act_idx;
                dsl << formatStepLine(act, 4) << "\n";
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
            std::string pad(static_cast<std::size_t>(indent), ' ');
            std::size_t i = 0;
            while (i < scoped.size()) {
                const auto& fn = scoped[i];
                const std::string par_id = fn.value("parent_parallel_id", "");
                if (!par_id.empty()) {
                    std::string par_name = fn.value("parent_parallel_name", par_id);
                    nlohmann::json par_meta = fn.value("parent_parallel_meta", nlohmann::json::object());
                    std::vector<nlohmann::json> par_group_nodes;
                    while (i < scoped.size() && scoped[i].value("parent_parallel_id", "") == par_id) {
                        par_group_nodes.push_back(scoped[i]);
                        ++i;
                    }

                    bool can_emit_list_step =
                        par_meta.value("expanded_from_list", false) &&
                        par_meta.contains("list_template") &&
                        par_meta["list_template"].is_object() &&
                        !par_meta.value("raw_target", "").empty() &&
                        par_group_nodes.size() == par_meta.value("expected_branch_count", std::size_t{0});

                    if (can_emit_list_step) {
                        const auto& tpl = par_meta["list_template"];
                        for (const auto& pgn : par_group_nodes) {
                            const auto bspec = pgn.value("spec", nlohmann::json::object());
                            if (bspec.value("type", "step") != tpl.value("type", "step") ||
                                bspec.value("action", "command") != tpl.value("action", "command")) {
                                can_emit_list_step = false;
                                break;
                            }
                        }
                        if (can_emit_list_step) {
                            dsl << pad << "步骤 " << par_id << " " << par_meta.value("raw_target", "[node_1]")
                                << " " << formatTimeWindow(tpl)
                                << formatStepActionOnly(tpl)
                                << formatStepModifiers(tpl) << "\n";
                            continue;
                        }
                    }

                    dsl << pad << "并发 " << par_id << " \"" << escapeDslString(par_name) << "\"";
                    if (par_meta.contains("sync_tolerance_ms") && par_meta["sync_tolerance_ms"].is_number()) {
                        dsl << " 同步偏差 " << par_meta["sync_tolerance_ms"].get<int64_t>() << "ms";
                    }
                    dsl << formatStepModifiers(par_meta) << " {\n";
                    for (const auto& pgn : par_group_nodes) {
                        nlohmann::json bspec = pgn.value("spec", nlohmann::json::object());
                        if (!bspec.contains("step_id")) bspec["step_id"] = pgn.value("id", "P_1");
                        if (pgn.contains("node_name") && pgn["node_name"].is_string()) {
                            if (!bspec.contains("node_name")) {
                                bspec["node_name"] = pgn["node_name"];
                            } else if (bspec["node_name"].is_string() && pgn["node_name"] != bspec["node_name"]) {
                                bspec["node_name"] = pgn["node_name"];
                                bspec.erase("_raw_node_ref");
                            }
                        }
                        dsl << formatStepLine(bspec, indent + 2) << "\n";
                    }
                    dsl << pad << "}\n";
                    continue;
                }

                if (fn.value("kind", "") == "condition" ||
                    fn.value("spec", nlohmann::json::object()).value("type", "") == "if_branch") {
                    const std::string cid = fn.value("id", "IF1");
                    const auto cspec = fn.value("spec", nlohmann::json::object());
                    const bool prefer_cond_text = cspec.contains("_prefer_condition_text") &&
                                                  cspec["_prefer_condition_text"].is_boolean() &&
                                                  cspec["_prefer_condition_text"].get<bool>();
                    std::string cexpr;
                    if (!prefer_cond_text && cspec.contains("_raw_condition_tree") &&
                        cspec["_raw_condition_tree"].is_object() && !cspec["_raw_condition_tree"].empty()) {
                        cexpr = formatConditionTreeWithParamTypes(cspec["_raw_condition_tree"], non_string_params);
                    } else if (!prefer_cond_text && cspec.contains("_raw_condition_text") &&
                               cspec["_raw_condition_text"].is_string() &&
                               !cspec["_raw_condition_text"].get<std::string>().empty()) {
                        cexpr = cspec["_raw_condition_text"].get<std::string>();
                    } else if (cspec.contains("condition_tree") && cspec["condition_tree"].is_object() &&
                               !cspec["condition_tree"].empty() && !prefer_cond_text) {
                        cexpr = formatConditionTree(cspec["condition_tree"]);
                    } else if (cspec.contains("condition_text") && cspec["condition_text"].is_string() &&
                               !cspec["condition_text"].get<std::string>().empty()) {
                        cexpr = cspec["condition_text"].get<std::string>();
                    } else {
                        const std::string eff_path =
                            (cspec.contains("_raw_path") && cspec["_raw_path"].is_string() &&
                             !cspec["_raw_path"].get<std::string>().empty())
                                ? cspec["_raw_path"].get<std::string>()
                                : cspec.value("path", "");
                        cexpr = eff_path + " " + cspec.value("op", "==") + " " +
                                (cspec.contains("expected") ? formatDslLiteral(cspec["expected"]) : "1");
                    }

                    dsl << pad << "如果 " << cid << " (" << cexpr << ") {\n";
                    emitScope(cid, "then", indent + 2);
                    dsl << pad << "}";

                    auto else_children = collectScopeNodes(cid, "else");
                    if (!else_children.empty()) {
                        dsl << " 否则 {\n";
                        emitScope(cid, "else", indent + 2);
                        dsl << pad << "}";
                    }
                    dsl << "\n";
                    ++i;
                    continue;
                }

                nlohmann::json sspec = fn.value("spec", nlohmann::json::object());
                if (!sspec.contains("step_id")) sspec["step_id"] = fn.value("id", "S1");
                if (fn.contains("node_name") && fn["node_name"].is_string()) {
                    if (!sspec.contains("node_name")) {
                        sspec["node_name"] = fn["node_name"];
                    } else if (sspec["node_name"].is_string() && fn["node_name"] != sspec["node_name"]) {
                        sspec["node_name"] = fn["node_name"];
                        sspec.erase("_raw_node_ref");
                    }
                }
                dsl << formatStepLine(sspec, indent) << "\n";
                ++i;
            }
        };

        emitScope("", "", 2);
        dsl << "}\n\n";
    }

    return compileDsl(dsl.str(), global_tree);
}

}  // namespace thesis
