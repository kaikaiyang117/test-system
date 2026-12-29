#include "common/resource_descriptor_loader.hpp"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace thesis {

namespace {

std::string trimCopy(const std::string& s) {
    std::size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    std::size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string trimSlashes(const std::string& s) {
    std::string out = trimCopy(s);
    while (!out.empty() && out.front() == '/') out.erase(out.begin());
    while (!out.empty() && out.back() == '/') out.pop_back();
    return out;
}

bool parseResourceKind(const std::string& raw, ResourceKind& out) {
    if (raw == "ResourceObject" || raw == "Object") {
        out = ResourceKind::ResourceObject;
        return true;
    }
    if (raw == "Attribute") {
        out = ResourceKind::Attribute;
        return true;
    }
    if (raw == "DataTable" || raw == "Table") {
        out = ResourceKind::DataTable;
        return true;
    }
    if (raw == "Command") {
        out = ResourceKind::Command;
        return true;
    }
    return false;
}

nlohmann::json defaultForDataType(const std::string& data_type) {
    if (data_type == "Int") return int64_t{0};
    if (data_type == "Double") return 0.0;
    if (data_type == "Bool") return false;
    return std::string("");
}

bool resolveSubtreeFilePath(const std::string& ref_rel,
                            const std::string& config_file_path,
                            fs::path& resolved_out) {
    if (ref_rel.empty()) return false;
    fs::path ref_p(ref_rel);
    for (const auto& part : ref_p) {
        if (part == "..") return false;
    }
    std::error_code ec;
    if (ref_p.is_absolute()) {
        if (fs::is_regular_file(ref_p, ec)) {
            resolved_out = fs::weakly_canonical(ref_p, ec);
            if (ec) resolved_out = ref_p;
            return true;
        }
        return false;
    }

    std::vector<fs::path> search_dirs;
    if (!config_file_path.empty()) {
        fs::path cfg_p(config_file_path);
        fs::path dir1 = cfg_p.has_parent_path() ? cfg_p.parent_path() : fs::current_path(ec);
        search_dirs.push_back(dir1);
        if (dir1.has_parent_path()) {
            search_dirs.push_back(dir1.parent_path());
            if (dir1.parent_path().has_parent_path()) {
                search_dirs.push_back(dir1.parent_path().parent_path());
            }
        }
    } else {
        search_dirs.push_back(fs::current_path(ec));
    }

    for (const auto& base : search_dirs) {
        fs::path cand = base / ref_p;
        if (fs::is_regular_file(cand, ec)) {
            resolved_out = fs::weakly_canonical(cand, ec);
            if (ec) resolved_out = cand;
            return true;
        }
    }
    return false;
}

std::string resolveNodeScopedPath(const std::string& node_name, const std::string& raw) {
    std::string trimmed = trimCopy(raw);
    if (trimmed.empty()) return "";
    if (trimmed.rfind("/root/", 0) == 0) {
        return ResourceTree::canonicalizeGlobalPath(trimmed);
    }
    std::string clean = trimSlashes(trimmed);
    if (clean == node_name || clean.rfind(node_name + "/", 0) == 0) {
        return ResourceTree::canonicalizeGlobalPath("/root/" + clean);
    }
    return ResourceTree::canonicalizeGlobalPath("/root/" + node_name + "/" + clean);
}

}  // namespace

bool ResourceDescriptorLoader::hasTwoLevelDescriptors(const nlohmann::json& node_cfg) {
    if (!node_cfg.is_object()) return false;
    return (node_cfg.contains("sut_subtrees") && node_cfg["sut_subtrees"].is_array()) ||
           (node_cfg.contains("station_subtrees") && node_cfg["station_subtrees"].is_array());
}

DescriptorLoadReport ResourceDescriptorLoader::loadAndValidate(
    const nlohmann::json& node_cfg,
    const std::string& config_file_path,
    const std::unordered_set<std::string>& allowed_handlers) {
    DescriptorLoadReport report;
    if (!node_cfg.is_object()) {
        report.ok = false;
        report.errors.push_back("节点顶层描述不是合法 JSON 对象");
        return report;
    }

    const std::string eff_cfg_path = !config_file_path.empty()
        ? config_file_path
        : node_cfg.value("_config_file_path", "");

    report.has_two_level_descriptors = hasTwoLevelDescriptors(node_cfg);
    if (!report.has_two_level_descriptors) {
        return report;
    }

    const std::string node_name = trimCopy(node_cfg.value("name", ""));
    if (node_name.empty()) {
        report.ok = false;
        report.errors.push_back("节点顶层描述缺少必填字段 name");
        return report;
    }

    const std::string node_root = "/root/" + node_name;
    const std::string sut_prefix = node_root + "/被测软件";
    const std::string station_prefix = node_root + "/测试站组件";
    std::unordered_set<std::string> seen_paths;

    auto addError = [&](const std::string& msg) {
        report.ok = false;
        report.errors.push_back(msg);
    };

    auto parseSingleResource = [&](const nlohmann::json& res_item,
                                   const std::string& mount_root_canonical,
                                   const std::string& subtree_id,
                                   const std::string& service_name,
                                   bool is_sut_domain) {
        if (!res_item.is_object()) {
            addError("子树 [" + subtree_id + "] 中存在非对象类型的资源条目");
            return;
        }
        const std::string kind_str = trimCopy(res_item.value("kind", res_item.value("resource_type", "Attribute")));
        ResourceKind kind = ResourceKind::Attribute;
        if (!parseResourceKind(kind_str, kind)) {
            addError("子树 [" + subtree_id + "] 中资源类型非法 kind=[" + kind_str + "]");
            return;
        }

        const std::string raw_name = trimSlashes(res_item.value("name", res_item.value("local_name", "")));
        if (raw_name.empty()) {
            addError("子树 [" + subtree_id + "] 中存在缺少必填字段 name 的资源条目");
            return;
        }

        const std::string canonical_path =
            ResourceTree::canonicalizeGlobalPath(mount_root_canonical + "/" + raw_name);

        if (!seen_paths.insert(canonical_path).second) {
            addError("资源路径重复定义冲突: " + canonical_path);
            return;
        }

        if (is_sut_domain || ResourceTree::isReadOnlySutPath(canonical_path)) {
            if (!ResourceTree::isReadOnlySutPath(canonical_path)) {
                addError("sut_subtrees 子树 [" + subtree_id + "] 挂载路径越出 /被测软件 边界: " + canonical_path);
                return;
            }
            if (kind == ResourceKind::Command) {
                addError("目录权限隔离违规：禁止在只读 /被测软件 目录下声明 Command 控制指令 (" + canonical_path + ")");
                return;
            }
        } else {
            if (canonical_path != station_prefix &&
                canonical_path.rfind(station_prefix + "/", 0) != 0) {
                addError("station_subtrees 子树 [" + subtree_id + "] 挂载路径越出 /测试站组件 边界: " + canonical_path);
                return;
            }
        }

        ResolvedResourceDecl decl;
        decl.kind = kind;
        decl.canonical_path = canonical_path;
        auto last_slash = canonical_path.rfind('/');
        decl.name = (last_slash == std::string::npos) ? raw_name : canonical_path.substr(last_slash + 1);
        decl.subtree_id = subtree_id;
        decl.service_name = service_name;
        decl.mount_root_path = mount_root_canonical;

        if (res_item.contains("binding") && res_item["binding"].is_object()) {
            decl.binding = res_item["binding"];
        } else if (res_item.contains("binding") && !res_item["binding"].is_null()) {
            addError("资源 [" + canonical_path + "] 的 binding 字段必须为 JSON 对象");
            return;
        }

        const std::string handler = trimCopy(decl.binding.value("handler", ""));
        if (!allowed_handlers.empty() && !handler.empty() &&
            allowed_handlers.find(handler) == allowed_handlers.end()) {
            addError("资源 [" + canonical_path + "] 引用了未注册的协议绑定处理器 handler=[" + handler + "]");
            return;
        }

        if (kind == ResourceKind::Attribute) {
            decl.data_type = trimCopy(res_item.value("data_type", "String"));
            if (decl.data_type.empty()) decl.data_type = "String";
            decl.default_value = res_item.contains("default_value")
                ? res_item["default_value"]
                : defaultForDataType(decl.data_type);
            decl.read_only = res_item.value("read_only", true);
            if (ResourceTree::isReadOnlySutPath(canonical_path) && !decl.read_only) {
                addError("目录权限隔离违规：只读 /被测软件 目录下的 Attribute 必须声明 read_only=true (" +
                         canonical_path + ")");
                return;
            }
        } else if (kind == ResourceKind::DataTable) {
            decl.row_limit = std::max(1, res_item.value("row_limit", 60));
            if (res_item.contains("columns") && res_item["columns"].is_array()) {
                for (const auto& col : res_item["columns"]) {
                    if (col.is_array() && col.size() >= 2 && col[0].is_string() && col[1].is_string()) {
                        std::string cn = trimCopy(col[0].get<std::string>());
                        std::string ct = trimCopy(col[1].get<std::string>());
                        if (!cn.empty()) decl.columns.emplace_back(cn, ct.empty() ? "String" : ct);
                    } else if (col.is_object()) {
                        std::string cn = trimCopy(col.value("name", ""));
                        std::string ct = trimCopy(col.value("type", "String"));
                        if (!cn.empty()) decl.columns.emplace_back(cn, ct.empty() ? "String" : ct);
                    }
                }
            }
            if (decl.columns.empty()) {
                addError("DataTable 资源缺少有效列定义 columns (" + canonical_path + ")");
                return;
            }
        } else if (kind == ResourceKind::Command) {
            if (handler.empty()) {
                addError("Command 资源缺少必填协议绑定处理器 binding.handler (" + canonical_path + ")");
                return;
            }
            decl.description = res_item.value("description", "");
            decl.timeout_ms = std::max(0, res_item.value("timeout_ms", 0));
            decl.side_effect = trimCopy(res_item.value("side_effect", "idempotent"));
            if (decl.side_effect != "readonly" && decl.side_effect != "idempotent" &&
                decl.side_effect != "non_idempotent" && decl.side_effect != "reversible_pair") {
                addError("Command 资源 [" + canonical_path + "] 的 side_effect=[" + decl.side_effect + "] 非法");
                return;
            }
            if (res_item.contains("precondition") && res_item["precondition"].is_object()) {
                decl.precondition = res_item["precondition"];
            }
            if (res_item.contains("params") && res_item["params"].is_array()) {
                for (const auto& pd : res_item["params"]) {
                    if (!pd.is_object()) continue;
                    std::string pname = trimCopy(pd.value("name", ""));
                    if (pname.empty()) {
                        addError("Command 资源 [" + canonical_path + "] 包含缺少 name 的参数定义");
                        return;
                    }
                    decl.params.push_back({
                        pname,
                        trimCopy(pd.value("type", "String")),
                        pd.contains("default") ? pd["default"] : nlohmann::json(""),
                        pd.value("description", "")
                    });
                }
            }
            if (res_item.contains("lock_prefixes")) {
                if (!res_item["lock_prefixes"].is_array()) {
                    addError("Command 资源 [" + canonical_path + "] 的 lock_prefixes 必须为数组");
                    return;
                }
                for (const auto& lp : res_item["lock_prefixes"]) {
                    if (!lp.is_string() || trimCopy(lp.get<std::string>()).empty()) {
                        addError("Command 资源 [" + canonical_path + "] 包含空的 lock_prefixes 项");
                        return;
                    }
                    std::string resolved_lp = resolveNodeScopedPath(node_name, lp.get<std::string>());
                    if (resolved_lp.rfind(node_root + "/", 0) != 0) {
                        addError("Command 资源 [" + canonical_path + "] 的锁前缀越出当前节点边界: " + resolved_lp);
                        return;
                    }
                    decl.lock_prefixes.push_back(std::move(resolved_lp));
                }
            }
            if (decl.lock_prefixes.empty()) {
                decl.lock_prefixes.push_back(canonical_path);
            }
        }

        report.resources.push_back(std::move(decl));
    };

    auto processSubtreeArray = [&](const nlohmann::json& arr, bool is_sut_domain) {
        for (const auto& entry : arr) {
            nlohmann::json subtree_doc = nlohmann::json::object();
            std::string ref_str;
            std::string mount_override;
            std::string service_override;
            nlohmann::json extra_resources = nlohmann::json::array();

            if (entry.is_string()) {
                ref_str = trimCopy(entry.get<std::string>());
                if (ref_str.empty()) {
                    addError("子树引用路径不能为空字符串");
                    continue;
                }
            } else if (entry.is_object()) {
                ref_str = trimCopy(entry.value("ref", ""));
                mount_override = trimSlashes(entry.value("mount_under", ""));
                service_override = trimCopy(entry.value("service_name", ""));
                if (entry.contains("extra_resources") && entry["extra_resources"].is_array()) {
                    extra_resources = entry["extra_resources"];
                }
                if (ref_str.empty()) {
                    subtree_doc = entry;
                }
            } else {
                addError("子树挂载项必须为文件路径字符串或 JSON 对象");
                continue;
            }

            if (!ref_str.empty()) {
                fs::path resolved_file;
                if (!resolveSubtreeFilePath(ref_str, eff_cfg_path, resolved_file)) {
                    addError("无法找到或访问子树描述文件: " + ref_str);
                    continue;
                }
                std::ifstream ifs(resolved_file);
                if (!ifs.is_open()) {
                    addError("无法打开子树描述文件: " + resolved_file.string());
                    continue;
                }
                try {
                    subtree_doc = nlohmann::json::parse(ifs);
                } catch (const std::exception& ex) {
                    addError("解析子树描述文件 JSON 失败 (" + ref_str + "): " + ex.what());
                    continue;
                }
                if (!subtree_doc.is_object()) {
                    addError("子树描述文件顶层必须为 JSON 对象: " + ref_str);
                    continue;
                }
                const std::string fstr = resolved_file.string();
                if (std::find(report.loaded_subtree_files.begin(),
                              report.loaded_subtree_files.end(),
                              fstr) == report.loaded_subtree_files.end()) {
                    report.loaded_subtree_files.push_back(fstr);
                }
            }

            const std::string subtree_id = trimCopy(
                subtree_doc.value("subtree_id", !ref_str.empty() ? ref_str : std::string("inline_subtree")));
            const std::string eff_mount = !mount_override.empty()
                ? mount_override
                : trimSlashes(subtree_doc.value("default_mount",
                                                subtree_doc.value("mount_under",
                                                                  is_sut_domain ? "被测软件" : "测试站组件")));
            const std::string eff_service = !service_override.empty()
                ? service_override
                : trimCopy(subtree_doc.value("service_name", ""));

            const std::string mount_root_canonical = resolveNodeScopedPath(node_name, eff_mount);
            if (is_sut_domain) {
                if (mount_root_canonical != sut_prefix &&
                    mount_root_canonical.rfind(sut_prefix + "/", 0) != 0) {
                    addError("sut_subtrees 子树 [" + subtree_id + "] 的挂载目录必须位于 /被测软件 下: " +
                             mount_root_canonical);
                    continue;
                }
            } else {
                if (mount_root_canonical != station_prefix &&
                    mount_root_canonical.rfind(station_prefix + "/", 0) != 0) {
                    addError("station_subtrees 子树 [" + subtree_id + "] 的挂载目录必须位于 /测试站组件 下: " +
                             mount_root_canonical);
                    continue;
                }
            }

            if (!eff_service.empty()) {
                report.service_to_subtree_path[eff_service] = mount_root_canonical;
            }

            if (!subtree_doc.contains("resources") || !subtree_doc["resources"].is_array()) {
                addError("子树描述 [" + subtree_id + "] 缺少必填数组字段 resources");
                continue;
            }
            for (const auto& r : subtree_doc["resources"]) {
                parseSingleResource(r, mount_root_canonical, subtree_id, eff_service, is_sut_domain);
            }
            for (const auto& r : extra_resources) {
                parseSingleResource(r, mount_root_canonical, subtree_id, eff_service, is_sut_domain);
            }
        }
    };

    if (node_cfg.contains("sut_subtrees")) {
        if (!node_cfg["sut_subtrees"].is_array()) {
            addError("sut_subtrees 字段必须为数组");
        } else {
            processSubtreeArray(node_cfg["sut_subtrees"], true);
        }
    }

    if (node_cfg.contains("station_subtrees")) {
        if (!node_cfg["station_subtrees"].is_array()) {
            addError("station_subtrees 字段必须为数组");
        } else {
            processSubtreeArray(node_cfg["station_subtrees"], false);
        }
    }

    return report;
}

bool ResourceDescriptorLoader::mountValidatedResources(
    const DescriptorLoadReport& report,
    ResourceTree& tree,
    const std::function<CommandHandler(const ResolvedResourceDecl&)>& command_binder,
    std::string* err_out) {
    if (!report.ok) {
        if (err_out) {
            std::ostringstream oss;
            for (std::size_t i = 0; i < report.errors.size(); ++i) {
                if (i > 0) oss << "; ";
                oss << report.errors[i];
            }
            *err_out = oss.str();
        }
        return false;
    }

    for (const auto& decl : report.resources) {
        if (decl.kind == ResourceKind::ResourceObject) {
            tree.ensureObject(decl.canonical_path);
        } else if (decl.kind == ResourceKind::Attribute) {
            tree.registerAttribute(decl.canonical_path, decl.data_type, decl.default_value, decl.read_only);
        } else if (decl.kind == ResourceKind::DataTable) {
            tree.registerDataTable(decl.canonical_path, decl.columns);
        } else if (decl.kind == ResourceKind::Command) {
            if (!command_binder) {
                if (err_out) *err_out = "未提供受控指令绑定处理器: " + decl.canonical_path;
                return false;
            }
            CommandHandler fn = command_binder(decl);
            if (!fn) {
                if (err_out) {
                    *err_out = "无法为受控指令绑定执行函数 (handler=" +
                               decl.binding.value("handler", "") + "): " + decl.canonical_path;
                }
                return false;
            }
            tree.registerCommand(decl.canonical_path,
                                 decl.params,
                                 std::move(fn),
                                 decl.description,
                                 decl.lock_prefixes,
                                 decl.timeout_ms,
                                 decl.side_effect,
                                 decl.precondition);
        }
    }
    return true;
}

}  // namespace thesis
