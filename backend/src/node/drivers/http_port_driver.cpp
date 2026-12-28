#include "node/drivers/http_port_driver.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cmath>
#include <httplib.h>
#include "common/time_utils.hpp"

namespace thesis {

bool HttpPortDriver::probeTcpPort(const std::string& host, int port, int timeout_ms, double* latency_ms) {
    if (port <= 0 || port > 65535) return false;
    const int64_t t0 = nowSteadyUs();
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;

    int flags = ::fcntl(fd, F_GETFL, 0);
    ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) <= 0) {
        ::close(fd);
        return false;
    }

    int rc = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    bool ok = false;
    if (rc == 0) {
        ok = true;
    } else if (errno == EINPROGRESS) {
        pollfd pfd{};
        pfd.fd = fd;
        pfd.events = POLLOUT;
        if (::poll(&pfd, 1, timeout_ms) > 0) {
            int so_err = 0;
            socklen_t len = sizeof(so_err);
            ::getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &len);
            ok = (so_err == 0);
        }
    }
    ::close(fd);
    if (latency_ms) {
        double ms = static_cast<double>(nowSteadyUs() - t0) / 1000.0;
        *latency_ms = std::round(ms * 100.0) / 100.0;
    }
    return ok;
}

HttpPortDriver::HttpPortDriver(nlohmann::json node_config, ResourceTree& tree)
    : cfg_(std::move(node_config)), tree_(tree) {
    node_name_ = cfg_.value("name", "node");
    const bool is_sim = (cfg_.value("type", "") == "SIM");
    base_path_ = is_sim
        ? ("/root/" + node_name_ + "/测试站组件/端口与接口状态")
        : ("/root/" + node_name_ + "/被测软件/端口与接口状态");
    cmd_base_path_ = "/root/" + node_name_ + "/测试站组件/测试输入控制";
    const std::string default_host = cfg_.value("host_ip", "127.0.0.1");

    auto addIfPresent = [this, &default_host](const std::string& key, const std::string& label, const std::string& attr) {
        int p = cfg_.value(key, 0);
        if (p > 0) {
            ports_.push_back({label, attr, default_host, p});
        }
    };
    addIfPresent("cli_port",          "主控命令端口",     "CLI端口可达");
    addIfPresent("interop_port",      "互操作脚本端口",   "互操作端口可达");
    addIfPresent("rest_port",         "内核查询端口",     "内核查询端口可达");
    addIfPresent("sim_port",          "仿真适配端口",     "仿真适配端口");
    addIfPresent("webview_http_port", "显控HTTP端口",     "显控HTTP端口可达");
    addIfPresent("webview_ws_port",   "显控WebSocket端口","显控WS端口可达");

    // Generic monitored_ports array from node config
    if (cfg_.contains("monitored_ports") && cfg_["monitored_ports"].is_array()) {
        for (const auto& item : cfg_["monitored_ports"]) {
            if (!item.is_object()) continue;
            int p = item.value("port", 0);
            std::string attr = item.value("attr", item.value("name", ""));
            std::string label = item.value("label", attr);
            std::string host = item.value("host", default_host);
            if (p > 0 && !attr.empty()) {
                ports_.push_back({label, attr, host, p});
            }
        }
    }
}

void HttpPortDriver::initialize() {
    for (const auto& mp : ports_) {
        tree_.registerAttribute(base_path_ + "/" + mp.attr_name, "Bool", false, true);
    }
    tree_.registerAttribute(base_path_ + "/在线端口计数", "Int", 0, true);
    tree_.registerDataTable(base_path_ + "/端口检测汇总表", {
        {"端口名称", "String"},
        {"端口号", "Int"},
        {"可达状态", "String"},
        {"响应耗时ms", "Double"}
    });

    const std::string def_host = cfg_.value("host_ip", "127.0.0.1");
    const int def_port = ports_.empty() ? 8080 : ports_.front().port;

    tree_.registerCommand(
        cmd_base_path_ + "/检测TCP端口",
        {
            {"host", "String", def_host, "目标主机 IP"},
            {"port", "Int", def_port, "目标 TCP 端口号"},
            {"timeout_ms", "Int", 500, "连接超时时间 (ms)"}
        },
        [](const nlohmann::json& args) -> CommandResult {
            std::string host = args.value("host", "127.0.0.1");
            int port = args.value("port", 0);
            int timeout_ms = args.value("timeout_ms", 500);
            double lat = 0.0;
            bool ok = probeTcpPort(host, port, timeout_ms, &lat);
            return {
                ok,
                ok ? ("端口可达: " + host + ":" + std::to_string(port))
                   : ("端口不可达: " + host + ":" + std::to_string(port)),
                {{"reachable", ok}, {"latency_ms", lat}, {"host", host}, {"port", port}}
            };
        },
        "检测指定 TCP 端口是否处于监听可达状态", {cmd_base_path_ + "/检测TCP端口"}, 10000, "readonly");

    tree_.registerCommand(
        cmd_base_path_ + "/请求HTTP状态接口",
        {
            {"host", "String", def_host, "HTTP 服务地址"},
            {"port", "Int", 8080, "HTTP 服务端口"},
            {"path", "String", "/", "HTTP 请求路径"}
        },
        [](const nlohmann::json& args) -> CommandResult {
            std::string host = args.value("host", "127.0.0.1");
            int port = args.value("port", 80);
            std::string path = args.value("path", "/");
            httplib::Client cli(host, port);
            cli.set_connection_timeout(1, 0);
            cli.set_read_timeout(2, 0);
            auto res = cli.Get(path.c_str());
            if (!res) {
                return {false, "HTTP 请求连接失败: " + host + ":" + std::to_string(port) + path, {}};
            }
            std::string snippet = res->body.substr(0, 512);
            bool ok = (res->status >= 200 && res->status < 400);
            return {
                ok,
                "HTTP 状态码 " + std::to_string(res->status),
                {{"status_code", res->status}, {"body_preview", snippet}}
            };
        },
        "请求目标 HTTP 状态接口并返回响应状态码与内容摘要");

    refreshPorts();
}

void HttpPortDriver::refreshPorts() {
    std::vector<nlohmann::json> rows;
    int reachable_cnt = 0;
    for (const auto& mp : ports_) {
        double lat = 0.0;
        bool ok = probeTcpPort(mp.host, mp.port, 120, &lat);
        if (ok) ++reachable_cnt;
        tree_.setAttributeValue(base_path_ + "/" + mp.attr_name, ok);
        rows.push_back({
            {"端口名称", mp.label},
            {"端口号", mp.port},
            {"可达状态", ok ? "可达" : "离线"},
            {"响应耗时ms", lat}
        });
    }
    tree_.setAttributeValue(base_path_ + "/在线端口计数", reachable_cnt);
    tree_.setDataTableRows(base_path_ + "/端口检测汇总表", rows);
}

}  // namespace thesis
