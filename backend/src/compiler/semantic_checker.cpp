#include "compiler/semantic_checker.hpp"
#include <set>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include "center/assertion_evaluator.hpp"
#include "common/resource_tree.hpp"

namespace thesis {

namespace {

std::vector<std::string> splitPathSegments(const std::string& path) {
    std::string norm = ResourceTree::canonicalizeGlobalPath(path);
    std::vector<std::string> parts;
    std::stringstream ss(norm);
    std::string seg;
    while (std::getline(ss, seg, '/')) {
        if (!seg.empty()) parts.push_back(seg);
    }
    return parts;
}

struct QueryParts {
    std::string base_path;
    bool want_row_count = false;
    bool has_bracket = false;
    std::string target_col;
};

QueryParts splitQueryExpression(const std::string& raw_query) {
    QueryParts qp;
    std::string canonical = ResourceTree::canonicalizeGlobalPath(raw_query);
    const std::string rc_suffix = ".#rowCount";
    if (canonical.size() > rc_suffix.size() &&
        canonical.compare(canonical.size() - rc_suffix.size(), rc_suffix.size(), rc_suffix) == 0) {
        qp.base_path = canonical.substr(0, canonical.size() - rc_suffix.size());
        qp.want_row_count = true;
        return qp;
    }
    auto lb = canonical.find('[');
    auto rb = (lb != std::string::npos) ? canonical.find(']', lb + 1) : std::string::npos;
    if (lb != std::string::npos && rb != std::string::npos) {
        qp.base_path = canonical.substr(0, lb);
        qp.has_bracket = true;
        if (rb + 2 <= canonical.size() && canonical[rb + 1] == '.') {
            qp.target_col = canonical.substr(rb + 2);
        }
        return qp;
    }
    qp.base_path = canonical;
    return qp;
}

const nlohmann::json* findNodeInSubtree(const nlohmann::json& subtree, const std::string& target_path) {
    if (!subtree.is_object() || subtree.empty()) return nullptr;
    auto parts = splitPathSegments(target_path);
    if (parts.empty()) return nullptr;

    const nlohmann::json* cur = &subtree;
    std::size_t idx = 0;
    const std::string root_name = cur->value("resourceName", "");
    if (!parts.empty() && parts[0] == root_name) {
        idx = 1;
    } else if (!parts.empty() && parts[0] == "root") {
        idx = 1;
    }

    for (; idx < parts.size(); ++idx) {
        if (!cur->contains("children") || !(*cur)["children"].is_array()) return nullptr;
        const nlohmann::json* next = nullptr;
        for (const auto& ch : (*cur)["children"]) {
            if (ch.value("resourceName", "") == parts[idx]) {
                next = &ch;
                break;
            }
        }
        if (!next) return nullptr;
        cur = next;
    }
    return cur;
}

bool extractNumericMs(const nlohmann::json& v, double& out) {
    if (v.is_number()) {
        out = v.get<double>();
        return true;
    }
    if (v.is_string()) {
        std::string s = v.get<std::string>();
        double scale = 1.0;
        if (s.size() > 2 && s.substr(s.size() - 2) == "ms") {
            s = s.substr(0, s.size() - 2);
        } else if (s.size() > 1 && s.back() == 's') {
            s = s.substr(0, s.size() - 1);
            scale = 1000.0;
        }
        try {
            std::size_t pos = 0;
            double d = std::stod(s, &pos);
            if (pos == s.size()) {
                out = d * scale;
                return true;
            }
        } catch (...) {
        }
    }
    return false;
}

}  // namespace

bool SemanticChecker::validate(const nlohmann::json& spec,
                               const GlobalResourceTree* global_tree,
                               std::vector<nlohmann::json>& diagnostics,
                               bool require_online_nodes) {
    // Non-empty business workflow check (applies even when raw spec JSON is submitted directly)
    {
        std::size_t total_items = 0;
        if (spec.is_object() && spec.contains("stages") && spec["stages"].is_object()) {
            for (auto it = spec["stages"].begin(); it != spec["stages"].end(); ++it) {
                if (it.value().is_array()) total_items += it.value().size();
            }
        }
        std::size_t total_subs = 0;
        if (spec.is_object() && spec.contains("table_subscriptions") && spec["table_subscriptions"].is_object()) {
            for (auto it = spec["table_subscriptions"].begin(); it != spec["table_subscriptions"].end(); ++it) {
                if (it.value().is_array()) total_subs += it.value().size();
            }
        }
        const std::size_t total_sr =
            (spec.is_object() && spec.contains("sampling_rules") && spec["sampling_rules"].is_array())
                ? spec["sampling_rules"].size() : 0;
        const std::size_t total_ew =
            (spec.is_object() && spec.contains("event_watchers") && spec["event_watchers"].is_array())
                ? spec["event_watchers"].size() : 0;
        if (!spec.is_object() || (total_items == 0 && total_subs == 0 && total_sr == 0 && total_ew == 0)) {
            diagnostics.push_back({
                {"line", 1},
                {"column", 1},
                {"severity", "error"},
                {"message", "测试计划为空：未包含任何有效的测试阶段或操作步骤"}
            });
            return false;
        }
    }
    bool ok = true;
    int optional_scope_depth = 0;
    std::unordered_map<std::string, int> seen_step_ids;
    std::unordered_set<std::string> optional_step_ids;
    std::unordered_set<std::string> warned_offline_nodes;

    struct StepDeclMeta {
        std::string step_id;
        std::string kind;          // "task" | "parallel" | "assertion" | "wait" | "retrieve_assign" | "if_branch" | "subscription" | "watcher"
        std::string stage;
        int line = 1;
        int col = 1;
        bool is_optional = false;
        bool has_controllable_stimulus = false;
        bool has_mandatory_stimulus = false;
        bool in_conditional_branch = false;
        bool in_async_watcher = false;
        std::string enclosing_parallel_id;
    };
    std::unordered_map<std::string, StepDeclMeta> all_declared_steps;
    // Index actual list expansions. A user-declared ID containing "__" is legal.
    std::unordered_map<std::string, std::string> generated_members;
    std::unordered_set<std::string> dominating_step_ids;
    std::string current_stage_name;
    bool in_conditional_scope = false;
    bool in_watcher_scope = false;
    std::string current_parallel_scope_id;

    std::function<bool(const nlohmann::json&, bool&)> itemHasControllableStimulus =
        [&](const nlohmann::json& it, bool& out_has_mandatory) -> bool {
            if (!it.is_object()) return false;
            const std::string t = it.value("type", "step");
            const std::string a = it.value("action", "command");
            const bool opt = it.value("optional", false);
            if (t == "parallel" && it.contains("branches") && it["branches"].is_array()) {
                bool any_c = false;
                for (const auto& br : it["branches"]) {
                    bool br_mand = false;
                    if (itemHasControllableStimulus(br, br_mand)) {
                        any_c = true;
                        if (br_mand && !opt) out_has_mandatory = true;
                    }
                }
                return any_c;
            }
            if (t != "task" && t != "step") return false;
            if (a == "wait" || a == "wait_until" || a == "assert" || a == "retrieve" || a == "branch") {
                return false;
            }
            if (it.contains("operations") && it["operations"].is_array() && !it["operations"].empty()) {
                bool any_exec = false;
                for (const auto& op : it["operations"]) {
                    if (op.is_object() && op.value("action", "exec") != "wait") {
                        any_exec = true;
                        break;
                    }
                }
                if (!any_exec) return false;
            }
            if (!opt) out_has_mandatory = true;
            return true;
        };

    // Pre-pass: index all declared step IDs across stages so undefined vs forward vs illegal-type is exact
    std::function<void(const nlohmann::json&, const std::string&, bool, bool, const std::string&, int)> preIndexItem =
        [&](const nlohmann::json& it, const std::string& stg, bool cond_sc, bool watch_sc, const std::string& par_sc, int opt_d) {
            if (!it.is_object()) return;
            const std::string sid = it.value("step_id", "");
            const std::string itype = it.value("type", "step");
            const std::string act = it.value("action", "command");
            const bool is_opt = (opt_d > 0) || it.value("optional", false);
            const int next_opt = is_opt ? (opt_d + 1) : opt_d;
            if (!sid.empty() && all_declared_steps.find(sid) == all_declared_steps.end()) {
                StepDeclMeta m;
                m.step_id = sid;
                if (itype == "wait" || act == "wait" || act == "wait_until") m.kind = "wait";
                else if (itype == "assertion" || act == "assert") m.kind = "assertion";
                else if (itype == "parallel") m.kind = "parallel";
                else if (itype == "if_branch") m.kind = "if_branch";
                else if (itype == "retrieve_assign" || act == "retrieve") m.kind = "retrieve_assign";
                else m.kind = "task";
                m.stage = stg;
                m.line = it.value("_line", 1);
                m.col = it.value("_col", 1);
                m.is_optional = is_opt;
                bool has_mand = false;
                m.has_controllable_stimulus = itemHasControllableStimulus(it, has_mand);
                m.has_mandatory_stimulus = has_mand && !is_opt;
                m.in_conditional_branch = cond_sc;
                m.in_async_watcher = watch_sc;
                m.enclosing_parallel_id = par_sc;
                all_declared_steps[sid] = std::move(m);
            }
            if (itype == "parallel" && it.contains("branches") && it["branches"].is_array()) {
                for (const auto& br : it["branches"]) {
                    if (!br.is_object()) continue;
                    if (it.value("expanded_from_list", false) || br.contains("_expanded_from_task") ||
                        br.value("group_kind", "") == "multi_host_task") {
                        generated_members[br.value("step_id", "")] = sid;
                    }
                    preIndexItem(br, stg, cond_sc, watch_sc, sid, next_opt);
                }
            } else if (itype == "if_branch") {
                if (it.contains("then_items") && it["then_items"].is_array()) {
                    for (const auto& ch : it["then_items"]) preIndexItem(ch, stg, true, watch_sc, par_sc, next_opt);
                }
                if (it.contains("else_items") && it["else_items"].is_array()) {
                    for (const auto& ch : it["else_items"]) preIndexItem(ch, stg, true, watch_sc, par_sc, next_opt);
                }
            }
        };
    if (spec.contains("stages") && spec["stages"].is_object()) {
        for (auto it = spec["stages"].begin(); it != spec["stages"].end(); ++it) {
            if (it.value().is_array()) {
                for (const auto& item : it.value()) preIndexItem(item, it.key(), false, false, "", 0);
            }
        }
    }
    if (spec.contains("event_watchers") && spec["event_watchers"].is_array()) {
        for (const auto& ew : spec["event_watchers"]) {
            if (!ew.is_object()) continue;
            const std::string wid = ew.value("watcher_id", "");
            if (!wid.empty() && all_declared_steps.find(wid) == all_declared_steps.end()) {
                StepDeclMeta wm;
                wm.step_id = wid;
                wm.kind = "watcher";
                wm.stage = ew.value("stage", "");
                wm.line = ew.value("_line", 1);
                wm.col = ew.value("_col", 1);
                wm.in_async_watcher = true;
                all_declared_steps[wid] = std::move(wm);
            }
            if (ew.contains("actions") && ew["actions"].is_array()) {
                for (const auto& act : ew["actions"]) {
                    preIndexItem(act, ew.value("stage", ""), false, true, "", 0);
                }
            }
        }
    }

    auto addDiag = [&](int line, int col, const std::string& severity, const std::string& msg) {
        diagnostics.push_back({
            {"line", std::max(1, line)},
            {"column", std::max(1, col)},
            {"severity", severity},
            {"message", msg}
        });
        if (severity == "error") ok = false;
    };

    auto registerStepId = [&](const std::string& sid, int line, int col) {
        if (sid.empty()) {
            addDiag(line, col, "error", "存在空的步骤或任务标识");
            return;
        }
        auto [it, inserted] = seen_step_ids.emplace(sid, line);
        if (!inserted) {
            addDiag(line, col, "error",
                    "标识符 [" + sid + "] 重复定义（首次定义于第 " + std::to_string(it->second) + " 行）");
        }
    };

    std::unordered_set<std::string> errored_offline_nodes;
    auto checkNodeRef = [&](int line,
                            int col,
                            const std::string& node_name,
                            const std::string& ctx_label,
                            bool is_mandatory_active = true) -> bool {
        if (node_name.empty()) {
            addDiag(line, col, "error", ctx_label + " 未指定受控节点名称");
            return false;
        }
        if (node_name.find("${") != std::string::npos) {
            return true;
        }
        if (global_tree) {
            if (!global_tree->hasNodeConfigured(node_name)) {
                addDiag(line, col, "error",
                        "受控节点 [" + node_name + "] 未在集群配置 cluster_nodes.json 中定义");
                return false;
            }
            if (!global_tree->isNodeOnline(node_name)) {
                if (require_online_nodes && is_mandatory_active) {
                    if (errored_offline_nodes.insert(node_name).second) {
                        addDiag(line, col, "error",
                                "开测前环境核验未通过：必选目标主机 [" + node_name + "] 当前未在线注册");
                    }
                } else if (warned_offline_nodes.insert(node_name).second) {
                    addDiag(line, col, "warning",
                            "受控节点当前处于离线状态: [" + node_name + "]");
                }
            }
        }
        return true;
    };

    auto getOnlineSubtreeIfReady = [&](const std::string& owner_node) -> nlohmann::json {
        if (!global_tree || owner_node.empty()) return nlohmann::json::object();
        if (!global_tree->hasNodeConfigured(owner_node)) {
            return nlohmann::json::object();
        }
        // Use either live online subtree or offline static descriptor skeleton for full static path/type verification
        auto tree = global_tree->getNodeTreeJson(owner_node);
        if (!tree.contains("children") || !tree["children"].is_array() || tree["children"].empty()) {
            return nlohmann::json::object();
        }
        return tree;
    };

    auto checkObservablePathExt = [&](int line,
                                      int col,
                                      const std::string& raw_path,
                                      const std::string& ctx_label,
                                      bool allow_dynamic_owner,
                                      bool allow_bare_datatable,
                                      const std::string& enforce_local_owner = "") {
        if (raw_path.empty() || raw_path.front() != '/') {
            addDiag(line, col, "error", ctx_label + " 引用了非法观测路径 [" + raw_path + "]");
            return;
        }
        const std::string canon_path = ResourceTree::canonicalizeGlobalPath(raw_path);
        std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(canon_path);
        if (!enforce_local_owner.empty() && owner != enforce_local_owner) {
            addDiag(line, col, "error",
                    ctx_label + " 违反节点本地边界：guard 门控条件仅允许引用当前任务目标节点 [" +
                    enforce_local_owner + "] 的本机路径，实际引用了 [" + owner + "]（跨节点判断请改用外层 if 分支）");
            return;
        }
        if (allow_dynamic_owner && owner.find("${") != std::string::npos) {
            return;
        }
        if (!checkNodeRef(line, col, owner, ctx_label + "路径", optional_scope_depth == 0)) {
            return;
        }
        nlohmann::json subtree = getOnlineSubtreeIfReady(owner);
        if (subtree.empty()) return;

        QueryParts qp = splitQueryExpression(canon_path);
        const nlohmann::json* target = findNodeInSubtree(subtree, qp.base_path);
        if (!target) {
            addDiag(line, col, "error",
                    "节点 [" + owner + "] 资源树中不存在观测路径: " + qp.base_path);
            return;
        }
        const std::string rtype = target->value("resourceType", "");
        if (rtype == "Attribute") {
            if (qp.want_row_count || qp.has_bracket) {
                addDiag(line, col, "error",
                        "属性路径 [" + qp.base_path + "] 不是数据表(DataTable)，不支持行或列查询后缀");
            }
            return;
        }
        if (rtype == "DataTable") {
            if (!qp.want_row_count && !qp.has_bracket) {
                if (allow_bare_datatable) return;
                addDiag(line, col, "error",
                        "数据表路径 [" + raw_path + "] 在条件表达式中须指定 .#rowCount 或 [行条件].列名");
                return;
            }
            if (qp.has_bracket) {
                if (qp.target_col.empty()) {
                    addDiag(line, col, "error",
                            "数据表行查询 [" + raw_path + "] 必须指定 .列名");
                    return;
                }
                if (target->contains("columns") && (*target)["columns"].is_object() &&
                    !(*target)["columns"].empty() && !(*target)["columns"].contains(qp.target_col)) {
                    addDiag(line, col, "error",
                            "数据表 [" + qp.base_path + "] 中不存在列名: " + qp.target_col);
                }
            }
            return;
        }
        addDiag(line, col, "error",
                "路径 [" + qp.base_path + "] 类型为 " + rtype + "，不可作为观测属性或数据表读取");
    };

    std::function<void(const nlohmann::json&, int, int, const std::string&, bool, const std::string&)>
        checkConditionTreeExt;
    checkConditionTreeExt = [&](const nlohmann::json& cnode,
                                int line,
                                int col,
                                const std::string& ctx_label,
                                bool allow_dynamic_owner,
                                const std::string& enforce_local_owner) {
        if (!cnode.is_object() || cnode.empty()) return;
        const std::string kind = cnode.value("kind", "compare");
        if (kind == "logic") {
            if (cnode.contains("left")) {
                checkConditionTreeExt(cnode["left"], line, col, ctx_label, allow_dynamic_owner, enforce_local_owner);
            }
            if (cnode.contains("right")) {
                checkConditionTreeExt(cnode["right"], line, col, ctx_label, allow_dynamic_owner, enforce_local_owner);
            }
            return;
        }
        const std::string p = cnode.value("path", "");
        if (!p.empty()) {
            checkObservablePathExt(line, col, p, ctx_label, allow_dynamic_owner, false, enforce_local_owner);
        }
        if (cnode.contains("expected") && cnode["expected"].is_object() &&
            cnode["expected"].contains("ref_path")) {
            const std::string rp = cnode["expected"].value("ref_path", "");
            if (!rp.empty()) {
                checkObservablePathExt(line, col, rp, ctx_label + "对比参考", allow_dynamic_owner, false, enforce_local_owner);
            }
        }
    };

    auto checkCallableCommand = [&](int line,
                                    int col,
                                    const std::string& step_node,
                                    const std::string& raw_path,
                                    const nlohmann::json& args,
                                    const std::string& step_id) {
        if (raw_path.empty() || raw_path.front() != '/') {
            addDiag(line, col, "error",
                    "任务 [" + step_id + "] 指令路径非法: [" + raw_path + "]");
            return;
        }
        const std::string canon_path = ResourceTree::canonicalizeGlobalPath(raw_path);
        if (ResourceTree::isReadOnlySutPath(canon_path)) {
            addDiag(line, col, "error",
                    "目录读写权限隔离拦截：任务 [" + step_id + "] 禁止对只读被测软件目录发起 exec 控制调用 (" +
                    canon_path + ")");
            return;
        }
        const std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(canon_path);
        if (!step_node.empty() && !owner.empty() && owner != step_node &&
            owner.find("${") == std::string::npos && step_node.find("${") == std::string::npos) {
            addDiag(line, col, "error",
                    "任务 [" + step_id + "] 目标节点 [" + step_node + "] 与指令所属节点 [" + owner + "] 不一致");
            return;
        }
        if (!checkNodeRef(line, col, owner.empty() ? step_node : owner, "任务 [" + step_id + "] ", optional_scope_depth == 0)) {
            return;
        }

        const bool looks_like_fault =
            (canon_path.find("/网络链路控制/注入") != std::string::npos) ||
            (canon_path.find("/网络链路控制/暂停") != std::string::npos) ||
            (canon_path.find("/故障注入控制/注入") != std::string::npos) ||
            (canon_path.find("/故障注入控制/暂停") != std::string::npos);

        nlohmann::json subtree = getOnlineSubtreeIfReady(owner);
        std::string cmd_side_effect;
        if (!subtree.empty()) {
            const nlohmann::json* target = findNodeInSubtree(subtree, canon_path);
            if (!target) {
                addDiag(line, col, "error",
                        "节点 [" + owner + "] 资源树中不存在受控指令路径: " + canon_path);
                return;
            }
            const std::string rtype = target->value("resourceType", "");
            if (rtype == "DataTable") {
                addDiag(line, col, "error",
                        "路径 [" + canon_path + "] 为只读数据表(DataTable)，不可作为指令调用");
                return;
            }
            if (rtype == "Attribute") {
                const bool ro = target->contains("data") && (*target)["data"].is_object()
                    ? (*target)["data"].value("readOnly", true)
                    : true;
                if (ro) {
                    addDiag(line, col, "error",
                            "路径 [" + canon_path + "] 为只读属性(Attribute)，禁止写入或作为指令调用");
                    return;
                }
            } else if (rtype != "Command") {
                addDiag(line, col, "error",
                        "路径 [" + canon_path + "] 类型为 " + rtype + "，不是可调用的受控指令(Command)");
                return;
            } else {
                cmd_side_effect = target->value("sideEffect", "");
                // Validate command parameter names, types, and basic numeric ranges against paramDefs
                if (args.is_object() && target->contains("paramDefs") && (*target)["paramDefs"].is_array()) {
                    std::unordered_map<std::string, std::string> declared_params;
                    for (const auto& pd : (*target)["paramDefs"]) {
                        if (pd.is_object() && !pd.value("name", "").empty()) {
                            declared_params[pd.value("name", "")] = pd.value("type", "String");
                        }
                    }
                    for (auto ait = args.begin(); ait != args.end(); ++ait) {
                        const std::string& ak = ait.key();
                        if (!ak.empty() && ak.front() == '_') continue;  // allow internal test flags like _plan_revision_override
                        auto pit = declared_params.find(ak);
                        if (pit == declared_params.end()) {
                            addDiag(line, col, "error",
                                    "任务 [" + step_id + "] 指令 [" + canon_path + "] 不存在参数 [" + ak + "]");
                            continue;
                        }
                        const auto& av = ait.value();
                        if (av.is_string() && av.get<std::string>().find("${") != std::string::npos) {
                            continue;  // Runtime rebound role placeholder
                        }
                        const std::string& ptype = pit->second;
                        if (ptype == "Int") {
                            bool ok_int = av.is_number_integer() || av.is_number_unsigned();
                            if (!ok_int && av.is_number_float()) {
                                double d = av.get<double>();
                                ok_int = (std::fabs(d - std::round(d)) < 1e-9);
                            }
                            if (!ok_int) {
                                addDiag(line, col, "error",
                                        "任务 [" + step_id + "] 指令参数 [" + ak + "] 类型错误：要求整数(Int)");
                            } else {
                                const int64_t iv = static_cast<int64_t>(std::llround(av.get<double>()));
                                if (ak == "port" && (iv < 1 || iv > 65535)) {
                                    addDiag(line, col, "error",
                                            "任务 [" + step_id + "] 指令参数 [port] 越界，须在 [1, 65535] 范围内");
                                } else if ((ak == "timeout_ms" || ak == "wait_timeout_ms") && iv <= 0) {
                                    addDiag(line, col, "error",
                                            "任务 [" + step_id + "] 指令参数 [" + ak + "] 必须大于 0");
                                } else if ((ak == "interval_ms" || ak == "max_frames" || ak == "delay_ms" || ak == "jitter_ms") && iv < 0) {
                                    addDiag(line, col, "error",
                                            "任务 [" + step_id + "] 指令参数 [" + ak + "] 不能为负数");
                                }
                            }
                        } else if (ptype == "Double") {
                            if (!av.is_number()) {
                                addDiag(line, col, "error",
                                        "任务 [" + step_id + "] 指令参数 [" + ak + "] 类型错误：要求数值(Double)");
                            } else {
                                const double dv = av.get<double>();
                                if (ak == "rate" && (dv <= 0.0 || dv > 100.0)) {
                                    addDiag(line, col, "error",
                                            "任务 [" + step_id + "] 仿真倍速参数 [rate] 越界，须在 (0, 100] 范围内");
                                } else if (ak == "loss_pct" && (dv < 0.0 || dv > 100.0)) {
                                    addDiag(line, col, "error",
                                            "任务 [" + step_id + "] 丢包率参数 [loss_pct] 越界，须在 [0, 100] 范围内");
                                }
                            }
                        } else if (ptype == "Bool") {
                            if (!av.is_boolean()) {
                                addDiag(line, col, "error",
                                        "任务 [" + step_id + "] 指令参数 [" + ak + "] 类型错误：要求布尔值(Bool)");
                            }
                        } else if (ptype == "String") {
                            if (!av.is_string()) {
                                addDiag(line, col, "error",
                                        "任务 [" + step_id + "] 指令参数 [" + ak + "] 类型错误：要求字符串(String)");
                            }
                        }
                    }
                }
            }
        }

        if (looks_like_fault || cmd_side_effect == "reversible_pair") {
            if (args.is_object() && (args.contains("duration_ms") || args.contains("max_duration_ms"))) {
                const nlohmann::json& dv = args.contains("duration_ms") ? args["duration_ms"] : args["max_duration_ms"];
                double dur_ms = 0.0;
                if (!extractNumericMs(dv, dur_ms) || dur_ms < 500.0 || dur_ms > 300000.0) {
                    addDiag(line, col, "error",
                            "任务 [" + step_id + "] 受控故障持续时长越界，必须位于安全范围 [500, 300000] ms 内");
                }
            }
        }
    };

    auto checkAnchor = [&](const std::string& ref, int line, int col) {
        if (ref.empty()) return;
        const auto it = generated_members.find(ref);
        if (it != generated_members.end()) {
            addDiag(line, col, "error", "不能引用批量任务自动生成的分支 [" + ref +
                    "] 作为时间锚点，请引用任务组 [" + it->second + "] 或使用显式命名的 parallel 分支");
        }
    };

    auto checkTimeWindowClause = [&](const nlohmann::json& item, int line, int col, const std::string& sid) {
        if (!item.contains("time_window") || !item["time_window"].is_object()) return;
        const auto& tw = item["time_window"];
        const int64_t lo = tw.value("at_least_ms", int64_t{0});
        const int64_t hi = tw.value("at_most_ms", int64_t{0});
        if (lo < 0 || hi < lo) {
            addDiag(line, col, "error",
                    "任务 [" + sid + "] 时间窗口 [" + std::to_string(lo) + "ms, " +
                    std::to_string(hi) + "ms] 上下界不合法");
        }
        const std::string ref_id = tw.value("after_step_id", "");
        checkAnchor(ref_id, line, col);
        const bool is_opt = (optional_scope_depth > 0) || item.value("optional", false);
        if (!is_opt && !ref_id.empty() && optional_step_ids.count(ref_id) > 0) {
            addDiag(line, col, "error",
                    "必选步骤 [" + sid + "] 的时间窗口不得依赖可选步骤 [" + ref_id +
                    "]，因可选步骤在运行期可能被跳过或裁剪");
        }
    };

    // 0. Validate roles declared at top level
    if (spec.contains("roles") && spec["roles"].is_array()) {
        for (const auto& r : spec["roles"]) {
            if (!r.is_object()) continue;
            const int ln = r.value("_line", 1);
            const int col = r.value("_col", 1);
            const std::string rname = r.value("name", "");
            if (r.contains("value")) {
                // Role header declarations themselves only warn if an unused role node is offline;
                // actual mandatory active steps/assertions/subscriptions enforce online presence in pretest mode.
                if (r["value"].is_string()) {
                    checkNodeRef(ln, col, r["value"].get<std::string>(), "角色声明 [" + rname + "] ", false);
                } else if (r["value"].is_array()) {
                    if (r["value"].empty()) {
                        addDiag(ln, col, "error", "角色列表 [" + rname + "] 不能为空");
                    }
                    for (const auto& el : r["value"]) {
                        if (el.is_string()) {
                            checkNodeRef(ln, col, el.get<std::string>(), "角色列表 [" + rname + "] ", false);
                        }
                    }
                }
            }
        }
    }

    // 1. Validate optional phase/stage duration budgets
    if (spec.contains("stage_budgets") && spec["stage_budgets"].is_object()) {
        for (auto it = spec["stage_budgets"].begin(); it != spec["stage_budgets"].end(); ++it) {
            if (!it.value().is_number() || it.value().get<int64_t>() <= 0) {
                addDiag(1, 1, "error",
                        "阶段 [" + it.key() + "] 预算时长 budget 必须为大于 0 的时长");
            }
        }
    }

    // 2. Validate periodic attribute sampling rules (derived from `subscribe from`)
    if (spec.contains("sampling_rules") && spec["sampling_rules"].is_array()) {
        for (const auto& sr : spec["sampling_rules"]) {
            const int line = sr.value("_line", 1);
            const int col = sr.value("_col", 1);
            checkAnchor(sr.value("anchor_step_id", ""), line, col);
            checkTimeWindowClause(sr, line, col, sr.value("sub_id", "属性订阅"));
            const int iv = sr.value("interval_ms", 500);
            if (iv < 50 || iv > 60000) {
                addDiag(line, col, "error",
                        "属性订阅采样周期 " + std::to_string(iv) + "ms 超出安全范围 [50, 60000]ms");
            }
            for (const auto& p : sr.value("paths", nlohmann::json::array())) {
                if (p.is_string()) {
                    checkObservablePathExt(line, col, p.get<std::string>(), "订阅观测 ", false, false);
                }
            }
        }
    }

    // 3. Recursive phase item validator
    std::function<void(const nlohmann::json&)> checkItem;
    checkItem = [&](const nlohmann::json& item) {
        if (!item.is_object()) return;
        const int line = item.value("_line", 1);
        const int col = item.value("_col", 1);
        struct OptGuard { int& d; bool a; OptGuard(int& d_, bool a_):d(d_),a(a_){if(a)++d;} ~OptGuard(){if(a)--d;} } opt_g(optional_scope_depth, item.value("optional", false));
        const std::string sid = item.value("step_id", "");
        const std::string itype = item.value("type", "step");

        registerStepId(sid, line, col);
        if (optional_scope_depth > 0 || item.value("optional", false)) {
            if (!sid.empty()) optional_step_ids.insert(sid);
        }
        checkTimeWindowClause(item, line, col, sid);
        checkAnchor(item.value("after_step_id", ""), line, col);

        if (item.contains("side_effect") && item["side_effect"].is_string()) {
            const std::string se = item["side_effect"].get<std::string>();
            if (!se.empty() && se != "readonly" && se != "idempotent" &&
                se != "non_idempotent" && se != "reversible_pair") {
                addDiag(line, col, "error",
                        "任务 [" + sid + "] 副作用类别 [" + se + "] 非法");
            }
        }

        if (itype == "parallel") {
            if (item.contains("sync_tolerance_ms") && item["sync_tolerance_ms"].is_number() &&
                item["sync_tolerance_ms"].get<int64_t>() < 0) {
                addDiag(line, col, "error",
                        "并发块 [" + sid + "] 同步偏差 sync 不能为负数");
            }
            if (!item.contains("branches") || !item["branches"].is_array() || item["branches"].empty()) {
                addDiag(line, col, "warning", "并发块 [" + sid + "] 内未包含任何并行任务分支");
                return;
            }
            const auto dom_before_par = dominating_step_ids;
            const std::string prev_par_id = current_parallel_scope_id;
            current_parallel_scope_id = sid;
            std::vector<std::string> branch_ids;
            std::set<std::pair<std::string, std::string>> batch_hosts;
            for (const auto& br : item["branches"]) {
                if (br.is_object() && generated_members.count(br.value("step_id", ""))) {
                    const auto batch_id = br.value("_expanded_from_task", sid);
                    const auto host = br.value("node_name", "");
                    if (!batch_hosts.emplace(batch_id, host).second) {
                        addDiag(line, col, "error", "批量任务 [" + batch_id + "] 的目标主机 [" + host +
                                "] 重复，请检查主机列表和角色展开结果");
                    }
                }
                // Parallel branches run concurrently without mutual ordering: reset dominators to pre-parallel snapshot!
                dominating_step_ids = dom_before_par;
                checkItem(br);
                if (br.is_object() && !br.value("step_id", "").empty()) {
                    branch_ids.push_back(br.value("step_id", ""));
                }
            }
            current_parallel_scope_id = prev_par_id;
            dominating_step_ids = dom_before_par;
            if (!in_watcher_scope) {
                if (!sid.empty()) dominating_step_ids.insert(sid);
                for (const auto& bid : branch_ids) dominating_step_ids.insert(bid);
            }
            return;
        }

        if (itype == "if_branch") {
            if (item.contains("condition_tree") && item["condition_tree"].is_object()) {
                checkConditionTreeExt(item["condition_tree"], line, col, "条件分支 [" + sid + "] ", false, "");
            }
            const auto dom_before_if = dominating_step_ids;
            const bool prev_cond = in_conditional_scope;
            in_conditional_scope = true;
            if (item.contains("then_items") && item["then_items"].is_array()) {
                dominating_step_ids = dom_before_if;
                for (const auto& sub : item["then_items"]) checkItem(sub);
            }
            if (item.contains("else_items") && item["else_items"].is_array()) {
                dominating_step_ids = dom_before_if;
                for (const auto& sub : item["else_items"]) checkItem(sub);
            }
            in_conditional_scope = prev_cond;
            // Steps inside an if/else branch do NOT dominate steps after the if/else join!
            dominating_step_ids = dom_before_if;
            return;
        }

        if (itype == "retrieve_assign") {
            const std::string tvar = item.value("target_var", "");
            if (tvar.empty()) {
                addDiag(line, col, "error", "retrieve 语句缺少赋值目标角色或变量名");
            }
            const std::string spath = item.value("path", "");
            checkObservablePathExt(line, col, spath, "retrieve 读取 [" + tvar + "] ", false, false);
            return;
        }

        if (itype == "assertion") {
            if (item.contains("condition_tree") && item["condition_tree"].is_object()) {
                checkConditionTreeExt(item["condition_tree"], line, col, "断言 [" + sid + "] ", false, "");
            }
            if (item.value("within_ms", int64_t{0}) < 0 ||
                item.value("hold_ms", int64_t{0}) < 0 ||
                item.value("extended_observe_ms", int64_t{0}) < 0) {
                addDiag(line, col, "error", "断言 [" + sid + "] 的时限/保持/观察期不可为负数");
            }
            const std::string after_sid = item.value("after_step_id", "");
            if (!after_sid.empty()) {
                const bool assert_is_opt = (optional_scope_depth > 0) || item.value("optional", false);
                auto decl_it = all_declared_steps.find(after_sid);
                if (after_sid == sid) {
                    addDiag(line, col, "error",
                            "断言 [" + sid + "] 引用了非法的 after 时间参考步骤 [" + after_sid +
                            "]：原因=自引用；建议改为引用触发该业务响应的前序受控激励任务");
                } else if (decl_it == all_declared_steps.end()) {
                    addDiag(line, col, "error",
                            "断言 [" + sid + "] 引用了未定义的 after 时间参考步骤 [" + after_sid +
                            "]：原因=步骤标识不存在；建议检查拼写并引用前序已声明的受控激励 task 或 parallel 任务组");
                } else if (seen_step_ids.find(after_sid) == seen_step_ids.end() &&
                           current_parallel_scope_id != decl_it->second.enclosing_parallel_id) {
                    addDiag(line, col, "error",
                            "断言 [" + sid + "] 引用了后置步骤 [" + after_sid +
                            "]（声明于第 " + std::to_string(decl_it->second.line) +
                            " 行）：原因=前向引用，断言执行时参考事件尚未发生；建议将参考激励任务移至该断言之前");
                } else {
                    const StepDeclMeta& ref_m = decl_it->second;
                    if (!current_parallel_scope_id.empty() &&
                        (ref_m.enclosing_parallel_id == current_parallel_scope_id || after_sid == current_parallel_scope_id)) {
                        addDiag(line, col, "error",
                                "断言 [" + sid + "] 不能将同一 parallel 块 [" + current_parallel_scope_id +
                                "] 内的无序并发分支 [" + after_sid +
                                "] 作为 after 时间参考：原因=并发分支间无确定先后执行关系；建议将断言移至 parallel 块汇合点之后");
                    } else if (dominating_step_ids.find(after_sid) == dominating_step_ids.end()) {
                        if (ref_m.in_async_watcher) {
                            addDiag(line, col, "error",
                                    "断言 [" + sid + "] 不能引用异步 when 触发块内的步骤 [" + after_sid +
                                    "]：原因=异步事件运行期可能未触发；建议引用必经主干路径上的受控激励任务");
                        } else if (ref_m.in_conditional_branch) {
                            addDiag(line, col, "error",
                                    "断言 [" + sid + "] 不能引用条件分支 if/else 内部步骤 [" + after_sid +
                                    "]：原因=条件分支未命中时该参考任务不会执行；建议将断言置于同一条件分支内部或改引外层必经任务");
                        } else {
                            addDiag(line, col, "error",
                                    "断言 [" + sid + "] 的 after 时间参考步骤 [" + after_sid +
                                    "] 不在当前断言的必经前驱路径上；建议引用顺序前序完成的受控激励任务");
                        }
                    } else if (ref_m.stage == "环境清理") {
                        addDiag(line, col, "error",
                                "断言 [" + sid + "] 不能引用环境清理阶段步骤 [" + after_sid + "] 作为业务响应参考");
                    } else if (ref_m.kind == "assertion") {
                        addDiag(line, col, "error",
                                "断言 [" + sid + "] 不能引用另一业务断言 [" + after_sid +
                                "] 作为 after 时间参考：原因=assert 属于观测核验而非测试激励事件；建议共享引用原始激励 task（如 after E_FAULT）");
                    } else if (ref_m.kind == "wait") {
                        addDiag(line, col, "error",
                                "断言 [" + sid + "] 不能引用同步等待步骤 [" + after_sid +
                                "] 作为 after 时间参考：原因=wait 属于流程同步屏障而非受控测试激励；建议改为引用施加激励的 task 步骤");
                    } else if (ref_m.kind == "retrieve_assign" || ref_m.kind == "if_branch" || ref_m.kind == "watcher") {
                        addDiag(line, col, "error",
                                "断言 [" + sid + "] 不能引用非激励步骤 [" + after_sid +
                                "]（类型=" + ref_m.kind + "）：建议引用实际执行 exec 受控操作的 task 或 parallel 任务组");
                    } else if (!ref_m.has_controllable_stimulus) {
                        addDiag(line, col, "error",
                                "断言 [" + sid + "] 引用的步骤 [" + after_sid +
                                "] 未包含任何受控激励操作（仅含等待或空操作）：建议引用包含 exec 指令的任务或并行任务组");
                    } else if (!assert_is_opt && (ref_m.is_optional || optional_step_ids.count(after_sid) > 0 || !ref_m.has_mandatory_stimulus)) {
                        addDiag(line, col, "error",
                                "必选断言 [" + sid + "] 的 after 时间参考步骤不得引用可选步骤或全可选任务组 [" + after_sid +
                                "]：原因=可选步骤在运行期可能被跳过或裁剪；建议引用必选激励任务或将断言一并放入 optional 块");
                    }
                }
            }
            return;
        }

        if (itype == "wait" || item.value("action", "") == "wait" || item.value("action", "") == "wait_until") {
            const std::string wait_node = item.value("node_name", "");
            if (!wait_node.empty()) {
                checkNodeRef(line, col, wait_node, "节点测试任务 [" + sid + "] ");
            }
            const std::string act = item.value("action", "wait");
            if (act == "wait_until") {
                if (item.contains("condition_tree") && item["condition_tree"].is_object() &&
                    !item["condition_tree"].empty()) {
                    checkConditionTreeExt(item["condition_tree"], line, col, "等待条件 [" + sid + "] ", false, "");
                } else if (item.contains("path")) {
                    checkObservablePathExt(line, col, item.value("path", ""), "等待条件 [" + sid + "] ", false, false);
                }
                if (item.value("timeout_ms", int64_t{0}) <= 0) {
                    addDiag(line, col, "error", "条件等待 [" + sid + "] 的 timeout 必须大于 0");
                }
            } else {
                if (item.value("duration_ms", int64_t{0}) < 0) {
                    addDiag(line, col, "error", "等待 [" + sid + "] 的时长不能为负数");
                }
            }
            return;
        }

        // type == "task" (L2 NodeTask with L3 operations) or legacy single "step"
        const std::string step_node = item.value("node_name", "");
        const bool item_is_mandatory = !item.value("optional", false);
        checkNodeRef(line, col, step_node, "节点测试任务 [" + sid + "] ", item_is_mandatory);

        if (item.contains("gate_condition_tree") && item["gate_condition_tree"].is_object() &&
            !item["gate_condition_tree"].empty()) {
            checkConditionTreeExt(item["gate_condition_tree"], line, col,
                                  "节点任务 [" + sid + "] 本地 guard ", false, step_node);
        }

        if (item.contains("operations") && item["operations"].is_array() && !item["operations"].empty()) {
            for (const auto& op : item["operations"]) {
                if (!op.is_object()) continue;
                const int oln = op.value("_line", line);
                const int ocol = op.value("_col", col);
                const std::string oact = op.value("action", "exec");
                if (oact == "wait") {
                    if (op.value("duration_ms", int64_t{0}) < 0) {
                        addDiag(oln, ocol, "error", "节点任务 [" + sid + "] 内部 wait 时长不能为负数");
                    }
                    continue;
                }
                const std::string op_path = op.value("path", "");
                const nlohmann::json op_args = op.value("args", nlohmann::json::object());
                checkCallableCommand(oln, ocol, step_node, op_path, op_args, sid);
                if (op.contains("guard_condition_tree") && op["guard_condition_tree"].is_object() &&
                    !op["guard_condition_tree"].empty()) {
                    checkConditionTreeExt(op["guard_condition_tree"], oln, ocol,
                                          "节点任务 [" + sid + "] 操作本地 guard ", false, step_node);
                }
            }
            if (!in_watcher_scope && !sid.empty()) {
                dominating_step_ids.insert(sid);
            }
            return;
        }

        const std::string cmd_path = item.value("path", "");
        const nlohmann::json cmd_args = item.value("args", nlohmann::json::object());
        checkCallableCommand(line, col, step_node, cmd_path, cmd_args, sid);
        if (!in_watcher_scope && !sid.empty()) {
            dominating_step_ids.insert(sid);
        }
    };

    // Determine ordered phase list
    std::vector<std::string> phase_order;
    if (spec.contains("phase_order") && spec["phase_order"].is_array()) {
        for (const auto& p : spec["phase_order"]) {
            if (p.is_string() && !p.get<std::string>().empty()) {
                phase_order.push_back(p.get<std::string>());
            }
        }
    }
    if (phase_order.empty() && spec.contains("stages") && spec["stages"].is_object()) {
        for (const char* def_stg : {"环境准备", "测试执行", "环境清理"}) {
            if (spec["stages"].contains(def_stg)) phase_order.push_back(def_stg);
        }
        for (auto it = spec["stages"].begin(); it != spec["stages"].end(); ++it) {
            if (std::find(phase_order.begin(), phase_order.end(), it.key()) == phase_order.end()) {
                phase_order.push_back(it.key());
            }
        }
    }

    if (spec.contains("stages") && spec["stages"].is_object()) {
        for (const auto& stg : phase_order) {
            current_stage_name = stg;
            if (stg == "环境清理") {
                dominating_step_ids.clear();
            }
            if (spec["stages"].contains(stg) && spec["stages"][stg].is_array()) {
                for (const auto& item : spec["stages"][stg]) {
                    checkItem(item);
                }
            }
        }
    }

    // 4. Validate DataTable window subscriptions (both per-phase and "*" cross-phase)
    if (spec.contains("table_subscriptions") && spec["table_subscriptions"].is_object()) {
        for (auto sit = spec["table_subscriptions"].begin(); sit != spec["table_subscriptions"].end(); ++sit) {
            if (!sit.value().is_array()) continue;
            for (const auto& sub : sit.value()) {
                if (!sub.is_object()) continue;
                const int line = sub.value("_line", sub.value("line", 1));
                const int col = sub.value("_col", sub.value("column", 1));
                const std::string sub_id = sub.value("sub_id", "");
                if (!sub_id.empty()) {
                    registerStepId(sub_id, line, col);
                }
                const int poll_iv = sub.value("poll_interval_ms", 100);
                if (poll_iv < 10 || poll_iv > 60000) {
                    addDiag(line, col, "error",
                            "数据表订阅 [" + sub_id + "] 采样周期 " + std::to_string(poll_iv) +
                            "ms 超出安全范围 [10, 60000]ms");
                }
                if (sub.value("lead_ms", int64_t{0}) < 0 ||
                    sub.value("cover_ms", int64_t{0}) < 0 ||
                    sub.value("setup_budget_ms", int64_t{200}) < 0) {
                    addDiag(line, col, "error",
                            "数据表订阅 [" + sub_id + "] 的 start/duration/setup_budget 不可为负数");
                }
                checkAnchor(sub.value("anchor_step_id", ""), line, col);
                checkTimeWindowClause(sub, line, col, sub_id);

                const std::string tpath = sub.value("table_path", "");
                if (!tpath.empty()) {
                    checkObservablePathExt(line, col, tpath, "数据表订阅 [" + sub_id + "] ", false, true);
                }
                if (sub.contains("stop_condition_tree") && sub["stop_condition_tree"].is_object() &&
                    !sub["stop_condition_tree"].empty()) {
                    checkConditionTreeExt(sub["stop_condition_tree"], line, col,
                                          "订阅收束条件 [" + sub_id + "] ", false, "");
                }
            }
        }
    }

    // 5. Validate asynchronous `when` event watchers
    if (spec.contains("event_watchers") && spec["event_watchers"].is_array()) {
        for (const auto& ew : spec["event_watchers"]) {
            if (!ew.is_object()) continue;
            const int line = ew.value("_line", 1);
            const int col = ew.value("_col", 1);
            const std::string wid = ew.value("watcher_id", "");
            if (!wid.empty()) registerStepId(wid, line, col);
            if (ew.contains("condition_tree") && ew["condition_tree"].is_object()) {
                checkConditionTreeExt(ew["condition_tree"], line, col, "异步事件触发器 [" + wid + "] ", false, "");
            }
            if (ew.contains("actions") && ew["actions"].is_array()) {
                const bool prev_w = in_watcher_scope;
                const auto dom_snap = dominating_step_ids;
                in_watcher_scope = true;
                for (const auto& act : ew["actions"]) checkItem(act);
                in_watcher_scope = prev_w;
                dominating_step_ids = dom_snap;
            }
        }
    }

    return ok;
}

}  // namespace thesis
