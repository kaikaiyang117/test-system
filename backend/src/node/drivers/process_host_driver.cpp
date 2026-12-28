#include "node/drivers/process_host_driver.hpp"
#include <signal.h>
#include <sys/types.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <vector>
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace fs = std::filesystem;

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

bool isReadableFile(const std::string& path) {
    if (path.empty()) return false;
    std::ifstream ifs(path);
    return ifs.good();
}

std::string shellQuote(const std::string& s) {
    std::string q = "'";
    for (char c : s) {
        if (c == '\'') q += "'\\''";
        else q += c;
    }
    q += "'";
    return q;
}

std::string base64Encode(const std::string& in) {
    static constexpr char kTable[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((in.size() + 2) / 3) * 4);
    std::size_t i = 0;
    while (i + 3 <= in.size()) {
        const uint32_t n = (static_cast<uint32_t>(static_cast<unsigned char>(in[i])) << 16) |
                           (static_cast<uint32_t>(static_cast<unsigned char>(in[i + 1])) << 8) |
                           static_cast<uint32_t>(static_cast<unsigned char>(in[i + 2]));
        out.push_back(kTable[(n >> 18) & 0x3F]);
        out.push_back(kTable[(n >> 12) & 0x3F]);
        out.push_back(kTable[(n >> 6) & 0x3F]);
        out.push_back(kTable[n & 0x3F]);
        i += 3;
    }
    const std::size_t rem = in.size() - i;
    if (rem == 1) {
        const uint32_t n = static_cast<uint32_t>(static_cast<unsigned char>(in[i])) << 16;
        out.push_back(kTable[(n >> 18) & 0x3F]);
        out.push_back(kTable[(n >> 12) & 0x3F]);
        out.push_back('=');
        out.push_back('=');
    } else if (rem == 2) {
        const uint32_t n = (static_cast<uint32_t>(static_cast<unsigned char>(in[i])) << 16) |
                           (static_cast<uint32_t>(static_cast<unsigned char>(in[i + 1])) << 8);
        out.push_back(kTable[(n >> 18) & 0x3F]);
        out.push_back(kTable[(n >> 12) & 0x3F]);
        out.push_back(kTable[(n >> 6) & 0x3F]);
        out.push_back('=');
    }
    return out;
}

bool parseDockerMemToMb(const std::string& raw, double& out_mb) {
    std::string s = trimStr(raw);
    auto slash = s.find('/');
    if (slash != std::string::npos) {
        s = trimStr(s.substr(0, slash));
    }
    if (s.empty()) return false;

    std::size_t idx = 0;
    double val = 0.0;
    try {
        val = std::stod(s, &idx);
    } catch (...) {
        return false;
    }
    std::string unit = trimStr(s.substr(idx));
    if (unit == "GiB" || unit == "G") {
        out_mb = val * 1024.0;
    } else if (unit == "GB") {
        out_mb = val * (1000.0 * 1000.0 * 1000.0) / (1024.0 * 1024.0);
    } else if (unit == "MiB" || unit == "M" || unit.empty()) {
        out_mb = val;
    } else if (unit == "MB") {
        out_mb = val * (1000.0 * 1000.0) / (1024.0 * 1024.0);
    } else if (unit == "KiB" || unit == "K") {
        out_mb = val / 1024.0;
    } else if (unit == "kB" || unit == "KB") {
        out_mb = val * 1000.0 / (1024.0 * 1024.0);
    } else if (unit == "B") {
        out_mb = val / (1024.0 * 1024.0);
    } else {
        return false;
    }
    out_mb = std::round(out_mb * 100.0) / 100.0;
    return true;
}

bool isProcessAliveNotZombie(int64_t pid) {
    if (pid <= 0) return false;
    std::ifstream ifs("/proc/" + std::to_string(pid) + "/stat");
    if (!ifs.is_open()) return false;
    std::string line;
    if (!std::getline(ifs, line)) return false;
    auto rp = line.rfind(')');
    if (rp == std::string::npos || rp + 2 >= line.size()) return false;
    char state = line[rp + 2];
    return state != 'Z' && state != 'X';
}

std::string readProcCmdline(int64_t pid) {
    std::ifstream ifs("/proc/" + std::to_string(pid) + "/cmdline", std::ios::binary);
    if (!ifs.is_open()) return "";
    std::string raw((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    for (char& c : raw) {
        if (c == '\0') c = ' ';
    }
    return trimStr(raw);
}

int64_t parseFirstPositiveInt64(const std::string& raw) {
    std::istringstream iss(raw);
    std::string line;
    while (std::getline(iss, line)) {
        std::string s = trimStr(line);
        if (s.empty()) continue;
        try {
            std::size_t idx = 0;
            int64_t val = std::stoll(s, &idx);
            if (idx == s.size() && val > 0) {
                return val;
            }
        } catch (...) {
        }
    }
    return 0;
}

int64_t findHostPidByCmdlineMatch(const std::string& match_pattern) {
    if (match_pattern.empty()) return 0;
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
        std::string cmdline = readProcCmdline(pid);
        if (cmdline.empty()) continue;
        if (cmdline.find("test_node") != std::string::npos ||
            cmdline.find("test_center") != std::string::npos) {
            continue;
        }
        if (cmdline.find(match_pattern) != std::string::npos && isProcessAliveNotZombie(pid)) {
            return pid;
        }
    }
    return 0;
}

}  // namespace

ProcessHostDriver::ProcessHostDriver(nlohmann::json node_config, ResourceTree& tree)
    : cfg_(std::move(node_config)), tree_(tree) {
    node_name_ = cfg_.value("name", "node");
    const bool is_sim = (cfg_.value("type", "") == "SIM");
    base_path_ = is_sim
        ? ("/root/" + node_name_ + "/测试站组件/宿主运行状态")
        : ("/root/" + node_name_ + "/被测软件/宿主与进程状态");
    cmd_base_path_ = "/root/" + node_name_ + "/测试站组件/软件运行控制";

    const bool has_legacy_crms_key = cfg_.contains("crms_container") && cfg_["crms_container"].is_string();
    const std::string legacy_crms = cfg_.value("crms_container", "");
    const bool has_legacy_redis_key = cfg_.contains("redis_container") && cfg_["redis_container"].is_string();
    const std::string legacy_redis = cfg_.value("redis_container", "");

    if (cfg_.contains("runtime") && cfg_["runtime"].is_object()) {
        const auto& rt = cfg_["runtime"];
        const std::string mode_str = rt.value("mode", "docker");
        if (mode_str == "systemd") {
            unit_name_ = rt.value("unit_name", "");
            if (!unit_name_.empty() && isValidIdentifier(unit_name_)) {
                runtime_mode_ = RuntimeMode::Systemd;
            }
        } else if (mode_str == "process") {
            pid_file_ = rt.value("pid_file", "");
            process_match_ = rt.value("process_match", "");
            start_cmd_ = rt.value("start_cmd", "");
            stop_cmd_ = rt.value("stop_cmd", "");
            restart_cmd_ = rt.value("restart_cmd", "");
            workdir_ = rt.value("workdir", "");
            if (!pid_file_.empty() || !process_match_.empty() || !start_cmd_.empty()) {
                runtime_mode_ = RuntimeMode::Process;
            }
        } else {
            // docker mode (respect explicit empty legacy override for sandboxed tests)
            crms_container_ = has_legacy_crms_key
                ? legacy_crms
                : rt.value("container", rt.value("container_name", ""));
            redis_container_ = has_legacy_redis_key ? legacy_redis : rt.value("aux_container", "");
            if (!crms_container_.empty() && isValidIdentifier(crms_container_)) {
                runtime_mode_ = RuntimeMode::Docker;
            }
        }
    } else {
        crms_container_ = legacy_crms;
        redis_container_ = legacy_redis;
        if (!crms_container_.empty() && isValidIdentifier(crms_container_)) {
            runtime_mode_ = RuntimeMode::Docker;
        }
    }

    core_process_match_ = cfg_.value("core_process_match", "");
    if (core_process_match_.empty() && cfg_.contains("runtime") && cfg_["runtime"].is_object()) {
        core_process_match_ = cfg_["runtime"].value("core_process_match", "");
    }

    nlohmann::json aux = nlohmann::json::object();
    if (cfg_.contains("auxiliary_service") && cfg_["auxiliary_service"].is_object()) {
        aux = cfg_["auxiliary_service"];
    } else if (cfg_.contains("runtime") && cfg_["runtime"].is_object() &&
               cfg_["runtime"].contains("auxiliary_service") && cfg_["runtime"]["auxiliary_service"].is_object()) {
        aux = cfg_["runtime"]["auxiliary_service"];
    }
    aux_label_ = aux.value("label", "附属服务");
    aux_process_match_ = aux.value("process_match", "");
    aux_restart_cmd_ = aux.value("restart_cmd", "");
    has_aux_service_ = (!aux_process_match_.empty() || !aux_restart_cmd_.empty());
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

std::string ProcessHostDriver::inspectContainerState(const std::string& container_name) const {
    if (!isValidIdentifier(container_name)) return "not_configured";
    auto [rc, out] = runShellCapture("docker inspect -f '{{.State.Status}}' " + container_name);
    if (rc != 0 || out.empty()) return "stopped";
    return out;
}

int64_t ProcessHostDriver::resolveProcessPidLocked() const {
    if (runtime_mode_ == RuntimeMode::Systemd) {
        if (!isValidIdentifier(unit_name_)) return 0;
        auto [rc, out] = runShellCapture("systemctl show -p MainPID --value " + shellQuote(unit_name_));
        if (rc == 0 && !out.empty()) {
            try {
                int64_t p = std::stoll(trimStr(out));
                if (isProcessAliveNotZombie(p)) return p;
            } catch (...) {
            }
        }
        return 0;
    }

    if (runtime_mode_ == RuntimeMode::Process) {
        if (!pid_file_.empty() && isReadableFile(pid_file_)) {
            std::ifstream pifs(pid_file_);
            int64_t pid = 0;
            if ((pifs >> pid) && isProcessAliveNotZombie(pid)) {
                if (process_match_.empty() || readProcCmdline(pid).find(process_match_) != std::string::npos) {
                    return pid;
                }
            }
        }
        if (!process_match_.empty()) {
            return findHostPidByCmdlineMatch(process_match_);
        }
    }
    return 0;
}

int64_t ProcessHostDriver::queryCoreProcessPid() const {
    if (runtime_mode_ == RuntimeMode::Docker) {
        if (!isValidIdentifier(crms_container_)) return 0;
        if (!core_process_match_.empty()) {
            auto [rc, out] = runShellCapture(
                "docker exec " + crms_container_ + " pgrep -f " + shellQuote(core_process_match_));
            if (rc == 0 && !out.empty()) {
                return parseFirstPositiveInt64(out);
            }
            return 0;
        }
        auto [rc, out] = runShellCapture("docker inspect -f '{{.State.Pid}}' " + crms_container_);
        if (rc == 0 && !out.empty()) {
            return parseFirstPositiveInt64(out);
        }
        return 0;
    }
    if (runtime_mode_ == RuntimeMode::Process || runtime_mode_ == RuntimeMode::Systemd) {
        if (runtime_mode_ == RuntimeMode::Process && !core_process_match_.empty() &&
            core_process_match_ != process_match_) {
            int64_t matched = findHostPidByCmdlineMatch(core_process_match_);
            if (matched > 0) return matched;
        }
        int64_t pid = 0;
        {
            std::lock_guard<std::mutex> lk(container_mtx_);
            (void)inspectRuntimeStateLocked(&pid);
        }
        return pid > 0 ? pid : 0;
    }
    if (!core_process_match_.empty()) {
        return findHostPidByCmdlineMatch(core_process_match_);
    }
    return 0;
}

int64_t ProcessHostDriver::queryAuxProcessPid() const {
    if (aux_process_match_.empty()) return 0;
    if (runtime_mode_ == RuntimeMode::Docker) {
        if (!isValidIdentifier(crms_container_)) return 0;
        auto [rc, out] = runShellCapture(
            "docker exec " + crms_container_ + " pgrep -f " + shellQuote(aux_process_match_));
        if (rc == 0 && !out.empty()) {
            return parseFirstPositiveInt64(out);
        }
        return 0;
    }
    return findHostPidByCmdlineMatch(aux_process_match_);
}

int64_t ProcessHostDriver::getCoreProcessPidThrottled(int64_t min_interval_ms) {
    const int64_t now_ms = nowSteadyMs();
    {
        std::lock_guard<std::mutex> lk(pid_query_mtx_);
        if (min_interval_ms > 0 && last_core_pid_query_ms_ > 0 &&
            (now_ms - last_core_pid_query_ms_) < min_interval_ms) {
            return cached_core_pid_;
        }
    }
    const int64_t fresh_pid = queryCoreProcessPid();
    {
        std::lock_guard<std::mutex> lk(pid_query_mtx_);
        cached_core_pid_ = fresh_pid;
        last_core_pid_query_ms_ = nowSteadyMs();
    }
    return fresh_pid;
}

int64_t ProcessHostDriver::getAuxProcessPidThrottled(int64_t min_interval_ms) {
    const int64_t now_ms = nowSteadyMs();
    {
        std::lock_guard<std::mutex> lk(pid_query_mtx_);
        if (min_interval_ms > 0 && last_aux_pid_query_ms_ > 0 &&
            (now_ms - last_aux_pid_query_ms_) < min_interval_ms) {
            return cached_aux_pid_;
        }
    }
    const int64_t fresh_pid = queryAuxProcessPid();
    {
        std::lock_guard<std::mutex> lk(pid_query_mtx_);
        cached_aux_pid_ = fresh_pid;
        last_aux_pid_query_ms_ = nowSteadyMs();
    }
    return fresh_pid;
}

std::string ProcessHostDriver::inspectRuntimeStateLocked(int64_t* out_pid) const {
    if (runtime_mode_ == RuntimeMode::Docker) {
        return inspectContainerState(crms_container_);
    }
    if (runtime_mode_ == RuntimeMode::Systemd) {
        if (!isValidIdentifier(unit_name_)) return "not_configured";
        auto [rc, out] = runShellCapture("systemctl is-active " + shellQuote(unit_name_));
        int64_t pid = resolveProcessPidLocked();
        if (out_pid) *out_pid = pid;
        if (rc == 0 && trimStr(out) == "active") return "running";
        return "stopped";
    }
    if (runtime_mode_ == RuntimeMode::Process) {
        int64_t pid = resolveProcessPidLocked();
        if (out_pid) *out_pid = pid;
        if (pid > 0) {
            std::ifstream ifs("/proc/" + std::to_string(pid) + "/stat");
            std::string line;
            if (std::getline(ifs, line)) {
                auto rp = line.rfind(')');
                if (rp != std::string::npos && rp + 2 < line.size() && line[rp + 2] == 'T') {
                    return "paused";
                }
            }
            return "running";
        }
        return "stopped";
    }
    return "not_applicable";
}

void ProcessHostDriver::invalidateContainerCacheLocked() {
    cached_container_pid_ = 0;
    cached_container_id_.clear();
    pid_proc_visible_ = false;
    cgroup_mode_ = CgroupMode::Unknown;
    cgroup_cpu_file_.clear();
    cgroup_mem_file_.clear();
    prev_container_cpu_us_ = 0;
    prev_container_wall_us_ = 0;
    last_pid_lookup_ms_ = 0;
}

void ProcessHostDriver::invalidateContainerCache() {
    std::lock_guard<std::mutex> lk(container_mtx_);
    invalidateContainerCacheLocked();
}

bool ProcessHostDriver::resolvePidCgroupLocked(int64_t new_pid, const std::string& cid_str) {
    std::string chosen_cpu_file;
    std::string chosen_mem_file;
    CgroupMode chosen_mode = CgroupMode::Unknown;

    auto tryV2Dir = [&](const std::string& dir) -> bool {
        if (dir.empty() || dir == "/sys/fs/cgroup" || dir == "/sys/fs/cgroup/") return false;
        std::string cf = dir + "/cpu.stat";
        std::string mf = dir + "/memory.current";
        if (isReadableFile(cf) && isReadableFile(mf)) {
            chosen_mode = CgroupMode::V2;
            chosen_cpu_file = std::move(cf);
            chosen_mem_file = std::move(mf);
            return true;
        }
        return false;
    };

    auto tryV1Rel = [&](const std::string& cpu_rel, const std::string& mem_rel) -> bool {
        if (cpu_rel.empty() || cpu_rel == "/" || mem_rel.empty() || mem_rel == "/") return false;
        std::vector<std::string> cpu_candidates = {
            "/sys/fs/cgroup/cpuacct" + cpu_rel + "/cpuacct.usage",
            "/sys/fs/cgroup/cpu,cpuacct" + cpu_rel + "/cpuacct.usage"
        };
        std::string mf = "/sys/fs/cgroup/memory" + mem_rel + "/memory.usage_in_bytes";
        if (!isReadableFile(mf)) return false;
        for (const auto& cf : cpu_candidates) {
            if (isReadableFile(cf)) {
                chosen_mode = CgroupMode::V1;
                chosen_cpu_file = cf;
                chosen_mem_file = mf;
                return true;
            }
        }
        return false;
    };

    const std::string proc_cg_path = "/proc/" + std::to_string(new_pid) + "/cgroup";
    bool proc_visible = isReadableFile(proc_cg_path);
    if (proc_visible) {
        std::ifstream cg_ifs(proc_cg_path);
        std::string line;
        std::string v2_rel;
        std::string v1_cpu_rel;
        std::string v1_mem_rel;

        while (std::getline(cg_ifs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto c1 = line.find(':');
            if (c1 == std::string::npos) continue;
            auto c2 = line.find(':', c1 + 1);
            if (c2 == std::string::npos) continue;

            std::string hid = line.substr(0, c1);
            std::string ctrls = line.substr(c1 + 1, c2 - c1 - 1);
            std::string rel = line.substr(c2 + 1);
            if (!rel.empty() && rel.front() != '/') rel = "/" + rel;

            if (hid == "0" && ctrls.empty()) {
                v2_rel = rel;
            } else if (!ctrls.empty()) {
                std::stringstream ss(ctrls);
                std::string tok;
                while (std::getline(ss, tok, ',')) {
                    if (tok == "cpuacct") v1_cpu_rel = rel;
                    else if (tok == "memory") v1_mem_rel = rel;
                }
            }
        }

        if (!v2_rel.empty() && v2_rel != "/") {
            if (!tryV2Dir("/sys/fs/cgroup" + v2_rel)) {
                tryV2Dir("/sys/fs/cgroup/unified" + v2_rel);
            }
        }
        if (chosen_mode == CgroupMode::Unknown && !v1_cpu_rel.empty() && !v1_mem_rel.empty()) {
            tryV1Rel(v1_cpu_rel, v1_mem_rel);
        }
    }

    if (chosen_mode == CgroupMode::Unknown && !cid_str.empty()) {
        const std::string systemd_rel = "/system.slice/docker-" + cid_str + ".scope";
        const std::string docker_rel = "/docker/" + cid_str;
        if (!tryV2Dir("/sys/fs/cgroup" + systemd_rel) &&
            !tryV2Dir("/sys/fs/cgroup" + docker_rel) &&
            !tryV1Rel(systemd_rel, systemd_rel)) {
            tryV1Rel(docker_rel, docker_rel);
        }
    }

    if (new_pid != cached_container_pid_ || cid_str != cached_container_id_) {
        prev_container_cpu_us_ = 0;
        prev_container_wall_us_ = 0;
    }

    cached_container_pid_ = new_pid;
    cached_container_id_ = cid_str;
    pid_proc_visible_ = proc_visible;

    if (chosen_mode == CgroupMode::V2 || chosen_mode == CgroupMode::V1) {
        cgroup_mode_ = chosen_mode;
        cgroup_cpu_file_ = std::move(chosen_cpu_file);
        cgroup_mem_file_ = std::move(chosen_mem_file);
        return true;
    }
    return false;
}

bool ProcessHostDriver::resolveContainerCgroupLocked() {
    if (runtime_mode_ == RuntimeMode::Systemd || runtime_mode_ == RuntimeMode::Process) {
        if (cached_container_pid_ > 0 && isProcessAliveNotZombie(cached_container_pid_)) {
            if (cgroup_mode_ == CgroupMode::ProcPid) return true;
            if ((cgroup_mode_ == CgroupMode::V2 || cgroup_mode_ == CgroupMode::V1) &&
                isReadableFile(cgroup_cpu_file_) && isReadableFile(cgroup_mem_file_)) {
                return true;
            }
        }
        const int64_t now_ms = nowSteadyMs();
        if (last_pid_lookup_ms_ > 0 && (now_ms - last_pid_lookup_ms_) < 1000) {
            return cached_container_pid_ > 0 && cgroup_mode_ != CgroupMode::Unknown;
        }
        last_pid_lookup_ms_ = now_ms;

        int64_t new_pid = resolveProcessPidLocked();
        if (new_pid <= 0) {
            invalidateContainerCacheLocked();
            cached_container_cpu_pct_ = 0.0;
            cached_container_mem_mb_ = 0.0;
            return false;
        }
        if (runtime_mode_ == RuntimeMode::Systemd && resolvePidCgroupLocked(new_pid, "")) {
            return true;
        }
        if (new_pid != cached_container_pid_) {
            prev_container_cpu_us_ = 0;
            prev_container_wall_us_ = 0;
        }
        cached_container_pid_ = new_pid;
        pid_proc_visible_ = true;
        cgroup_mode_ = CgroupMode::ProcPid;
        return true;
    }

    if (runtime_mode_ != RuntimeMode::Docker || !isValidIdentifier(crms_container_)) return false;

    if (cached_container_pid_ > 0 &&
        (cgroup_mode_ == CgroupMode::V2 || cgroup_mode_ == CgroupMode::V1)) {
        std::error_code ec1, ec2, ec3;
        bool pid_ok = !pid_proc_visible_ ||
                      fs::exists("/proc/" + std::to_string(cached_container_pid_), ec1);
        if (pid_ok &&
            fs::exists(cgroup_cpu_file_, ec2) &&
            fs::exists(cgroup_mem_file_, ec3)) {
            return true;
        }
        cached_container_pid_ = 0;
        cgroup_mode_ = CgroupMode::Unknown;
        cgroup_cpu_file_.clear();
        cgroup_mem_file_.clear();
    }

    if (cached_container_pid_ > 0 && cgroup_mode_ == CgroupMode::DockerStatsFallback) {
        std::error_code ec;
        if (!pid_proc_visible_ || fs::exists("/proc/" + std::to_string(cached_container_pid_), ec)) {
            return false;
        }
        cached_container_pid_ = 0;
        cgroup_mode_ = CgroupMode::Unknown;
    }

    const int64_t now_ms = nowSteadyMs();
    if (last_pid_lookup_ms_ > 0 && (now_ms - last_pid_lookup_ms_) < 2000) {
        return false;
    }
    last_pid_lookup_ms_ = now_ms;

    auto [rc, out] = runShellCapture("docker inspect -f '{{.State.Pid}}|{{.Id}}' " + crms_container_);
    if (rc != 0 || out.empty()) {
        cached_container_pid_ = 0;
        cgroup_mode_ = CgroupMode::Unknown;
        cached_container_cpu_pct_ = 0.0;
        cached_container_mem_mb_ = 0.0;
        return false;
    }

    auto bar = out.find('|');
    std::string pid_str = trimStr(bar == std::string::npos ? out : out.substr(0, bar));
    std::string cid_str = trimStr(bar == std::string::npos ? "" : out.substr(bar + 1));

    int64_t new_pid = 0;
    try {
        new_pid = std::stoll(pid_str);
    } catch (...) {
        new_pid = 0;
    }
    if (new_pid <= 0) {
        cached_container_pid_ = 0;
        cgroup_mode_ = CgroupMode::Unknown;
        cached_container_cpu_pct_ = 0.0;
        cached_container_mem_mb_ = 0.0;
        return false;
    }

    if (resolvePidCgroupLocked(new_pid, cid_str)) {
        LOG_INFO("ProcessHostDriver:" + node_name_,
                 std::string("容器独立资源监控已绑定 cgroup ") +
                 (cgroup_mode_ == CgroupMode::V2 ? "v2" : "v1") + ": container=" + crms_container_ +
                 ", pid=" + std::to_string(cached_container_pid_) + ", cpu=" + cgroup_cpu_file_);
        return true;
    }

    cgroup_mode_ = CgroupMode::DockerStatsFallback;
    LOG_WARN("ProcessHostDriver:" + node_name_,
             "cgroup 文件不可直读，回退至节流 docker stats 模式: " + crms_container_);
    return false;
}

bool ProcessHostDriver::readCgroupMetricsLocked(uint64_t& out_cpu_us, uint64_t& out_mem_bytes) {
    if (cgroup_mode_ == CgroupMode::ProcPid) {
        return readProcPidMetricsLocked(cached_container_pid_, out_cpu_us, out_mem_bytes);
    }

    bool cpu_ok = false;
    bool mem_ok = false;

    if (cgroup_mode_ == CgroupMode::V2) {
        std::ifstream cpu_ifs(cgroup_cpu_file_);
        std::string line;
        while (std::getline(cpu_ifs, line)) {
            std::istringstream iss(line);
            std::string key;
            uint64_t val = 0;
            if ((iss >> key >> val) && key == "usage_usec") {
                out_cpu_us = val;
                cpu_ok = true;
                break;
            }
        }
        std::ifstream mem_ifs(cgroup_mem_file_);
        uint64_t mem_b = 0;
        if (mem_ifs >> mem_b) {
            out_mem_bytes = mem_b;
            mem_ok = true;
        }
    } else if (cgroup_mode_ == CgroupMode::V1) {
        std::ifstream cpu_ifs(cgroup_cpu_file_);
        uint64_t cpu_ns = 0;
        if (cpu_ifs >> cpu_ns) {
            out_cpu_us = cpu_ns / 1000ULL;
            cpu_ok = true;
        }
        std::ifstream mem_ifs(cgroup_mem_file_);
        uint64_t mem_b = 0;
        if (mem_ifs >> mem_b) {
            out_mem_bytes = mem_b;
            mem_ok = true;
        }
    }

    if (!cpu_ok || !mem_ok) {
        cached_container_pid_ = 0;
        cgroup_mode_ = CgroupMode::Unknown;
        cgroup_cpu_file_.clear();
        cgroup_mem_file_.clear();
        return false;
    }
    return true;
}

bool ProcessHostDriver::readProcPidMetricsLocked(int64_t pid, uint64_t& out_cpu_us, uint64_t& out_mem_bytes) {
    if (pid <= 0) return false;
    std::ifstream stat_ifs("/proc/" + std::to_string(pid) + "/stat");
    std::string stat_line;
    if (!std::getline(stat_ifs, stat_line)) return false;
    auto rp = stat_line.rfind(')');
    if (rp == std::string::npos || rp + 2 >= stat_line.size()) return false;

    std::istringstream iss(stat_line.substr(rp + 2));
    std::vector<std::string> fields;
    std::string tok;
    while (iss >> tok) fields.push_back(tok);
    // After ')': [0]=state, [11]=utime, [12]=stime, [13]=cutime, [14]=cstime
    if (fields.size() <= 14) return false;
    uint64_t utime = 0, stime = 0, cutime = 0, cstime = 0;
    try {
        utime = std::stoull(fields[11]);
        stime = std::stoull(fields[12]);
        cutime = std::stoull(fields[13]);
        cstime = std::stoull(fields[14]);
    } catch (...) {
        return false;
    }
    long clk_tck = ::sysconf(_SC_CLK_TCK);
    if (clk_tck <= 0) clk_tck = 100;
    out_cpu_us = ((utime + stime + cutime + cstime) * 1000000ULL) / static_cast<uint64_t>(clk_tck);

    uint64_t rss_kb = 0;
    std::ifstream status_ifs("/proc/" + std::to_string(pid) + "/status");
    std::string sline;
    while (std::getline(status_ifs, sline)) {
        if (sline.rfind("VmRSS:", 0) == 0) {
            std::istringstream siss(sline.substr(6));
            siss >> rss_kb;
            break;
        }
    }
    if (rss_kb == 0) {
        std::ifstream statm_ifs("/proc/" + std::to_string(pid) + "/statm");
        uint64_t total_pages = 0, rss_pages = 0;
        if (statm_ifs >> total_pages >> rss_pages) {
            long page_sz = ::sysconf(_SC_PAGESIZE);
            if (page_sz <= 0) page_sz = 4096;
            out_mem_bytes = rss_pages * static_cast<uint64_t>(page_sz);
            return true;
        }
    }
    out_mem_bytes = rss_kb * 1024ULL;
    return true;
}

bool ProcessHostDriver::fallbackDockerStatsLocked() {
    if (!isValidIdentifier(crms_container_)) return false;
    const int64_t now_ms = nowSteadyMs();
    if (last_docker_stats_ms_ > 0 && (now_ms - last_docker_stats_ms_) < 2000) {
        return true;
    }
    last_docker_stats_ms_ = now_ms;

    auto [rc, out] = runShellCapture(
        "docker stats --no-stream --format '{{.CPUPerc}}|{{.MemUsage}}' " + crms_container_);
    if (rc != 0 || out.empty()) return false;

    auto bar = out.find('|');
    if (bar == std::string::npos) return false;

    std::string cpu_str = trimStr(out.substr(0, bar));
    if (!cpu_str.empty() && cpu_str.back() == '%') cpu_str.pop_back();
    std::string mem_str = trimStr(out.substr(bar + 1));

    try {
        double cpu_val = std::stod(cpu_str);
        cached_container_cpu_pct_ = std::round(std::max(0.0, cpu_val) * 100.0) / 100.0;
    } catch (...) {
        return false;
    }

    double mem_mb = 0.0;
    if (parseDockerMemToMb(mem_str, mem_mb)) {
        cached_container_mem_mb_ = std::max(0.0, mem_mb);
    }
    return true;
}

void ProcessHostDriver::refreshContainerMetrics(int64_t min_interval_ms) {
    if (runtime_mode_ == RuntimeMode::None) return;

    std::lock_guard<std::mutex> lk(container_mtx_);
    const int64_t now_ms = nowSteadyMs();
    if (min_interval_ms > 0 && last_container_sample_ms_ > 0 &&
        (now_ms - last_container_sample_ms_) < min_interval_ms) {
        return;
    }

    if (resolveContainerCgroupLocked()) {
        uint64_t cur_cpu_us = 0;
        uint64_t mem_bytes = 0;
        if (readCgroupMetricsLocked(cur_cpu_us, mem_bytes)) {
            const int64_t now_wall_us = nowSteadyUs();
            cached_container_mem_mb_ =
                std::round((static_cast<double>(mem_bytes) / (1024.0 * 1024.0)) * 100.0) / 100.0;

            if (prev_container_wall_us_ > 0 &&
                now_wall_us > prev_container_wall_us_ &&
                cur_cpu_us >= prev_container_cpu_us_) {
                const uint64_t delta_cpu_us = cur_cpu_us - prev_container_cpu_us_;
                const uint64_t delta_wall_us = static_cast<uint64_t>(now_wall_us - prev_container_wall_us_);
                if (delta_wall_us >= 1000) {
                    const double raw_pct =
                        100.0 * static_cast<double>(delta_cpu_us) / static_cast<double>(delta_wall_us);
                    cached_container_cpu_pct_ = std::round(std::max(0.0, raw_pct) * 100.0) / 100.0;
                    prev_container_cpu_us_ = cur_cpu_us;
                    prev_container_wall_us_ = now_wall_us;
                }
            } else {
                prev_container_cpu_us_ = cur_cpu_us;
                prev_container_wall_us_ = now_wall_us;
            }
            last_container_sample_ms_ = now_ms;
            return;
        }
    }

    if (cgroup_mode_ == CgroupMode::DockerStatsFallback && cached_container_pid_ > 0) {
        fallbackDockerStatsLocked();
    } else {
        cached_container_cpu_pct_ = 0.0;
        cached_container_mem_mb_ = 0.0;
    }
    last_container_sample_ms_ = now_ms;
}

nlohmann::json ProcessHostDriver::collectHostMetrics() {
    double cpu_pct = sampleCpuPercent();
    double mem_pct = 0.0;
    int64_t avail_mb = 0;
    sampleMemStats(mem_pct, avail_mb);

    tree_.setAttributeValue(base_path_ + "/主机CPU占用率", cpu_pct);
    tree_.setAttributeValue(base_path_ + "/主机内存占用率", mem_pct);
    tree_.setAttributeValue(base_path_ + "/主机可用内存MB", avail_mb);

    std::string proc_state = "not_applicable";
    std::string redis_state = "not_applicable";
    double proc_cpu_pct = 0.0;
    double proc_mem_mb = 0.0;

    if (runtime_mode_ != RuntimeMode::None) {
        {
            std::lock_guard<std::mutex> lk(container_mtx_);
            proc_state = inspectRuntimeStateLocked();
        }
        if (proc_state == "running" || proc_state == "paused") {
            refreshContainerMetrics(250);
            std::lock_guard<std::mutex> lk(container_mtx_);
            proc_cpu_pct = cached_container_cpu_pct_;
            proc_mem_mb = cached_container_mem_mb_;
        } else {
            std::lock_guard<std::mutex> lk(container_mtx_);
            invalidateContainerCacheLocked();
            cached_container_cpu_pct_ = 0.0;
            cached_container_mem_mb_ = 0.0;
        }
        tree_.setAttributeValue(base_path_ + "/业务进程状态", proc_state);
        tree_.setAttributeValue(base_path_ + "/业务容器运行状态", proc_state);
        tree_.setAttributeValue(base_path_ + "/业务容器CPU占用率", proc_cpu_pct);
        tree_.setAttributeValue(base_path_ + "/业务容器内存占用MB", proc_mem_mb);
        if (runtime_mode_ != RuntimeMode::Docker) {
            tree_.setAttributeValue(base_path_ + "/业务进程CPU占用率", proc_cpu_pct);
            tree_.setAttributeValue(base_path_ + "/业务进程内存占用MB", proc_mem_mb);
        }
    }

    if (runtime_mode_ == RuntimeMode::Docker && !redis_container_.empty() && isValidIdentifier(redis_container_)) {
        redis_state = inspectContainerState(redis_container_);
        tree_.setAttributeValue(base_path_ + "/Redis容器运行状态", redis_state);
    }

    const int64_t core_pid = getCoreProcessPidThrottled(4500);
    tree_.setAttributeValue(base_path_ + "/核心宿主进程PID", core_pid);
    if (has_aux_service_) {
        const int64_t aux_pid = getAuxProcessPidThrottled(4500);
        tree_.setAttributeValue(base_path_ + "/外围附属服务PID", aux_pid);
    }

    std::string mode_label = "none";
    if (runtime_mode_ == RuntimeMode::Docker) mode_label = "docker";
    else if (runtime_mode_ == RuntimeMode::Systemd) mode_label = "systemd";
    else if (runtime_mode_ == RuntimeMode::Process) mode_label = "process";

    return {
        {"runtime_mode", mode_label},
        {"cpu_percent", cpu_pct},
        {"mem_percent", mem_pct},
        {"mem_avail_mb", avail_mb},
        {"container_cpu_percent", proc_cpu_pct},
        {"container_mem_mb", proc_mem_mb},
        {"process_cpu_percent", proc_cpu_pct},
        {"process_mem_mb", proc_mem_mb},
        {"process_state", proc_state},
        {"crms_container_state", proc_state},
        {"redis_container_state", redis_state}
    };
}

void ProcessHostDriver::initialize() {
    sampleCpuPercent();
    double mem_pct = 0.0;
    int64_t avail_mb = 0;
    sampleMemStats(mem_pct, avail_mb);

    tree_.registerAttribute(base_path_ + "/节点类型", "String", cfg_.value("type", "RPI"), true);
    tree_.registerAttribute(base_path_ + "/节点职责", "String", cfg_.value("role", ""), true);
    tree_.registerAttribute(base_path_ + "/主机CPU占用率", "Double", 0.0, true);
    tree_.registerAttribute(base_path_ + "/主机内存占用率", "Double", mem_pct, true);
    tree_.registerAttribute(base_path_ + "/主机可用内存MB", "Int", avail_mb, true);

    if (runtime_mode_ == RuntimeMode::Docker) {
        refreshContainerMetrics(0);
        const std::string init_state = inspectContainerState(crms_container_);
        refreshContainerMetrics(0);

        double init_cont_cpu = 0.0;
        double init_cont_mem = 0.0;
        {
            std::lock_guard<std::mutex> lk(container_mtx_);
            init_cont_cpu = cached_container_cpu_pct_;
            init_cont_mem = cached_container_mem_mb_;
        }

        tree_.registerAttribute(base_path_ + "/业务容器名称", "String", crms_container_, true);
        tree_.registerAttribute(base_path_ + "/业务容器运行状态", "String", init_state, true);
        tree_.registerAttribute(base_path_ + "/业务进程状态", "String", init_state, true);

        tree_.registerAttribute(
            base_path_ + "/业务容器CPU占用率", "Double", init_cont_cpu, true,
            [this]() -> nlohmann::json {
                refreshContainerMetrics(250);
                std::lock_guard<std::mutex> lk(container_mtx_);
                return cached_container_cpu_pct_;
            });

        tree_.registerAttribute(
            base_path_ + "/业务容器内存占用MB", "Double", init_cont_mem, true,
            [this]() -> nlohmann::json {
                refreshContainerMetrics(250);
                std::lock_guard<std::mutex> lk(container_mtx_);
                return cached_container_mem_mb_;
            });

        tree_.registerCommand(
            cmd_base_path_ + "/启动业务容器", {},
            [this](const nlohmann::json&) -> CommandResult {
                auto [rc, out] = runShellCapture("docker start " + crms_container_);
                invalidateContainerCache();
                std::string st = inspectContainerState(crms_container_);
                tree_.setAttributeValue(base_path_ + "/业务容器运行状态", st);
                tree_.setAttributeValue(base_path_ + "/业务进程状态", st);
                refreshContainerMetrics(0);
                return {rc == 0, rc == 0 ? ("已启动容器 " + crms_container_) : out, {{"state", st}}};
            },
            "启动当前节点对应的业务容器", {base_path_}, 30000, "idempotent");

        tree_.registerCommand(
            cmd_base_path_ + "/停止业务容器", {},
            [this](const nlohmann::json&) -> CommandResult {
                auto [rc, out] = runShellCapture("docker stop -t 2 " + crms_container_);
                invalidateContainerCache();
                std::string st = inspectContainerState(crms_container_);
                tree_.setAttributeValue(base_path_ + "/业务容器运行状态", st);
                tree_.setAttributeValue(base_path_ + "/业务进程状态", st);
                tree_.setAttributeValue(base_path_ + "/业务容器CPU占用率", 0.0);
                tree_.setAttributeValue(base_path_ + "/业务容器内存占用MB", 0.0);
                return {rc == 0, rc == 0 ? ("已停止容器 " + crms_container_) : out, {{"state", st}}};
            },
            "停止当前节点对应的业务容器", {base_path_}, 30000, "idempotent");

        tree_.registerCommand(
            cmd_base_path_ + "/重启业务容器", {},
            [this](const nlohmann::json&) -> CommandResult {
                auto [rc, out] = runShellCapture("docker restart -t 2 " + crms_container_);
                invalidateContainerCache();
                std::string st = inspectContainerState(crms_container_);
                tree_.setAttributeValue(base_path_ + "/业务容器运行状态", st);
                tree_.setAttributeValue(base_path_ + "/业务进程状态", st);
                refreshContainerMetrics(0);
                return {rc == 0, rc == 0 ? ("已重启容器 " + crms_container_) : out, {{"state", st}}};
            },
            "重启当前节点对应的业务容器", {base_path_}, 30000, "idempotent");

        if (!redis_container_.empty() && isValidIdentifier(redis_container_)) {
            tree_.registerAttribute(base_path_ + "/Redis容器运行状态", "String",
                                    inspectContainerState(redis_container_), true);

            tree_.registerCommand(
                cmd_base_path_ + "/清空节点Redis缓存", {},
                [this](const nlohmann::json&) -> CommandResult {
                    auto [rc, out] = runShellCapture("docker exec " + redis_container_ + " redis-cli FLUSHALL");
                    return {rc == 0, rc == 0 ? ("已清空 " + redis_container_ + " 缓存: " + out) : out, {{"output", out}}};
                },
                "在测试准备或清理阶段清空当前节点 Redis 容器缓存", {base_path_}, 30000, "idempotent");
        }
    } else if (runtime_mode_ == RuntimeMode::Systemd || runtime_mode_ == RuntimeMode::Process) {
        refreshContainerMetrics(0);
        std::string init_state;
        int64_t init_pid = 0;
        {
            std::lock_guard<std::mutex> lk(container_mtx_);
            init_state = inspectRuntimeStateLocked(&init_pid);
        }
        refreshContainerMetrics(0);

        double init_cpu = 0.0;
        double init_mem = 0.0;
        {
            std::lock_guard<std::mutex> lk(container_mtx_);
            init_cpu = cached_container_cpu_pct_;
            init_mem = cached_container_mem_mb_;
        }

        const std::string target_label = (runtime_mode_ == RuntimeMode::Systemd)
                                             ? unit_name_
                                             : (!process_match_.empty() ? process_match_ : pid_file_);
        tree_.registerAttribute(base_path_ + "/业务进程名称", "String", target_label, true);
        if (runtime_mode_ == RuntimeMode::Process) {
            auto state_getter = [this]() -> nlohmann::json {
                std::lock_guard<std::mutex> lk(container_mtx_);
                return inspectRuntimeStateLocked();
            };
            tree_.registerAttribute(base_path_ + "/业务进程状态", "String", init_state, true, state_getter);
            tree_.registerAttribute(base_path_ + "/业务容器运行状态", "String", init_state, true, state_getter);
        } else {
            tree_.registerAttribute(base_path_ + "/业务进程状态", "String", init_state, true);
            tree_.registerAttribute(base_path_ + "/业务容器运行状态", "String", init_state, true);
        }

        auto cpu_getter = [this]() -> nlohmann::json {
            refreshContainerMetrics(250);
            std::lock_guard<std::mutex> lk(container_mtx_);
            return cached_container_cpu_pct_;
        };
        auto mem_getter = [this]() -> nlohmann::json {
            refreshContainerMetrics(250);
            std::lock_guard<std::mutex> lk(container_mtx_);
            return cached_container_mem_mb_;
        };

        tree_.registerAttribute(base_path_ + "/业务进程CPU占用率", "Double", init_cpu, true, cpu_getter);
        tree_.registerAttribute(base_path_ + "/业务进程内存占用MB", "Double", init_mem, true, mem_getter);
        tree_.registerAttribute(base_path_ + "/业务容器CPU占用率", "Double", init_cpu, true, cpu_getter);
        tree_.registerAttribute(base_path_ + "/业务容器内存占用MB", "Double", init_mem, true, mem_getter);

        auto syncProcAttrs = [this](const std::string& st) {
            tree_.setAttributeValue(base_path_ + "/业务进程状态", st);
            tree_.setAttributeValue(base_path_ + "/业务容器运行状态", st);
        };

        tree_.registerCommand(
            cmd_base_path_ + "/启动业务进程", {},
            [this, syncProcAttrs](const nlohmann::json&) -> CommandResult {
                int rc = 0;
                std::string out;
                if (runtime_mode_ == RuntimeMode::Systemd) {
                    std::tie(rc, out) = runShellCapture("systemctl start " + shellQuote(unit_name_));
                } else if (!start_cmd_.empty()) {
                    std::string cmd = workdir_.empty()
                                          ? ("nohup sh -c " + shellQuote(start_cmd_) + " >/dev/null 2>&1 &")
                                          : ("cd " + shellQuote(workdir_) + " && nohup sh -c " + shellQuote(start_cmd_) + " >/dev/null 2>&1 &");
                    std::tie(rc, out) = runShellCapture(cmd);
                    for (int i = 0; i < 15; ++i) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        std::lock_guard<std::mutex> lk(container_mtx_);
                        if (resolveProcessPidLocked() > 0) break;
                    }
                } else {
                    return {false, "未配置 start_cmd，无法启动原生进程", {}};
                }
                invalidateContainerCache();
                std::string st;
                {
                    std::lock_guard<std::mutex> lk(container_mtx_);
                    st = inspectRuntimeStateLocked();
                }
                syncProcAttrs(st);
                refreshContainerMetrics(0);
                return {rc == 0 && st == "running",
                        (rc == 0 && st == "running") ? ("已启动业务进程 " + node_name_) : (out.empty() ? "进程未运行" : out),
                        {{"state", st}}};
            },
            "启动当前节点托管的业务进程或 systemd 服务", {base_path_}, 30000, "idempotent");

        tree_.registerCommand(
            cmd_base_path_ + "/停止业务进程", {},
            [this, syncProcAttrs](const nlohmann::json&) -> CommandResult {
                int rc = 0;
                std::string out;
                if (runtime_mode_ == RuntimeMode::Systemd) {
                    std::tie(rc, out) = runShellCapture("systemctl stop " + shellQuote(unit_name_));
                } else if (!stop_cmd_.empty()) {
                    std::string cmd = workdir_.empty()
                                          ? stop_cmd_
                                          : ("cd " + shellQuote(workdir_) + " && " + stop_cmd_);
                    std::tie(rc, out) = runShellCapture(cmd);
                } else {
                    int64_t pid = 0;
                    {
                        std::lock_guard<std::mutex> lk(container_mtx_);
                        pid = resolveProcessPidLocked();
                    }
                    if (pid > 0) {
                        ::kill(static_cast<pid_t>(pid), SIGTERM);
                        for (int i = 0; i < 20; ++i) {
                            if (!isProcessAliveNotZombie(pid)) break;
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        }
                        if (isProcessAliveNotZombie(pid)) {
                            ::kill(static_cast<pid_t>(pid), SIGKILL);
                        }
                    }
                }
                invalidateContainerCache();
                std::string st;
                {
                    std::lock_guard<std::mutex> lk(container_mtx_);
                    st = inspectRuntimeStateLocked();
                }
                syncProcAttrs(st);
                tree_.setAttributeValue(base_path_ + "/业务进程CPU占用率", 0.0);
                tree_.setAttributeValue(base_path_ + "/业务进程内存占用MB", 0.0);
                tree_.setAttributeValue(base_path_ + "/业务容器CPU占用率", 0.0);
                tree_.setAttributeValue(base_path_ + "/业务容器内存占用MB", 0.0);
                return {rc == 0, rc == 0 ? ("已停止业务进程 " + node_name_) : out, {{"state", st}}};
            },
            "停止当前节点托管的业务进程或 systemd 服务", {base_path_}, 30000, "idempotent");

        tree_.registerCommand(
            cmd_base_path_ + "/重启业务进程", {},
            [this, syncProcAttrs](const nlohmann::json&) -> CommandResult {
                int rc = 0;
                std::string out;
                if (runtime_mode_ == RuntimeMode::Systemd) {
                    std::tie(rc, out) = runShellCapture("systemctl restart " + shellQuote(unit_name_));
                } else if (!restart_cmd_.empty()) {
                    std::string cmd = workdir_.empty()
                                          ? ("nohup sh -c " + shellQuote(restart_cmd_) + " >/dev/null 2>&1 &")
                                          : ("cd " + shellQuote(workdir_) + " && nohup sh -c " + shellQuote(restart_cmd_) + " >/dev/null 2>&1 &");
                    std::tie(rc, out) = runShellCapture(cmd);
                    std::this_thread::sleep_for(std::chrono::milliseconds(300));
                } else {
                    int64_t pid = 0;
                    {
                        std::lock_guard<std::mutex> lk(container_mtx_);
                        pid = resolveProcessPidLocked();
                    }
                    if (pid > 0) {
                        ::kill(static_cast<pid_t>(pid), SIGTERM);
                        for (int i = 0; i < 15; ++i) {
                            if (!isProcessAliveNotZombie(pid)) break;
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        }
                    }
                    if (!start_cmd_.empty()) {
                        std::string cmd = workdir_.empty()
                                              ? ("nohup sh -c " + shellQuote(start_cmd_) + " >/dev/null 2>&1 &")
                                              : ("cd " + shellQuote(workdir_) + " && nohup sh -c " + shellQuote(start_cmd_) + " >/dev/null 2>&1 &");
                        std::tie(rc, out) = runShellCapture(cmd);
                        for (int i = 0; i < 15; ++i) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                            std::lock_guard<std::mutex> lk(container_mtx_);
                            if (resolveProcessPidLocked() > 0) break;
                        }
                    }
                }
                invalidateContainerCache();
                std::string st;
                {
                    std::lock_guard<std::mutex> lk(container_mtx_);
                    st = inspectRuntimeStateLocked();
                }
                syncProcAttrs(st);
                refreshContainerMetrics(0);
                return {rc == 0 && st == "running",
                        (rc == 0 && st == "running") ? ("已重启业务进程 " + node_name_) : out,
                        {{"state", st}}};
            },
            "重启当前节点托管的业务进程或 systemd 服务", {base_path_}, 30000, "idempotent");
    }

    const int64_t init_core_pid = getCoreProcessPidThrottled(0);
    tree_.registerAttribute(
        base_path_ + "/核心宿主进程PID", "Int", init_core_pid, true);
    tree_.registerAttribute(
        base_path_ + "/最近重启前核心进程PID", "Int", init_core_pid, true);

    if (has_aux_service_) {
        const int64_t init_aux_pid = getAuxProcessPidThrottled(0);
        tree_.registerAttribute(
            base_path_ + "/外围附属服务PID", "Int", init_aux_pid, true);

        tree_.registerCommand(
            cmd_base_path_ + "/重启外围附属服务", {},
            [this](const nlohmann::json&) -> CommandResult {
                const int64_t pid_before = getCoreProcessPidThrottled(0);
                const int64_t aux_pid_before = getAuxProcessPidThrottled(0);
                tree_.setAttributeValue(base_path_ + "/最近重启前核心进程PID", pid_before);
                tree_.setAttributeValue(base_path_ + "/核心宿主进程PID", pid_before);

                if (aux_restart_cmd_.empty()) {
                    return {
                        false,
                        "未配置外围附属服务重启命令",
                        {
                            {"core_pid_before", pid_before},
                            {"core_pid_after", pid_before},
                            {"core_pid_unchanged", true},
                            {"aux_pid_after", aux_pid_before}
                        }
                    };
                }

                int rc = 0;
                std::string out;
                const std::string b64_script = base64Encode(aux_restart_cmd_);
                const std::string safe_pipe_script =
                    "printf '%s' '" + b64_script + "' | base64 -d | sh";
                if (runtime_mode_ == RuntimeMode::Docker) {
                    if (!isValidIdentifier(crms_container_)) {
                        return {false, "未配置有效的业务容器标识", {}};
                    }
                    std::tie(rc, out) = runShellCapture(
                        "docker exec " + crms_container_ + " sh -c " + shellQuote(safe_pipe_script));
                } else {
                    std::string cmd = workdir_.empty()
                        ? ("nohup sh -c " + shellQuote(safe_pipe_script) + " >/dev/null 2>&1 &")
                        : ("cd " + shellQuote(workdir_) + " && nohup sh -c " + shellQuote(safe_pipe_script) +
                           " >/dev/null 2>&1 &");
                    std::tie(rc, out) = runShellCapture(cmd);
                }

                std::this_thread::sleep_for(std::chrono::milliseconds(350));
                int64_t aux_pid_after = getAuxProcessPidThrottled(0);
                if (rc == 0 && !aux_process_match_.empty()) {
                    for (int retry = 0; retry < 8; ++retry) {
                        if (aux_pid_after > 0 && (aux_pid_before <= 0 || aux_pid_after != aux_pid_before)) {
                            break;
                        }
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        aux_pid_after = getAuxProcessPidThrottled(0);
                    }
                }
                const int64_t pid_after = getCoreProcessPidThrottled(0);

                tree_.setAttributeValue(base_path_ + "/核心宿主进程PID", pid_after);
                tree_.setAttributeValue(base_path_ + "/外围附属服务PID", aux_pid_after);

                const bool ok = (rc == 0 && pid_before > 0 && pid_after == pid_before);
                const std::string msg = ok
                    ? ("已独立重启外围附属服务，核心宿主进程 PID 保持不变 (" + std::to_string(pid_after) + ")")
                    : (rc != 0
                           ? ("重启外围附属服务执行失败: " + out)
                           : ("外围附属服务重启后核心宿主进程 PID 校验未通过 (before=" +
                              std::to_string(pid_before) + ", after=" + std::to_string(pid_after) + ")"));

                return {
                    ok,
                    msg,
                    {
                        {"label", aux_label_},
                        {"core_pid_before", pid_before},
                        {"core_pid_after", pid_after},
                        {"core_pid_unchanged", pid_before == pid_after},
                        {"aux_pid_before", aux_pid_before},
                        {"aux_pid_after", aux_pid_after}
                    }
                };
            },
            "独立重启当前节点配置的外围附属服务并校验核心宿主进程隔离性");
    }
}

}  // namespace thesis
