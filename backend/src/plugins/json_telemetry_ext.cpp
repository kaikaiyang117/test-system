#include "plugin/extension_plugin.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>
#include <httplib.h>
#include "common/logger.hpp"
#include "common/resource_descriptor_loader.hpp"
#include "common/time_utils.hpp"

namespace fs = std::filesystem;

namespace thesis {

namespace {

std::string replaceTemplateTokens(std::string tpl, const nlohmann::json& args) {
    if (!args.is_object()) return tpl;
    for (auto it = args.begin(); it != args.end(); ++it) {
        std::string token = "${" + it.key() + "}";
        std::string val_str;
        if (it.value().is_string()) val_str = it.value().get<std::string>();
        else if (it.value().is_boolean()) val_str = it.value().get<bool>() ? "true" : "false";
        else if (it.value().is_number_integer()) val_str = std::to_string(it.value().get<int64_t>());
        else if (it.value().is_number()) {
            std::ostringstream oss;
            oss << it.value().get<double>();
            val_str = oss.str();
        } else {
            val_str = it.value().dump();
        }
        std::size_t pos = 0;
        while ((pos = tpl.find(token, pos)) != std::string::npos) {
            tpl.replace(pos, token.size(), val_str);
            pos += val_str.size();
        }
    }
    return tpl;
}

const nlohmann::json* resolveJsonSubPath(const nlohmann::json& root, const std::string& raw_path) {
    if (raw_path.empty()) return &root;
    const nlohmann::json* cur = &root;
    std::stringstream ss(raw_path);
    std::string seg;
    while (std::getline(ss, seg, '/')) {
        if (seg.empty()) continue;
        if (!cur->is_object()) return nullptr;
        auto it = cur->find(seg);
        if (it == cur->end()) return nullptr;
        cur = &(*it);
    }
    return cur;
}

nlohmann::json coerceJsonValue(const nlohmann::json& raw,
                               const std::string& data_type,
                               const nlohmann::json& fallback) {
    if (raw.is_null()) return fallback;
    if (data_type == "Int") {
        if (raw.is_number_integer()) return raw.get<int64_t>();
        if (raw.is_number()) return static_cast<int64_t>(std::llround(raw.get<double>()));
        if (raw.is_boolean()) return raw.get<bool>() ? int64_t{1} : int64_t{0};
        if (raw.is_string()) {
            try { return std::stoll(raw.get<std::string>()); } catch (...) { return fallback; }
        }
        return fallback;
    }
    if (data_type == "Double") {
        if (raw.is_number()) return raw.get<double>();
        if (raw.is_boolean()) return raw.get<bool>() ? 1.0 : 0.0;
        if (raw.is_string()) {
            try { return std::stod(raw.get<std::string>()); } catch (...) { return fallback; }
        }
        return fallback;
    }
    if (data_type == "Bool") {
        if (raw.is_boolean()) return raw.get<bool>();
        if (raw.is_number()) return raw.get<double>() != 0.0;
        if (raw.is_string()) {
            const std::string s = raw.get<std::string>();
            return (s == "true" || s == "1" || s == "yes");
        }
        return fallback;
    }
    if (raw.is_string()) return raw.get<std::string>();
    if (raw.is_boolean()) return raw.get<bool>() ? "true" : "false";
    if (raw.is_number_integer()) return std::to_string(raw.get<int64_t>());
    if (raw.is_number()) {
        std::ostringstream oss;
        oss << raw.get<double>();
        return oss.str();
    }
    return raw.dump();
}

}  // namespace

class JsonTelemetryExtensionPlugin final : public ITestExtensionPlugin {
public:
    std::string pluginName() const override { return "json_telemetry_ext"; }

    bool initialize(const nlohmann::json& node_config, ResourceTree& tree) override {
        cfg_ = node_config;
        tree_ptr_ = &tree;
        node_name_ = cfg_.value("name", "node");
        support_path_ = "/root/" + node_name_ + "/被测软件/基础支撑软件";
        base_path_ = "/root/" + node_name_ + "/被测软件/业务功能服务";
        input_ctrl_path_ = "/root/" + node_name_ + "/测试站组件/测试输入控制";

        state_file_ = cfg_.value("state_file", "");
        command_file_ = cfg_.value("command_file", "");
        control_host_ = cfg_.value("control_http_host", cfg_.value("host_ip", "127.0.0.1"));
        control_port_ = cfg_.value("control_http_port", 0);
        control_path_ = cfg_.value("control_http_path", "/command");

        tree.ensureObject(support_path_);
        tree.ensureObject(base_path_);
        tree.ensureObject(input_ctrl_path_);

        static const std::unordered_set<std::string> kAllowedHandlers = {
            "json_state_attr",
            "json_state_table",
            "http_json_post"
        };

        if (ResourceDescriptorLoader::hasTwoLevelDescriptors(cfg_)) {
            auto report = ResourceDescriptorLoader::loadAndValidate(
                cfg_, cfg_.value("_config_file_path", ""), kAllowedHandlers);
            if (!report.ok) {
                for (const auto& err : report.errors) {
                    LOG_ERROR("json_telemetry_ext:" + node_name_, "资源描述校验失败: " + err);
                }
                return false;
            }
            std::string mount_err;
            const bool mounted = ResourceDescriptorLoader::mountValidatedResources(
                report,
                tree,
                [this](const ResolvedResourceDecl& decl) -> CommandHandler {
                    return bindHttpJsonCommand(decl);
                },
                &mount_err);
            if (!mounted) {
                LOG_ERROR("json_telemetry_ext:" + node_name_, "挂载子树资源失败: " + mount_err);
                return false;
            }
            for (const auto& decl : report.resources) {
                const std::string handler = decl.binding.value("handler", "");
                if (decl.kind == ResourceKind::Attribute && handler == "json_state_attr") {
                    const std::string src = decl.binding.value("source_path", "");
                    if (!src.empty()) {
                        watched_attrs_.push_back({
                            src,
                            decl.canonical_path,
                            decl.data_type,
                            decl.default_value
                        });
                    }
                } else if (decl.kind == ResourceKind::DataTable && handler == "json_state_table") {
                    const std::string src = decl.binding.value("source_path", "");
                    if (!src.empty()) {
                        watched_tables_.push_back({
                            src,
                            decl.canonical_path,
                            decl.row_limit,
                            decl.columns
                        });
                    }
                }
            }
        } else {
            setupFromLegacyInlineConfig(tree);
        }

        pollRefresh(tree);
        return true;
    }

    void pollRefresh(ResourceTree& tree) override {
        if (state_file_.empty()) return;
        std::lock_guard<std::mutex> lk(poll_mtx_);
        std::error_code ec;
        if (!fs::exists(state_file_, ec)) return;

        nlohmann::json state_doc;
        try {
            std::ifstream ifs(state_file_);
            if (!ifs.is_open()) return;
            state_doc = nlohmann::json::parse(ifs);
        } catch (...) {
            return;
        }
        if (!state_doc.is_object()) return;

        for (const auto& attr : watched_attrs_) {
            const nlohmann::json* val_ptr = resolveJsonSubPath(state_doc, attr.source_path);
            if (!val_ptr) continue;
            tree.setAttributeValue(
                attr.target_path,
                coerceJsonValue(*val_ptr, attr.data_type, attr.default_value));
        }

        for (const auto& tbl : watched_tables_) {
            const nlohmann::json* arr_ptr = resolveJsonSubPath(state_doc, tbl.source_path);
            if (!arr_ptr || !arr_ptr->is_array()) continue;
            std::vector<nlohmann::json> rows;
            const std::size_t total = arr_ptr->size();
            const std::size_t start_idx =
                (total > static_cast<std::size_t>(tbl.row_limit))
                    ? (total - static_cast<std::size_t>(tbl.row_limit))
                    : 0;
            for (std::size_t i = start_idx; i < total; ++i) {
                const auto& item = (*arr_ptr)[i];
                if (!item.is_object()) continue;
                nlohmann::json norm_row = nlohmann::json::object();
                for (const auto& [col_name, col_type] : tbl.columns) {
                    nlohmann::json def_val =
                        (col_type == "Int") ? nlohmann::json(0)
                        : (col_type == "Double") ? nlohmann::json(0.0)
                        : (col_type == "Bool") ? nlohmann::json(false)
                        : nlohmann::json("");
                    if (item.contains(col_name)) {
                        norm_row[col_name] = coerceJsonValue(item[col_name], col_type, def_val);
                    } else {
                        norm_row[col_name] = std::move(def_val);
                    }
                }
                rows.push_back(std::move(norm_row));
            }
            tree.setDataTableRows(tbl.target_path, rows);
        }
    }

    void shutdown() override {}

private:
    struct WatchedAttrSpec {
        std::string source_path;
        std::string target_path;
        std::string data_type;
        nlohmann::json default_value;
    };

    struct WatchedTableSpec {
        std::string source_path;
        std::string target_path;
        int row_limit = 50;
        std::vector<std::pair<std::string, std::string>> columns;
    };

    CommandHandler makeHttpPostHandler(const std::string& cmd_name,
                                       const std::string& action_type,
                                       const nlohmann::json& default_args,
                                       const std::string& success_tpl,
                                       int timeout_ms,
                                       const std::string& cmd_host,
                                       int cmd_port,
                                       const std::string& cmd_path) {
        return [this, cmd_name, action_type, default_args, success_tpl, timeout_ms, cmd_host, cmd_port, cmd_path](
                   const nlohmann::json& args) -> CommandResult {
            nlohmann::json merged = default_args;
            if (args.is_object()) {
                for (auto it = args.begin(); it != args.end(); ++it) {
                    merged[it.key()] = it.value();
                }
            }

            if (cmd_port > 0) {
                httplib::Client cli(cmd_host, cmd_port);
                int sec = std::max(1, timeout_ms / 1000);
                int usec = (timeout_ms % 1000) * 1000;
                cli.set_connection_timeout(1, 500000);
                cli.set_read_timeout(sec, usec);
                cli.set_write_timeout(sec, usec);

                nlohmann::json req_body = {
                    {"action", action_type},
                    {"command_name", cmd_name},
                    {"node_name", node_name_},
                    {"args", merged},
                    {"timestamp_ms", nowEpochMs()}
                };
                auto res = cli.Post(cmd_path.c_str(), req_body.dump(), "application/json");
                if (!res) {
                    return {
                        false,
                        "连接业务进程控制接口失败 (" + cmd_host + ":" + std::to_string(cmd_port) + cmd_path + ")",
                        {}
                    };
                }
                nlohmann::json resp_json = nlohmann::json::object();
                try {
                    if (!res->body.empty()) resp_json = nlohmann::json::parse(res->body);
                } catch (...) {
                }
                const bool ok = (res->status >= 200 && res->status < 300) &&
                                resp_json.value("ok", true);
                if (tree_ptr_) {
                    pollRefresh(*tree_ptr_);
                }
                const std::string msg = resp_json.value(
                    "message",
                    ok ? replaceTemplateTokens(success_tpl, merged)
                       : ("业务接口返回错误 HTTP " + std::to_string(res->status)));
                return {ok, msg, resp_json};
            }

            if (!command_file_.empty()) {
                try {
                    fs::create_directories(fs::path(command_file_).parent_path());
                    std::ofstream ofs(command_file_, std::ios::app);
                    nlohmann::json line_obj = {
                        {"action", action_type},
                        {"command_name", cmd_name},
                        {"node_name", node_name_},
                        {"args", merged},
                        {"timestamp_ms", nowEpochMs()}
                    };
                    ofs << line_obj.dump() << "\n";
                } catch (const std::exception& ex) {
                    return {false, std::string("写入控制命令文件失败: ") + ex.what(), {}};
                }
                if (tree_ptr_) {
                    pollRefresh(*tree_ptr_);
                }
                return {true, replaceTemplateTokens(success_tpl, merged), merged};
            }

            return {false, "未配置 control_http_port 或 command_file", {}};
        };
    }

    CommandHandler bindHttpJsonCommand(const ResolvedResourceDecl& decl) {
        if (decl.binding.value("handler", "") != "http_json_post") return nullptr;
        const std::string action_type = decl.binding.value("action_type", decl.name);
        const std::string success_tpl = decl.binding.value("success_message", "已执行命令: " + decl.name);
        const int timeout_ms = std::max(500, decl.timeout_ms > 0 ? decl.timeout_ms : 10000);
        const int cmd_port = decl.binding.value("http_port", control_port_);
        const std::string cmd_host = decl.binding.value("http_host", control_host_);
        const std::string cmd_path = decl.binding.value("http_path", control_path_);

        nlohmann::json default_args = nlohmann::json::object();
        for (const auto& p : decl.params) {
            default_args[p.name] = p.default_value;
        }
        return makeHttpPostHandler(
            decl.name, action_type, default_args, success_tpl, timeout_ms, cmd_host, cmd_port, cmd_path);
    }

    void setupFromLegacyInlineConfig(ResourceTree& tree) {
        if (cfg_.contains("watched_attributes") && cfg_["watched_attributes"].is_array()) {
            for (const auto& item : cfg_["watched_attributes"]) {
                if (!item.is_object()) continue;
                const std::string src = item.value("source_path", "");
                const std::string local = item.value("local_name", src);
                const std::string dtype = item.value("data_type", "String");
                nlohmann::json def_val;
                if (item.contains("default_value")) def_val = item["default_value"];
                else if (dtype == "Int") def_val = 0;
                else if (dtype == "Double") def_val = 0.0;
                else if (dtype == "Bool") def_val = false;
                else def_val = "";
                if (local.empty()) continue;
                const std::string target =
                    ((local == "业务服务在线") ? support_path_ : base_path_) + "/" + local;
                tree.registerAttribute(target, dtype, def_val, true);
                watched_attrs_.push_back({src, target, dtype, def_val});
            }
        }

        if (cfg_.contains("watched_tables") && cfg_["watched_tables"].is_array()) {
            for (const auto& item : cfg_["watched_tables"]) {
                if (!item.is_object()) continue;
                WatchedTableSpec tspec;
                tspec.source_path = item.value("source_path", "");
                const std::string local = item.value("local_name", tspec.source_path);
                tspec.row_limit = std::max(1, item.value("row_limit", 50));
                if (item.contains("columns") && item["columns"].is_array()) {
                    for (const auto& c : item["columns"]) {
                        if (c.is_array() && c.size() >= 2 && c[0].is_string() && c[1].is_string()) {
                            tspec.columns.emplace_back(c[0].get<std::string>(), c[1].get<std::string>());
                        } else if (c.is_object()) {
                            std::string cn = c.value("name", "");
                            std::string ct = c.value("type", "String");
                            if (!cn.empty()) tspec.columns.emplace_back(cn, ct);
                        }
                    }
                }
                if (local.empty() || tspec.columns.empty()) continue;
                tspec.target_path = base_path_ + "/" + local;
                tree.registerDataTable(tspec.target_path, tspec.columns);
                watched_tables_.push_back(std::move(tspec));
            }
        }

        if (cfg_.contains("custom_commands") && cfg_["custom_commands"].is_array()) {
            for (const auto& cmd : cfg_["custom_commands"]) {
                if (!cmd.is_object()) continue;
                const std::string cmd_name = cmd.value("name", "");
                if (cmd_name.empty()) continue;
                const std::string desc = cmd.value("description", "执行节点协同业务控制命令");
                const int timeout_ms = std::max(500, cmd.value("timeout_ms", 10000));
                const std::string action_type = cmd.value("action_type", cmd_name);
                const std::string success_tpl = cmd.value("success_message", "已执行命令: " + cmd_name);
                const int cmd_port = cmd.value("http_port", control_port_);
                const std::string cmd_host = cmd.value("http_host", control_host_);
                const std::string cmd_path = cmd.value("http_path", control_path_);

                std::vector<CommandParamDef> param_defs;
                nlohmann::json default_args = nlohmann::json::object();
                if (cmd.contains("params") && cmd["params"].is_array()) {
                    for (const auto& p : cmd["params"]) {
                        if (!p.is_object()) continue;
                        std::string pname = p.value("name", "");
                        if (pname.empty()) continue;
                        std::string ptype = p.value("type", "String");
                        nlohmann::json pdef = p.contains("default") ? p["default"] : nlohmann::json("");
                        std::string pdesc = p.value("description", "");
                        param_defs.push_back({pname, ptype, pdef, pdesc});
                        default_args[pname] = pdef;
                    }
                }

                const std::string cmd_se = cmd.value(
                    "side_effect",
                    (action_type == "preset_assemble") ? "idempotent" : "non_idempotent");
                tree.registerCommand(
                    input_ctrl_path_ + "/" + cmd_name,
                    param_defs,
                    makeHttpPostHandler(
                        cmd_name, action_type, default_args, success_tpl, timeout_ms, cmd_host, cmd_port, cmd_path),
                    desc,
                    {input_ctrl_path_ + "/" + cmd_name},
                    timeout_ms,
                    cmd_se);
            }
        }
    }

    nlohmann::json cfg_;
    ResourceTree* tree_ptr_ = nullptr;
    std::string node_name_;
    std::string support_path_;
    std::string base_path_;
    std::string input_ctrl_path_;
    std::string state_file_;
    std::string command_file_;
    std::string control_host_ = "127.0.0.1";
    int control_port_ = 0;
    std::string control_path_ = "/command";

    std::vector<WatchedAttrSpec> watched_attrs_;
    std::vector<WatchedTableSpec> watched_tables_;
    std::mutex poll_mtx_;
};

}  // namespace thesis

THESIS_EXPORT_PLUGIN(thesis::JsonTelemetryExtensionPlugin)
