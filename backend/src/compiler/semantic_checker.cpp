#include "compiler/semantic_checker.hpp"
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
                               std::vector<nlohmann::json>& diagnostics) {
    bool ok = true;
    std::unordered_map<std::string, int> seen_step_ids;
    std::unordered_set<std::string> warned_offline_nodes;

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

    auto checkNodeRef = [&](int line, int col, const std::string& node_name, const std::string& ctx_label) -> bool {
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
                if (warned_offline_nodes.insert(node_name).second) {
                    addDiag(line, col, "warning",
                            "受控节点当前处于离线状态: [" + node_name + "]");
                }
            }
        }
        return true;
    };

    auto getOnlineSubtreeIfReady = [&](const std::string& owner_node) -> nlohmann::json {
        if (!global_tree || owner_node.empty()) return nlohmann::json::object();
        if (!global_tree->hasNodeConfigured(owner_node) || !global_tree->isNodeOnline(owner_node)) {
            return nlohmann::json::object();
        }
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
        if (!checkNodeRef(line, col, owner, ctx_label + "路径")) {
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
        if (!checkNodeRef(line, col, owner.empty() ? step_node : owner, "任务 [" + step_id + "] ")) {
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
    };

    // 0. Validate roles declared at top level
    if (spec.contains("roles") && spec["roles"].is_array()) {
        for (const auto& r : spec["roles"]) {
            if (!r.is_object()) continue;
            const int ln = r.value("_line", 1);
            const int col = r.value("_col", 1);
            const std::string rname = r.value("name", "");
            if (r.contains("value")) {
                if (r["value"].is_string()) {
                    checkNodeRef(ln, col, r["value"].get<std::string>(), "角色声明 [" + rname + "] ");
                } else if (r["value"].is_array()) {
                    if (r["value"].empty()) {
                        addDiag(ln, col, "error", "角色列表 [" + rname + "] 不能为空");
                    }
                    for (const auto& el : r["value"]) {
                        if (el.is_string()) {
                            checkNodeRef(ln, col, el.get<std::string>(), "角色列表 [" + rname + "] ");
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
        const std::string sid = item.value("step_id", "");
        const std::string itype = item.value("type", "step");

        registerStepId(sid, line, col);
        checkTimeWindowClause(item, line, col, sid);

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
            for (const auto& br : item["branches"]) {
                checkItem(br);
            }
            return;
        }

        if (itype == "if_branch") {
            if (item.contains("condition_tree") && item["condition_tree"].is_object()) {
                checkConditionTreeExt(item["condition_tree"], line, col, "条件分支 [" + sid + "] ", false, "");
            }
            if (item.contains("then_items") && item["then_items"].is_array()) {
                for (const auto& sub : item["then_items"]) checkItem(sub);
            }
            if (item.contains("else_items") && item["else_items"].is_array()) {
                for (const auto& sub : item["else_items"]) checkItem(sub);
            }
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
        checkNodeRef(line, col, step_node, "节点测试任务 [" + sid + "] ");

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
            return;
        }

        const std::string cmd_path = item.value("path", "");
        const nlohmann::json cmd_args = item.value("args", nlohmann::json::object());
        checkCallableCommand(line, col, step_node, cmd_path, cmd_args, sid);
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
                for (const auto& act : ew["actions"]) checkItem(act);
            }
        }
    }

    return ok;
}

}  // namespace thesis
