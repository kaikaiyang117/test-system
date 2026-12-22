#include "node/drivers/process_host_driver.hpp"
#include <array>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "common/logger.hpp"

namespace thesis {

namespace {

std::pair<int, std::string> runShellCapture(const std::string& cmd) {
    std::string full = cmd + " 2>&1";
    FILE* pipe = ::popen(full.c_str(), "r");
    if (!pipe) return {-1, "popen failed"};
    std::array<char, 512> buf{};
    std::string out;
    while (::fgets(buf.data(), static_cast<int>(buf.size()), pipe) != nullptr) {
        out += buf.data();
    }
    int status = ::pclose(pipe);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
        out.pop_back();
    }
    return {status, out};
}

bool isValidIdentifier(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')) return false;
    }
    return true;
}

}  // namespace

ProcessHostDriver::ProcessHostDriver(nlohmann::json node_config, ResourceTree& tree)
    : cfg_(std::move(node_config)), tree_(tree) {
    node_name_ = cfg_.value("name", "node");
    base_path_ = "/root/" + node_name_ + "/主机与进程监控";
    crms_container_ = cfg_.value("crms_container", "");
    redis_container_ = cfg_.value("redis_container", "");
    sim_repo_ = cfg_.value("simulator_repo", "/home/mars/CLionProjects/unmanned-cluster-simulator");
}

double ProcessHostDriver::sampleCpuPercent() {
    std::ifstream ifs("/proc/stat");
    std::string cpu_label;
    uint64_t user = 0, nice = 0, system = 0, idle = 0, iowait = 0, irq = 0, softirq = 0, steal = 0;
    if (!(ifs >> cpu_label >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal)) {
        return 0.0;
    }
    const uint64_t idle_all = idle + iowait;
    const uint64_t total = user + nice + system + idle_all + irq + softirq + steal;

    std::lock_guard<std::mutex> lk(cpu_mtx_);
    double pct = 0.0;
    if (prev_total_jiffies_ > 0 && total > prev_total_jiffies_) {
        uint64_t total_d = total - prev_total_jiffies_;
        uint64_t idle_d = idle_all - prev_idle_jiffies_;
        pct = 100.0 * static_cast<double>(total_d - idle_d) / static_cast<double>(total_d);
    }
    prev_total_jiffies_ = total;
    prev_idle_jiffies_ = idle_all;
    return std::round(pct * 100.0) / 100.0;
}

void ProcessHostDriver::sampleMemStats(double& used_pct, int64_t& avail_mb) {
    std::ifstream ifs("/proc/meminfo");
    std::string key, unit;
    uint64_t val = 0;
    uint64_t mem_total_kb = 0;
    uint64_t mem_avail_kb = 0;
    while (ifs >> key >> val >> unit) {
        if (key == "MemTotal:") mem_total_kb = val;
        else if (key == "MemAvailable:") mem_avail_kb = val;
        if (mem_total_kb > 0 && mem_avail_kb > 0) break;
    }
    avail_mb = static_cast<int64_t>(mem_avail_kb / 1024);
    if (mem_total_kb > 0) {
        double pct = 100.0 * static_cast<double>(mem_total_kb - mem_avail_kb) / static_cast<double>(mem_total_kb);
        used_pct = std::round(pct * 100.0) / 100.0;
    } else {
        used_pct = 0.0;
    }
}

std::string ProcessHostDriver::inspectContainerState(const std::string& container_name) {
    if (!isValidIdentifier(container_name)) return "not_configured";
    auto [rc, out] = runShellCapture("docker inspect -f '{{.State.Status}}' " + container_name);
    if (rc != 0 || out.empty()) return "stopped";
    return out;
}

nlohmann::json ProcessHostDriver::collectHostMetrics() {
    double cpu_pct = sampleCpuPercent();
    double mem_pct = 0.0;
    int64_t avail_mb = 0;
    sampleMemStats(mem_pct, avail_mb);

    tree_.setAttributeValue(base_path_ + "/主机CPU占用率", cpu_pct);
    tree_.setAttributeValue(base_path_ + "/主机内存占用率", mem_pct);
    tree_.setAttributeValue(base_path_ + "/主机可用内存MB", avail_mb);

    std::string crms_state = "not_applicable";
    std::string redis_state = "not_applicable";
    if (!crms_container_.empty()) {
        crms_state = inspectContainerState(crms_container_);
        tree_.setAttributeValue(base_path_ + "/业务容器运行状态", crms_state);
    }
    if (!redis_container_.empty()) {
        redis_state = inspectContainerState(redis_container_);
        tree_.setAttributeValue(base_path_ + "/Redis容器运行状态", redis_state);
    }

    return {
        {"cpu_percent", cpu_pct},
        {"mem_percent", mem_pct},
        {"mem_avail_mb", avail_mb},
        {"crms_container_state", crms_state},
        {"redis_container_state", redis_state}
    };
}

void ProcessHostDriver::initialize() {
    // Prime CPU jiffies baseline
    sampleCpuPercent();
    double mem_pct = 0.0;
    int64_t avail_mb = 0;
    sampleMemStats(mem_pct, avail_mb);

    tree_.registerAttribute(base_path_ + "/节点类型", "String", cfg_.value("type", "RPI"), true);
    tree_.registerAttribute(base_path_ + "/节点职责", "String", cfg_.value("role", ""), true);
    tree_.registerAttribute(base_path_ + "/主机CPU占用率", "Double", 0.0, true);
    tree_.registerAttribute(base_path_ + "/主机内存占用率", "Double", mem_pct, true);
    tree_.registerAttribute(base_path_ + "/主机可用内存MB", "Int", avail_mb, true);

    if (!crms_container_.empty() && isValidIdentifier(crms_container_)) {
        tree_.registerAttribute(base_path_ + "/业务容器名称", "String", crms_container_, true);
        tree_.registerAttribute(base_path_ + "/业务容器运行状态", "String",
                                inspectContainerState(crms_container_), true);

        tree_.registerCommand(
            base_path_ + "/启动业务容器", {},
            [this](const nlohmann::json&) -> CommandResult {
                auto [rc, out] = runShellCapture("docker start " + crms_container_);
                std::string st = inspectContainerState(crms_container_);
                tree_.setAttributeValue(base_path_ + "/业务容器运行状态", st);
                return {rc == 0, rc == 0 ? ("已启动容器 " + crms_container_) : out, {{"state", st}}};
            },
            "启动当前节点对应的 CRMS 业务容器");

        tree_.registerCommand(
            base_path_ + "/停止业务容器", {},
            [this](const nlohmann::json&) -> CommandResult {
                auto [rc, out] = runShellCapture("docker stop -t 2 " + crms_container_);
                std::string st = inspectContainerState(crms_container_);
                tree_.setAttributeValue(base_path_ + "/业务容器运行状态", st);
                return {rc == 0, rc == 0 ? ("已停止容器 " + crms_container_) : out, {{"state", st}}};
            },
            "停止当前节点对应的 CRMS 业务容器");

        tree_.registerCommand(
            base_path_ + "/重启业务容器", {},
            [this](const nlohmann::json&) -> CommandResult {
                auto [rc, out] = runShellCapture("docker restart -t 2 " + crms_container_);
                std::string st = inspectContainerState(crms_container_);
                tree_.setAttributeValue(base_path_ + "/业务容器运行状态", st);
                return {rc == 0, rc == 0 ? ("已重启容器 " + crms_container_) : out, {{"state", st}}};
            },
            "重启当前节点对应的 CRMS 业务容器");
    }

    if (!redis_container_.empty() && isValidIdentifier(redis_container_)) {
        tree_.registerAttribute(base_path_ + "/Redis容器运行状态", "String",
                                inspectContainerState(redis_container_), true);

        tree_.registerCommand(
            base_path_ + "/清空节点Redis缓存", {},
            [this](const nlohmann::json&) -> CommandResult {
                auto [rc, out] = runShellCapture("docker exec " + redis_container_ + " redis-cli FLUSHALL");
                return {rc == 0, rc == 0 ? ("已清空 " + redis_container_ + " 缓存: " + out) : out, {{"output", out}}};
            },
            "在测试准备或清理阶段清空当前节点 Redis 容器缓存");
    }
}

}  // namespace thesis
