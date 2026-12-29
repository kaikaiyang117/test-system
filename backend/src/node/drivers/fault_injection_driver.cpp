#include "node/drivers/fault_injection_driver.hpp"
#include <signal.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "common/logger.hpp"

namespace fs = std::filesystem;

namespace thesis {

namespace {

std::pair<int, std::string> execShell(const std::string& cmd) {
    std::string full = cmd + " 2>&1";
    FILE* pipe = ::popen(full.c_str(), "r");
    if (!pipe) return {-1, "popen failed"};
    std::array<char, 512> buf{};
    std::string out;
    while (::fgets(buf.data(), static_cast<int>(buf.size()), pipe) != nullptr) {
        out += buf.data();
    }
    int rc = ::pclose(pipe);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return {rc, out};
}

bool isSafeIpv4(const std::string& ip) {
    if (ip.empty()) return false;
    for (char c : ip) {
        if (!(std::isdigit(static_cast<unsigned char>(c)) || c == '.')) return false;
    }
    return true;
}

bool isSafeNic(const std::string& nic) {
    if (nic.empty()) return false;
    for (char c : nic) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '@' || c == '.')) {
            return false;
        }
    }
    return true;
}

bool isSafeIdentifier(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.' || c == '@')) {
            return false;
        }
    }
    return true;
}

std::string trimStr(const std::string& s) {
    std::size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    std::size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string extractIpPrefix2(const std::string& ip_or_cidr) {
    std::string s = trimStr(ip_or_cidr);
    auto slash = s.find('/');
    if (slash != std::string::npos) s = s.substr(0, slash);
    auto d1 = s.find('.');
    if (d1 == std::string::npos) return "";
    auto d2 = s.find('.', d1 + 1);
    if (d2 == std::string::npos) return s.substr(0, d1 + 1);
    return s.substr(0, d2 + 1);
}

}  // namespace

FaultInjectionDriver::FaultInjectionDriver(nlohmann::json node_config,
                                           ResourceTree& tree,
                                           FaultRecoveryTimer& recovery_timer)
    : cfg_(std::move(node_config)), tree_(tree), recovery_timer_(recovery_timer) {
    node_name_ = cfg_.value("name", "node");
    base_path_ = "/root/" + node_name_ + "/测试站组件/网络链路控制";
    const bool is_sim = (cfg_.value("type", "") == "SIM");
    host_obs_path_ = is_sim
        ? ("/root/" + node_name_ + "/测试站组件/宿主运行状态")
        : ("/root/" + node_name_ + "/被测软件/宿主与进程状态");
    if (cfg_.contains("peer_node_ips") && cfg_["peer_node_ips"].is_object()) {
        for (auto it = cfg_["peer_node_ips"].begin(); it != cfg_["peer_node_ips"].end(); ++it) {
            if (it.value().is_string()) {
                peer_node_ips_[it.key()] = it.value().get<std::string>();
            }
        }
    }
    center_host_ = cfg_.value("center_host", "127.0.0.1");
    center_tcp_port_ = cfg_.value("center_tcp_port", 10087);
    fault_target_nic_ = cfg_.value("fault_target_nic", "");
    fault_target_cidr_ = cfg_.value("fault_target_cidr", "");
    std::string explicit_fault_mode = cfg_.value("fault_mode", "");
    if (cfg_.contains("fault_injection") && cfg_["fault_injection"].is_object()) {
        const auto& fi = cfg_["fault_injection"];
        if (explicit_fault_mode.empty()) {
            explicit_fault_mode = fi.value("mode", "");
        }
        if (fault_target_nic_.empty()) {
            fault_target_nic_ = fi.value("net_iface", fi.value("fault_target_nic", ""));
        }
    }

    const bool has_legacy_crms_key = cfg_.contains("crms_container") && cfg_["crms_container"].is_string();
    const std::string legacy_crms = cfg_.value("crms_container", "");

    if (cfg_.contains("runtime") && cfg_["runtime"].is_object()) {
        const auto& rt = cfg_["runtime"];
        runtime_mode_str_ = rt.value("mode", "docker");
        if (runtime_mode_str_ == "docker") {
            container_name_ = has_legacy_crms_key
                ? legacy_crms
                : rt.value("container", rt.value("container_name", ""));
        } else if (runtime_mode_str_ == "systemd") {
            unit_name_ = rt.value("unit_name", "");
            has_process_runtime_ = !unit_name_.empty();
        } else if (runtime_mode_str_ == "process") {
            pid_file_ = rt.value("pid_file", "");
            process_match_ = rt.value("process_match", "");
            has_process_runtime_ = !pid_file_.empty() || !process_match_.empty();
        }
    } else {
        container_name_ = legacy_crms;
    }

    if (explicit_fault_mode == "host_nic" && isSafeNic(fault_target_nic_)) {
        carrier_mode_ = CarrierMode::HostNic;
    } else if (explicit_fault_mode == "none") {
        carrier_mode_ = CarrierMode::None;
    } else if (!container_name_.empty() && isSafeIdentifier(container_name_)) {
        carrier_mode_ = CarrierMode::Container;
    } else if (isSafeNic(fault_target_nic_)) {
        carrier_mode_ = CarrierMode::HostNic;
    } else {
        carrier_mode_ = CarrierMode::None;
    }
}

std::string FaultInjectionDriver::detectContainerClusterNic() const {
    if (isSafeNic(fault_target_nic_)) return fault_target_nic_;
    if (container_name_.empty()) return "";

    std::string prefix = extractIpPrefix2(fault_target_cidr_);
    if (prefix.empty()) {
        prefix = extractIpPrefix2(cfg_.value("ip", ""));
    }
    if (!prefix.empty() && isSafeIpv4(prefix)) {
        std::string escaped;
        for (char c : prefix) {
            if (c == '.') escaped += "\\\\.";
            else escaped += c;
        }
        std::string cmd = "docker exec " + container_name_ +
                          " sh -c 'ip -o -4 addr show | awk \"\\$2 != \\\"lo\\\" && \\$4 ~ /^" +
                          escaped + "/ {print \\$2; exit}\"'";
        auto [rc, out] = execShell(cmd);
        if (rc == 0 && !out.empty()) {
            auto at = out.find('@');
            std::string nic = trimStr((at == std::string::npos) ? out : out.substr(0, at));
            if (isSafeNic(nic)) {
                cached_container_nic_ = nic;
                return nic;
            }
        }
        // Fail-safe: when business IP prefix is configured, never fall back to management NIC.
        return "";
    }

    auto [rc2, out2] = execShell(
        "docker exec " + container_name_ +
        " sh -c 'ip -o -4 addr show | awk \"\\$2 != \\\"lo\\\" && \\$4 !~ /^172\\\\.29\\\\./ {print \\$2; exit}\"'");
    if (rc2 == 0 && !out2.empty()) {
        auto at = out2.find('@');
        std::string nic = trimStr((at == std::string::npos) ? out2 : out2.substr(0, at));
        if (isSafeNic(nic)) {
            cached_container_nic_ = nic;
            return nic;
        }
    }
    return "";
}

std::string FaultInjectionDriver::buildHostNicNetemCmd(const std::string& nic,
                                                       const std::string& netem_spec,
                                                       const std::string& peer_ip) const {
    // Always protect SSH (22) and test management channel (center_tcp_port_) in prio band 1 (1:1)
    std::ostringstream tc;
    tc << "tc qdisc del dev " << nic << " root 2>/dev/null || true; "
       << "tc qdisc add dev " << nic << " root handle 1: prio bands 3; "
       << "tc qdisc add dev " << nic << " parent 1:3 handle 30: netem" << netem_spec << "; "
       << "tc filter add dev " << nic << " protocol ip parent 1:0 prio 1 u32 match ip sport 22 0xffff flowid 1:1; "
       << "tc filter add dev " << nic << " protocol ip parent 1:0 prio 1 u32 match ip dport 22 0xffff flowid 1:1; "
       << "tc filter add dev " << nic << " protocol ip parent 1:0 prio 1 u32 match ip sport " << center_tcp_port_ << " 0xffff flowid 1:1; "
       << "tc filter add dev " << nic << " protocol ip parent 1:0 prio 1 u32 match ip dport " << center_tcp_port_ << " 0xffff flowid 1:1; ";
    if (!peer_ip.empty() && isSafeIpv4(peer_ip)) {
        tc << "tc filter add dev " << nic << " protocol ip parent 1:0 prio 2 u32 match ip dst " << peer_ip << "/32 flowid 1:3";
    } else {
        tc << "tc filter add dev " << nic << " protocol ip parent 1:0 prio 2 u32 match u32 0 0 flowid 1:3";
    }
    return tc.str();
}

void FaultInjectionDriver::clearNetem() const {
    if (carrier_mode_ == CarrierMode::Container && !container_name_.empty()) {
        std::string nic = detectContainerClusterNic();
        if (!nic.empty()) {
            execShell("docker exec " + container_name_ + " sh -c 'tc qdisc del dev " + nic + " root 2>/dev/null || true'");
        }
    } else if (carrier_mode_ == CarrierMode::HostNic && isSafeNic(fault_target_nic_)) {
        execShell("tc qdisc del dev " + fault_target_nic_ + " root 2>/dev/null || true");
    }
}

void FaultInjectionDriver::ensureContainerUnpaused() const {
    if (carrier_mode_ != CarrierMode::Container || container_name_.empty()) return;
    auto [rc, st] = execShell("docker inspect -f '{{.State.Paused}}' " + container_name_);
    if (rc == 0 && st == "true") {
        execShell("docker unpause " + container_name_);
    }
}

int64_t FaultInjectionDriver::resolveTargetProcessPid() const {
    if (!has_process_runtime_) return 0;
    if (runtime_mode_str_ == "systemd" && isSafeIdentifier(unit_name_)) {
        auto [rc, out] = execShell("systemctl show -p MainPID --value '" + unit_name_ + "'");
        if (rc == 0 && !out.empty()) {
            try {
                int64_t p = std::stoll(trimStr(out));
                if (p > 0) return p;
            } catch (...) {
            }
        }
        return 0;
    }
    if (!pid_file_.empty()) {
        std::ifstream ifs(pid_file_);
        int64_t p = 0;
        if ((ifs >> p) && p > 0 && fs::exists("/proc/" + std::to_string(p))) {
            return p;
        }
    }
    if (!process_match_.empty()) {
        const int64_t self_pid = static_cast<int64_t>(::getpid());
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator("/proc", ec)) {
            const std::string dname = entry.path().filename().string();
            if (dname.empty() || !std::all_of(dname.begin(), dname.end(), [](unsigned char c) {
                    return std::isdigit(c) != 0;
                })) {
                continue;
            }
            int64_t pid = 0;
            try {
                pid = std::stoll(dname);
            } catch (...) {
                continue;
            }
            if (pid <= 1 || pid == self_pid) continue;
            std::ifstream cifs("/proc/" + dname + "/cmdline", std::ios::binary);
            if (!cifs.is_open()) continue;
            std::string raw((std::istreambuf_iterator<char>(cifs)), std::istreambuf_iterator<char>());
            for (char& c : raw) {
                if (c == '\0') c = ' ';
            }
            if (raw.find("test_node") != std::string::npos || raw.find("test_center") != std::string::npos) {
                continue;
            }
            if (raw.find(process_match_) != std::string::npos) return pid;
        }
    }
    return 0;
}

void FaultInjectionDriver::ensureProcessResumed() const {
    int64_t pid = resolveTargetProcessPid();
    if (pid > 0) {
        ::kill(static_cast<pid_t>(pid), SIGCONT);
    }
}

std::string FaultInjectionDriver::resolvePeerIp(const nlohmann::json& args, std::string* err_out) const {
    std::string peer_ip = args.value("peer_ip", "");
    if (!peer_ip.empty()) return peer_ip;
    std::string peer_node = args.value("peer_node", "");
    if (peer_node.empty()) return "";
    auto it = peer_node_ips_.find(peer_node);
    if (it != peer_node_ips_.end()) return it->second;
    if (err_out) *err_out = "未找到对端节点 [" + peer_node + "] 的业务网 IP 配置";
    return "";
}

int64_t FaultInjectionDriver::extractFaultDurationMs(const nlohmann::json& args, int64_t def_ms) {
    if (args.contains("duration_ms") && args["duration_ms"].is_number()) {
        return args["duration_ms"].get<int64_t>();
    }
    if (args.contains("max_duration_ms") && args["max_duration_ms"].is_number()) {
        return args["max_duration_ms"].get<int64_t>();
    }
    return def_ms;
}

void FaultInjectionDriver::initialize() {
    if (carrier_mode_ == CarrierMode::Container) {
        ensureContainerUnpaused();
        clearNetem();
    } else if (carrier_mode_ == CarrierMode::HostNic) {
        clearNetem();
    }
    if (has_process_runtime_) {
        ensureProcessResumed();
    }

    tree_.registerAttribute(base_path_ + "/当前激活故障数", "Int", 0, true);
    tree_.registerAttribute(base_path_ + "/网卡故障规则状态", "String", "正常", true);
    tree_.registerDataTable(base_path_ + "/激活故障表", {
        {"故障编号", "String"},
        {"故障类型", "String"},
        {"故障描述", "String"},
        {"剩余恢复毫秒", "Int"}
    });

    if (carrier_mode_ != CarrierMode::None) {
        tree_.registerCommand(
            base_path_ + "/注入网卡延迟与丢包",
            {
                {"delay_ms", "Int", 150, "网卡发送延迟 (ms)"},
                {"jitter_ms", "Int", 20, "延迟抖动 (ms)"},
                {"loss_pct", "Double", 10.0, "丢包率百分比 (0~100)"},
                {"peer_node", "String", "", "可选对端节点名称（自动解析业务网 IP）"},
                {"peer_ip", "String", "", "可选对端节点 IP (为空则作用于整个业务网卡)"},
                {"duration_ms", "Int", 15000, "故障持续时间 (到期自动清除, ms)"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                int delay_ms = args.value("delay_ms", 150);
                int jitter_ms = args.value("jitter_ms", 0);
                double loss_pct = args.value("loss_pct", 0.0);
                std::string peer_err;
                std::string peer_ip = resolvePeerIp(args, &peer_err);
                if (!peer_err.empty()) return {false, peer_err, {}};
                int64_t duration_ms = extractFaultDurationMs(args, 15000);

                std::ostringstream netem;
                if (delay_ms > 0) {
                    netem << " delay " << delay_ms << "ms";
                    if (jitter_ms > 0) netem << " " << jitter_ms << "ms";
                }
                if (loss_pct > 0.0) {
                    netem << " loss " << loss_pct << "%";
                }
                std::string netem_spec = netem.str();
                if (netem_spec.empty()) {
                    return {false, "delay_ms 与 loss_pct 不能同时为 0", {}};
                }

                std::string nic;
                std::string tc_cmd;
                std::string target_label;
                if (carrier_mode_ == CarrierMode::Container) {
                    nic = detectContainerClusterNic();
                    if (nic.empty()) {
                        return {false, "未在容器 " + container_name_ + " 中找到受控业务网卡，拒绝向测试管理网卡注入故障", {}};
                    }
                    target_label = container_name_ + ":" + nic;
                    if (!peer_ip.empty() && isSafeIpv4(peer_ip)) {
                        tc_cmd = "docker exec " + container_name_ + " sh -c '"
                                 "tc qdisc del dev " + nic + " root 2>/dev/null || true; "
                                 "tc qdisc add dev " + nic + " root handle 1: prio bands 3; "
                                 "tc qdisc add dev " + nic + " parent 1:3 handle 30: netem" + netem_spec + "; "
                                 "tc filter add dev " + nic + " protocol ip parent 1:0 prio 3 u32 match ip dst " + peer_ip + "/32 flowid 1:3'";
                    } else {
                        tc_cmd = "docker exec " + container_name_ +
                                 " sh -c 'tc qdisc replace dev " + nic + " root netem" + netem_spec + "'";
                    }
                } else {
                    nic = fault_target_nic_;
                    target_label = node_name_ + ":" + nic;
                    tc_cmd = buildHostNicNetemCmd(nic, netem_spec, peer_ip);
                }

                auto [rc, out] = execShell(tc_cmd);
                if (rc != 0) {
                    std::string err_msg = "tc netem 注入失败: " + out;
                    if (carrier_mode_ == CarrierMode::HostNic &&
                        out.find("Operation not permitted") != std::string::npos) {
                        err_msg += "（宿主机网卡注入需 root 权限或执行 sudo setcap cap_net_admin+ep /usr/sbin/tc）";
                    }
                    return {false, err_msg, {}};
                }

                std::string desc = target_label + " -> netem" + netem_spec +
                                   (peer_ip.empty() ? "" : (" (peer=" + peer_ip + ")"));
                std::string fid = recovery_timer_.registerFault(
                    "网卡延迟丢包", desc, duration_ms,
                    [this]() {
                        clearNetem();
                        tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", "正常");
                    });
                tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", desc);
                refreshFaultStatus();
                return {true, "已注入网卡故障并启动超时自动恢复: " + desc,
                        {{"fault_id", fid}, {"duration_ms", duration_ms}, {"rule", desc}}};
            },
            "在受控业务网卡注入延迟与丢包故障，测试管理通道与SSH受保护且到期自动清除");

        tree_.registerCommand(
            base_path_ + "/注入网卡完全断连",
            {
                {"peer_node", "String", "", "可选对端节点名称（自动解析业务网 IP，与 peer_ip 均为空则阻断整张业务网卡）"},
                {"peer_ip", "String", "", "可选对端节点 IP (为空则阻断当前节点全部业务通信)"},
                {"duration_ms", "Int", 10000, "断连持续时间 (到期自动恢复, ms)"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                std::string peer_err;
                std::string peer_ip = resolvePeerIp(args, &peer_err);
                if (!peer_err.empty()) return {false, peer_err, {}};
                int64_t duration_ms = extractFaultDurationMs(args, 10000);

                std::string nic;
                std::string tc_cmd;
                std::string target_label;
                if (carrier_mode_ == CarrierMode::Container) {
                    nic = detectContainerClusterNic();
                    if (nic.empty()) {
                        return {false, "未在容器 " + container_name_ + " 中找到受控业务网卡，拒绝向测试管理网卡注入故障", {}};
                    }
                    target_label = container_name_ + ":" + nic;
                    if (!peer_ip.empty() && isSafeIpv4(peer_ip)) {
                        tc_cmd = "docker exec " + container_name_ + " sh -c '"
                                 "tc qdisc del dev " + nic + " root 2>/dev/null || true; "
                                 "tc qdisc add dev " + nic + " root handle 1: prio bands 3; "
                                 "tc qdisc add dev " + nic + " parent 1:3 handle 30: netem loss 100%; "
                                 "tc filter add dev " + nic + " protocol ip parent 1:0 prio 3 u32 match ip dst " + peer_ip + "/32 flowid 1:3'";
                    } else {
                        tc_cmd = "docker exec " + container_name_ +
                                 " sh -c 'tc qdisc replace dev " + nic + " root netem loss 100%'";
                    }
                } else {
                    nic = fault_target_nic_;
                    target_label = node_name_ + ":" + nic;
                    tc_cmd = buildHostNicNetemCmd(nic, " loss 100%", peer_ip);
                }

                auto [rc, out] = execShell(tc_cmd);
                if (rc != 0) {
                    std::string err_msg = "网卡断连故障注入失败: " + out;
                    if (carrier_mode_ == CarrierMode::HostNic &&
                        out.find("Operation not permitted") != std::string::npos) {
                        err_msg += "（宿主机网卡注入需 root 权限或执行 sudo setcap cap_net_admin+ep /usr/sbin/tc）";
                    }
                    return {false, err_msg, {}};
                }

                std::string desc = target_label + " 业务链路断连 (loss 100%)" +
                                   (peer_ip.empty() ? "" : (" peer=" + peer_ip));
                std::string fid = recovery_timer_.registerFault(
                    "网卡断连", desc, duration_ms,
                    [this]() {
                        clearNetem();
                        tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", "正常");
                    });
                tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", desc);
                refreshFaultStatus();
                return {true, "已注入业务网卡断连故障 (" + std::to_string(duration_ms) + " ms 后自动恢复)",
                        {{"fault_id", fid}, {"duration_ms", duration_ms}}};
            },
            "阻断受控业务网卡流量，管理通道与SSH受保护，到期由本地单调定时器自动恢复", {base_path_}, 30000, "reversible_pair");
    }

    if (carrier_mode_ == CarrierMode::Container && !container_name_.empty()) {
        tree_.registerCommand(
            base_path_ + "/暂停业务容器进程",
            {
                {"duration_ms", "Int", 8000, "暂停持续时间 (到期自动恢复运行, ms)"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                int64_t duration_ms = extractFaultDurationMs(args, 8000);
                auto [rc, out] = execShell("docker pause " + container_name_);
                if (rc != 0) {
                    return {false, "暂停业务容器失败: " + out, {}};
                }
                const std::string host_base = host_obs_path_;
                tree_.setAttributeValue(host_base + "/业务容器运行状态", "paused");
                tree_.setAttributeValue(host_base + "/业务进程状态", "paused");
                std::string desc = "暂停容器进程 " + container_name_;
                std::string fid = recovery_timer_.registerFault(
                    "进程暂停", desc, duration_ms,
                    [this]() {
                        ensureContainerUnpaused();
                        const std::string hb = host_obs_path_;
                        tree_.setAttributeValue(hb + "/业务容器运行状态", "running");
                        tree_.setAttributeValue(hb + "/业务进程状态", "running");
                    });
                refreshFaultStatus();
                return {true, "已暂停容器 " + container_name_ + " (" + std::to_string(duration_ms) + " ms 后自动恢复)",
                        {{"fault_id", fid}, {"duration_ms", duration_ms}}};
            },
            "冻结业务容器内全部进程以模拟节点挂起故障，到期自动解冻", {host_obs_path_}, 30000, "reversible_pair");

        tree_.registerCommand(
            base_path_ + "/恢复业务容器进程", {},
            [this](const nlohmann::json&) -> CommandResult {
                std::size_t n = recovery_timer_.recoverFaultsByType("进程暂停", "命令主动恢复容器");
                ensureContainerUnpaused();
                const std::string host_base = host_obs_path_;
                tree_.setAttributeValue(host_base + "/业务容器运行状态", "running");
                tree_.setAttributeValue(host_base + "/业务进程状态", "running");
                refreshFaultStatus();
                return {true, "已恢复业务容器 " + container_name_,
                        {{"container", container_name_}, {"recovered_faults", n}}};
            },
            "立即解冻恢复已暂停的业务容器内进程");
    } else if (has_process_runtime_) {
        tree_.registerCommand(
            base_path_ + "/暂停业务进程",
            {
                {"duration_ms", "Int", 8000, "暂停持续时间 (到期自动恢复运行, ms)"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                int64_t duration_ms = extractFaultDurationMs(args, 8000);
                int64_t pid = resolveTargetProcessPid();
                if (pid <= 0) {
                    return {false, "未找到运行中的托管业务进程", {}};
                }
                if (::kill(static_cast<pid_t>(pid), SIGSTOP) != 0) {
                    return {false, "发送 SIGSTOP 暂停进程失败", {}};
                }
                const std::string host_base = host_obs_path_;
                tree_.setAttributeValue(host_base + "/业务进程状态", "paused");
                tree_.setAttributeValue(host_base + "/业务容器运行状态", "paused");
                std::string desc = "暂停业务进程 PID=" + std::to_string(pid);
                std::string fid = recovery_timer_.registerFault(
                    "进程暂停", desc, duration_ms,
                    [this, pid]() {
                        ::kill(static_cast<pid_t>(pid), SIGCONT);
                        const std::string hb = host_obs_path_;
                        tree_.setAttributeValue(hb + "/业务进程状态", "running");
                        tree_.setAttributeValue(hb + "/业务容器运行状态", "running");
                    });
                refreshFaultStatus();
                return {true, "已暂停进程 PID=" + std::to_string(pid) + " (" + std::to_string(duration_ms) + " ms 后自动恢复)",
                        {{"fault_id", fid}, {"duration_ms", duration_ms}, {"pid", pid}}};
            },
            "通过 SIGSTOP 冻结托管业务进程模拟节点挂起故障，到期自动发送 SIGCONT 恢复", {host_obs_path_}, 30000, "reversible_pair");

        tree_.registerCommand(
            base_path_ + "/恢复业务进程", {},
            [this](const nlohmann::json&) -> CommandResult {
                std::size_t n = recovery_timer_.recoverFaultsByType("进程暂停", "命令主动恢复进程");
                int64_t pid = resolveTargetProcessPid();
                if (pid > 0) {
                    ::kill(static_cast<pid_t>(pid), SIGCONT);
                }
                const std::string host_base = host_obs_path_;
                const std::string st = (pid > 0) ? "running" : "stopped";
                tree_.setAttributeValue(host_base + "/业务进程状态", st);
                tree_.setAttributeValue(host_base + "/业务容器运行状态", st);
                refreshFaultStatus();
                if (pid <= 0 && n == 0) {
                    return {false, "未找到已暂停或运行中的托管业务进程", {}};
                }
                return {true, "已恢复业务进程 PID=" + std::to_string(pid),
                        {{"pid", pid}, {"recovered_faults", n}}};
            },
            "立即向已冻结的托管业务进程发送 SIGCONT 信号恢复运行");
    }

    tree_.registerCommand(
        base_path_ + "/清除全部故障", {},
        [this](const nlohmann::json&) -> CommandResult {
            std::size_t n = recovery_timer_.recoverAllActiveFaults("命令主动清除");
            if (carrier_mode_ == CarrierMode::Container) {
                ensureContainerUnpaused();
                clearNetem();
            } else if (carrier_mode_ == CarrierMode::HostNic) {
                clearNetem();
            }
            if (has_process_runtime_) {
                ensureProcessResumed();
            }
            tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", "正常");
            refreshFaultStatus();
            return {true, "已清除当前节点全部注入故障", {{"cleared_count", n}}};
        },
        "立即清除当前节点上的全部网卡与进程故障规则", {base_path_}, 30000, "idempotent");
}

void FaultInjectionDriver::refreshFaultStatus() {
    auto rows = recovery_timer_.activeFaultRows();
    tree_.setAttributeValue(base_path_ + "/当前激活故障数", static_cast<int64_t>(rows.size()));
    tree_.setDataTableRows(base_path_ + "/激活故障表", rows);
    if (rows.empty()) {
        tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", "正常");
    }
}

}  // namespace thesis
