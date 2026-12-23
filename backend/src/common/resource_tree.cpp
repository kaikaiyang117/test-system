#include "common/resource_tree.hpp"
#include <algorithm>
#include <sstream>
#include "common/time_utils.hpp"

namespace thesis {

namespace {

std::string normalizePath(const std::string& raw) {
    if (raw.empty() || raw == "/") return "/root";
    std::string p = raw;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    if (p.front() != '/') p = "/" + p;
    return p;
}

std::string jsonScalarToString(const nlohmann::json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
    }
    if (v.is_null()) return "";
    return v.dump();
}

struct ParsedQuery {
    std::string base_path;
    bool want_row_count = false;
    bool has_row_index = false;
    std::size_t row_index = 0;
    bool has_row_filter = false;
    std::string filter_col;
    std::string filter_val;
    std::string target_col;
};

ParsedQuery parseQueryExpression(const std::string& raw_query) {
    ParsedQuery pq;
    std::string q = raw_query;
    const std::string rc_suffix = ".#rowCount";
    if (q.size() > rc_suffix.size() &&
        q.compare(q.size() - rc_suffix.size(), rc_suffix.size(), rc_suffix) == 0) {
        pq.base_path = normalizePath(q.substr(0, q.size() - rc_suffix.size()));
        pq.want_row_count = true;
        return pq;
    }

    auto lb = q.find('[');
    auto rb = (lb != std::string::npos) ? q.find(']', lb + 1) : std::string::npos;
    if (lb != std::string::npos && rb != std::string::npos) {
        pq.base_path = normalizePath(q.substr(0, lb));
        std::string inside = q.substr(lb + 1, rb - lb - 1);
        if (rb + 2 <= q.size() && q[rb + 1] == '.') {
            pq.target_col = q.substr(rb + 2);
        }
        auto eq = inside.find('=');
        if (eq != std::string::npos) {
            pq.has_row_filter = true;
            pq.filter_col = inside.substr(0, eq);
            pq.filter_val = inside.substr(eq + 1);
            if (pq.filter_val.size() >= 2 &&
                ((pq.filter_val.front() == '"' && pq.filter_val.back() == '"') ||
                 (pq.filter_val.front() == '\'' && pq.filter_val.back() == '\''))) {
                pq.filter_val = pq.filter_val.substr(1, pq.filter_val.size() - 2);
            }
        } else {
            try {
                pq.row_index = static_cast<std::size_t>(std::stoul(inside));
                pq.has_row_index = true;
            } catch (...) {
            }
        }
        return pq;
    }

    pq.base_path = normalizePath(q);
    return pq;
}

}  // namespace

ResourceTree::ResourceTree(std::string owner_node) : owner_node_(std::move(owner_node)) {
    root_ = std::make_shared<ResourceNode>();
    root_->name = "root";
    root_->path = "/root";
    root_->kind = ResourceKind::ResourceObject;
    index_["/root"] = root_;
}

void ResourceTree::setOwnerNode(const std::string& owner_node) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    owner_node_ = owner_node;
}

std::vector<std::string> ResourceTree::splitPath(const std::string& path) {
    std::string norm = normalizePath(path);
    std::vector<std::string> parts;
    std::stringstream ss(norm);
    std::string item;
    while (std::getline(ss, item, '/')) {
        if (!item.empty()) parts.push_back(item);
    }
    return parts;
}

ResourceNode::Ptr ResourceTree::ensureObject(const std::string& path) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto parts = splitPath(path);
    ResourceNode::Ptr cur = root_;
    std::string cur_path = "/root";
    std::size_t start_idx = (!parts.empty() && parts[0] == "root") ? 1 : 0;
    for (std::size_t i = start_idx; i < parts.size(); ++i) {
        cur_path += "/" + parts[i];
        auto it = index_.find(cur_path);
        if (it != index_.end()) {
            cur = it->second;
        } else {
            auto child = std::make_shared<ResourceNode>();
            child->name = parts[i];
            child->path = cur_path;
            child->kind = ResourceKind::ResourceObject;
            cur->children.push_back(child);
            index_[cur_path] = child;
            cur = child;
        }
    }
    return cur;
}

void ResourceTree::registerAttribute(const std::string& path,
                                     const std::string& data_type,
                                     const nlohmann::json& initial_value,
                                     bool read_only,
                                     AttributeGetter getter) {
    auto parts = splitPath(path);
    if (parts.empty()) return;
    std::string leaf_name = parts.back();
    std::string parent_path = "/root";
    std::size_t start_idx = (parts[0] == "root") ? 1 : 0;
    for (std::size_t i = start_idx; i + 1 < parts.size(); ++i) {
        parent_path += "/" + parts[i];
    }
    auto parent = ensureObject(parent_path);
    std::string full_path = parent_path + "/" + leaf_name;

    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(full_path);
    ResourceNode::Ptr node;
    if (it != index_.end()) {
        node = it->second;
    } else {
        node = std::make_shared<ResourceNode>();
        node->name = leaf_name;
        node->path = full_path;
        parent->children.push_back(node);
        index_[full_path] = node;
    }
    node->kind = ResourceKind::Attribute;
    node->data_type = data_type;
    node->value = initial_value;
    node->read_only = read_only;
    node->getter = std::move(getter);
    node->updated_epoch_ms = nowEpochMs();
}

bool ResourceTree::setAttributeValue(const std::string& path, const nlohmann::json& val) {
    std::string norm = normalizePath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::Attribute) return false;
    it->second->value = val;
    it->second->updated_epoch_ms = nowEpochMs();
    return true;
}

std::optional<nlohmann::json> ResourceTree::getAttributeValue(const std::string& path, bool invoke_getter) {
    std::string norm = normalizePath(path);
    auto rlock = lock_mgr_.acquireRead(norm);
    AttributeGetter getter_copy;
    {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        auto it = index_.find(norm);
        if (it == index_.end() || it->second->kind != ResourceKind::Attribute) return std::nullopt;
        if (!invoke_getter || !it->second->getter) {
            return it->second->value;
        }
        getter_copy = it->second->getter;
    }
    try {
        nlohmann::json fresh = getter_copy();
        setAttributeValue(norm, fresh);
        return fresh;
    } catch (...) {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        auto it = index_.find(norm);
        if (it != index_.end()) return it->second->value;
        return std::nullopt;
    }
}

void ResourceTree::registerDataTable(const std::string& path,
                                     const std::vector<std::pair<std::string, std::string>>& columns) {
    auto parts = splitPath(path);
    if (parts.empty()) return;
    std::string leaf_name = parts.back();
    std::string parent_path = "/root";
    std::size_t start_idx = (parts[0] == "root") ? 1 : 0;
    for (std::size_t i = start_idx; i + 1 < parts.size(); ++i) {
        parent_path += "/" + parts[i];
    }
    auto parent = ensureObject(parent_path);
    std::string full_path = parent_path + "/" + leaf_name;

    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(full_path);
    ResourceNode::Ptr node;
    if (it != index_.end()) {
        node = it->second;
    } else {
        node = std::make_shared<ResourceNode>();
        node->name = leaf_name;
        node->path = full_path;
        parent->children.push_back(node);
        index_[full_path] = node;
    }
    node->kind = ResourceKind::DataTable;
    node->columns = columns;
    node->updated_epoch_ms = nowEpochMs();
}

bool ResourceTree::setDataTableRows(const std::string& path, const std::vector<nlohmann::json>& rows) {
    std::string norm = normalizePath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::DataTable) return false;
    it->second->rows = rows;
    it->second->updated_epoch_ms = nowEpochMs();
    return true;
}

bool ResourceTree::appendDataTableRow(const std::string& path, const nlohmann::json& row, std::size_t max_rows) {
    std::string norm = normalizePath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::DataTable) return false;
    if (it->second->rows.size() >= max_rows) {
        it->second->rows.erase(it->second->rows.begin());
    }
    it->second->rows.push_back(row);
    it->second->updated_epoch_ms = nowEpochMs();
    return true;
}

std::vector<nlohmann::json> ResourceTree::getDataTableRows(const std::string& path) const {
    std::string norm = normalizePath(path);
    auto rlock = lock_mgr_.acquireRead(norm);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::DataTable) return {};
    return it->second->rows;
}

void ResourceTree::registerCommand(const std::string& path,
                                   const std::vector<CommandParamDef>& params,
                                   CommandHandler handler,
                                   const std::string& description) {
    registerCommand(path, params, std::move(handler), description, std::vector<std::string>{});
}

void ResourceTree::registerCommand(const std::string& path,
                                   const std::vector<CommandParamDef>& params,
                                   CommandHandler handler,
                                   const std::string& description,
                                   const std::vector<std::string>& lock_prefixes,
                                   int timeout_ms) {
    auto parts = splitPath(path);
    if (parts.empty()) return;
    std::string leaf_name = parts.back();
    std::string parent_path = "/root";
    std::size_t start_idx = (parts[0] == "root") ? 1 : 0;
    for (std::size_t i = start_idx; i + 1 < parts.size(); ++i) {
        parent_path += "/" + parts[i];
    }
    auto parent = ensureObject(parent_path);
    std::string full_path = parent_path + "/" + leaf_name;

    std::vector<std::string> effective_locks;
    for (const auto& lp : lock_prefixes) {
        if (!lp.empty()) {
            std::string np = normalizePath(lp);
            if (std::find(effective_locks.begin(), effective_locks.end(), np) == effective_locks.end()) {
                effective_locks.push_back(std::move(np));
            }
        }
    }
    if (effective_locks.empty()) {
        effective_locks.push_back(parent_path);
    }

    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(full_path);
    ResourceNode::Ptr node;
    if (it != index_.end()) {
        node = it->second;
    } else {
        node = std::make_shared<ResourceNode>();
        node->name = leaf_name;
        node->path = full_path;
        parent->children.push_back(node);
        index_[full_path] = node;
    }
    node->kind = ResourceKind::Command;
    node->params = params;
    node->handler = std::move(handler);
    node->description = description;
    node->exec_status = "Idle";
    node->lock_prefixes = std::move(effective_locks);
    node->timeout_ms = timeout_ms;
}

bool ResourceTree::setCommandTimeoutMs(const std::string& path, int timeout_ms) {
    std::string norm = normalizePath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::Command) return false;
    it->second->timeout_ms = timeout_ms;
    return true;
}

CommandResult ResourceTree::invokeCommand(const std::string& path, const nlohmann::json& args) {
    std::string norm = normalizePath(path);
    // Also support legacy ".../Execute" or ".../execute" suffix
    const std::string exec_suf1 = "/Execute";
    const std::string exec_suf2 = "/execute";
    if (norm.size() > exec_suf1.size() &&
        (norm.compare(norm.size() - exec_suf1.size(), exec_suf1.size(), exec_suf1) == 0 ||
         norm.compare(norm.size() - exec_suf2.size(), exec_suf2.size(), exec_suf2) == 0)) {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        if (index_.find(norm) == index_.end()) {
            norm = norm.substr(0, norm.size() - exec_suf1.size());
        }
    }

    CommandHandler handler_copy;
    std::string cmd_name;
    std::string owner;
    std::vector<std::string> target_lock_prefixes;
    bool is_writable_attr = false;

    {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        owner = owner_node_;
        auto it = index_.find(norm);
        if (it == index_.end()) {
            CommandResult miss;
            miss.ok = false;
            miss.message = "未找到命令或属性路径: " + norm;
            return miss;
        }
        if (it->second->kind == ResourceKind::Attribute) {
            if (it->second->read_only) {
                CommandResult ro;
                ro.ok = false;
                ro.message = "只读属性不可写入: " + norm;
                return ro;
            }
            is_writable_attr = true;
            cmd_name = it->second->name;
            target_lock_prefixes = {norm};
        } else if (it->second->kind == ResourceKind::Command && it->second->handler) {
            handler_copy = it->second->handler;
            cmd_name = it->second->name;
            target_lock_prefixes = it->second->lock_prefixes;
            if (target_lock_prefixes.empty()) {
                target_lock_prefixes.push_back(PathLockManager::parentPath(norm));
            }
        } else {
            CommandResult bad;
            bad.ok = false;
            bad.message = "目标资源不是可执行命令: " + norm;
            return bad;
        }
    }

    auto lock_attempt = lock_mgr_.tryAcquireWrite(target_lock_prefixes, norm);
    if (!lock_attempt.acquired) {
        const int64_t now_ms = nowEpochMs();
        CommandResult conflict;
        conflict.ok = false;
        conflict.message = "路径并发写锁占用冲突: 目标子树 [" + lock_attempt.conflict_path +
                           "] 正被命令 [" + lock_attempt.active_holder + "] 操作中";
        conflict.data = {
            {"lock_conflict", true},
            {"conflict_path", lock_attempt.conflict_path},
            {"active_holder", lock_attempt.active_holder}
        };
        conflict.start_epoch_ms = now_ms;
        conflict.end_epoch_ms = now_ms;
        conflict.duration_ms = 0.0;

        CommandTraceRecord trace;
        trace.trace_id = generateUniqueId("cmd");
        trace.node_name = owner;
        trace.resource_path = norm;
        trace.command_name = cmd_name;
        trace.params = args;
        trace.output = conflict.data;
        trace.start_epoch_ms = now_ms;
        trace.end_epoch_ms = now_ms;
        trace.duration_ms = 0.0;
        trace.ok = false;
        trace.message = conflict.message;
        history_.record(std::move(trace));
        return conflict;
    }

    if (is_writable_attr) {
        const int64_t t0 = nowEpochMs();
        const int64_t s0 = nowSteadyUs();
        nlohmann::json new_val = args.contains("value") ? args["value"] : args;
        {
            std::unique_lock<std::shared_mutex> lk(mtx_);
            auto it = index_.find(norm);
            if (it == index_.end() || it->second->kind != ResourceKind::Attribute || it->second->read_only) {
                CommandResult err;
                err.ok = false;
                err.message = "属性不存在或已变为只读: " + norm;
                return err;
            }
            it->second->value = new_val;
            it->second->updated_epoch_ms = nowEpochMs();
        }
        CommandResult ok_res;
        ok_res.ok = true;
        ok_res.message = "属性更新成功";
        ok_res.data = {{"value", new_val}};
        ok_res.start_epoch_ms = t0;
        ok_res.end_epoch_ms = nowEpochMs();
        ok_res.duration_ms = static_cast<double>(nowSteadyUs() - s0) / 1000.0;
        return ok_res;
    }

    {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = index_.find(norm);
        if (it != index_.end()) {
            it->second->exec_status = "Running";
        }
    }

    const int64_t start_epoch = nowEpochMs();
    const int64_t start_steady_us = nowSteadyUs();
    CommandResult res;
    try {
        res = handler_copy(args);
    } catch (const std::exception& ex) {
        res.ok = false;
        res.message = std::string("命令执行异常: ") + ex.what();
    } catch (...) {
        res.ok = false;
        res.message = "命令执行发生未知异常";
    }
    const int64_t end_steady_us = nowSteadyUs();
    const int64_t end_epoch = nowEpochMs();
    res.start_epoch_ms = start_epoch;
    res.end_epoch_ms = end_epoch;
    res.duration_ms = static_cast<double>(end_steady_us - start_steady_us) / 1000.0;

    {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = index_.find(norm);
        if (it != index_.end()) {
            it->second->exec_status = res.ok ? "Succeeded" : "Failed";
            it->second->updated_epoch_ms = end_epoch;
        }
    }

    CommandTraceRecord trace;
    trace.trace_id = generateUniqueId("cmd");
    trace.node_name = owner;
    trace.resource_path = norm;
    trace.command_name = cmd_name;
    trace.params = args;
    trace.output = res.data;
    trace.start_epoch_ms = res.start_epoch_ms;
    trace.end_epoch_ms = res.end_epoch_ms;
    trace.duration_ms = res.duration_ms;
    trace.ok = res.ok;
    trace.message = res.message;
    history_.record(std::move(trace));

    return res;
}

void ResourceTree::refreshDynamicAttributes() {
    std::vector<std::pair<std::string, AttributeGetter>> getters;
    {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        for (const auto& [path, node] : index_) {
            if (node->kind == ResourceKind::Attribute && node->getter) {
                getters.emplace_back(path, node->getter);
            }
        }
    }
    for (const auto& [path, fn] : getters) {
        try {
            nlohmann::json val = fn();
            setAttributeValue(path, val);
        } catch (...) {
        }
    }
}

std::optional<nlohmann::json> ResourceTree::readValueByQuery(const std::string& query) const {
    ParsedQuery pq = parseQueryExpression(query);
    auto rlock = lock_mgr_.acquireRead(pq.base_path);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(pq.base_path);
    if (it == index_.end()) return std::nullopt;
    const auto& node = it->second;

    if (node->kind == ResourceKind::Attribute) {
        return node->value;
    }
    if (node->kind == ResourceKind::DataTable) {
        if (pq.want_row_count) {
            return static_cast<int64_t>(node->rows.size());
        }
        if (pq.has_row_index) {
            if (pq.row_index >= node->rows.size()) return std::nullopt;
            const auto& row = node->rows[pq.row_index];
            if (pq.target_col.empty()) return row;
            if (row.contains(pq.target_col)) return row[pq.target_col];
            return std::nullopt;
        }
        if (pq.has_row_filter) {
            for (const auto& row : node->rows) {
                if (row.contains(pq.filter_col) &&
                    jsonScalarToString(row[pq.filter_col]) == pq.filter_val) {
                    if (pq.target_col.empty()) return row;
                    if (row.contains(pq.target_col)) return row[pq.target_col];
                    return std::nullopt;
                }
            }
            return std::nullopt;
        }
        return nlohmann::json(node->rows);
    }
    return std::nullopt;
}

nlohmann::json ResourceTree::serializeNodeToFrontend(const ResourceNode::Ptr& node, const std::string& owner) {
    nlohmann::json j;
    j["resourceName"] = node->name;
    j["name"] = node->name;
    j["path"] = node->path;
    j["platform"] = owner;
    j["public"] = true;
    j["resourceType"] = resourceKindToString(node->kind);

    if (node->kind == ResourceKind::ResourceObject) {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& ch : node->children) {
            arr.push_back(serializeNodeToFrontend(ch, owner));
        }
        j["children"] = std::move(arr);
    } else if (node->kind == ResourceKind::Attribute) {
        j["dataType"] = node->data_type;
        j["readOnly"] = node->read_only;
        j["data"] = {{"value", node->value}};
        j["updatedAt"] = node->updated_epoch_ms;
    } else if (node->kind == ResourceKind::DataTable) {
        nlohmann::json cols = nlohmann::json::object();
        for (const auto& [cname, ctype] : node->columns) {
            cols[cname] = ctype;
        }
        j["columns"] = std::move(cols);
        j["rowCount"] = node->rows.size();
        nlohmann::json wrapped_rows = nlohmann::json::array();
        for (const auto& r : node->rows) {
            nlohmann::json wr = nlohmann::json::object();
            if (r.is_object()) {
                for (auto it = r.begin(); it != r.end(); ++it) {
                    wr[it.key()] = {{"value", it.value()}};
                }
            }
            wrapped_rows.push_back(std::move(wr));
        }
        j["rows"] = std::move(wrapped_rows);
    } else if (node->kind == ResourceKind::Command) {
        nlohmann::json pmap = nlohmann::json::object();
        nlohmann::json plist = nlohmann::json::array();
        for (const auto& p : node->params) {
            pmap[p.name] = p.type;
            plist.push_back({
                {"name", p.name},
                {"type", p.type},
                {"default", p.default_value},
                {"description", p.description}
            });
        }
        j["params"] = std::move(pmap);
        j["paramDefs"] = std::move(plist);
        j["description"] = node->description;
        j["execStatus"] = node->exec_status;
        j["lockPrefixes"] = node->lock_prefixes;
        j["timeout_ms"] = node->timeout_ms > 0 ? node->timeout_ms : 30000;
    }
    return j;
}

nlohmann::json ResourceTree::toFrontendJson(const std::string& subtree_path) const {
    std::string norm = normalizePath(subtree_path);
    auto rlock = lock_mgr_.acquireRead(norm);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end()) return nlohmann::json::object();
    return serializeNodeToFrontend(it->second, owner_node_);
}

std::vector<std::string> ResourceTree::listAllPaths() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    std::vector<std::string> paths;
    paths.reserve(index_.size());
    for (const auto& [k, _] : index_) {
        paths.push_back(k);
    }
    std::sort(paths.begin(), paths.end());
    return paths;
}

std::optional<nlohmann::json> ResourceTree::queryFrontendTreeJson(const nlohmann::json& tree_json,
                                                                  const std::string& query) {
    if (!tree_json.is_object()) return std::nullopt;
    ParsedQuery pq = parseQueryExpression(query);
    auto parts = splitPath(pq.base_path);
    const nlohmann::json* cur = &tree_json;
    std::size_t start_idx = (!parts.empty() && parts[0] == "root") ? 1 : 0;
    for (std::size_t i = start_idx; i < parts.size(); ++i) {
        if (!cur->contains("children") || !(*cur)["children"].is_array()) return std::nullopt;
        const nlohmann::json* next = nullptr;
        for (const auto& ch : (*cur)["children"]) {
            if (ch.value("resourceName", "") == parts[i]) {
                next = &ch;
                break;
            }
        }
        if (!next) return std::nullopt;
        cur = next;
    }

    const std::string rtype = cur->value("resourceType", "");
    if (rtype == "Attribute") {
        if (cur->contains("data") && (*cur)["data"].contains("value")) {
            return (*cur)["data"]["value"];
        }
        return std::nullopt;
    }
    if (rtype == "DataTable") {
        if (pq.want_row_count) {
            if (cur->contains("rows") && (*cur)["rows"].is_array()) {
                return static_cast<int64_t>((*cur)["rows"].size());
            }
            return static_cast<int64_t>(cur->value("rowCount", 0));
        }
        if (!cur->contains("rows") || !(*cur)["rows"].is_array()) return std::nullopt;
        const auto& rows = (*cur)["rows"];
        auto unwrapRowCell = [](const nlohmann::json& row, const std::string& col) -> std::optional<nlohmann::json> {
            if (!row.contains(col)) return std::nullopt;
            const auto& cell = row[col];
            if (cell.is_object() && cell.contains("value")) return cell["value"];
            return cell;
        };
        if (pq.has_row_index) {
            if (pq.row_index >= rows.size()) return std::nullopt;
            if (pq.target_col.empty()) return rows[pq.row_index];
            return unwrapRowCell(rows[pq.row_index], pq.target_col);
        }
        if (pq.has_row_filter) {
            for (const auto& row : rows) {
                auto fval = unwrapRowCell(row, pq.filter_col);
                if (fval && jsonScalarToString(*fval) == pq.filter_val) {
                    if (pq.target_col.empty()) return row;
                    return unwrapRowCell(row, pq.target_col);
                }
            }
            return std::nullopt;
        }
        return rows;
    }
    return std::nullopt;
}

}  // namespace thesis
