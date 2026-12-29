#include "common/resource_tree.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include "common/time_utils.hpp"

namespace thesis {

namespace {

std::pair<std::string, std::string> splitBaseAndQuerySuffix(const std::string& raw) {
    const std::string rc_suffix = ".#rowCount";
    if (raw.size() > rc_suffix.size() &&
        raw.compare(raw.size() - rc_suffix.size(), rc_suffix.size(), rc_suffix) == 0) {
        return {raw.substr(0, raw.size() - rc_suffix.size()), rc_suffix};
    }
    auto lb = raw.find('[');
    if (lb != std::string::npos) {
        return {raw.substr(0, lb), raw.substr(lb)};
    }
    return {raw, ""};
}

std::string normalizePath(const std::string& raw) {
    if (raw.empty() || raw == "/") return "/root";
    auto [base, suffix] = splitBaseAndQuerySuffix(raw);
    std::string p = base;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    if (p.empty()) return "/root" + suffix;
    if (p.front() != '/') p = "/" + p;
    if (p != "/root" && p.rfind("/root/", 0) != 0) {
        p = "/root" + p;
    }
    return p + suffix;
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

int64_t extractJsonNumberMs(const nlohmann::json& v) {
    if (v.is_number_integer()) return v.get<int64_t>();
    if (v.is_number_unsigned()) return static_cast<int64_t>(v.get<uint64_t>());
    if (v.is_number_float()) return static_cast<int64_t>(std::llround(v.get<double>()));
    return 0;
}

int64_t extractSourceTimestampMs(const nlohmann::json& r, int64_t collect_ts) {
    if (r.is_object()) {
        if (r.contains("source_timestamp_ms") && r["source_timestamp_ms"].is_number()) {
            return extractJsonNumberMs(r["source_timestamp_ms"]);
        }
        if (r.contains("sim_time_ms") && r["sim_time_ms"].is_number()) {
            return extractJsonNumberMs(r["sim_time_ms"]);
        }
        if (r.contains("timestamp_ms") && r["timestamp_ms"].is_number()) {
            return extractJsonNumberMs(r["timestamp_ms"]);
        }
    }
    return collect_ts;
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

std::string ResourceTree::canonicalizeGlobalPath(const std::string& raw) {
    return normalizePath(raw);
}

bool ResourceTree::isReadOnlySutPath(const std::string& canonical_path) {
    auto [base, _] = splitBaseAndQuerySuffix(canonical_path);
    auto parts = splitPath(base);
    return parts.size() >= 3 && parts[0] == "root" && parts[2] == "被测软件";
}

std::string ResourceTree::resolveLocalPath(const std::string& raw) const {
    if (raw.empty() || raw == "/") return "/root";
    auto [base, suffix] = splitBaseAndQuerySuffix(raw);
    std::string p = base;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    if (p.empty()) return "/root" + suffix;
    if (p.front() != '/') p = "/" + p;
    if (p == "/root" || p.rfind("/root/", 0) == 0) {
        return p + suffix;
    }
    std::string owner;
    {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        owner = owner_node_;
    }
    if (!owner.empty()) {
        if (p == "/被测软件" || p.rfind("/被测软件/", 0) == 0 ||
            p == "/测试站组件" || p.rfind("/测试站组件/", 0) == 0) {
            return "/root/" + owner + p + suffix;
        }
        if (p == "/" + owner || p.rfind("/" + owner + "/", 0) == 0) {
            return "/root" + p + suffix;
        }
    }
    return "/root" + p + suffix;
}

void ResourceTree::ensureExecHistoryTableLocked() {
    if (owner_node_.empty()) return;
    const std::string tbl_path = "/root/" + owner_node_ + "/测试站组件/指令执行记录/历史指令执行记录表";
    if (index_.find(tbl_path) != index_.end()) return;

    const std::vector<std::string> segs = {owner_node_, "测试站组件", "指令执行记录"};
    ResourceNode::Ptr cur = root_;
    std::string cur_path = "/root";
    for (const auto& s : segs) {
        cur_path += "/" + s;
        auto it = index_.find(cur_path);
        if (it != index_.end()) {
            cur = it->second;
        } else {
            auto ch = std::make_shared<ResourceNode>();
            ch->name = s;
            ch->path = cur_path;
            ch->kind = ResourceKind::ResourceObject;
            cur->children.push_back(ch);
            index_[cur_path] = ch;
            cur = ch;
        }
    }
    auto tbl = std::make_shared<ResourceNode>();
    tbl->name = "历史指令执行记录表";
    tbl->path = tbl_path;
    tbl->kind = ResourceKind::DataTable;
    tbl->columns = {
        {"指令名称", "String"},
        {"指令路径", "String"},
        {"副作用类别", "String"},
        {"开始时刻ms", "Int"},
        {"结束时刻ms", "Int"},
        {"耗时ms", "Double"},
        {"执行状态", "String"},
        {"回执摘要", "String"}
    };
    tbl->updated_epoch_ms = nowEpochMs();
    cur->children.push_back(tbl);
    index_[tbl_path] = tbl;
}

void ResourceTree::appendExecHistoryRow(const std::string& cmd_name,
                                        const std::string& cmd_path,
                                        const std::string& side_effect,
                                        int64_t start_ms,
                                        int64_t end_ms,
                                        double dur_ms,
                                        bool ok,
                                        const std::string& msg) {
    std::string owner;
    {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        owner = owner_node_;
    }
    if (owner.empty()) return;
    const std::string tbl_path = "/root/" + owner + "/测试站组件/指令执行记录/历史指令执行记录表";
    if (cmd_path == tbl_path) return;
    appendDataTableRow(tbl_path, {
        {"指令名称", cmd_name},
        {"指令路径", cmd_path},
        {"副作用类别", side_effect.empty() ? "idempotent" : side_effect},
        {"开始时刻ms", start_ms},
        {"结束时刻ms", end_ms},
        {"耗时ms", std::round(dur_ms * 100.0) / 100.0},
        {"执行状态", ok ? "成功" : "失败"},
        {"回执摘要", msg}
    }, 200);
}

ResourceTree::ResourceTree(std::string owner_node) : owner_node_(std::move(owner_node)) {
    root_ = std::make_shared<ResourceNode>();
    root_->name = "root";
    root_->path = "/root";
    root_->kind = ResourceKind::ResourceObject;
    index_["/root"] = root_;
    ensureExecHistoryTableLocked();
}

void ResourceTree::setOwnerNode(const std::string& owner_node) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    owner_node_ = owner_node;
    ensureExecHistoryTableLocked();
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
    std::string norm = resolveLocalPath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::Attribute) return false;
    it->second->value = val;
    it->second->updated_epoch_ms = nowEpochMs();
    return true;
}

std::optional<nlohmann::json> ResourceTree::getAttributeValue(const std::string& path, bool invoke_getter) {
    std::string norm = resolveLocalPath(path);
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

bool ResourceTree::setDataTableRows(const std::string& path, const std::vector<nlohmann::json>& new_rows) {
    std::string norm = resolveLocalPath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::DataTable) return false;
    auto& node = it->second;

    if (new_rows == node->rows) {
        return true;
    }

    const int64_t collect_ts = nowEpochMs();
    const std::size_t old_n = node->rows.size();
    const std::size_t new_n = new_rows.size();

    if (new_n == 0) {
        node->rows.clear();
        node->row_entries.clear();
        node->updated_epoch_ms = collect_ts;
        return true;
    }

    // Ensure row_entries matches old_n before computing prefix/suffix match
    if (node->row_entries.size() != old_n) {
        node->row_entries.clear();
        node->row_entries.reserve(old_n);
        for (const auto& r : node->rows) {
            DataTableRowEntry e;
            e.cursor = node->next_row_cursor++;
            e.collect_timestamp_ms = collect_ts;
            e.source_timestamp_ms = extractSourceTimestampMs(r, collect_ts);
            e.row = r;
            node->row_entries.push_back(std::move(e));
        }
    }

    bool full_prefix_match = (new_n >= old_n);
    if (full_prefix_match) {
        for (std::size_t i = 0; i < old_n; ++i) {
            if (new_rows[i] != node->rows[i]) {
                full_prefix_match = false;
                break;
            }
        }
    }

    if (full_prefix_match) {
        node->row_entries.reserve(new_n);
        for (std::size_t i = old_n; i < new_n; ++i) {
            DataTableRowEntry e;
            e.cursor = node->next_row_cursor++;
            e.collect_timestamp_ms = collect_ts;
            e.source_timestamp_ms = extractSourceTimestampMs(new_rows[i], collect_ts);
            e.row = new_rows[i];
            node->row_entries.push_back(std::move(e));
        }
        node->rows = new_rows;
        node->updated_epoch_ms = collect_ts;
        return true;
    }

    // Find longest suffix of existing row_entries that matches a prefix of new_rows
    std::size_t matched_suffix_len = 0;
    const std::size_t max_k = std::min(old_n, new_n);
    for (std::size_t k = max_k; k >= 1; --k) {
        bool match = true;
        const std::size_t old_offset = old_n - k;
        for (std::size_t j = 0; j < k; ++j) {
            if (node->row_entries[old_offset + j].row != new_rows[j]) {
                match = false;
                break;
            }
        }
        if (match) {
            matched_suffix_len = k;
            break;
        }
    }

    std::vector<DataTableRowEntry> updated_entries;
    updated_entries.reserve(new_n);
    if (matched_suffix_len > 0) {
        const std::size_t old_offset = old_n - matched_suffix_len;
        for (std::size_t j = 0; j < matched_suffix_len; ++j) {
            updated_entries.push_back(std::move(node->row_entries[old_offset + j]));
        }
    }
    for (std::size_t i = matched_suffix_len; i < new_n; ++i) {
        DataTableRowEntry e;
        e.cursor = node->next_row_cursor++;
        e.collect_timestamp_ms = collect_ts;
        e.source_timestamp_ms = extractSourceTimestampMs(new_rows[i], collect_ts);
        e.row = new_rows[i];
        updated_entries.push_back(std::move(e));
    }

    node->row_entries = std::move(updated_entries);
    node->rows = new_rows;
    node->updated_epoch_ms = collect_ts;
    return true;
}

bool ResourceTree::appendDataTableRow(const std::string& path, const nlohmann::json& row, std::size_t max_rows) {
    std::string norm = resolveLocalPath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::DataTable) return false;
    auto& node = it->second;
    if (max_rows == 0) return true;

    const int64_t collect_ts = nowEpochMs();
    if (node->row_entries.size() != node->rows.size()) {
        node->row_entries.clear();
        node->row_entries.reserve(node->rows.size());
        for (const auto& r : node->rows) {
            DataTableRowEntry e;
            e.cursor = node->next_row_cursor++;
            e.collect_timestamp_ms = collect_ts;
            e.source_timestamp_ms = extractSourceTimestampMs(r, collect_ts);
            e.row = r;
            node->row_entries.push_back(std::move(e));
        }
    }

    while (node->rows.size() >= max_rows) {
        node->rows.erase(node->rows.begin());
        if (!node->row_entries.empty()) {
            node->row_entries.erase(node->row_entries.begin());
        }
    }

    DataTableRowEntry entry;
    entry.cursor = node->next_row_cursor++;
    entry.collect_timestamp_ms = collect_ts;
    entry.source_timestamp_ms = extractSourceTimestampMs(row, collect_ts);
    entry.row = row;

    node->rows.push_back(row);
    node->row_entries.push_back(std::move(entry));
    node->updated_epoch_ms = collect_ts;
    return true;
}

std::vector<nlohmann::json> ResourceTree::getDataTableRows(const std::string& path) const {
    std::string norm = resolveLocalPath(path);
    auto rlock = lock_mgr_.acquireRead(norm);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::DataTable) return {};
    return it->second->rows;
}

bool ResourceTree::hasDataTable(const std::string& path) const {
    if (path.empty()) return false;
    std::string norm = resolveLocalPath(path);
    auto rlock = lock_mgr_.acquireRead(norm);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    return it != index_.end() && it->second->kind == ResourceKind::DataTable;
}

uint64_t ResourceTree::getDataTableLatestCursor(const std::string& path) const {
    if (path.empty()) return 0;
    std::string norm = resolveLocalPath(path);
    auto rlock = lock_mgr_.acquireRead(norm);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::DataTable) return 0;
    return it->second->next_row_cursor > 0 ? (it->second->next_row_cursor - 1) : 0;
}

std::vector<nlohmann::json> ResourceTree::getDataTableRowsSinceCursor(const std::string& path,
                                                                      uint64_t after_cursor,
                                                                      uint64_t* out_latest_cursor) const {
    if (path.empty()) {
        if (out_latest_cursor) *out_latest_cursor = 0;
        return {};
    }
    std::string norm = resolveLocalPath(path);
    auto rlock = lock_mgr_.acquireRead(norm);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::DataTable) {
        if (out_latest_cursor) *out_latest_cursor = 0;
        return {};
    }
    const auto& node = it->second;
    const uint64_t latest = node->next_row_cursor > 0 ? (node->next_row_cursor - 1) : 0;
    if (out_latest_cursor) *out_latest_cursor = latest;

    std::vector<nlohmann::json> out;
    for (const auto& e : node->row_entries) {
        if (e.cursor > after_cursor) {
            out.push_back({
                {"cursor", e.cursor},
                {"source_timestamp_ms", e.source_timestamp_ms},
                {"collect_timestamp_ms", e.collect_timestamp_ms},
                {"row", e.row}
            });
        }
    }
    return out;
}

nlohmann::json ResourceTree::querySingleTableJson(const std::string& path,
                                                  std::size_t limit,
                                                  uint64_t after_cursor) const {
    std::string norm = resolveLocalPath(path);
    auto rlock = lock_mgr_.acquireRead(norm);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (path.empty() || it == index_.end() || it->second->kind != ResourceKind::DataTable) {
        const std::string err = "未找到数据表: " + (path.empty() ? std::string("<empty>") : norm);
        return {
            {"ok", false},
            {"path", norm},
            {"table_path", norm},
            {"error", err},
            {"message", err}
        };
    }

    const auto& node = it->second;
    nlohmann::json cols = nlohmann::json::object();
    for (const auto& [cname, ctype] : node->columns) {
        cols[cname] = ctype;
    }

    const uint64_t latest_cursor = node->next_row_cursor > 0 ? (node->next_row_cursor - 1) : 0;
    std::vector<const DataTableRowEntry*> matching;
    matching.reserve(node->row_entries.size());
    for (const auto& e : node->row_entries) {
        if (e.cursor > after_cursor) {
            matching.push_back(&e);
        }
    }

    std::size_t start_idx = 0;
    std::size_t end_idx = matching.size();
    if (limit > 0 && matching.size() > limit) {
        if (after_cursor == 0) {
            start_idx = matching.size() - limit;
        } else {
            end_idx = limit;
        }
    }

    nlohmann::json rows_arr = nlohmann::json::array();
    for (std::size_t i = start_idx; i < end_idx; ++i) {
        rows_arr.push_back(matching[i]->row);
    }

    return {
        {"ok", true},
        {"path", norm},
        {"table_path", norm},
        {"columns", std::move(cols)},
        {"rowCount", node->rows.size()},
        {"lastUpdatedMs", node->updated_epoch_ms},
        {"latestCursor", latest_cursor},
        {"rows", std::move(rows_arr)}
    };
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
                                   int timeout_ms,
                                   const std::string& side_effect,
                                   const nlohmann::json& precondition) {
    std::string resolved = resolveLocalPath(path);
    auto parts = splitPath(resolved);
    if (parts.empty()) return;
    std::string leaf_name = parts.back();
    std::string parent_path = "/root";
    std::size_t start_idx = (parts[0] == "root") ? 1 : 0;
    for (std::size_t i = start_idx; i + 1 < parts.size(); ++i) {
        parent_path += "/" + parts[i];
    }
    std::string full_path = parent_path + "/" + leaf_name;
    if (isReadOnlySutPath(full_path)) {
        throw std::invalid_argument("目录权限隔离违规：禁止在只读被测软件目录下注册控制指令 (" + full_path + ")");
    }
    auto parent = ensureObject(parent_path);

    std::vector<std::string> effective_locks;
    for (const auto& lp : lock_prefixes) {
        if (!lp.empty()) {
            std::string np = resolveLocalPath(lp);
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
    node->side_effect = side_effect.empty() ? "idempotent" : side_effect;
    node->precondition = precondition.is_object() ? precondition : nlohmann::json::object();
}

bool ResourceTree::setCommandTimeoutMs(const std::string& path, int timeout_ms) {
    std::string norm = resolveLocalPath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::Command) return false;
    it->second->timeout_ms = timeout_ms;
    return true;
}

bool ResourceTree::setCommandLockResolver(const std::string& path, LockPrefixResolver resolver) {
    std::string norm = resolveLocalPath(path);
    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end() || it->second->kind != ResourceKind::Command) return false;
    it->second->lock_resolver = std::move(resolver);
    return true;
}

bool ResourceTree::removeSubtree(const std::string& path) {
    if (path.empty()) return false;
    std::string norm = resolveLocalPath(path);
    if (norm.empty() || norm == "/root") return false;

    std::unique_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end()) return false;

    std::string parent_path = PathLockManager::parentPath(norm);
    auto pit = index_.find(parent_path);
    if (pit != index_.end()) {
        auto& ch = pit->second->children;
        ch.erase(std::remove_if(ch.begin(), ch.end(),
                                [&](const ResourceNode::Ptr& n) { return n && n->path == norm; }),
                 ch.end());
    }

    const std::string desc_prefix = norm + "/";
    for (auto mit = index_.begin(); mit != index_.end(); ) {
        if (mit->first == norm || mit->first.rfind(desc_prefix, 0) == 0) {
            mit = index_.erase(mit);
        } else {
            ++mit;
        }
    }
    return true;
}

std::optional<nlohmann::json> ResourceTree::readValueUnlocked(const std::string& canonical_query) const {
    ParsedQuery pq = parseQueryExpression(canonical_query);
    auto it = index_.find(pq.base_path);
    if (it == index_.end()) return std::nullopt;
    const auto& node = it->second;
    if (node->kind == ResourceKind::Attribute) {
        if (pq.want_row_count || pq.has_row_index || pq.has_row_filter) return std::nullopt;
        return node->value;
    }
    if (node->kind == ResourceKind::DataTable) {
        if (pq.want_row_count) return static_cast<int64_t>(node->rows.size());
        if (pq.has_row_index) {
            if (pq.row_index >= node->rows.size()) return std::nullopt;
            const auto& r = node->rows[pq.row_index];
            if (pq.target_col.empty()) return r;
            if (r.is_object() && r.contains(pq.target_col)) return r[pq.target_col];
            return std::nullopt;
        }
        if (pq.has_row_filter) {
            for (const auto& r : node->rows) {
                if (r.is_object() && r.contains(pq.filter_col) &&
                    jsonScalarToString(r[pq.filter_col]) == pq.filter_val) {
                    if (pq.target_col.empty()) return r;
                    if (r.contains(pq.target_col)) return r[pq.target_col];
                    return std::nullopt;
                }
            }
            return std::nullopt;
        }
        return nlohmann::json(node->rows);
    }
    return std::nullopt;
}

CommandResult ResourceTree::invokeCommand(const std::string& path,
                                          const nlohmann::json& args,
                                          bool controlled_read_only,
                                          bool lock_already_held) {
    std::string norm = resolveLocalPath(path);
    if (isReadOnlySutPath(norm)) {
        const int64_t now_ms = nowEpochMs();
        CommandResult denied;
        denied.ok = false;
        denied.message = "目录读写权限拦截：被测软件一级目录仅允许只读观测，禁止发起控制调用 (" + norm + ")";
        denied.data = {{"permission_denied", true}};
        denied.start_epoch_ms = now_ms;
        denied.end_epoch_ms = now_ms;
        return denied;
    }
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
    LockPrefixResolver lock_resolver_copy;
    std::string cmd_name;
    std::string owner;
    std::string cmd_side_effect = "idempotent";
    nlohmann::json cmd_precondition = nlohmann::json::object();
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
            lock_resolver_copy = it->second->lock_resolver;
            cmd_name = it->second->name;
            cmd_side_effect = it->second->side_effect;
            cmd_precondition = it->second->precondition;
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

    if (lock_resolver_copy) {
        auto dyn_prefixes = lock_resolver_copy(args);
        if (!dyn_prefixes.empty()) {
            std::vector<std::string> resolved_dyn;
            for (const auto& lp : dyn_prefixes) {
                if (!lp.empty()) {
                    std::string rlp = resolveLocalPath(lp);
                    if (std::find(resolved_dyn.begin(), resolved_dyn.end(), rlp) == resolved_dyn.end()) {
                        resolved_dyn.push_back(std::move(rlp));
                    }
                }
            }
            if (!resolved_dyn.empty()) {
                target_lock_prefixes = std::move(resolved_dyn);
            }
        }
    }

    const bool effective_ro = controlled_read_only || (cmd_side_effect == "readonly");
    PathLockManager::WriteLockGuard write_guard;
    PathLockManager::ControlledReadLockGuard cread_guard;
    if (!lock_already_held) {
        if (effective_ro && !is_writable_attr) {
            auto ro_attempt = lock_mgr_.tryAcquireControlledRead(target_lock_prefixes, norm);
            if (!ro_attempt.acquired) {
                const int64_t now_ms = nowEpochMs();
                CommandResult conflict;
                conflict.ok = false;
                conflict.message = "路径受控读锁被并发写锁阻断: 目标子树 [" + ro_attempt.conflict_path +
                                   "] 正被命令 [" + ro_attempt.active_holder + "] 操作中";
                conflict.data = {
                    {"lock_conflict", true},
                    {"conflict_path", ro_attempt.conflict_path},
                    {"active_holder", ro_attempt.active_holder}
                };
                conflict.start_epoch_ms = now_ms;
                conflict.end_epoch_ms = now_ms;
                conflict.duration_ms = 0.0;
                return conflict;
            }
            cread_guard = std::move(ro_attempt.guard);
        } else {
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
            write_guard = std::move(lock_attempt.guard);
        }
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

    if (!cmd_precondition.empty() && (!args.is_object() || !args.value("_skip_precondition", false))) {
        const std::string pre_raw_path = cmd_precondition.value("path", "");
        if (!pre_raw_path.empty()) {
            const std::string pre_path = resolveLocalPath(pre_raw_path);
            const std::string pre_op = cmd_precondition.value("op", "==");
            const nlohmann::json pre_exp = cmd_precondition.contains("expected")
                ? cmd_precondition["expected"] : nlohmann::json(true);
            std::optional<nlohmann::json> pre_act;
            {
                std::shared_lock<std::shared_mutex> lk(mtx_);
                pre_act = readValueUnlocked(pre_path);
            }
            bool pre_ok = false;
            if (pre_act.has_value()) {
                const std::string act_s = jsonScalarToString(*pre_act);
                const std::string exp_s = jsonScalarToString(pre_exp);
                if (pre_op == "==" || pre_op == "=") pre_ok = (act_s == exp_s);
                else if (pre_op == "!=") pre_ok = (act_s != exp_s);
                else if (pre_op == "contains") pre_ok = (act_s.find(exp_s) != std::string::npos);
                else {
                    try {
                        double a = std::stod(act_s);
                        double b = std::stod(exp_s);
                        if (pre_op == ">") pre_ok = (a > b);
                        else if (pre_op == ">=") pre_ok = (a >= b);
                        else if (pre_op == "<") pre_ok = (a < b);
                        else if (pre_op == "<=") pre_ok = (a <= b);
                    } catch (...) {}
                }
            }
            if (!pre_ok) {
                const int64_t now_ms = nowEpochMs();
                CommandResult pre_fail;
                pre_fail.ok = false;
                pre_fail.message = "节点本地前置运行状态条件未满足: " + pre_path;
                pre_fail.data = {{"precondition_failed", true}, {"path", pre_path}};
                pre_fail.start_epoch_ms = now_ms;
                pre_fail.end_epoch_ms = now_ms;
                appendExecHistoryRow(cmd_name, norm, cmd_side_effect, now_ms, now_ms, 0.0, false, pre_fail.message);
                return pre_fail;
            }
        }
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
    appendExecHistoryRow(cmd_name, norm, cmd_side_effect, res.start_epoch_ms, res.end_epoch_ms, res.duration_ms, res.ok, res.message);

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
    ParsedQuery pq = parseQueryExpression(resolveLocalPath(query));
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

nlohmann::json ResourceTree::serializeNodeToFrontend(const ResourceNode::Ptr& node,
                                                     const std::string& owner,
                                                     bool include_table_rows) {
    nlohmann::json j;
    j["resourceName"] = node->name;
    j["name"] = node->name;
    j["path"] = node->path;
    j["platform"] = owner;
    j["public"] = true;
    j["resourceType"] = resourceKindToString(node->kind);

    if (node->kind == ResourceKind::ResourceObject) {
        std::vector<ResourceNode::Ptr> ordered_children = node->children;
        if (node->path == "/root") {
            std::stable_sort(ordered_children.begin(), ordered_children.end(),
                             [](const ResourceNode::Ptr& a, const ResourceNode::Ptr& b) {
                                 auto rank = [](const std::string& nm) {
                                     if (nm == "被测软件") return 0;
                                     if (nm == "测试站组件") return 1;
                                     return 2;
                                 };
                                 return rank(a->name) < rank(b->name);
                             });
        }
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& ch : ordered_children) {
            arr.push_back(serializeNodeToFrontend(ch, owner, include_table_rows));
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
        j["lastUpdatedMs"] = node->updated_epoch_ms;
        j["latestCursor"] = node->next_row_cursor > 0 ? (node->next_row_cursor - 1) : uint64_t{0};
        if (include_table_rows) {
            j["summaryOnly"] = false;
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
        } else {
            j["summaryOnly"] = true;
        }
    } else if (node->kind == ResourceKind::Command) {
        j["execStatus"] = node->exec_status;
        if (include_table_rows) {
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
            j["lockPrefixes"] = node->lock_prefixes;
            j["sideEffect"] = node->side_effect;
            if (!node->precondition.empty()) {
                j["precondition"] = node->precondition;
            }
            j["timeout_ms"] = node->timeout_ms > 0 ? node->timeout_ms : 30000;
        } else {
            j["summaryOnly"] = true;
            j["lockPrefixes"] = node->lock_prefixes;
            j["sideEffect"] = node->side_effect;
        }
    }
    return j;
}

nlohmann::json ResourceTree::toFrontendJson(const std::string& subtree_path, bool include_table_rows) const {
    std::string norm = resolveLocalPath(subtree_path);
    auto rlock = lock_mgr_.acquireRead(norm);
    std::shared_lock<std::shared_mutex> lk(mtx_);
    auto it = index_.find(norm);
    if (it == index_.end()) return nlohmann::json::object();
    return serializeNodeToFrontend(it->second, owner_node_, include_table_rows);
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
