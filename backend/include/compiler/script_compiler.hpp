#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "center/global_resource_tree.hpp"

namespace thesis {

struct CompileResult {
    bool ok = true;
    std::vector<nlohmann::json> diagnostics;  // {line, severity: "error"|"warning", message}
    nlohmann::json spec = nlohmann::json::object();       // Executable 3-stage TestCaseSpec
    nlohmann::json flow_graph = nlohmann::json::object(); // Visual flowchart {case_name, nodes, edges}
    std::string dsl_text;

    nlohmann::json toJson() const {
        return {
            {"ok", ok},
            {"diagnostics", diagnostics},
            {"spec", spec},
            {"flow_graph", flow_graph},
            {"dsl_text", dsl_text}
        };
    }
};

class ScriptCompiler {
public:
    // Validate an embedded DRMSCLI resource statement using ANTLR4 generated Lexer & Parser
    static bool validateDrmsStatementWithAntlr(const std::string& drms_stmt, std::string* error_out = nullptr);

    // Parse .tdsl script text -> executable 3-stage spec + visual FlowGraph JSON + node config checks
    static CompileResult compileDsl(const std::string& dsl_text,
                                    const GlobalResourceTree* global_tree = nullptr);

    // Convert edited visual FlowGraph JSON -> formatted .tdsl script text + executable spec
    static CompileResult flowGraphToDsl(const nlohmann::json& flow_graph,
                                        const GlobalResourceTree* global_tree = nullptr);

    // Build visual FlowGraph JSON from canonical 3-stage spec
    static nlohmann::json buildFlowGraphFromSpec(const nlohmann::json& spec);
};

}  // namespace thesis
