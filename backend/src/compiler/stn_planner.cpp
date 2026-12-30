#include "compiler/stn_planner.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <functional>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "center/assertion_evaluator.hpp"
#include "common/path_lock_manager.hpp"
#include "common/resource_tree.hpp"

namespace thesis {

namespace {

constexpr int64_t kStnInf = 1000000000000LL;  // 10^12 ms (~31.7 years), overflow-safe for int64_t

struct StnVertex {
    std::string id;
    std::string owner_id;
    int line = 1;
    int col = 1;
    bool optional = false;
    std::string pair_id;
    std::string test_item;
};

struct StnEdge {
    int from = 0;
    int to = 0;
    int64_t weight = 0;  // Represents difference constraint: X[to] - X[from] <= weight
    std::string label;
    std::string owner_id;
    int line = 1;
    int col = 1;
};

struct StnCycleInfo {
    bool has_negative_cycle = false;
    int64_t total_weight_ms = 0;
    std::vector<int> edge_indices;
    std::vector<std::string> vertex_ids;
    std::vector<std::string> conflict_ids;
    int line = 1;
    int col = 1;
    std::string summary;
};

struct StnBellmanFordOutput {
    bool feasible = true;
    StnCycleInfo cycle;
    std::vector<int64_t> earliest_ms;  // t_plan[i] = t_min[i] = -d(i, X0)
    std::vector<int64_t> latest_ms;    // t_max[i]  = d(X0, i), or >= kStnInf/2 if unbounded
};

class StnDistanceGraph {
public:
    int ensureVertex(const std::string& id,
                     const std::string& owner_id = "",
                     int line = 1,
                     int col = 1,
                     bool optional = false,
                     const std::string& pair_id = "",
                     const std::string& test_item = "") {
        auto it = index_by_id_.find(id);
        if (it != index_by_id_.end()) {
            auto& v = vertices_[static_cast<std::size_t>(it->second)];
            if (v.owner_id.empty() && !owner_id.empty()) v.owner_id = owner_id;
            if (v.line <= 1 && line > 1) {
                v.line = line;
                v.col = col;
            }
            if (optional) v.optional = true;
            if (v.pair_id.empty() && !pair_id.empty()) v.pair_id = pair_id;
            if (v.test_item.empty() && !test_item.empty()) v.test_item = test_item;
            return it->second;
        }
        int idx = static_cast<int>(vertices_.size());
        vertices_.push_back({id, owner_id, std::max(1, line), std::max(1, col), optional, pair_id, test_item});
        index_by_id_[id] = idx;
        return idx;
    }

    bool hasVertex(const std::string& id) const {
        return index_by_id_.find(id) != index_by_id_.end();
    }

    int vertexIndex(const std::string& id) const {
        auto it = index_by_id_.find(id);
        return (it != index_by_id_.end()) ? it->second : -1;
    }

    // X[to] - X[from] <= max_diff
    void addUpperBound(int from,
                       int to,
                       int64_t max_diff,
                       const std::string& label,
                       const std::string& owner_id = "",
                       int line = 1,
                       int col = 1) {
        if (from < 0 || to < 0) return;
        edges_.push_back({from, to, max_diff, label, owner_id, std::max(1, line), std::max(1, col)});
    }

    // X[to] - X[from] >= min_diff  <=>  X[from] - X[to] <= -min_diff
    void addLowerBound(int from,
                       int to,
                       int64_t min_diff,
                       const std::string& label,
                       const std::string& owner_id = "",
                       int line = 1,
                       int col = 1) {
        if (from < 0 || to < 0) return;
        edges_.push_back({to, from, -min_diff, label, owner_id, std::max(1, line), std::max(1, col)});
    }

    // min_diff <= X[to] - X[from] <= max_diff
    void addInterval(int from,
                     int to,
                     int64_t min_diff,
                     int64_t max_diff,
                     const std::string& label,
                     const std::string& owner_id = "",
                     int line = 1,
                     int col = 1) {
        addLowerBound(from, to, min_diff, label + "(下界)", owner_id, line, col);
        addUpperBound(from, to, max_diff, label + "(上界)", owner_id, line, col);
    }

    const std::vector<StnVertex>& vertices() const { return vertices_; }
    const std::vector<StnEdge>& edges() const { return edges_; }

    StnBellmanFordOutput solve(int origin_idx = 0) const {
        StnBellmanFordOutput out;
        const int n = static_cast<int>(vertices_.size());
        if (n == 0) return out;

        // 1. Virtual-source Bellman-Ford (all dist initialized to 0) to detect any negative cycle
        std::vector<int64_t> vdist(static_cast<std::size_t>(n), 0);
        std::vector<int> pred_edge(static_cast<std::size_t>(n), -1);
        int last_relaxed_vertex = -1;

        for (int iter = 0; iter <= n; ++iter) {
            last_relaxed_vertex = -1;
            for (int ei = 0; ei < static_cast<int>(edges_.size()); ++ei) {
                const auto& e = edges_[static_cast<std::size_t>(ei)];
                if (vdist[static_cast<std::size_t>(e.from)] + e.weight <
                    vdist[static_cast<std::size_t>(e.to)]) {
                    vdist[static_cast<std::size_t>(e.to)] =
                        vdist[static_cast<std::size_t>(e.from)] + e.weight;
                    pred_edge[static_cast<std::size_t>(e.to)] = ei;
                    last_relaxed_vertex = e.to;
                }
            }
            if (last_relaxed_vertex == -1) break;
        }

        if (last_relaxed_vertex != -1) {
            out.feasible = false;
            out.cycle.has_negative_cycle = true;

            int curr = last_relaxed_vertex;
            for (int i = 0; i < n; ++i) {
                int pe = pred_edge[static_cast<std::size_t>(curr)];
                if (pe < 0) break;
                curr = edges_[static_cast<std::size_t>(pe)].from;
            }

            const int cycle_start = curr;
            std::vector<int> rev_edges;
            std::unordered_set<int> visited_v;
            int p = cycle_start;
            while (true) {
                int pe = pred_edge[static_cast<std::size_t>(p)];
                if (pe < 0) break;
                rev_edges.push_back(pe);
                visited_v.insert(p);
                p = edges_[static_cast<std::size_t>(pe)].from;
                if (p == cycle_start || visited_v.count(p) > 0) {
                    if (p != cycle_start) {
                        std::vector<int> trimmed;
                        for (int idx : rev_edges) {
                            trimmed.push_back(idx);
                            if (edges_[static_cast<std::size_t>(idx)].from == p) break;
                        }
                        rev_edges = std::move(trimmed);
                    }
                    break;
                }
            }
            std::reverse(rev_edges.begin(), rev_edges.end());
            out.cycle.edge_indices = rev_edges;

            int64_t sum_w = 0;
            std::unordered_set<std::string> seen_conflict;
            std::ostringstream chain_oss;
            for (std::size_t k = 0; k < rev_edges.size(); ++k) {
                const auto& ce = edges_[static_cast<std::size_t>(rev_edges[k])];
                sum_w += ce.weight;
                const auto& vf = vertices_[static_cast<std::size_t>(ce.from)];
                const auto& vt = vertices_[static_cast<std::size_t>(ce.to)];
                if (k == 0) {
                    out.cycle.vertex_ids.push_back(vf.id);
                    chain_oss << vf.id;
                }
                out.cycle.vertex_ids.push_back(vt.id);
                chain_oss << " --(" << (ce.weight >= 0 ? "+" : "") << ce.weight << "ms";
                if (!ce.label.empty()) chain_oss << ":" << ce.label;
                chain_oss << ")--> " << vt.id;

                for (const std::string& cand : {vf.owner_id, ce.owner_id, vt.owner_id}) {
                    if (!cand.empty() && cand != "X0" && cand != "STAGE_END") {
                        if (seen_conflict.insert(cand).second) {
                            out.cycle.conflict_ids.push_back(cand);
                        }
                    }
                }
                if (out.cycle.line <= 1 && ce.line > 1) {
                    out.cycle.line = ce.line;
                    out.cycle.col = ce.col;
                } else if (out.cycle.line <= 1 && vt.line > 1) {
                    out.cycle.line = vt.line;
                    out.cycle.col = vt.col;
                }
            }
            out.cycle.total_weight_ms = sum_w;

            std::ostringstream msg;
            msg << "时间约束冲突（检出负权有向环，闭环总裕度 " << sum_w << "ms）";
            if (!out.cycle.conflict_ids.empty()) {
                msg << "：涉及事件 [";
                for (std::size_t i = 0; i < out.cycle.conflict_ids.size(); ++i) {
                    if (i > 0) msg << ", ";
                    msg << out.cycle.conflict_ids[i];
                }
                msg << "]";
            }
            msg << "，冲突链路: " << chain_oss.str();
            out.cycle.summary = msg.str();
            return out;
        }

        // 2. Forward single-source shortest path from X0: d(X0, i) = latest feasible time t_max[i]
        std::vector<int64_t> dfwd(static_cast<std::size_t>(n), kStnInf);
        if (origin_idx >= 0 && origin_idx < n) {
            dfwd[static_cast<std::size_t>(origin_idx)] = 0;
            for (int iter = 0; iter < n - 1; ++iter) {
                bool changed = false;
                for (const auto& e : edges_) {
                    int64_t u_d = dfwd[static_cast<std::size_t>(e.from)];
                    if (u_d >= kStnInf / 2) continue;
                    if (u_d + e.weight < dfwd[static_cast<std::size_t>(e.to)]) {
                        dfwd[static_cast<std::size_t>(e.to)] = u_d + e.weight;
                        changed = true;
                    }
                }
                if (!changed) break;
            }
        }

        // 3. Reverse single-source shortest path TO X0: d(i, X0) -> earliest compatible time t_plan[i] = -d(i, X0)
        std::vector<int64_t> drev(static_cast<std::size_t>(n), kStnInf);
        if (origin_idx >= 0 && origin_idx < n) {
            drev[static_cast<std::size_t>(origin_idx)] = 0;
            for (int iter = 0; iter < n - 1; ++iter) {
                bool changed = false;
                for (const auto& e : edges_) {
                    int64_t v_d = drev[static_cast<std::size_t>(e.to)];
                    if (v_d >= kStnInf / 2) continue;
                    if (v_d + e.weight < drev[static_cast<std::size_t>(e.from)]) {
                        drev[static_cast<std::size_t>(e.from)] = v_d + e.weight;
                        changed = true;
                    }
                }
                if (!changed) break;
            }
        }

        out.earliest_ms.resize(static_cast<std::size_t>(n), 0);
        out.latest_ms.resize(static_cast<std::size_t>(n), kStnInf);
        for (int i = 0; i < n; ++i) {
            int64_t dr = drev[static_cast<std::size_t>(i)];
            out.earliest_ms[static_cast<std::size_t>(i)] = (dr < kStnInf / 2) ? (-dr) : 0;
            out.latest_ms[static_cast<std::size_t>(i)] = dfwd[static_cast<std::size_t>(i)];
        }
        return out;
    }

private:
    std::vector<StnVertex> vertices_;
    std::unordered_map<std::string, int> index_by_id_;
    std::vector<StnEdge> edges_;
};

std::string stripQuerySuffix(const std::string& raw_path) {
    const std::string canon = ResourceTree::canonicalizeGlobalPath(raw_path);
    const std::string rc_suf = ".#rowCount";
    if (canon.size() > rc_suf.size() &&
        canon.compare(canon.size() - rc_suf.size(), rc_suf.size(), rc_suf) == 0) {
        return PathLockManager::normalizePath(canon.substr(0, canon.size() - rc_suf.size()));
    }
    auto lb = canon.find('[');
    if (lb != std::string::npos) {
        return PathLockManager::normalizePath(canon.substr(0, lb));
    }
    return PathLockManager::normalizePath(canon);
}

std::string toGlobalNodeLockPath(const std::string& node_name, const std::string& raw_lp) {
    if (raw_lp.empty()) return "";
    std::string norm = PathLockManager::normalizePath(raw_lp);
    if (node_name.empty()) return norm;
    const std::string node_prefix = "/root/" + node_name;
    if (norm == node_prefix || norm.rfind(node_prefix + "/", 0) == 0) {
        return norm;
    }
    if (norm == "/root") {
        return node_prefix;
    }
    if (norm.rfind("/root/", 0) == 0) {
        return node_prefix + "/" + norm.substr(6);
    }
    if (norm.front() == '/') {
        const std::string alt_prefix = "/" + node_name + "/";
        if (norm.rfind(alt_prefix, 0) == 0) {
            return "/root" + norm;
        }
        return node_prefix + norm;
    }
    return node_prefix + "/" + norm;
}

void collectConditionPaths(const nlohmann::json& ctree, std::vector<std::string>& out_paths) {
    if (!ctree.is_object() || ctree.empty()) return;
    if (ctree.value("kind", "compare") == "logic") {
        if (ctree.contains("left")) collectConditionPaths(ctree["left"], out_paths);
        if (ctree.contains("right")) collectConditionPaths(ctree["right"], out_paths);
        return;
    }
    std::string p = ctree.value("path", "");
    if (!p.empty() && p.front() == '/') {
        out_paths.push_back(stripQuerySuffix(p));
    }
    if (ctree.value("op", "") == "abs_diff_le" &&
        ctree.contains("expected") && ctree["expected"].is_object()) {
        std::string rp = ctree["expected"].value("ref_path", "");
        if (!rp.empty() && rp.front() == '/') {
            out_paths.push_back(stripQuerySuffix(rp));
        }
    }
}

const nlohmann::json* findResourceInSubtree(const nlohmann::json& subtree, const std::string& norm_path) {
    if (!subtree.is_object() || subtree.empty()) return nullptr;
    std::vector<std::string> parts;
    std::stringstream ss(norm_path);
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
        if (idx < parts.size() && parts[idx] == root_name) {
            ++idx;
        }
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

bool isDrmsReadOnly(const std::string& stmt) {
    std::size_t i = 0;
    while (i < stmt.size() && std::isspace(static_cast<unsigned char>(stmt[i]))) ++i;
    std::size_t j = i;
    while (j < stmt.size() && std::isalpha(static_cast<unsigned char>(stmt[j]))) ++j;
    std::string verb = stmt.substr(i, j - i);
    std::transform(verb.begin(), verb.end(), verb.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return verb == "RETRIEVE" || verb == "SELECT" || verb == "SHOW" || verb == "GET";
}

std::string extractFirstRootPath(const std::string& text) {
    auto pos = text.find("/root/");
    if (pos == std::string::npos) return "";
    std::size_t end = pos;
    while (end < text.size()) {
        unsigned char c = static_cast<unsigned char>(text[end]);
        if (std::isspace(c) || c == ';' || c == ',' || c == ')' || c == '(' || c == '"' || c == '\'') {
            break;
        }
        ++end;
    }
    return stripQuerySuffix(text.substr(pos, end - pos));
}

struct ShardLockDescriptor {
    std::string step_id;
    std::string node_name;
    std::string parallel_group_id;
    int branch_index = -1;
    bool is_write = false;
    std::vector<std::string> prefixes;
    int64_t start_plan_ms = 0;
    int64_t dur_ms = 0;
    std::string after_step_id;
    int64_t after_at_least_ms = 0;
    int line = 1;
    int col = 1;
};

ShardLockDescriptor buildShardLockDescriptor(const nlohmann::json& item,
                                             const std::string& parallel_group_id,
                                             int branch_index,
                                             int64_t start_plan_ms,
                                             int64_t dur_ms,
                                             const GlobalResourceTree* global_tree) {
    ShardLockDescriptor d;
    d.step_id = item.value("step_id", "");
    d.node_name = item.value("node_name", "");
    d.parallel_group_id = parallel_group_id;
    d.branch_index = branch_index;
    d.start_plan_ms = start_plan_ms;
    d.dur_ms = dur_ms;
    d.line = item.value("_line", item.value("line", 1));
    d.col = item.value("_col", item.value("column", 1));

    if (item.contains("time_window") && item["time_window"].is_object()) {
        d.after_step_id = item["time_window"].value("after_step_id", "");
        d.after_at_least_ms = item["time_window"].value("at_least_ms", int64_t{0});
    }

    const std::string itype = item.value("type", "step");
    const std::string action = item.value("action", "command");
    const std::string side_effect = item.value("side_effect", "");

    auto appendUniquePrefix = [&](const std::string& p) {
        if (!p.empty() && std::find(d.prefixes.begin(), d.prefixes.end(), p) == d.prefixes.end()) {
            d.prefixes.push_back(p);
        }
    };

    auto collectSingleCommandLocks = [&](const std::string& raw_cmd_path, bool& out_is_write) {
        if (raw_cmd_path.empty()) return;
        const std::string norm = stripQuerySuffix(raw_cmd_path);
        if (global_tree && !d.node_name.empty() &&
            global_tree->hasNodeConfigured(d.node_name) &&
            global_tree->isNodeOnline(d.node_name)) {
            nlohmann::json subtree = global_tree->getNodeTreeJson(d.node_name);
            const nlohmann::json* node_json = findResourceInSubtree(subtree, norm);
            if (node_json) {
                const std::string rtype = node_json->value("resourceType", "");
                const std::string cmd_se = node_json->value("sideEffect", "");
                if (!cmd_se.empty()) {
                    if (cmd_se != "readonly") out_is_write = true;
                } else if (rtype == "Command") {
                    out_is_write = true;
                }
                if (rtype == "Command" && node_json->contains("lockPrefixes") &&
                    (*node_json)["lockPrefixes"].is_array() && !(*node_json)["lockPrefixes"].empty()) {
                    for (const auto& lp : (*node_json)["lockPrefixes"]) {
                        if (lp.is_string() && !lp.get<std::string>().empty()) {
                            appendUniquePrefix(toGlobalNodeLockPath(d.node_name, lp.get<std::string>()));
                        }
                    }
                    return;
                }
                if (rtype == "Attribute") {
                    appendUniquePrefix(toGlobalNodeLockPath(d.node_name, norm));
                    return;
                }
            }
        }
        out_is_write = true;
        appendUniquePrefix(toGlobalNodeLockPath(d.node_name, PathLockManager::parentPath(norm)));
    };

    if (itype == "task" || (item.contains("operations") && item["operations"].is_array() &&
                            !item["operations"].empty())) {
        bool any_write = (!side_effect.empty() && side_effect != "readonly");
        for (const auto& op : item.value("operations", nlohmann::json::array())) {
            if (!op.is_object() || op.value("action", "exec") == "wait") continue;
            bool op_write = false;
            collectSingleCommandLocks(op.value("path", ""), op_write);
            if (op_write) any_write = true;
            if (op.contains("guard_condition_tree") && op["guard_condition_tree"].is_object()) {
                std::vector<std::string> gpaths;
                collectConditionPaths(op["guard_condition_tree"], gpaths);
                for (const auto& gp : gpaths) {
                    if (AssertionEvaluator::extractOwnerNodeFromPath(gp) == d.node_name) {
                        appendUniquePrefix(gp);
                    }
                }
            }
        }
        d.is_write = side_effect == "readonly" ? false : any_write;
        return d;
    }

    if (!side_effect.empty()) {
        d.is_write = (side_effect != "readonly");
    } else if (itype == "assertion" || itype == "retrieve_assign" || itype == "wait" ||
               action == "wait" || action == "wait_until") {
        d.is_write = false;
    } else if (item.contains("drms_statement") && item["drms_statement"].is_string()) {
        d.is_write = !isDrmsReadOnly(item["drms_statement"].get<std::string>());
    } else {
        d.is_write = (action == "command" || action == "exec");
    }

    if (itype == "assertion") {
        std::vector<std::string> cpaths;
        if (item.contains("condition_tree")) {
            collectConditionPaths(item["condition_tree"], cpaths);
        } else if (item.contains("path") && item["path"].is_string()) {
            cpaths.push_back(stripQuerySuffix(item["path"].get<std::string>()));
        }
        for (const auto& cp : cpaths) {
            if (AssertionEvaluator::extractOwnerNodeFromPath(cp) == d.node_name) {
                appendUniquePrefix(cp);
            }
        }
        return d;
    }

    if (itype == "retrieve_assign") {
        std::string p = item.value("path", "");
        if (!p.empty()) appendUniquePrefix(stripQuerySuffix(p));
        return d;
    }

    if (itype == "wait" || action == "wait") {
        return d;
    }

    if (action == "wait_until") {
        std::string p = item.value("path", "");
        if (!p.empty()) appendUniquePrefix(stripQuerySuffix(p));
        return d;
    }

    if (item.contains("drms_statement") && item["drms_statement"].is_string()) {
        std::string target_p = extractFirstRootPath(item["drms_statement"].get<std::string>());
        if (!target_p.empty()) {
            appendUniquePrefix(d.is_write ? PathLockManager::parentPath(target_p) : target_p);
            return d;
        }
    }

    const std::string raw_path = item.value("path", "");
    if (raw_path.empty()) return d;
    bool single_w = d.is_write;
    collectSingleCommandLocks(raw_path, single_w);
    if (side_effect.empty()) d.is_write = single_w;
    return d;
}

int64_t computeControllableDurationMs(const nlohmann::json& item) {
    if (item.contains("est_duration_ms") && item["est_duration_ms"].is_number()) {
        return std::max<int64_t>(0, item["est_duration_ms"].get<int64_t>());
    }
    if (item.contains("exec_budget_ms") && item["exec_budget_ms"].is_number()) {
        return std::max<int64_t>(0, item["exec_budget_ms"].get<int64_t>());
    }
    const std::string itype = item.value("type", "step");
    const std::string action = item.value("action", "command");
    if (itype == "assertion" || action == "assert") {
        // Never bind within_ms polling deadline as controllable execution duration;
        // only steady-state hold occupies a minimum deterministic observation window.
        const std::string mode = item.value("mode", "immediate");
        if (mode == "hold" || mode == "within_hold") {
            return std::max<int64_t>(0, item.value("hold_ms", int64_t{0}));
        }
        return 0;
    }
    if (action == "wait" || (itype == "wait" && action != "wait_until")) {
        return std::max<int64_t>(0, item.value("duration_ms", int64_t{0}));
    }
    auto estimateReplayOpDur = [](const nlohmann::json& obj) -> int64_t {
        const std::string p = obj.value("path", "");
        if (p.find("/加载并同步回放本地数据包") != std::string::npos &&
            obj.contains("args") && obj["args"].is_object()) {
            const auto& a = obj["args"];
            if (a.contains("max_frames") && a["max_frames"].is_number() &&
                a.contains("interval_ms") && a["interval_ms"].is_number()) {
                const int64_t mf = a["max_frames"].get<int64_t>();
                const int64_t iv = a["interval_ms"].get<int64_t>();
                if (mf > 1 && iv > 0) {
                    return (mf - 1) * iv;
                }
            }
        }
        return 0;
    };

    if (item.contains("operations") && item["operations"].is_array()) {
        int64_t total = 0;
        for (const auto& op : item["operations"]) {
            if (!op.is_object()) continue;
            if (op.value("action", "exec") == "wait") {
                total += std::max<int64_t>(0, op.value("duration_ms", int64_t{0}));
            } else if (op.contains("est_duration_ms") && op["est_duration_ms"].is_number()) {
                total += std::max<int64_t>(0, op["est_duration_ms"].get<int64_t>());
            } else {
                total += estimateReplayOpDur(op);
            }
        }
        return total;
    }
    return estimateReplayOpDur(item);
}

void collectAllDefinedIds(const nlohmann::json& items,
                          std::unordered_set<std::string>& out_ids,
                          std::unordered_map<std::string, nlohmann::json>& out_assertions,
                          std::vector<std::string>* out_if_with_else = nullptr) {
    if (!items.is_array()) return;
    for (const auto& item : items) {
        if (!item.is_object()) continue;
        std::string sid = item.value("step_id", "");
        if (!sid.empty()) out_ids.insert(sid);
        std::string itype = item.value("type", "step");
        if (itype == "assertion") {
            out_assertions[sid] = item;
        } else if (itype == "parallel" && item.contains("branches") && item["branches"].is_array()) {
            collectAllDefinedIds(item["branches"], out_ids, out_assertions, out_if_with_else);
        } else if (itype == "if_branch") {
            bool has_else = item.contains("else_items") && item["else_items"].is_array() &&
                            !item["else_items"].empty();
            if (has_else && out_if_with_else && !sid.empty()) {
                out_if_with_else->push_back(sid);
            }
            if (item.contains("then_items")) {
                collectAllDefinedIds(item["then_items"], out_ids, out_assertions, out_if_with_else);
            }
            if (item.contains("else_items")) {
                collectAllDefinedIds(item["else_items"], out_ids, out_assertions, out_if_with_else);
            }
        }
    }
}

std::vector<std::string> resolveDynamicStageOrder(const nlohmann::json& spec) {
    std::vector<std::string> order;
    if (spec.contains("phase_order") && spec["phase_order"].is_array()) {
        for (const auto& p : spec["phase_order"]) {
            if (p.is_string() && !p.get<std::string>().empty()) {
                if (std::find(order.begin(), order.end(), p.get<std::string>()) == order.end()) {
                    order.push_back(p.get<std::string>());
                }
            }
        }
    }
    if (!order.empty()) return order;

    order = {"环境准备", "测试执行", "环境清理"};
    if (spec.contains("stages") && spec["stages"].is_object()) {
        for (auto it = spec["stages"].begin(); it != spec["stages"].end(); ++it) {
            if (std::find(order.begin(), order.end(), it.key()) == order.end()) {
                order.push_back(it.key());
            }
        }
    }
    return order;
}

nlohmann::json cycleToJson(const StnCycleInfo& c, const std::string& stage_name = "", const std::string& branch_ctx = "") {
    nlohmann::json j = {
        {"cycle_weight_ms", c.total_weight_ms},
        {"vertices", c.vertex_ids},
        {"conflict_ids", c.conflict_ids},
        {"line", c.line},
        {"column", c.col},
        {"message", c.summary}
    };
    if (!stage_name.empty()) j["stage"] = stage_name;
    if (!branch_ctx.empty()) j["branch_context"] = branch_ctx;
    return j;
}

}  // namespace

StnSolveResult StnPlanner::solveSpec(const nlohmann::json& spec,
                                     const GlobalResourceTree* global_tree) {
    const auto t_begin = std::chrono::steady_clock::now();
    StnSolveResult result;
    result.feasible = true;

    const std::vector<std::string> stage_order = resolveDynamicStageOrder(spec);
    const nlohmann::json stage_budgets = spec.value("stage_budgets", nlohmann::json::object());
    const nlohmann::json table_subs_all = spec.value("table_subscriptions", nlohmann::json::object());
    const bool strict_lock_check = spec.value("strict_lock_check", false);

    std::unordered_set<std::string> global_defined_ids;
    std::unordered_map<std::string, std::unordered_set<std::string>> stage_defined_ids;
    std::unordered_map<std::string, std::unordered_map<std::string, nlohmann::json>> stage_assertions;
    std::unordered_map<std::string, std::vector<std::string>> stage_else_ifs;
    std::unordered_map<std::string, nlohmann::json> effective_stage_subs;

    for (const auto& stg : stage_order) {
        effective_stage_subs[stg] = nlohmann::json::array();
        if (spec.contains("stages") && spec["stages"].contains(stg)) {
            collectAllDefinedIds(spec["stages"][stg],
                                 stage_defined_ids[stg],
                                 stage_assertions[stg],
                                 &stage_else_ifs[stg]);
        }
        if (table_subs_all.is_object() && table_subs_all.contains(stg) && table_subs_all[stg].is_array()) {
            for (const auto& s : table_subs_all[stg]) {
                if (!s.is_object()) continue;
                effective_stage_subs[stg].push_back(s);
                std::string sub_id = s.value("sub_id", "");
                if (!sub_id.empty()) stage_defined_ids[stg].insert(sub_id);
            }
        }
        for (const auto& id : stage_defined_ids[stg]) {
            global_defined_ids.insert(id);
        }
    }

    // Route cross-phase "*" subscriptions to the phase defining their anchor_step_id (or first business phase)
    if (table_subs_all.is_object() && table_subs_all.contains("*") && table_subs_all["*"].is_array()) {
        std::string default_business_stg = stage_order.empty() ? "测试执行" : stage_order.front();
        for (const auto& stg : stage_order) {
            if (stg != "环境准备" && stg != "环境清理") {
                default_business_stg = stg;
                break;
            }
        }
        for (const auto& s : table_subs_all["*"]) {
            if (!s.is_object()) continue;
            std::string sub_id = s.value("sub_id", "");
            if (!sub_id.empty()) global_defined_ids.insert(sub_id);

            std::string anchor = s.value("anchor_step_id", "");
            if (anchor.empty() && s.contains("time_window") && s["time_window"].is_object()) {
                anchor = s["time_window"].value("after_step_id", "");
            }
            std::string target_stg = default_business_stg;
            if (!anchor.empty()) {
                for (const auto& stg : stage_order) {
                    if (stage_defined_ids[stg].count(anchor) > 0) {
                        target_stg = stg;
                        break;
                    }
                }
            }
            nlohmann::json s_copy = s;
            s_copy["cross_phase"] = true;
            effective_stage_subs[target_stg].push_back(std::move(s_copy));
            if (!sub_id.empty()) stage_defined_ids[target_stg].insert(sub_id);
        }
    }

    // Also include named Attribute subscriptions from subscriptions_v2 not already in table_subscriptions
    if (spec.contains("subscriptions_v2") && spec["subscriptions_v2"].is_array()) {
        std::string default_business_stg = stage_order.empty() ? "测试执行" : stage_order.front();
        for (const auto& stg : stage_order) {
            if (stg != "环境准备" && stg != "环境清理") {
                default_business_stg = stg;
                break;
            }
        }
        for (const auto& sv2 : spec["subscriptions_v2"]) {
            if (!sv2.is_object()) continue;
            const std::string sub_id = sv2.value("sub_id", "");
            if (sub_id.empty() || global_defined_ids.count(sub_id) > 0) continue;
            const std::string stg_decl = sv2.value("stage", "*");
            std::string target_stg = (stg_decl == "*" || effective_stage_subs.find(stg_decl) == effective_stage_subs.end())
                ? default_business_stg
                : stg_decl;
            const std::string anchor = sv2.value("anchor_step_id", "");
            if (stg_decl == "*" && !anchor.empty()) {
                for (const auto& stg : stage_order) {
                    if (stage_defined_ids[stg].count(anchor) > 0) {
                        target_stg = stg;
                        break;
                    }
                }
            }
            nlohmann::json norm = sv2;
            norm["poll_interval_ms"] = sv2.value("period_ms", 100);
            norm["cross_phase"] = (stg_decl == "*");
            nlohmann::json wpaths = nlohmann::json::array();
            if (sv2.contains("raw_paths") && sv2["raw_paths"].is_array()) {
                for (const auto& rp : sv2["raw_paths"]) {
                    if (!rp.is_string()) continue;
                    std::string rps = rp.get<std::string>();
                    if (!rps.empty() && rps[0] == '/' && rps.rfind("/root/", 0) != 0) {
                        rps = "/root" + rps;
                    }
                    wpaths.push_back(rps);
                }
            }
            norm["watched_paths"] = std::move(wpaths);
            effective_stage_subs[target_stg].push_back(std::move(norm));
            stage_defined_ids[target_stg].insert(sub_id);
            global_defined_ids.insert(sub_id);
        }
    }

    nlohmann::json stages_plan = nlohmann::json::object();
    nlohmann::json all_lock_warnings = nlohmann::json::array();
    nlohmann::json all_negative_cycles = nlohmann::json::array();
    int64_t cumulative_min_duration_ms = 0;

    for (const auto& stg : stage_order) {
        const nlohmann::json stage_items =
            (spec.contains("stages") && spec["stages"].contains(stg) && spec["stages"][stg].is_array())
                ? spec["stages"][stg]
                : nlohmann::json::array();
        const nlohmann::json& stage_subs = effective_stage_subs[stg];

        const bool has_stage_budget = stage_budgets.is_object() && stage_budgets.contains(stg) &&
                                      stage_budgets[stg].is_number();
        const int64_t stage_budget_ms = has_stage_budget ? stage_budgets[stg].get<int64_t>() : -1;

        struct VariantItemRef {
            nlohmann::json item;
            std::string parallel_group_id;
            int branch_index = -1;
            int64_t dur_ms = 0;
        };

        auto solveStageVariant = [&](const std::unordered_set<std::string>& else_if_ids,
                                     const std::string& branch_label,
                                     std::vector<VariantItemRef>* out_leaf_refs) -> std::pair<StnDistanceGraph, StnBellmanFordOutput> {
            StnDistanceGraph g;
            const int v_x0 = g.ensureVertex("X0", "X0", 1, 1);
            const int v_end = g.ensureVertex("STAGE_END", "STAGE_END", 1, 1);
            g.addLowerBound(v_x0, v_end, 0, "阶段非负时长");
            if (has_stage_budget && stage_budget_ms >= 0) {
                g.addUpperBound(v_x0, v_end, stage_budget_ms, "阶段时长上限", stg, 1, 1);
            }

            // Register continuous DataTable subscription control points: start, ready, stop
            for (const auto& s : stage_subs) {
                if (!s.is_object()) continue;
                const std::string sub_id = s.value("sub_id", "");
                if (sub_id.empty()) continue;
                const int ln = s.value("_line", s.value("line", 1));
                const int col = s.value("_col", s.value("column", 1));
                const bool is_cross_phase = s.value("cross_phase", false);

                const int vs_start = g.ensureVertex(sub_id + ".start", sub_id, ln, col);
                const int vs_ready = g.ensureVertex(sub_id + ".ready", sub_id, ln, col);
                const int vs_stop = g.ensureVertex(sub_id + ".stop", sub_id, ln, col);

                g.addLowerBound(v_x0, vs_start, 0, "订阅起订非负", sub_id, ln, col);
                const int64_t setup_min = std::max<int64_t>(0, s.value("setup_min_ms", int64_t{0}));
                const int64_t setup_max = std::max<int64_t>(setup_min, s.value("setup_budget_ms", int64_t{200}));
                g.addInterval(vs_start, vs_ready, setup_min, setup_max, "订阅建链就绪预算", sub_id, ln, col);

                if (s.value("min_ready_ms", int64_t{0}) > 0) {
                    g.addLowerBound(v_x0, vs_ready, s.value("min_ready_ms", int64_t{0}), "订阅就绪下界", sub_id, ln, col);
                }
                if (s.contains("max_ready_ms") && s["max_ready_ms"].is_number()) {
                    g.addUpperBound(v_x0, vs_ready, s["max_ready_ms"].get<int64_t>(), "订阅就绪上界", sub_id, ln, col);
                }

                g.addLowerBound(vs_ready, vs_stop, 0, "订阅持续非负", sub_id, ln, col);
                if (!is_cross_phase) {
                    g.addLowerBound(vs_stop, v_end, 0, "阶段收束等待订阅停止", sub_id, ln, col);
                }
            }

            std::vector<nlohmann::json> active_window_items;

            std::function<int(const nlohmann::json&, int, const std::string&)> buildSeq;
            buildSeq = [&](const nlohmann::json& arr, int prev_v, const std::string& par_group) -> int {
                int cur_prev = prev_v;
                if (!arr.is_array()) return cur_prev;
                for (const auto& item : arr) {
                    if (!item.is_object()) continue;
                    const std::string sid = item.value("step_id", "");
                    if (sid.empty()) continue;
                    const std::string itype = item.value("type", "step");
                    const int ln = item.value("_line", item.value("line", 1));
                    const int col = item.value("_col", item.value("column", 1));

                    if (itype == "parallel") {
                        const int vp_s = g.ensureVertex(sid + ".start", sid, ln, col);
                        const int vp_e = g.ensureVertex(sid + ".end", sid, ln, col);
                        g.addLowerBound(v_x0, vp_s, 0, "并发块起点非负", sid, ln, col);
                        g.addLowerBound(cur_prev, vp_s, 0, "顺序前置约束", sid, ln, col);
                        g.addLowerBound(vp_s, vp_e, 0, "并发块非负跨度", sid, ln, col);
                        if (item.contains("time_window") && item["time_window"].is_object()) {
                            active_window_items.push_back(item);
                        }

                        std::vector<int> branch_start_vertices;
                        if (item.contains("branches") && item["branches"].is_array()) {
                            const auto& branches = item["branches"];
                            for (std::size_t bi = 0; bi < branches.size(); ++bi) {
                                const auto& br = branches[bi];
                                if (!br.is_object()) continue;
                                const std::string bid = br.value("step_id", sid + "_" + std::to_string(bi + 1));
                                const int bln = br.value("_line", br.value("line", ln));
                                const int bcol = br.value("_col", br.value("column", col));
                                const int vb_s = g.ensureVertex(bid + ".start", bid, bln, bcol,
                                                                br.value("optional", false),
                                                                br.value("pair_id", ""),
                                                                br.value("test_item", ""));
                                const int vb_e = g.ensureVertex(bid + ".end", bid, bln, bcol,
                                                                br.value("optional", false),
                                                                br.value("pair_id", ""),
                                                                br.value("test_item", ""));
                                const int64_t dur = computeControllableDurationMs(br);
                                g.addLowerBound(vp_s, vb_s, 0, "并发分支派生", bid, bln, bcol);
                                g.addInterval(vb_s, vb_e, dur, dur, "分支步骤执行预算", bid, bln, bcol);
                                g.addLowerBound(vb_e, vp_e, 0, "并发分支汇合", bid, bln, bcol);
                                branch_start_vertices.push_back(vb_s);
                                if (br.contains("time_window") && br["time_window"].is_object()) {
                                    active_window_items.push_back(br);
                                }
                                if (out_leaf_refs) {
                                    out_leaf_refs->push_back({br, sid, static_cast<int>(bi), dur});
                                }
                            }
                        }

                        if (item.contains("sync_tolerance_ms") && item["sync_tolerance_ms"].is_number()) {
                            const int64_t sync_tol = std::max<int64_t>(0, item["sync_tolerance_ms"].get<int64_t>());
                            for (std::size_t i = 0; i < branch_start_vertices.size(); ++i) {
                                for (std::size_t j = i + 1; j < branch_start_vertices.size(); ++j) {
                                    g.addUpperBound(branch_start_vertices[i], branch_start_vertices[j],
                                                    sync_tol, "并发同步偏差上界", sid, ln, col);
                                    g.addUpperBound(branch_start_vertices[j], branch_start_vertices[i],
                                                    sync_tol, "并发同步偏差上界", sid, ln, col);
                                }
                            }
                        }

                        cur_prev = vp_e;
                        continue;
                    }

                    if (itype == "if_branch") {
                        const int vif_s = g.ensureVertex(sid + ".start", sid, ln, col);
                        const int vif_e = g.ensureVertex(sid + ".end", sid, ln, col);
                        g.addLowerBound(v_x0, vif_s, 0, "条件分支起点非负", sid, ln, col);
                        g.addLowerBound(cur_prev, vif_s, 0, "顺序前置约束", sid, ln, col);

                        const bool take_else = (else_if_ids.count(sid) > 0);
                        const nlohmann::json chosen = take_else
                            ? item.value("else_items", nlohmann::json::array())
                            : item.value("then_items", nlohmann::json::array());
                        int branch_tail = buildSeq(chosen, vif_s, par_group);
                        g.addLowerBound(branch_tail, vif_e, 0, "条件分支汇合", sid, ln, col);
                        cur_prev = vif_e;
                        continue;
                    }

                    // Leaf task / step / assertion / wait / retrieve_assign
                    const int vu_s = g.ensureVertex(sid + ".start", sid, ln, col,
                                                    item.value("optional", false),
                                                    item.value("pair_id", ""),
                                                    item.value("test_item", ""));
                    const int vu_e = g.ensureVertex(sid + ".end", sid, ln, col,
                                                    item.value("optional", false),
                                                    item.value("pair_id", ""),
                                                    item.value("test_item", ""));
                    const int64_t dur = computeControllableDurationMs(item);
                    g.addLowerBound(v_x0, vu_s, 0, "步骤起点非负", sid, ln, col);
                    g.addLowerBound(cur_prev, vu_s, 0, "顺序前置约束", sid, ln, col);
                    g.addInterval(vu_s, vu_e, dur, dur, "步骤执行预算", sid, ln, col);

                    if (item.contains("time_window") && item["time_window"].is_object()) {
                        active_window_items.push_back(item);
                    }
                    if (out_leaf_refs) {
                        out_leaf_refs->push_back({item, par_group, -1, dur});
                    }
                    cur_prev = vu_e;
                }
                return cur_prev;
            };

            int last_v = buildSeq(stage_items, v_x0, "");
            g.addLowerBound(last_v, v_end, 0, "阶段收尾顺序约束");

            auto resolveAnchor = [&](const std::string& ref_id, int ln, int col, const std::string& owner_desc) -> int {
                if (ref_id.empty() || ref_id == "X0" || ref_id == "STAGE_START") {
                    return v_x0;
                }
                if (g.hasVertex(ref_id)) {
                    return g.vertexIndex(ref_id);
                }
                if (g.hasVertex(ref_id + ".end")) {
                    return g.vertexIndex(ref_id + ".end");
                }
                if (g.hasVertex(ref_id + ".ready")) {
                    return g.vertexIndex(ref_id + ".ready");
                }
                if (branch_label == "primary" && stage_defined_ids[stg].count(ref_id) == 0) {
                    if (global_defined_ids.count(ref_id) == 0) {
                        result.feasible = false;
                        result.diagnostics.push_back({
                            {"line", std::max(1, ln)},
                            {"column", std::max(1, col)},
                            {"severity", "error"},
                            {"code", "STN_MISSING_ANCHOR"},
                            {"message", owner_desc + " 引用的时间锚点 [" + ref_id + "] 未定义"}
                        });
                    } else {
                        return v_x0;
                    }
                }
                return -1;
            };

            // Pass 2A: Attach step/branch relative time windows
            for (const auto& witem : active_window_items) {
                const std::string sid = witem.value("step_id", "");
                const int ln = witem.value("_line", witem.value("line", 1));
                const int col = witem.value("_col", witem.value("column", 1));
                const auto& tw = witem["time_window"];
                const int64_t lo = tw.value("at_least_ms", int64_t{0});
                const int64_t hi = tw.value("at_most_ms", int64_t{0});
                const std::string ref_id = tw.value("after_step_id", "");

                const int anchor_v = resolveAnchor(ref_id, ln, col, "任务 [" + sid + "] 时间窗口");
                const int target_v = g.vertexIndex(sid + ".start");
                if (anchor_v >= 0 && target_v >= 0) {
                    g.addInterval(anchor_v, target_v, lo, hi, "时间窗口[" + std::to_string(lo) + "," + std::to_string(hi) + "]", sid, ln, col);
                }
            }

            // Pass 2B: Attach DataTable subscription lead_ms, cover_ms, and optional time_window
            for (const auto& s : stage_subs) {
                if (!s.is_object()) continue;
                const std::string sub_id = s.value("sub_id", "");
                if (sub_id.empty()) continue;
                const int ln = s.value("_line", s.value("line", 1));
                const int col = s.value("_col", s.value("column", 1));
                const int vs_ready = g.vertexIndex(sub_id + ".ready");
                const int vs_stop = g.vertexIndex(sub_id + ".stop");

                if (s.contains("time_window") && s["time_window"].is_object()) {
                    const auto& tw = s["time_window"];
                    const int64_t lo = tw.value("at_least_ms", int64_t{0});
                    const int64_t hi = tw.value("at_most_ms", int64_t{0});
                    const std::string ref_id = tw.value("after_step_id", "");
                    const int anchor_v = resolveAnchor(ref_id, ln, col, "数据表订阅 [" + sub_id + "] 时间窗口");
                    if (anchor_v >= 0 && vs_ready >= 0) {
                        g.addInterval(anchor_v, vs_ready, lo, hi, "订阅就绪窗口", sub_id, ln, col);
                    }
                }

                const int64_t lead_ms = std::max<int64_t>(0, s.value("lead_ms", int64_t{0}));
                const std::string anchor_id = s.value("anchor_step_id", "");
                int anchor_start_v = -1;
                if (!anchor_id.empty()) {
                    if (g.hasVertex(anchor_id + ".start")) {
                        anchor_start_v = g.vertexIndex(anchor_id + ".start");
                    } else if (g.hasVertex(anchor_id)) {
                        anchor_start_v = g.vertexIndex(anchor_id);
                    } else if (branch_label == "primary" && stage_defined_ids[stg].count(anchor_id) == 0 &&
                               global_defined_ids.count(anchor_id) == 0) {
                        result.feasible = false;
                        result.diagnostics.push_back({
                            {"line", std::max(1, ln)},
                            {"column", std::max(1, col)},
                            {"severity", "error"},
                            {"code", "STN_MISSING_ANCHOR"},
                            {"message", "数据表订阅 [" + sub_id + "] 引用的锚点 [" + anchor_id + "] 未定义"}
                        });
                    }
                }

                if (anchor_start_v >= 0 && vs_ready >= 0) {
                    g.addLowerBound(vs_ready, anchor_start_v, lead_ms, "订阅提前量", sub_id, ln, col);
                }

                int64_t cover_ms = s.value("cover_ms", int64_t{0});
                if (cover_ms <= 0 && !s.value("cross_phase", false)) {
                    auto it_a = stage_assertions[stg].find(anchor_id);
                    if (it_a != stage_assertions[stg].end()) {
                        const auto& aspec = it_a->second;
                        std::string amode = aspec.value("mode", "immediate");
                        int64_t base_w = (amode == "hold")
                            ? aspec.value("hold_ms", int64_t{0})
                            : ((amode == "within" || amode == "within_hold") ? aspec.value("within_ms", int64_t{0}) : int64_t{0});
                        cover_ms = base_w + aspec.value("extended_observe_ms", int64_t{0});
                    } else {
                        const std::string tpath = stripQuerySuffix(s.value("table_path", ""));
                        for (const auto& [aid, aspec] : stage_assertions[stg]) {
                            std::vector<std::string> apaths;
                            if (aspec.contains("condition_tree")) {
                                collectConditionPaths(aspec["condition_tree"], apaths);
                            }
                            for (const auto& ap : apaths) {
                                if (!tpath.empty() && ap == tpath) {
                                    std::string amode = aspec.value("mode", "immediate");
                                    int64_t base_w = (amode == "hold")
                                        ? aspec.value("hold_ms", int64_t{0})
                                        : ((amode == "within" || amode == "within_hold") ? aspec.value("within_ms", int64_t{0}) : int64_t{0});
                                    cover_ms = std::max(cover_ms, base_w + aspec.value("extended_observe_ms", int64_t{0}));
                                }
                            }
                        }
                    }
                }

                const bool has_stop_cond =
                    s.contains("stop_condition_tree") && s["stop_condition_tree"].is_object() &&
                    !s["stop_condition_tree"].empty();
                if (cover_ms > 0 && vs_stop >= 0) {
                    const int ref_v = (anchor_start_v >= 0) ? anchor_start_v : vs_ready;
                    if (ref_v >= 0) {
                        if (has_stop_cond) {
                            // With `until`, `duration` acts as the upper-bound safety ceiling [0, cover_ms]
                            g.addInterval(ref_v, vs_stop, 0, cover_ms, "订阅持续上限(until+duration)", sub_id, ln, col);
                        } else {
                            // Without `until`, `duration` defines the exact collection span from ref_v to stop
                            g.addInterval(ref_v, vs_stop, cover_ms, cover_ms, "订阅声明持续区间", sub_id, ln, col);
                        }
                    }
                }
            }

            return {g, g.solve(v_x0)};
        };

        std::vector<VariantItemRef> primary_leaf_refs;
        auto [primary_graph, primary_out] = solveStageVariant({}, "primary", &primary_leaf_refs);

        nlohmann::json stg_schedule = nlohmann::json::object();
        nlohmann::json stg_intervals = nlohmann::json::object();
        nlohmann::json stg_steps = nlohmann::json::object();
        nlohmann::json stg_subs = nlohmann::json::object();
        nlohmann::json stg_cycles = nlohmann::json::array();
        bool stg_feasible = primary_out.feasible;
        int64_t stg_min_dur = 0;

        auto runSameHostLockScan = [&](const StnDistanceGraph& g,
                                       const StnBellmanFordOutput& bf,
                                       const std::vector<VariantItemRef>& leaf_refs,
                                       std::unordered_set<std::string>& emitted_pairs) {
            if (!bf.feasible) return;
            std::vector<ShardLockDescriptor> descs;
            descs.reserve(leaf_refs.size());
            for (const auto& lr : leaf_refs) {
                std::string sid = lr.item.value("step_id", "");
                int vs = g.vertexIndex(sid + ".start");
                int64_t t_plan = (vs >= 0 && static_cast<std::size_t>(vs) < bf.earliest_ms.size())
                    ? bf.earliest_ms[static_cast<std::size_t>(vs)]
                    : 0;
                descs.push_back(buildShardLockDescriptor(
                    lr.item, lr.parallel_group_id, lr.branch_index, t_plan, lr.dur_ms, global_tree));
            }

            for (std::size_t i = 0; i < descs.size(); ++i) {
                const auto& a = descs[i];
                if (a.parallel_group_id.empty() || a.node_name.empty() || a.prefixes.empty()) continue;
                for (std::size_t j = i + 1; j < descs.size(); ++j) {
                    const auto& b = descs[j];
                    if (b.parallel_group_id != a.parallel_group_id) continue;
                    if (b.branch_index == a.branch_index) continue;
                    if (b.node_name != a.node_name || b.prefixes.empty()) continue;
                    if (!a.is_write && !b.is_write) continue;

                    const int64_t a_lo = a.start_plan_ms;
                    const int64_t a_hi = a.start_plan_ms + std::max<int64_t>(1, a.dur_ms);
                    const int64_t b_lo = b.start_plan_ms;
                    const int64_t b_hi = b.start_plan_ms + std::max<int64_t>(1, b.dur_ms);
                    if (std::max(a_lo, b_lo) >= std::min(a_hi, b_hi)) continue;

                    for (const auto& pa : a.prefixes) {
                        bool matched = false;
                        for (const auto& pb : b.prefixes) {
                            if (PathLockManager::pathsOverlap(pa, pb)) {
                                std::string key = stg + ":" + a.step_id + ":" + b.step_id;
                                if (!emitted_pairs.insert(key).second) {
                                    matched = true;
                                    break;
                                }
                                const std::string ctype = (a.is_write && b.is_write) ? "WRITE_WRITE" : "READ_WRITE";
                                nlohmann::json warn_obj = {
                                    {"stage", stg},
                                    {"node_name", a.node_name},
                                    {"steps", {a.step_id, b.step_id}},
                                    {"conflict_type", ctype},
                                    {"prefix_a", pa},
                                    {"prefix_b", pb},
                                    {"overlap_interval_ms", {std::max(a_lo, b_lo), std::min(a_hi, b_hi)}}
                                };
                                all_lock_warnings.push_back(warn_obj);

                                const std::string sev = strict_lock_check ? "error" : "warning";
                                if (strict_lock_check) {
                                    result.feasible = false;
                                    stg_feasible = false;
                                }
                                result.diagnostics.push_back({
                                    {"line", b.line},
                                    {"column", b.col},
                                    {"severity", sev},
                                    {"code", "STATIC_LOCK_CONFLICT"},
                                    {"stage", stg},
                                    {"node_name", a.node_name},
                                    {"steps", {a.step_id, b.step_id}},
                                    {"message", "同机并发子树锁重叠预警: 节点 [" + a.node_name +
                                                "] 上并发任务 [" + a.step_id + "] 与 [" + b.step_id +
                                                "] 计划执行区间重叠且访问重叠资源前缀 [" + pa + "] <-> [" + pb + "]"}
                                });
                                matched = true;
                                break;
                            }
                        }
                        if (matched) break;
                    }
                }
            }
        };

        std::unordered_set<std::string> emitted_lock_pairs;

        if (!primary_out.feasible) {
            result.feasible = false;
            auto cj = cycleToJson(primary_out.cycle, stg, "then");
            stg_cycles.push_back(cj);
            all_negative_cycles.push_back(cj);
            result.diagnostics.push_back({
                {"line", primary_out.cycle.line},
                {"column", primary_out.cycle.col},
                {"severity", "error"},
                {"code", "STN_NEGATIVE_CYCLE"},
                {"stage", stg},
                {"conflict_ids", primary_out.cycle.conflict_ids},
                {"cycle_weight_ms", primary_out.cycle.total_weight_ms},
                {"vertices", primary_out.cycle.vertex_ids},
                {"message", "阶段 [" + stg + "] " + primary_out.cycle.summary}
            });
        } else {
            const auto& verts = primary_graph.vertices();
            for (std::size_t i = 0; i < verts.size(); ++i) {
                const int64_t t_min = primary_out.earliest_ms[i];
                const int64_t raw_max = primary_out.latest_ms[i];
                const nlohmann::json t_max_json =
                    (raw_max < kStnInf / 2) ? nlohmann::json(raw_max) : nlohmann::json(nullptr);
                stg_schedule[verts[i].id] = t_min;
                stg_intervals[verts[i].id] = {
                    {"plan_ms", t_min},
                    {"min_ms", t_min},
                    {"max_ms", t_max_json}
                };
            }

            int end_idx = primary_graph.vertexIndex("STAGE_END");
            if (end_idx >= 0) {
                stg_min_dur = primary_out.earliest_ms[static_cast<std::size_t>(end_idx)];
                cumulative_min_duration_ms += stg_min_dur;
            }

            for (const auto& lr : primary_leaf_refs) {
                std::string sid = lr.item.value("step_id", "");
                int vs = primary_graph.vertexIndex(sid + ".start");
                int ve = primary_graph.vertexIndex(sid + ".end");
                if (vs >= 0 && ve >= 0) {
                    int64_t raw_max = primary_out.latest_ms[static_cast<std::size_t>(vs)];
                    stg_steps[sid] = {
                        {"start_plan_ms", primary_out.earliest_ms[static_cast<std::size_t>(vs)]},
                        {"end_plan_ms", primary_out.earliest_ms[static_cast<std::size_t>(ve)]},
                        {"min_start_ms", primary_out.earliest_ms[static_cast<std::size_t>(vs)]},
                        {"max_start_ms", (raw_max < kStnInf / 2) ? nlohmann::json(raw_max) : nlohmann::json(nullptr)},
                        {"duration_ms", lr.dur_ms}
                    };
                }
            }

            for (const auto& s : stage_subs) {
                std::string sub_id = s.value("sub_id", "");
                int vs = primary_graph.vertexIndex(sub_id + ".start");
                int vr = primary_graph.vertexIndex(sub_id + ".ready");
                int vt = primary_graph.vertexIndex(sub_id + ".stop");
                if (vs >= 0 && vr >= 0 && vt >= 0) {
                    stg_subs[sub_id] = {
                        {"start_plan_ms", primary_out.earliest_ms[static_cast<std::size_t>(vs)]},
                        {"ready_plan_ms", primary_out.earliest_ms[static_cast<std::size_t>(vr)]},
                        {"stop_plan_ms", primary_out.earliest_ms[static_cast<std::size_t>(vt)]}
                    };
                }
            }

            runSameHostLockScan(primary_graph, primary_out, primary_leaf_refs, emitted_lock_pairs);

            // Scan `when` asynchronous watchers in this stage for potential concurrent write-lock overlap
            if (spec.contains("event_watchers") && spec["event_watchers"].is_array()) {
                for (const auto& ew : spec["event_watchers"]) {
                    if (!ew.is_object() || ew.value("stage", "") != stg) continue;
                    const std::string wid = ew.value("watcher_id", "WATCH");
                    if (!ew.contains("actions") || !ew["actions"].is_array()) continue;
                    for (const auto& wact : ew["actions"]) {
                        if (!wact.is_object()) continue;
                        ShardLockDescriptor wd = buildShardLockDescriptor(
                            wact, wid, -1, 0, computeControllableDurationMs(wact), global_tree);
                        if (wd.node_name.empty() || wd.prefixes.empty()) continue;
                        for (const auto& lr : primary_leaf_refs) {
                            ShardLockDescriptor md = buildShardLockDescriptor(
                                lr.item, lr.parallel_group_id, lr.branch_index, 0, lr.dur_ms, global_tree);
                            if (md.node_name != wd.node_name || md.prefixes.empty()) continue;
                            if (!wd.is_write && !md.is_write) continue;
                            bool hit = false;
                            for (const auto& pa : wd.prefixes) {
                                for (const auto& pb : md.prefixes) {
                                    if (PathLockManager::pathsOverlap(pa, pb)) {
                                        std::string wkey = "WHEN:" + stg + ":" + wid + ":" + wd.step_id + ":" + md.step_id;
                                        if (emitted_lock_pairs.insert(wkey).second) {
                                            const std::string sev = strict_lock_check ? "error" : "warning";
                                            if (strict_lock_check) {
                                                stg_feasible = false;
                                                result.feasible = false;
                                            }
                                            result.diagnostics.push_back({
                                                {"line", wd.line},
                                                {"column", wd.col},
                                                {"severity", sev},
                                                {"code", "WHEN_CONCURRENT_LOCK_WARNING"},
                                                {"stage", stg},
                                                {"node_name", wd.node_name},
                                                {"steps", {wd.step_id, md.step_id}},
                                                {"message", "异步 when 触发动作与主干任务同机资源锁潜在并发冲突预警: 触发器 [" +
                                                            wid + "] 动作 [" + wd.step_id + "] 与主干任务 [" + md.step_id +
                                                            "] 在节点 [" + wd.node_name + "] 上访问重叠读写子树 [" + pa + "]"}
                                            });
                                        }
                                        hit = true;
                                        break;
                                    }
                                }
                                if (hit) break;
                            }
                        }
                    }
                }
            }

            // Verify observation coverage & lead-time constraints for evidence-collecting subscriptions
            for (const auto& s : stage_subs) {
                if (!s.is_object()) continue;
                const std::string sub_id = s.value("sub_id", "");
                if (sub_id.empty()) continue;
                const int ln = s.value("_line", s.value("line", 1));
                const int col = s.value("_col", s.value("column", 1));
                const int64_t decl_cover_ms = s.value("cover_ms", int64_t{0});
                const int64_t lead_ms = std::max<int64_t>(0, s.value("lead_ms", int64_t{0}));
                const int64_t poll_ms = std::max<int64_t>(10, s.value("poll_interval_ms", 100));
                const std::string anchor_id = s.value("anchor_step_id", "");
                const bool is_cross_phase = s.value("cross_phase", false);

                std::unordered_set<std::string> sub_table_paths;
                const std::string base_tp = stripQuerySuffix(s.value("table_path", ""));
                if (!base_tp.empty()) sub_table_paths.insert(base_tp);
                if (s.contains("per_node_paths") && s["per_node_paths"].is_object()) {
                    for (auto pit = s["per_node_paths"].begin(); pit != s["per_node_paths"].end(); ++pit) {
                        if (pit.value().is_string()) {
                            sub_table_paths.insert(stripQuerySuffix(pit.value().get<std::string>()));
                        }
                    }
                }
                if (s.contains("watched_paths") && s["watched_paths"].is_array()) {
                    for (const auto& wp : s["watched_paths"]) {
                        if (wp.is_string()) {
                            sub_table_paths.insert(stripQuerySuffix(wp.get<std::string>()));
                        }
                    }
                }

                auto assertionDependsOnSub = [&](const nlohmann::json& aspec) -> bool {
                    std::vector<std::string> apaths;
                    if (aspec.contains("condition_tree") && aspec["condition_tree"].is_object()) {
                        collectConditionPaths(aspec["condition_tree"], apaths);
                    } else if (aspec.contains("path") && aspec["path"].is_string()) {
                        apaths.push_back(stripQuerySuffix(aspec["path"].get<std::string>()));
                    }
                    for (const auto& ap : apaths) {
                        if (sub_table_paths.count(ap) > 0) return true;
                    }
                    return false;
                };

                int ref_v = -1;
                if (!anchor_id.empty()) {
                    ref_v = primary_graph.hasVertex(anchor_id + ".start")
                        ? primary_graph.vertexIndex(anchor_id + ".start")
                        : primary_graph.vertexIndex(anchor_id);
                }
                if (ref_v < 0) ref_v = primary_graph.vertexIndex(sub_id + ".ready");
                const int64_t t_ref_ms =
                    (ref_v >= 0 && static_cast<std::size_t>(ref_v) < primary_out.earliest_ms.size())
                        ? primary_out.earliest_ms[static_cast<std::size_t>(ref_v)]
                        : 0;

                // Collect dependent assertions in current phase (and subsequent phases if cross_phase)
                struct EvidenceReq {
                    std::string assert_id;
                    std::string phase_name;
                    int64_t req_cover_ms = 0;
                    int64_t activity_offset_ms = 0;
                    int64_t verify_window_ms = 0;
                };
                std::vector<EvidenceReq> evidence_reqs;

                for (const auto& [aid, aspec] : stage_assertions[stg]) {
                    if (!assertionDependsOnSub(aspec)) continue;
                    const std::string amode = aspec.value("mode", "immediate");
                    const int64_t w_ms = (amode == "within" || amode == "within_hold")
                        ? std::max<int64_t>(0, aspec.value("within_ms", int64_t{0})) : 0;
                    const int64_t h_ms = (amode == "hold" || amode == "within_hold")
                        ? std::max<int64_t>(0, aspec.value("hold_ms", int64_t{0})) : 0;
                    const int64_t o_ms = std::max<int64_t>(0, aspec.value("extended_observe_ms", int64_t{0}));
                    const int64_t verify_win = w_ms + h_ms + o_ms;

                    int a_ref_v = primary_graph.vertexIndex(aid + ".start");
                    const std::string after_sid = aspec.value("after_step_id", "");
                    if (!after_sid.empty() && primary_graph.hasVertex(after_sid + ".end")) {
                        a_ref_v = primary_graph.vertexIndex(after_sid + ".end");
                    }
                    const int64_t t_a_ms =
                        (a_ref_v >= 0 && static_cast<std::size_t>(a_ref_v) < primary_out.earliest_ms.size())
                            ? primary_out.earliest_ms[static_cast<std::size_t>(a_ref_v)]
                            : t_ref_ms;
                    const int64_t act_offset = std::max<int64_t>(0, t_a_ms - t_ref_ms);
                    evidence_reqs.push_back({aid, stg, act_offset + verify_win, act_offset, verify_win});
                }

                if (is_cross_phase) {
                    // Check subsequent phases for cross-phase evidence assertions
                    bool after_cur = false;
                    int64_t cross_offset_ms = std::max<int64_t>(0, stg_min_dur - t_ref_ms);
                    for (const auto& later_stg : stage_order) {
                        if (later_stg == stg) {
                            after_cur = true;
                            continue;
                        }
                        if (!after_cur || later_stg == "环境清理") continue;
                        int64_t later_ctrl_sum = 0;
                        if (spec.contains("stages") && spec["stages"].contains(later_stg) &&
                            spec["stages"][later_stg].is_array()) {
                            for (const auto& litem : spec["stages"][later_stg]) {
                                if (!litem.is_object()) continue;
                                const std::string lid = litem.value("step_id", "");
                                if (litem.value("type", "") == "assertion" && assertionDependsOnSub(litem)) {
                                    const std::string amode = litem.value("mode", "immediate");
                                    const int64_t w_ms = (amode == "within" || amode == "within_hold")
                                        ? std::max<int64_t>(0, litem.value("within_ms", int64_t{0})) : 0;
                                    const int64_t h_ms = (amode == "hold" || amode == "within_hold")
                                        ? std::max<int64_t>(0, litem.value("hold_ms", int64_t{0})) : 0;
                                    const int64_t o_ms = std::max<int64_t>(0, litem.value("extended_observe_ms", int64_t{0}));
                                    const int64_t vwin = w_ms + h_ms + o_ms;
                                    const int64_t tot_off = cross_offset_ms + later_ctrl_sum;
                                    evidence_reqs.push_back({lid, later_stg, tot_off + vwin, tot_off, vwin});
                                }
                                std::function<int64_t(const nlohmann::json&)> estMinSpan =
                                    [&](const nlohmann::json& node_it) -> int64_t {
                                        if (!node_it.is_object()) return 0;
                                        if (node_it.value("type", "") == "parallel" &&
                                            node_it.contains("branches") && node_it["branches"].is_array()) {
                                            int64_t mx = 0;
                                            for (const auto& br : node_it["branches"]) {
                                                mx = std::max(mx, estMinSpan(br));
                                            }
                                            return mx;
                                        }
                                        return computeControllableDurationMs(node_it);
                                    };
                                later_ctrl_sum += estMinSpan(litem);
                            }
                        }
                        cross_offset_ms += later_ctrl_sum;
                    }
                }

                if (!evidence_reqs.empty()) {
                    if (!anchor_id.empty() && lead_ms < poll_ms) {
                        stg_feasible = false;
                        result.feasible = false;
                        result.diagnostics.push_back({
                            {"line", std::max(1, ln)},
                            {"column", std::max(1, col)},
                            {"severity", "error"},
                            {"code", "STN_OBS_LEAD_INSUFFICIENT"},
                            {"stage", stg},
                            {"sub_id", sub_id},
                            {"message", "证据采集订阅 [" + sub_id + "] 观测就绪提前量 start " +
                                        std::to_string(lead_ms) + "ms 小于采样周期 period " +
                                        std::to_string(poll_ms) + "ms，无法保证激励 [" + anchor_id +
                                        "] 生效前完成基线采样"}
                        });
                    }
                    if (decl_cover_ms > 0) {
                        for (const auto& req : evidence_reqs) {
                            if (decl_cover_ms < req.req_cover_ms) {
                                stg_feasible = false;
                                result.feasible = false;
                                result.diagnostics.push_back({
                                    {"line", std::max(1, ln)},
                                    {"column", std::max(1, col)},
                                    {"severity", "error"},
                                    {"code", "STN_OBS_COVERAGE_INSUFFICIENT"},
                                    {"stage", stg},
                                    {"sub_id", sub_id},
                                    {"assertion_id", req.assert_id},
                                    {"declared_cover_ms", decl_cover_ms},
                                    {"required_cover_ms", req.req_cover_ms},
                                    {"message", "证据采集订阅 [" + sub_id + "] 声明持续时间 duration " +
                                                std::to_string(decl_cover_ms) + "ms 不足，无法覆盖阶段 [" +
                                                req.phase_name + "] 业务断言 [" + req.assert_id +
                                                "] 所需的最小观测窗口 " + std::to_string(req.req_cover_ms) +
                                                "ms (测试活动偏移 " + std::to_string(req.activity_offset_ms) +
                                                "ms + 业务判定与观察窗口 " + std::to_string(req.verify_window_ms) + "ms)"}
                                });
                                break;
                            }
                        }
                    }
                }
            }
        }

        // Precheck every candidate else branch in this stage
        for (const auto& if_id : stage_else_ifs[stg]) {
            std::vector<VariantItemRef> else_leaf_refs;
            auto [else_graph, else_out] = solveStageVariant({if_id}, if_id + ":else", &else_leaf_refs);
            if (!else_out.feasible) {
                stg_feasible = false;
                result.feasible = false;
                auto cj = cycleToJson(else_out.cycle, stg, if_id + ":else");
                stg_cycles.push_back(cj);
                all_negative_cycles.push_back(cj);
                result.diagnostics.push_back({
                    {"line", else_out.cycle.line},
                    {"column", else_out.cycle.col},
                    {"severity", "error"},
                    {"code", "STN_NEGATIVE_CYCLE"},
                    {"stage", stg},
                    {"if_step_id", if_id},
                    {"branch", "else"},
                    {"conflict_ids", else_out.cycle.conflict_ids},
                    {"cycle_weight_ms", else_out.cycle.total_weight_ms},
                    {"vertices", else_out.cycle.vertex_ids},
                    {"message", "阶段 [" + stg + "] 条件分支 [" + if_id + "] 候选 else 路径" + else_out.cycle.summary}
                });
            } else {
                const auto& everts = else_graph.vertices();
                for (std::size_t i = 0; i < everts.size(); ++i) {
                    if (!stg_schedule.contains(everts[i].id)) {
                        const int64_t t_min = else_out.earliest_ms[i];
                        const int64_t raw_max = else_out.latest_ms[i];
                        stg_schedule[everts[i].id] = t_min;
                        stg_intervals[everts[i].id] = {
                            {"plan_ms", t_min},
                            {"min_ms", t_min},
                            {"max_ms", (raw_max < kStnInf / 2) ? nlohmann::json(raw_max) : nlohmann::json(nullptr)},
                            {"branch_context", if_id + ":else"}
                        };
                    }
                }
                for (const auto& lr : else_leaf_refs) {
                    std::string sid = lr.item.value("step_id", "");
                    if (!stg_steps.contains(sid)) {
                        int vs = else_graph.vertexIndex(sid + ".start");
                        int ve = else_graph.vertexIndex(sid + ".end");
                        if (vs >= 0 && ve >= 0) {
                            int64_t raw_max = else_out.latest_ms[static_cast<std::size_t>(vs)];
                            stg_steps[sid] = {
                                {"start_plan_ms", else_out.earliest_ms[static_cast<std::size_t>(vs)]},
                                {"end_plan_ms", else_out.earliest_ms[static_cast<std::size_t>(ve)]},
                                {"min_start_ms", else_out.earliest_ms[static_cast<std::size_t>(vs)]},
                                {"max_start_ms", (raw_max < kStnInf / 2) ? nlohmann::json(raw_max) : nlohmann::json(nullptr)},
                                {"duration_ms", lr.dur_ms},
                                {"branch_context", if_id + ":else"}
                            };
                        }
                    }
                }
                runSameHostLockScan(else_graph, else_out, else_leaf_refs, emitted_lock_pairs);
            }
        }

        stages_plan[stg] = {
            {"feasible", stg_feasible},
            {"budget_ms", has_stage_budget ? nlohmann::json(stage_budget_ms) : nlohmann::json(nullptr)},
            {"min_stage_duration_ms", stg_min_dur},
            {"vertex_count", primary_graph.vertices().size()},
            {"edge_count", primary_graph.edges().size()},
            {"schedule", std::move(stg_schedule)},
            {"intervals", std::move(stg_intervals)},
            {"steps", std::move(stg_steps)},
            {"subscriptions", std::move(stg_subs)},
            {"negative_cycles", std::move(stg_cycles)}
        };
    }

    if (spec.contains("total_budget_ms") && spec["total_budget_ms"].is_number()) {
        const int64_t total_budget = spec["total_budget_ms"].get<int64_t>();
        if (cumulative_min_duration_ms > total_budget) {
            result.feasible = false;
            result.diagnostics.push_back({
                {"line", 1},
                {"column", 1},
                {"severity", "error"},
                {"code", "STN_TOTAL_BUDGET_EXCEEDED"},
                {"cycle_weight_ms", total_budget - cumulative_min_duration_ms},
                {"message", "多阶段累计最短执行耗时 (" + std::to_string(cumulative_min_duration_ms) +
                            "ms) 超出用例总时长上限 (" + std::to_string(total_budget) + "ms)"}
            });
        }
    }

    const auto t_end = std::chrono::steady_clock::now();
    result.solve_time_ms =
        std::chrono::duration<double, std::milli>(t_end - t_begin).count();

    result.plan_json = {
        {"feasible", result.feasible},
        {"solve_time_ms", result.solve_time_ms},
        {"cumulative_min_duration_ms", cumulative_min_duration_ms},
        {"phase_order", stage_order},
        {"stages", std::move(stages_plan)},
        {"lock_warnings", std::move(all_lock_warnings)},
        {"negative_cycles", std::move(all_negative_cycles)}
    };
    return result;
}

StnSolveResult StnPlanner::solveSubgraph(const nlohmann::json& subgraph_req) {
    const auto t_begin = std::chrono::steady_clock::now();
    StnSolveResult result;
    result.feasible = true;

    const nlohmann::json anchored = subgraph_req.value("anchored_events", nlohmann::json::object());
    const nlohmann::json raw_vertices = subgraph_req.value("vertices", nlohmann::json::array());
    const nlohmann::json raw_constraints = subgraph_req.value("constraints", nlohmann::json::array());
    const bool auto_prune = subgraph_req.value("auto_prune_optional_pairs", false);

    struct SubVertexMeta {
        std::string id;
        bool optional = false;
        std::string pair_id;
        std::string test_item;
        bool is_anchored = false;
        int64_t anchor_ms = 0;
    };

    std::vector<std::string> ordered_ids;
    std::unordered_map<std::string, SubVertexMeta> meta_map;

    auto registerMeta = [&](const std::string& id) -> SubVertexMeta& {
        auto it = meta_map.find(id);
        if (it == meta_map.end()) {
            ordered_ids.push_back(id);
            SubVertexMeta m;
            m.id = id;
            auto [ins_it, _] = meta_map.emplace(id, std::move(m));
            return ins_it->second;
        }
        return it->second;
    };

    int64_t min_anchor_val = 0;
    if (anchored.is_object()) {
        for (auto it = anchored.begin(); it != anchored.end(); ++it) {
            if (!it.value().is_number()) continue;
            auto& m = registerMeta(it.key());
            m.is_anchored = true;
            m.anchor_ms = it.value().get<int64_t>();
            min_anchor_val = std::min(min_anchor_val, m.anchor_ms);
        }
    }

    if (raw_vertices.is_array()) {
        for (const auto& v : raw_vertices) {
            if (!v.is_object()) continue;
            std::string vid = v.value("id", "");
            if (vid.empty()) continue;
            auto& m = registerMeta(vid);
            m.optional = v.value("optional", m.optional);
            if (v.contains("pair_id") && v["pair_id"].is_string()) {
                m.pair_id = v["pair_id"].get<std::string>();
            }
            if (v.contains("test_item") && v["test_item"].is_string()) {
                m.test_item = v["test_item"].get<std::string>();
            }
        }
    }

    if (raw_constraints.is_array()) {
        for (const auto& c : raw_constraints) {
            if (!c.is_object()) continue;
            std::string u = c.value("from", "");
            std::string v = c.value("to", "");
            if (!u.empty()) registerMeta(u);
            if (!v.empty()) registerMeta(v);
        }
    }

    std::unordered_set<std::string> pruned_set;
    std::vector<std::string> pruned_order;
    nlohmann::json pruned_groups = nlohmann::json::array();
    nlohmann::json initial_neg_cycle = nullptr;

    StnDistanceGraph final_graph;
    StnBellmanFordOutput final_bf;

    while (true) {
        StnDistanceGraph g;
        const int v_x0 = g.ensureVertex("X0", "X0");

        for (const auto& vid : ordered_ids) {
            if (pruned_set.count(vid) > 0) continue;
            const auto& m = meta_map[vid];
            int idx = g.ensureVertex(m.id, m.id, 1, 1, m.optional, m.pair_id, m.test_item);
            if (m.is_anchored) {
                g.addInterval(v_x0, idx, m.anchor_ms, m.anchor_ms, "观测锚定时刻", m.id);
            } else {
                g.addLowerBound(v_x0, idx, min_anchor_val, "时间轴下界", m.id);
            }
        }

        if (raw_constraints.is_array()) {
            for (const auto& c : raw_constraints) {
                if (!c.is_object()) continue;
                const std::string u_id = c.value("from", "");
                const std::string v_id = c.value("to", "");
                if (u_id.empty() || v_id.empty()) continue;
                if (pruned_set.count(u_id) > 0 || pruned_set.count(v_id) > 0) continue;

                const int u_idx = g.vertexIndex(u_id);
                const int v_idx = g.vertexIndex(v_id);
                if (u_idx < 0 || v_idx < 0) continue;

                const std::string lbl = c.value("label", "");
                if (c.contains("min_ms") && c["min_ms"].is_number()) {
                    g.addLowerBound(u_idx, v_idx, c["min_ms"].get<int64_t>(), lbl, v_id);
                }
                if (c.contains("max_ms") && c["max_ms"].is_number()) {
                    g.addUpperBound(u_idx, v_idx, c["max_ms"].get<int64_t>(), lbl, v_id);
                }
            }
        }

        StnBellmanFordOutput bf = g.solve(v_x0);
        if (bf.feasible) {
            final_graph = std::move(g);
            final_bf = std::move(bf);
            result.feasible = true;
            break;
        }

        if (initial_neg_cycle.is_null()) {
            initial_neg_cycle = cycleToJson(bf.cycle);
        }

        if (!auto_prune) {
            result.feasible = false;
            result.diagnostics.push_back({
                {"line", 1},
                {"column", 1},
                {"severity", "error"},
                {"code", "STN_NEGATIVE_CYCLE"},
                {"conflict_ids", bf.cycle.conflict_ids},
                {"cycle_weight_ms", bf.cycle.total_weight_ms},
                {"vertices", bf.cycle.vertex_ids},
                {"message", bf.cycle.summary}
            });
            final_graph = std::move(g);
            final_bf = std::move(bf);
            break;
        }

        std::string chosen_opt_id;
        for (const auto& cv_id : bf.cycle.vertex_ids) {
            auto it = meta_map.find(cv_id);
            if (it != meta_map.end() && it->second.optional && !it->second.is_anchored &&
                pruned_set.count(cv_id) == 0) {
                chosen_opt_id = cv_id;
                break;
            }
        }

        if (chosen_opt_id.empty()) {
            result.feasible = false;
            result.diagnostics.push_back({
                {"line", 1},
                {"column", 1},
                {"severity", "error"},
                {"code", "STN_MANDATORY_NEGATIVE_CYCLE"},
                {"conflict_ids", bf.cycle.conflict_ids},
                {"cycle_weight_ms", bf.cycle.total_weight_ms},
                {"vertices", bf.cycle.vertex_ids},
                {"message", "必选主干存在不可裁剪的负权冲突环: " + bf.cycle.summary}
            });
            final_graph = std::move(g);
            final_bf = std::move(bf);
            break;
        }

        const auto& chosen_meta = meta_map[chosen_opt_id];
        std::vector<std::string> group_ids;
        std::string group_test_item = chosen_meta.test_item;

        if (!chosen_meta.pair_id.empty()) {
            for (const auto& vid : ordered_ids) {
                if (pruned_set.count(vid) > 0) continue;
                const auto& m = meta_map[vid];
                if (m.pair_id == chosen_meta.pair_id) {
                    group_ids.push_back(vid);
                    if (group_test_item.empty() && !m.test_item.empty()) {
                        group_test_item = m.test_item;
                    }
                }
            }
        } else if (!chosen_meta.test_item.empty()) {
            for (const auto& vid : ordered_ids) {
                if (pruned_set.count(vid) > 0) continue;
                const auto& m = meta_map[vid];
                if (m.optional && m.test_item == chosen_meta.test_item) {
                    group_ids.push_back(vid);
                }
            }
        } else {
            group_ids.push_back(chosen_opt_id);
        }

        for (const auto& gid : group_ids) {
            if (pruned_set.insert(gid).second) {
                pruned_order.push_back(gid);
            }
        }

        pruned_groups.push_back({
            {"pair_id", chosen_meta.pair_id},
            {"vertex_ids", group_ids},
            {"test_item", group_test_item},
            {"cycle_weight_ms", bf.cycle.total_weight_ms},
            {"reason", "CANCELLED_WINDOW_INSUFFICIENT"},
            {"conflict_cycle", bf.cycle.vertex_ids}
        });

        std::ostringstream pmsg;
        pmsg << "在线STN重求解检出窗口不足 (" << bf.cycle.total_weight_ms
             << "ms)，已整块裁剪可选扰动项";
        if (!chosen_meta.pair_id.empty()) pmsg << " [配对=" << chosen_meta.pair_id << "]";
        if (!group_test_item.empty()) pmsg << " [测试项=" << group_test_item << "]";

        result.diagnostics.push_back({
            {"line", 1},
            {"column", 1},
            {"severity", "warning"},
            {"code", "STN_OPTIONAL_PAIR_PRUNED"},
            {"pair_id", chosen_meta.pair_id},
            {"vertex_ids", group_ids},
            {"test_item", group_test_item},
            {"cycle_weight_ms", bf.cycle.total_weight_ms},
            {"reason", "CANCELLED_WINDOW_INSUFFICIENT"},
            {"message", pmsg.str()}
        });
    }

    const auto t_end = std::chrono::steady_clock::now();
    result.solve_time_ms =
        std::chrono::duration<double, std::milli>(t_end - t_begin).count();

    nlohmann::json schedule = nlohmann::json::object();
    nlohmann::json intervals = nlohmann::json::object();
    if (result.feasible) {
        for (const auto& vid : ordered_ids) {
            if (pruned_set.count(vid) > 0) continue;
            int idx = final_graph.vertexIndex(vid);
            if (idx < 0) continue;
            const int64_t t_min = final_bf.earliest_ms[static_cast<std::size_t>(idx)];
            const int64_t raw_max = final_bf.latest_ms[static_cast<std::size_t>(idx)];
            schedule[vid] = t_min;
            intervals[vid] = {
                {"plan_ms", t_min},
                {"min_ms", t_min},
                {"max_ms", (raw_max < kStnInf / 2) ? nlohmann::json(raw_max) : nlohmann::json(nullptr)}
            };
        }
    }

    result.plan_json = {
        {"feasible", result.feasible},
        {"solve_time_ms", result.solve_time_ms},
        {"schedule", std::move(schedule)},
        {"intervals", std::move(intervals)},
        {"pruned_optional_groups", std::move(pruned_groups)},
        {"pruned_vertex_ids", pruned_order},
        {"initial_negative_cycle", initial_neg_cycle}
    };
    return result;
}

}  // namespace thesis
