#include "compiler/semantic_checker.hpp"
#include <algorithm>
#include <cstdint>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include "center/assertion_evaluator.hpp"

namespace thesis {

namespace {

std::string normalizePath(const std::string& raw) {
    if (raw.empty() || raw == "/") return "/root";
    std::string p = raw;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    if (p.front() != '/') p = "/" + p;
    return p;
}

std::vector<std::string> splitPathSegments(const std::string& path) {
    std::string norm = normalizePath(path);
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
    const std::string rc_suffix = ".#rowCount";
    if (raw_query.size() > rc_suffix.size() &&
        raw_query.compare(raw_query.size() - rc_suffix.size(), rc_suffix.size(), rc_suffix) == 0) {
        qp.base_path = normalizePath(raw_query.substr(0, raw_query.size() - rc_suffix.size()));
        qp.want_row_count = true;
        return qp;
    }
    auto lb = raw_query.find('[');
    auto rb = (lb != std::string::npos) ? raw_query.find(']', lb + 1) : std::string::npos;
    if (lb != std::string::npos && rb != std::string::npos) {
        qp.base_path = normalizePath(raw_query.substr(0, lb));
        qp.has_bracket = true;
        if (rb + 2 <= raw_query.size() && raw_query[rb + 1] == '.') {
            qp.target_col = raw_query.substr(rb + 2);
        }
        return qp;
    }
    qp.base_path = normalizePath(raw_query);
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
        if (s.size() > 2 && s.substr(s.size() - 2) == "ms") {
            s = s.substr(0, s.size() - 2);
        }
        try {
            std::size_t pos = 0;
            double d = std::stod(s, &pos);
            if (pos == s.size()) {
                out = d;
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

    auto checkNodeRef = [&](int line, int col, const std::string& node_name, const std::string& ctx_label) -> bool {
        if (node_name.empty()) {
            addDiag(line, col, "error", ctx_label + " 未指定受控节点名称");
            return false;
        }
        if (global_tree) {
            if (!global_tree->hasNodeConfigured(node_name)) {
                addDiag(line, col, "error",
                        "受控节点 [" + node_name + "] 未在 cluster_nodes.json 集群配置中定义");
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
                                      bool allow_bare_datatable) {
        if (raw_path.empty() || raw_path.rfind("/root/", 0) != 0) {
            addDiag(line, col, "error", ctx_label + " 引用了非法观测路径 [" + raw_path + "]（须以 /root/<节点>/ 开头）");
            return;
        }
        std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(raw_path);
        if (allow_dynamic_owner && owner.find("${") != std::string::npos) {
            return;
        }
        if (!checkNodeRef(line, col, owner, ctx_label + "路径")) {
            return;
        }
        nlohmann::json subtree = getOnlineSubtreeIfReady(owner);
        if (subtree.empty()) return;

        QueryParts qp = splitQueryExpression(raw_path);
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
                        "属性路径 [" + qp.base_path + "] 不是数据表(DataTable)，不支持行或列查询语法");
            }
            return;
        }
        if (rtype == "DataTable") {
            if (!qp.want_row_count && !qp.has_bracket) {
                if (allow_bare_datatable) {
                    return;
                }
                addDiag(line, col, "error",
                        "数据表路径 [" + raw_path + "] 须指定 .#rowCount 或 [行条件].列名 查询表达式");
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

    auto checkObservablePath = [&](int line, int col, const std::string& raw_path, const std::string& ctx_label) {
        checkObservablePathExt(line, col, raw_path, ctx_label, false, false);
    };

    auto checkCallablePath = [&](int line,
                                 int col,
                                 const std::string& step_node,
                                 const std::string& raw_path,
                                 const std::string& step_id) {
        if (raw_path.empty() || raw_path.rfind("/root/", 0) != 0) {
            addDiag(line, col, "error",
                    "步骤 [" + step_id + "] 调用路径非法: [" + raw_path + "]（须以 /root/<节点>/ 开头）");
            return;
        }
        std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(raw_path);
        if (!checkNodeRef(line, col, owner, "步骤 [" + step_id + "] 命令路径")) {
            return;
        }
        if (!step_node.empty() && !owner.empty() && step_node != owner) {
            addDiag(line, col, "error",
                    "步骤 [" + step_id + "] 声明节点 [" + step_node + "] 与命令路径所属节点 [" + owner + "] 不一致");
            return;
        }

        nlohmann::json subtree = getOnlineSubtreeIfReady(owner);
        if (subtree.empty()) return;

        std::string norm = normalizePath(raw_path);
        const nlohmann::json* target = findNodeInSubtree(subtree, norm);
        if (!target) {
            const std::string suf1 = "/Execute";
            const std::string suf2 = "/execute";
            if (norm.size() > suf1.size() &&
                (norm.compare(norm.size() - suf1.size(), suf1.size(), suf1) == 0 ||
                 norm.compare(norm.size() - suf2.size(), suf2.size(), suf2) == 0)) {
                target = findNodeInSubtree(subtree, norm.substr(0, norm.size() - suf1.size()));
            }
        }
        if (!target) {
            addDiag(line, col, "error",
                    "节点 [" + owner + "] 资源树中不存在命令路径: " + norm);
            return;
        }

        const std::string rtype = target->value("resourceType", "");
        if (rtype == "Command") return;
        if (rtype == "Attribute") {
            if (target->value("readOnly", true)) {
                addDiag(line, col, "error",
                        "路径 [" + norm + "] 为只读观测属性(Attribute)，禁止作为命令调用或写入");
            }
            return;
        }
        addDiag(line, col, "error",
                "路径 [" + norm + "] 类型为 " + rtype + "，不是可执行命令(Command)");
    };

    std::function<void(const nlohmann::json&, int, int, const std::string&, bool)> checkConditionTreeExt;
    checkConditionTreeExt = [&](const nlohmann::json& ctree,
                                int line,
                                int col,
                                const std::string& ctx_label,
                                bool allow_dynamic_owner) {
        if (!ctree.is_object() || ctree.empty()) return;
        std::string kind = ctree.value("kind", "compare");
        if (kind == "logic") {
            if (ctree.contains("left")) checkConditionTreeExt(ctree["left"], line, col, ctx_label, allow_dynamic_owner);
            if (ctree.contains("right")) checkConditionTreeExt(ctree["right"], line, col, ctx_label, allow_dynamic_owner);
            return;
        }
        std::string p = ctree.value("path", "");
        checkObservablePathExt(line, col, p, ctx_label, allow_dynamic_owner, false);
        if (ctree.value("op", "") == "abs_diff_le" && ctree.contains("expected") && ctree["expected"].is_object()) {
            std::string ref_p = ctree["expected"].value("ref_path", "");
            checkObservablePathExt(line, col, ref_p, ctx_label + "参考对比", allow_dynamic_owner, false);
        }
    };

    auto checkConditionTree = [&](const nlohmann::json& ctree, int line, int col, const std::string& ctx_label) {
        checkConditionTreeExt(ctree, line, col, ctx_label, false);
    };

    auto checkItemModifiers = [&](const nlohmann::json& item, int line, int col, const std::string& sid) {
        if (item.contains("side_effect") && item["side_effect"].is_string()) {
            const std::string se = item["side_effect"].get<std::string>();
            if (!se.empty() &&
                se != "readonly" &&
                se != "idempotent" &&
                se != "non_idempotent" &&
                se != "reversible_pair") {
                addDiag(line, col, "error",
                        "步骤 [" + sid + "] 副作用类别 [" + se +
                        "] 非法，仅支持 readonly / idempotent / non_idempotent / reversible_pair");
            }
        }
        if (item.contains("gate_condition_tree") && item["gate_condition_tree"].is_object() &&
            !item["gate_condition_tree"].empty()) {
            checkConditionTree(item["gate_condition_tree"], line, col, "步骤门控条件 [" + sid + "] ");
        }
    };

    auto registerStepId = [&](const std::string& sid, int line, int col) {
        if (sid.empty()) {
            addDiag(line, col, "error", "存在空的步骤 ID");
            return;
        }
        auto [it, inserted] = seen_step_ids.emplace(sid, line);
        if (!inserted) {
            addDiag(line, col, "error",
                    "步骤 ID [" + sid + "] 重复定义（首次定义于第 " + std::to_string(it->second) + " 行）");
        }
    };

    // 0. Validate optional stage duration budgets
    if (spec.contains("stage_budgets") && spec["stage_budgets"].is_object()) {
        for (auto it = spec["stage_budgets"].begin(); it != spec["stage_budgets"].end(); ++it) {
            if (!it.value().is_number() || it.value().get<int64_t>() <= 0) {
                addDiag(1, 1, "error",
                        "阶段 [" + it.key() + "] 上限时长必须为大于 0 的整数毫秒");
            }
        }
    }

    // 1. Validate periodic sampling declarations
    if (spec.contains("sampling_rules") && spec["sampling_rules"].is_array()) {
        for (const auto& sr : spec["sampling_rules"]) {
            int line = sr.value("_line", 1);
            int col = sr.value("_col", 1);
            int iv = sr.value("interval_ms", 500);
            if (iv < 50 || iv > 60000) {
                addDiag(line, col, "error",
                        "采样周期 " + std::to_string(iv) + "ms 超出安全范围 [50, 60000]ms");
            }
            std::unordered_set<std::string> declared_nodes;
            for (const auto& n : sr.value("nodes", nlohmann::json::array())) {
                if (n.is_string()) {
                    std::string nn = n.get<std::string>();
                    checkNodeRef(line, col, nn, "采样声明");
                    declared_nodes.insert(nn);
                }
            }
            for (const auto& p : sr.value("paths", nlohmann::json::array())) {
                if (!p.is_string()) continue;
                std::string path_str = p.get<std::string>();
                checkObservablePath(line, col, path_str, "采样");
                std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(path_str);
                if (!owner.empty() && !declared_nodes.empty() && declared_nodes.find(owner) == declared_nodes.end()) {
                    addDiag(line, col, "warning",
                            "采样路径 [" + path_str + "] 所属节点 [" + owner + "] 未包含在该采样块的节点列表中");
                }
            }
        }
    }

    // 2. Recursive stage items validator
    std::function<void(const nlohmann::json&)> checkItem;
    checkItem = [&](const nlohmann::json& item) {
        if (!item.is_object()) return;
        const int line = item.value("_line", 1);
        const int col = item.value("_col", 1);
        const std::string sid = item.value("step_id", "");
        const std::string itype = item.value("type", "step");

        registerStepId(sid, line, col);
        checkItemModifiers(item, line, col, sid);

        if (itype == "parallel") {
            if (item.contains("sync_tolerance_ms") && item["sync_tolerance_ms"].is_number() &&
                item["sync_tolerance_ms"].get<int64_t>() < 0) {
                addDiag(line, col, "error",
                        "并发块 [" + sid + "] 同步偏差容忍度不能为负数");
            }
            if (!item.contains("branches") || !item["branches"].is_array() || item["branches"].empty()) {
                addDiag(line, col, "warning", "并发块 [" + sid + "] 内未包含任何分支步骤");
                return;
            }
            for (const auto& br : item["branches"]) {
                checkItem(br);
            }
            return;
        }

        if (itype == "if_branch") {
            if (item.contains("condition_tree") && item["condition_tree"].is_object()) {
                checkConditionTree(item["condition_tree"], line, col, "条件分支 [" + sid + "] ");
            } else if (item.contains("path")) {
                checkObservablePath(line, col, item.value("path", ""), "条件分支 [" + sid + "] ");
            }
            if (item.contains("then_items") && item["then_items"].is_array()) {
                for (const auto& sub : item["then_items"]) checkItem(sub);
            }
            if (item.contains("else_items") && item["else_items"].is_array()) {
                for (const auto& sub : item["else_items"]) checkItem(sub);
            }
            return;
        }

        const std::string node_name = item.value("node_name", "");
        checkNodeRef(line, col, node_name, "步骤 [" + sid + "]");

        // Validate optional Stage 3 time_window if present
        if (item.contains("time_window") && item["time_window"].is_object()) {
            int64_t lo = item["time_window"].value("at_least_ms", 0);
            int64_t hi = item["time_window"].value("at_most_ms", 0);
            if (lo < 0 || hi < lo) {
                addDiag(line, col, "error",
                        "步骤 [" + sid + "] 时间窗口 [" + std::to_string(lo) + "ms, " +
                        std::to_string(hi) + "ms] 上下界不合法");
            }
        }

        if (itype == "assertion") {
            if (item.contains("condition_tree") && item["condition_tree"].is_object()) {
                checkConditionTree(item["condition_tree"], line, col, "断言 [" + sid + "] ");
            } else {
                checkObservablePath(line, col, item.value("path", ""), "断言 [" + sid + "] ");
                if (item.value("op", "") == "abs_diff_le" &&
                    item.contains("expected") && item["expected"].is_object()) {
                    checkObservablePath(line, col, item["expected"].value("ref_path", ""),
                                        "断言 [" + sid + "] 参考对比");
                }
            }
            return;
        }

        const std::string action = item.value("action", "command");
        if (action == "wait") {
            int64_t dur = item.value("duration_ms", 0);
            if (dur < 0 || dur > 600000) {
                addDiag(line, col, "error",
                        "等待步骤 [" + sid + "] 时长 " + std::to_string(dur) + "ms 超出合理范围 [0, 600000]ms");
            }
            return;
        }

        if (action == "wait_until") {
            std::string path = item.value("path", "");
            std::string owner = AssertionEvaluator::extractOwnerNodeFromPath(path);
            if (!node_name.empty() && !owner.empty() && node_name != owner) {
                addDiag(line, col, "error",
                        "等待直到步骤 [" + sid + "] 声明节点 [" + node_name +
                        "] 与监听路径所属节点 [" + owner + "] 不一致");
            }
            checkObservablePath(line, col, path, "等待直到 [" + sid + "] ");
            int64_t tmo = item.value("timeout_ms", 0);
            if (tmo <= 0 || tmo > 600000) {
                addDiag(line, col, "error",
                        "等待直到步骤 [" + sid + "] 超时时间 " + std::to_string(tmo) + "ms 须在 (0, 600000]ms 内");
            }
            return;
        }

        // action == "command" (including DRMS statement & fault injection)
        const std::string path = item.value("path", "");
        checkCallablePath(line, col, node_name, path, sid);

        const std::string category = item.value("category", "command");
        const bool is_fault_cmd =
            (category == "fault") ||
            (path.find("/故障注入控制/注入") != std::string::npos) ||
            (path.find("/故障注入控制/暂停") != std::string::npos);

        if (is_fault_cmd) {
            const auto args = item.value("args", nlohmann::json::object());
            double dur_ms = 0.0;
            if (!args.is_object() || !args.contains("duration_ms") || !extractNumericMs(args["duration_ms"], dur_ms)) {
                addDiag(line, col, "error",
                        "故障注入步骤 [" + sid + "] 必须指定数值型 duration_ms 参数（安全范围 [500, 300000]ms）");
            } else if (dur_ms < 500.0 || dur_ms > 300000.0) {
                addDiag(line, col, "error",
                        "故障注入步骤 [" + sid + "] 的 duration_ms (" +
                        std::to_string(static_cast<int64_t>(dur_ms)) +
                        "ms) 超出安全范围 [500, 300000]ms");
            }
        }
    };

    if (spec.contains("stages") && spec["stages"].is_object()) {
        for (const char* stg_c : {"环境准备", "测试执行", "环境清理"}) {
            const std::string stg(stg_c);
            if (!spec["stages"].contains(stg) || !spec["stages"][stg].is_array()) continue;
            for (const auto& item : spec["stages"][stg]) {
                checkItem(item);
            }
        }
    }

    if (spec.contains("table_subscriptions") && spec["table_subscriptions"].is_object()) {
        for (const char* stg_c : {"环境准备", "测试执行", "环境清理"}) {
            const std::string stg(stg_c);
            if (!spec["table_subscriptions"].contains(stg) ||
                !spec["table_subscriptions"][stg].is_array()) {
                continue;
            }
            for (const auto& sub : spec["table_subscriptions"][stg]) {
                if (!sub.is_object()) continue;
                int line = sub.value("_line", sub.value("line", 1));
                int col = sub.value("_col", sub.value("column", 1));
                std::string sub_id = sub.value("sub_id", "");
                registerStepId(sub_id, line, col);

                int64_t poll_iv = sub.value("poll_interval_ms", int64_t{100});
                if (poll_iv < 10 || poll_iv > 60000) {
                    addDiag(line, col, "error",
                            "数据表订阅 [" + sub_id + "] 轮询周期 " + std::to_string(poll_iv) +
                            "ms 超出安全范围 [10, 60000]ms");
                }
                if (sub.value("lead_ms", int64_t{0}) < 0 ||
                    sub.value("cover_ms", int64_t{0}) < 0 ||
                    sub.value("setup_budget_ms", int64_t{200}) < 0) {
                    addDiag(line, col, "error",
                            "数据表订阅 [" + sub_id + "] 的提前量/覆盖时长/建链上限不可为负数");
                }
                if (sub.contains("time_window") && sub["time_window"].is_object()) {
                    int64_t lo = sub["time_window"].value("at_least_ms", int64_t{0});
                    int64_t hi = sub["time_window"].value("at_most_ms", int64_t{0});
                    if (lo < 0 || hi < lo) {
                        addDiag(line, col, "error",
                                "数据表订阅 [" + sub_id + "] 时间窗口 [" + std::to_string(lo) + "ms, " +
                                std::to_string(hi) + "ms] 上下界不合法");
                    }
                }

                for (const auto& n : sub.value("nodes", nlohmann::json::array())) {
                    if (n.is_string()) {
                        checkNodeRef(line, col, n.get<std::string>(), "数据表订阅 [" + sub_id + "]");
                    }
                }

                if (sub.contains("per_node_paths") && sub["per_node_paths"].is_object() &&
                    !sub["per_node_paths"].empty()) {
                    for (auto it = sub["per_node_paths"].begin(); it != sub["per_node_paths"].end(); ++it) {
                        if (it.value().is_string()) {
                            checkObservablePathExt(line, col, it.value().get<std::string>(),
                                                   "数据表订阅 [" + sub_id + "] ", false, true);
                        }
                    }
                } else {
                    std::string tpath = sub.value("table_path", "");
                    checkObservablePathExt(line, col, tpath, "数据表订阅 [" + sub_id + "] ", false, true);
                }

                if (sub.contains("stop_condition_tree") && sub["stop_condition_tree"].is_object() &&
                    !sub["stop_condition_tree"].empty()) {
                    checkConditionTree(sub["stop_condition_tree"], line, col,
                                       "数据表订阅收束条件 [" + sub_id + "] ");
                }
            }
        }
    }

    if (spec.contains("rebind_rules") && spec["rebind_rules"].is_array()) {
        for (const auto& rb : spec["rebind_rules"]) {
            if (!rb.is_object()) continue;
            int line = rb.value("_line", rb.value("line", 1));
            int col = rb.value("_col", rb.value("column", 1));
            std::string rid = rb.value("rule_id", "");
            registerStepId(rid, line, col);

            std::string target_param = rb.value("target_param", "");
            if (target_param.empty()) {
                addDiag(line, col, "error", "重绑定规则 [" + rid + "] 缺少目标参数名");
            }
            if (rb.contains("trigger_condition_tree") && rb["trigger_condition_tree"].is_object()) {
                checkConditionTree(rb["trigger_condition_tree"], line, col, "重绑定触发条件 [" + rid + "] ");
            }
            std::string sq = rb.value("source_query", "");
            checkObservablePath(line, col, sq, "重绑定源路径 [" + rid + "] ");

            if (rb.contains("readiness_checks") && rb["readiness_checks"].is_array()) {
                for (const auto& rc : rb["readiness_checks"]) {
                    if (rc.is_object() && rc.contains("condition_tree") && rc["condition_tree"].is_object()) {
                        checkConditionTreeExt(rc["condition_tree"], line, col,
                                              "重绑定就绪核验 [" + rid + "] ", true);
                    }
                }
            }
        }
    }

    if (spec.contains("event_watchers") && spec["event_watchers"].is_array()) {
        for (const auto& ew : spec["event_watchers"]) {
            int line = ew.value("_line", 1);
            int col = ew.value("_col", 1);
            std::string wid = ew.value("watcher_id", "");
            if (!wid.empty()) registerStepId(wid, line, col);
            if (ew.contains("condition_tree") && ew["condition_tree"].is_object()) {
                checkConditionTree(ew["condition_tree"], line, col, "事件触发器 [" + wid + "] ");
            }
            if (ew.contains("actions") && ew["actions"].is_array()) {
                for (const auto& act : ew["actions"]) checkItem(act);
            }
        }
    }

    return ok;
}

}  // namespace thesis
