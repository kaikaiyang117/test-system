#include "node/drivers/fault_injection_driver.hpp"
#include <array>
#include <cstdio>
#include <sstream>
#include "common/logger.hpp"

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
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '@')) return false;
    }
    return true;
}

}  // namespace

FaultInjectionDriver::FaultInjectionDriver(nlohmann::json node_config,
                                           ResourceTree& tree,
                                           FaultRecoveryTimer& recovery_timer)
    : cfg_(std::move(node_config)), tree_(tree), recovery_timer_(recovery_timer) {
    node_name_ = cfg_.value("name", "node");
    base_path_ = "/root/" + node_name_ + "/故障注入控制";
    crms_container_ = cfg_.value("crms_container", "");
}

std::string FaultInjectionDriver::detectContainerClusterNic() const {
    if (crms_container_.empty()) return "eth0";
    std::string cmd = "docker exec " + crms_container_ +
                      " sh -c 'ip -o -4 addr show | awk \"\\$2 != \\\"lo\\\" && \\$4 ~ /^172\\.28\\./ {print \\$2; exit}\"'";
    auto [rc, out] = execShell(cmd);
    if (rc == 0 && !out.empty()) {
        // Strip possible @ifXX suffix if ip -o prints eth0
        auto at = out.find('@');
        std::string nic = (at == std::string::npos) ? out : out.substr(0, at);
        if (isSafeNic(nic)) return nic;
    }
    return "eth0";
}

void FaultInjectionDriver::clearContainerNetem() const {
    if (crms_container_.empty()) return;
    std::string nic = detectContainerClusterNic();
    execShell("docker exec " + crms_container_ + " sh -c 'tc qdisc del dev " + nic + " root 2>/dev/null || true'");
}

void FaultInjectionDriver::ensureContainerUnpaused() const {
    if (crms_container_.empty()) return;
    auto [rc, st] = execShell("docker inspect -f '{{.State.Paused}}' " + crms_container_);
    if (rc == 0 && st == "true") {
        execShell("docker unpause " + crms_container_);
    }
}

void FaultInjectionDriver::initialize() {
    if (!crms_container_.empty()) {
        ensureContainerUnpaused();
        clearContainerNetem();
    }

    tree_.registerAttribute(base_path_ + "/当前激活故障数", "Int", 0, true);
    tree_.registerAttribute(base_path_ + "/网卡故障规则状态", "String", "正常", true);
    tree_.registerDataTable(base_path_ + "/激活故障表", {
        {"故障编号", "String"},
        {"故障类型", "String"},
        {"故障描述", "String"},
        {"剩余恢复毫秒", "Int"}
    });

    if (!crms_container_.empty()) {
        tree_.registerCommand(
            base_path_ + "/注入网卡延迟与丢包",
            {
                {"delay_ms", "Int", 150, "网卡发送延迟 (ms)"},
                {"jitter_ms", "Int", 20, "延迟抖动 (ms)"},
                {"loss_pct", "Double", 10.0, "丢包率百分比 (0~100)"},
                {"peer_ip", "String", "", "可选对端容器 IP (为空则作用于整个容器业务网卡)"},
                {"duration_ms", "Int", 15000, "故障持续时间 (到期自动清除, ms)"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                int delay_ms = args.value("delay_ms", 150);
                int jitter_ms = args.value("jitter_ms", 0);
                double loss_pct = args.value("loss_pct", 0.0);
                std::string peer_ip = args.value("peer_ip", "");
                int64_t duration_ms = args.value("duration_ms", 15000);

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

                std::string nic = detectContainerClusterNic();
                std::string tc_cmd;
                if (!peer_ip.empty() && isSafeIpv4(peer_ip)) {
                    tc_cmd = "docker exec " + crms_container_ + " sh -c '"
                             "tc qdisc del dev " + nic + " root 2>/dev/null || true; "
                             "tc qdisc add dev " + nic + " root handle 1: prio bands 3; "
                             "tc qdisc add dev " + nic + " parent 1:3 handle 30: netem" + netem_spec + "; "
                             "tc filter add dev " + nic + " protocol ip parent 1:0 prio 3 u32 match ip dst " + peer_ip + "/32 flowid 1:3'";
                } else {
                    tc_cmd = "docker exec " + crms_container_ +
                             " sh -c 'tc qdisc replace dev " + nic + " root netem" + netem_spec + "'";
                }

                auto [rc, out] = execShell(tc_cmd);
                if (rc != 0) {
                    return {false, "tc netem 注入失败: " + out, {}};
                }

                std::string desc = crms_container_ + ":" + nic + " -> netem" + netem_spec +
                                   (peer_ip.empty() ? "" : (" (peer=" + peer_ip + ")"));
                std::string fid = recovery_timer_.registerFault(
                    "网卡延迟丢包", desc, duration_ms,
                    [this]() {
                        clearContainerNetem();
                        tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", "正常");
                    });
                tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", desc);
                refreshFaultStatus();
                return {true, "已注入网卡故障并启动超时自动恢复: " + desc,
                        {{"fault_id", fid}, {"duration_ms", duration_ms}, {"rule", desc}}};
            },
            "在容器业务网卡 172.28.10.x 注入延迟与丢包故障，测试管理通道不受影响且到期自动清除");

        tree_.registerCommand(
            base_path_ + "/注入网卡完全断连",
            {
                {"peer_ip", "String", "", "可选对端容器 IP (为空则阻断当前容器全部业务通信)"},
                {"duration_ms", "Int", 10000, "断连持续时间 (到期自动恢复, ms)"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                std::string peer_ip = args.value("peer_ip", "");
                int64_t duration_ms = args.value("duration_ms", 10000);
                std::string nic = detectContainerClusterNic();

                std::string tc_cmd;
                if (!peer_ip.empty() && isSafeIpv4(peer_ip)) {
                    tc_cmd = "docker exec " + crms_container_ + " sh -c '"
                             "tc qdisc del dev " + nic + " root 2>/dev/null || true; "
                             "tc qdisc add dev " + nic + " root handle 1: prio bands 3; "
                             "tc qdisc add dev " + nic + " parent 1:3 handle 30: netem loss 100%; "
                             "tc filter add dev " + nic + " protocol ip parent 1:0 prio 3 u32 match ip dst " + peer_ip + "/32 flowid 1:3'";
                } else {
                    tc_cmd = "docker exec " + crms_container_ +
                             " sh -c 'tc qdisc replace dev " + nic + " root netem loss 100%'";
                }

                auto [rc, out] = execShell(tc_cmd);
                if (rc != 0) {
                    return {false, "网卡断连故障注入失败: " + out, {}};
                }

                std::string desc = crms_container_ + ":" + nic + " 业务链路断连 (loss 100%)" +
                                   (peer_ip.empty() ? "" : (" peer=" + peer_ip));
                std::string fid = recovery_timer_.registerFault(
                    "网卡断连", desc, duration_ms,
                    [this]() {
                        clearContainerNetem();
                        tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", "正常");
                    });
                tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", desc);
                refreshFaultStatus();
                return {true, "已注入业务网卡断连故障 (" + std::to_string(duration_ms) + " ms 后自动恢复)",
                        {{"fault_id", fid}, {"duration_ms", duration_ms}}};
            },
            "阻断容器业务网卡流量，到期由本地单调定时器自动恢复");

        tree_.registerCommand(
            base_path_ + "/暂停业务容器进程",
            {
                {"duration_ms", "Int", 8000, "暂停持续时间 (到期自动恢复运行, ms)"}
            },
            [this](const nlohmann::json& args) -> CommandResult {
                int64_t duration_ms = args.value("duration_ms", 8000);
                auto [rc, out] = execShell("docker pause " + crms_container_);
                if (rc != 0) {
                    return {false, "暂停业务容器失败: " + out, {}};
                }
                std::string desc = "暂停容器进程 " + crms_container_;
                std::string fid = recovery_timer_.registerFault(
                    "进程暂停", desc, duration_ms,
                    [this]() { ensureContainerUnpaused(); });
                refreshFaultStatus();
                return {true, "已暂停容器 " + crms_container_ + " (" + std::to_string(duration_ms) + " ms 后自动恢复)",
                        {{"fault_id", fid}, {"duration_ms", duration_ms}}};
            },
            "冻结业务容器内全部进程以模拟节点挂起故障，到期自动解冻");
    }

    tree_.registerCommand(
        base_path_ + "/清除全部故障", {},
        [this](const nlohmann::json&) -> CommandResult {
            std::size_t n = recovery_timer_.recoverAllActiveFaults("命令主动清除");
            if (!crms_container_.empty()) {
                ensureContainerUnpaused();
                clearContainerNetem();
            }
            tree_.setAttributeValue(base_path_ + "/网卡故障规则状态", "正常");
            refreshFaultStatus();
            return {true, "已清除当前节点全部注入故障", {{"cleared_count", n}}};
        },
        "立即清除当前节点上的全部网卡与进程故障规则");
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
