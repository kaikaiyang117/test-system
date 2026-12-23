#include "compiler/script_compiler.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <sstream>
#include <unordered_map>
#include "center/assertion_evaluator.hpp"
#include "compiler/semantic_checker.hpp"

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
    return v.dump();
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
            {"sampling_rules", nlohmann::json::array()},
            {"event_watchers", nlohmann::json::array()},
            {"stages", {
                {"环境准备", nlohmann::json::array()},
                {"测试执行", nlohmann::json::array()},
                {"环境清理", nlohmann::json::array()}
            }}
        };
        res.flow_graph = buildFlowGraphFromSpec(res.spec);
        return res;
    }

    auto addDiag = [&](int line, int col, const std::string& sev, const std::string& msg) {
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

    // 1. Parse parameter declarations first so ${param} works everywhere below
    for (auto* pctx : script_ctx->paramDecl()) {
        auto [ln, col] = ctxLoc(pctx);
        std::string pname = pctx->IDENT()->getText();
        if (param_table.find(pname) != param_table.end()) {
            addDiag(ln, col, "error", "参数 [" + pname + "] 重复声明");
            continue;
        }
        nlohmann::json val = evalLiteralValue(pctx->literalValue());
        param_table[pname] = val;
        param_list.push_back({{"name", pname}, {"value", val}});
    }

    // 2. Case header
    std::string case_name = "未命名测试用例";
    if (auto* ch = script_ctx->caseHeader()) {
        auto [ln, col] = ctxLoc(ch);
        auto* tv = ch->textValue();
        if (tv->STRING()) case_name = expandParamsInText(unquoteAndUnescape(tv->STRING()->getText()), ln, col);
        else if (tv->PARAM_REF()) case_name = jsonScalarToPlainStr(resolveParamRef(tv->PARAM_REF()->getText(), ln, col));
        else case_name = tv->getText();
    }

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

    auto evalNodeRef = [&](thesis_dsl::TestFlowDSLParser::NodeRefContext* ctx) -> std::string {
        if (!ctx) return "";
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->STRING()) return expandParamsInText(unquoteAndUnescape(ctx->STRING()->getText()), ln, col);
        if (ctx->PARAM_REF()) return jsonScalarToPlainStr(resolveParamRef(ctx->PARAM_REF()->getText(), ln, col));
        return ctx->getText();
    };

    auto evalPathExpr = [&](thesis_dsl::TestFlowDSLParser::PathExprContext* ctx) -> std::string {
        if (!ctx) return "";
        auto [ln, col] = ctxLoc(ctx);
        if (ctx->STRING()) return expandParamsInText(unquoteAndUnescape(ctx->STRING()->getText()), ln, col);
        if (ctx->PARAM_REF()) return jsonScalarToPlainStr(resolveParamRef(ctx->PARAM_REF()->getText(), ln, col));
        return expandParamsInText(ctx->getText(), ln, col);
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

    auto compileActionBody = [&](int line,
                                 int col,
                                 const std::string& step_id,
                                 const std::string& node_name,
                                 thesis_dsl::TestFlowDSLParser::TimeWindowClauseContext* tw_ctx,
                                 thesis_dsl::TestFlowDSLParser::ActionBodyContext* act) -> nlohmann::json {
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
        } else if (auto* d = act->drmsAction()) {
            std::string stmt;
            if (d->DRMS_RAW_STMT()) {
                std::string raw = d->DRMS_RAW_STMT()->getText();
                auto colon_pos = raw.find(':');
                stmt = trimStr(colon_pos != std::string::npos ? raw.substr(colon_pos + 1) : raw);
                if (stmt.size() >= 2 &&
                    ((stmt.front() == '"' && stmt.back() == '"') ||
                     (stmt.front() == '\'' && stmt.back() == '\''))) {
                    stmt = unquoteAndUnescape(stmt);
                }
            } else if (d->STRING()) {
                stmt = unquoteAndUnescape(d->STRING()->getText());
            }
            stmt = trimStr(expandParamsInText(stmt, line, col));

            std::string antlr_err;
            int sub_ln = 1, sub_col = 1;
            if (!validateDrmsStatementWithAntlr(stmt, &antlr_err, &sub_ln, &sub_col)) {
                addDiag(line + sub_ln - 1, col + sub_col - 1, "error",
                        "内嵌 DRMS 语句 ANTLR4 语法校验未通过: " + antlr_err);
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

        return {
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
    };

    compileStageItem = [&](thesis_dsl::TestFlowDSLParser::StageItemContext* item_ctx) -> nlohmann::json {
        if (auto* st = item_ctx->stepStmt()) {
            auto [ln, col] = ctxLoc(st);
            std::string sid = st->stepId()->getText();
            std::string node_name = evalNodeRef(st->bracketTarget()->nodeRef());
            return compileActionBody(ln, col, sid, node_name, st->timeWindowClause(), st->actionBody());
        }
        if (auto* par = item_ctx->parallelBlock()) {
            auto [ln, col] = ctxLoc(par);
            std::string pid = par->stepId()->getText();
            std::string pname = par->STRING()
                ? expandParamsInText(unquoteAndUnescape(par->STRING()->getText()), ln, col)
                : ("并发块 " + pid);
            nlohmann::json branches = nlohmann::json::array();
            int sub_idx = 1;
            for (auto* pi : par->parallelItem()) {
                if (auto* st = pi->stepStmt()) {
                    auto [bln, bcol] = ctxLoc(st);
                    std::string bid = st->stepId()->getText();
                    std::string nn = evalNodeRef(st->bracketTarget()->nodeRef());
                    branches.push_back(compileActionBody(bln, bcol, bid, nn, st->timeWindowClause(), st->actionBody()));
                } else if (auto* lb = pi->legacyBranchStmt()) {
                    auto [bln, bcol] = ctxLoc(lb);
                    std::string bid = pid + "_" + std::to_string(sub_idx++);
                    std::string nn = evalNodeRef(lb->bracketTarget()->nodeRef());
                    branches.push_back(compileActionBody(bln, bcol, bid, nn, lb->timeWindowClause(), lb->actionBody()));
                }
            }
            for (auto* lb : par->legacyBranchStmt()) {
                auto [bln, bcol] = ctxLoc(lb);
                std::string bid = pid + "_" + std::to_string(sub_idx++);
                std::string nn = evalNodeRef(lb->bracketTarget()->nodeRef());
                branches.push_back(compileActionBody(bln, bcol, bid, nn, lb->timeWindowClause(), lb->actionBody()));
            }
            return {
                {"_line", ln},
                {"_col", col},
                {"step_id", pid},
                {"name", pname},
                {"type", "parallel"},
                {"branches", std::move(branches)}
            };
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
    nlohmann::json sampling_rules = nlohmann::json::array();
    nlohmann::json event_watchers = nlohmann::json::array();

    for (auto* sb : script_ctx->stageBlock()) {
        std::string stg = sb->stageName()->getText();
        for (auto* el : sb->stageElement()) {
            if (auto* sd = el->sampleDecl()) {
                auto [ln, col] = ctxLoc(sd);
                std::vector<std::string> nodes;
                for (auto* nr : sd->nodeList()->nodeRef()) {
                    nodes.push_back(evalNodeRef(nr));
                }
                int64_t iv = evalDurationMs(sd->durationVal());
                nlohmann::json paths = nlohmann::json::array();
                for (auto* rp : sd->RESOURCE_PATH()) {
                    paths.push_back(expandParamsInText(rp->getText(), ln, col));
                }
                sampling_rules.push_back({
                    {"_line", ln},
                    {"_col", col},
                    {"stage", stg},
                    {"nodes", nodes},
                    {"interval_ms", iv},
                    {"paths", std::move(paths)}
                });
            } else if (auto* ew = el->eventWatcherDecl()) {
                auto [ln, col] = ctxLoc(ew);
                std::string wid = ew->stepId() ? ew->stepId()->getText()
                                               : ("WATCH_" + std::to_string(auto_watch_seq++));
                nlohmann::json ctree = buildConditionTree(ew->conditionExpr());
                nlohmann::json first_leaf = extractFirstCompareLeaf(ctree);
                std::string cond_text = formatConditionTree(ctree);
                int64_t delay_ms = ew->durationVal() ? evalDurationMs(ew->durationVal()) : 0;

                nlohmann::json actions = nlohmann::json::array();
                if (ew->actionBody()) {
                    std::string nn;
                    if (ew->bracketTarget()) {
                        nn = evalNodeRef(ew->bracketTarget()->nodeRef());
                    } else if (ew->actionBody()->drmsAction() || ew->actionBody()->waitAction()) {
                        nn = AssertionEvaluator::extractOwnerNodeFromPath(first_leaf.value("path", ""));
                    }
                    nlohmann::json act_item = compileActionBody(ln, col, wid + "_ACT", nn, nullptr, ew->actionBody());
                    if (nn.empty()) {
                        std::string inferred = AssertionEvaluator::extractOwnerNodeFromPath(act_item.value("path", ""));
                        if (!inferred.empty()) {
                            act_item["node_name"] = inferred;
                        }
                    }
                    actions.push_back(std::move(act_item));
                } else {
                    for (auto* si : ew->stageItem()) {
                        actions.push_back(compileStageItem(si));
                    }
                }
                event_watchers.push_back({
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
                });
            } else if (auto* si = el->stageItem()) {
                stages[stg].push_back(compileStageItem(si));
            }
        }
    }

    res.spec = {
        {"case_name", case_name},
        {"parameters", std::move(param_list)},
        {"sampling_rules", std::move(sampling_rules)},
        {"event_watchers", std::move(event_watchers)},
        {"stages", std::move(stages)}
    };

    // Run pre-test SemanticChecker (node existence, resource tree path permissions, fault duration bounds, unique IDs)
    if (!SemanticChecker::validate(res.spec, global_tree, res.diagnostics)) {
        res.ok = false;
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
        {"sampling_rules", spec.value("sampling_rules", nlohmann::json::array())},
        {"event_watchers", spec.value("event_watchers", nlohmann::json::array())},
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

    if (flow_graph.contains("parameters") && flow_graph["parameters"].is_array() &&
        !flow_graph["parameters"].empty()) {
        for (const auto& p : flow_graph["parameters"]) {
            std::string pname = p.value("name", "");
            if (!pname.empty() && p.contains("value")) {
                dsl << "参数 " << pname << " = " << formatDslLiteral(p["value"]) << "\n";
            }
        }
    }
    dsl << "\n";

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

    auto formatStepActionOnly = [](const nlohmann::json& s) -> std::string {
        std::ostringstream ln;
        const std::string itype = s.value("type", "step");

        if (itype == "assertion") {
            const bool prefer_cond_text = s.contains("_prefer_condition_text") &&
                                          s["_prefer_condition_text"].is_boolean() &&
                                          s["_prefer_condition_text"].get<bool>();
            std::string cond_str;
            if (s.contains("condition_tree") && s["condition_tree"].is_object() &&
                !s["condition_tree"].empty() && !prefer_cond_text) {
                cond_str = formatConditionTree(s["condition_tree"]);
            } else if (s.contains("condition_text") && s["condition_text"].is_string() &&
                       !s["condition_text"].get<std::string>().empty()) {
                cond_str = s["condition_text"].get<std::string>();
            } else {
                std::string op = s.value("op", "==");
                if (op == "abs_diff_le" && s.contains("expected") && s["expected"].is_object()) {
                    cond_str = s.value("path", "") + " 误差<= " +
                               s["expected"].value("ref_path", "") + ":" +
                               std::to_string(s["expected"].value("tolerance", 25.0));
                } else {
                    cond_str = s.value("path", "") + " " + op + " " +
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

        if (s.contains("drms_statement") && !s.value("drms_statement", "").empty()) {
            ln << "DRMS语句 \"" << escapeDslString(s.value("drms_statement", "")) << "\"";
            return ln.str();
        }

        const std::string action = s.value("action", "command");
        if (action == "wait") {
            ln << "等待 " << s.value("duration_ms", 1000) << "ms";
            return ln.str();
        }
        if (action == "wait_until") {
            ln << "等待直到 " << s.value("path", "") << " "
               << s.value("op", "==") << " "
               << (s.contains("expected") ? formatDslLiteral(s["expected"]) : "1")
               << " 超时 " << s.value("timeout_ms", 10000) << "ms";
            return ln.str();
        }

        const std::string kw = (s.value("category", "") == "fault") ? "注入故障" : "调用";
        ln << kw << " " << s.value("path", "") << " "
           << s.value("args", nlohmann::json::object()).dump();
        return ln.str();
    };

    auto formatStepLine = [&](const nlohmann::json& s, int indent_spaces) -> std::string {
        std::string pad(static_cast<std::size_t>(indent_spaces), ' ');
        std::string sid = (s.contains("step_id") && s["step_id"].is_string()) ? s["step_id"].get<std::string>() : "";
        if (sid.empty()) sid = "S1";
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
        return pad + "步骤 " + sid + " [" + node + "] " + formatTimeWindow(s) + formatStepActionOnly(s);
    };

    const auto sampling_rules = flow_graph.value("sampling_rules", nlohmann::json::array());
    const auto event_watchers = flow_graph.value("event_watchers", nlohmann::json::array());
    const auto all_nodes = flow_graph.value("nodes", nlohmann::json::array());
    const std::vector<std::string> stage_order = {"环境准备", "测试执行", "环境清理"};

    for (const auto& stg : stage_order) {
        dsl << "阶段 " << stg << " {\n";

        for (const auto& sr : sampling_rules) {
            if (sr.value("stage", "环境准备") != stg) continue;
            if (!sr.contains("paths") || sr["paths"].empty()) continue;
            dsl << "  采样 [";
            const auto& snodes = sr["nodes"];
            for (std::size_t i = 0; i < snodes.size(); ++i) {
                if (i > 0) dsl << ", ";
                dsl << snodes[i].get<std::string>();
            }
            dsl << "] 周期 " << sr.value("interval_ms", 500) << "ms {\n";
            for (const auto& p : sr["paths"]) {
                dsl << "    " << p.get<std::string>() << "\n";
            }
            dsl << "  }\n";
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
            if (ew.contains("condition_tree") && ew["condition_tree"].is_object() &&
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
                    dsl << pad << "并发 " << par_id << " \"" << escapeDslString(par_name) << "\" {\n";
                    while (i < scoped.size() && scoped[i].value("parent_parallel_id", "") == par_id) {
                        nlohmann::json bspec = scoped[i].value("spec", nlohmann::json::object());
                        if (!bspec.contains("step_id")) bspec["step_id"] = scoped[i].value("id", "P_1");
                        if (!bspec.contains("node_name")) bspec["node_name"] = scoped[i].value("node_name", "");
                        dsl << formatStepLine(bspec, indent + 2) << "\n";
                        ++i;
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
                    if (cspec.contains("condition_tree") && cspec["condition_tree"].is_object() &&
                        !cspec["condition_tree"].empty() && !prefer_cond_text) {
                        cexpr = formatConditionTree(cspec["condition_tree"]);
                    } else if (cspec.contains("condition_text") && cspec["condition_text"].is_string() &&
                               !cspec["condition_text"].get<std::string>().empty()) {
                        cexpr = cspec["condition_text"].get<std::string>();
                    } else {
                        cexpr = cspec.value("path", "") + " " + cspec.value("op", "==") + " " +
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
                if (!sspec.contains("node_name")) sspec["node_name"] = fn.value("node_name", "");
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
