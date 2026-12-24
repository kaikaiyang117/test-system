#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"

namespace thesis {

struct CompileResult {
    bool ok = true;
    std::vector<nlohmann::json> diagnostics;  // {line, column, severity: "error"|"warning", message}
    nlohmann::json spec = nlohmann::json::object();       // Executable 3-stage TestCaseSpec
    nlohmann::json flow_graph = nlohmann::json::object(); // Visual flowchart {case_name, parameters, nodes, edges}
    nlohmann::json stn_plan = nlohmann::json::object();   // Static STN timing schedule & feasibility summary
    std::string dsl_text;

    nlohmann::json toJson() const {
        return {
            {"ok", ok},
            {"diagnostics", diagnostics},
            {"spec", spec},
            {"flow_graph", flow_graph},
            {"stn_plan", stn_plan},
            {"dsl_text", dsl_text}
        };
    }
};

class ScriptCompiler {
public:
    // Validate an embedded DRMSCLI resource statement using ANTLR4 generated Lexer & Parser
    static bool validateDrmsStatementWithAntlr(const std::string& drms_stmt,
                                               std::string* error_out = nullptr,
                                               int* err_line_out = nullptr,
                                               int* err_col_out = nullptr);

    // Parse .tdsl script text using ANTLR4 TestFlowDSL grammar + SemanticChecker
    // -> executable 3-stage spec + visual FlowGraph JSON
    static CompileResult compileDsl(const std::string& dsl_text,
                                    const GlobalResourceTree* global_tree = nullptr);

    // Convert edited visual FlowGraph JSON -> formatted formal .tdsl script text + executable spec
    static CompileResult flowGraphToDsl(const nlohmann::json& flow_graph,
                                        const GlobalResourceTree* global_tree = nullptr);

    // Build visual FlowGraph JSON (including diamond condition nodes, join nodes, and labeled edges)
    static nlohmann::json buildFlowGraphFromSpec(const nlohmann::json& spec);

    // Format a condition_tree JSON back into canonical DSL expression text
    static std::string formatConditionTree(const nlohmann::json& ctree);
};

}  // namespace thesis
