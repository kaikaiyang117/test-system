#pragma once

#include <unistd.h>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace thesis {

class PathResolver {
public:
    static std::string detectRepoRoot(const std::string& hint_path = "") {
        namespace fs = std::filesystem;
        std::error_code ec;

        if (const char* env_root = std::getenv("THESIS_TEST_ROOT")) {
            std::string s(env_root);
            if (!s.empty() && fs::is_directory(s, ec)) {
                return fs::weakly_canonical(s, ec).string();
            }
        }

        std::vector<fs::path> seeds;
        if (!hint_path.empty()) {
            fs::path hp = fs::absolute(hint_path, ec);
            if (!ec) {
                seeds.push_back(fs::is_directory(hp, ec) ? hp : hp.parent_path());
            }
        }

        char exe_buf[4096]{};
        ssize_t len = ::readlink("/proc/self/exe", exe_buf, sizeof(exe_buf) - 1);
        if (len > 0) {
            exe_buf[len] = '\0';
            seeds.push_back(fs::path(exe_buf).parent_path());
        }

        fs::path cwd = fs::current_path(ec);
        if (!ec) seeds.push_back(cwd);

        for (const auto& seed : seeds) {
            fs::path cur = seed;
            while (!cur.empty()) {
                if (fs::is_regular_file(cur / "configs" / "center.json", ec) ||
                    fs::is_regular_file(cur / "configs" / "profiles.json", ec) ||
                    (fs::is_regular_file(cur / "backend" / "CMakeLists.txt", ec) &&
                     fs::is_directory(cur / "configs", ec))) {
                    auto norm = fs::weakly_canonical(cur, ec);
                    return ec ? cur.string() : norm.string();
                }
                fs::path parent = cur.parent_path();
                if (parent == cur) break;
                cur = parent;
            }
        }
        return cwd.empty() ? "." : cwd.string();
    }

    static std::string detectSutRoot(const std::string& repo_root) {
        namespace fs = std::filesystem;
        std::error_code ec;
        if (const char* env_sut = std::getenv("THESIS_SUT_ROOT")) {
            std::string s(env_sut);
            if (!s.empty()) {
                fs::path p(s);
                if (p.is_relative() && !repo_root.empty()) {
                    p = fs::path(repo_root) / p;
                }
                auto norm = fs::weakly_canonical(p, ec);
                return ec ? p.lexically_normal().string() : norm.string();
            }
        }
        fs::path base = repo_root.empty() ? fs::current_path(ec) : fs::path(repo_root);
        fs::path sibling = base.parent_path() / "unmanned-cluster-simulator";
        auto norm = fs::weakly_canonical(sibling, ec);
        return ec ? sibling.lexically_normal().string() : norm.string();
    }

    static std::string expandTokens(std::string s,
                                    const std::string& repo_root,
                                    const std::string& sut_root = "") {
        if (s.empty()) return s;
        const std::string eff_repo = repo_root.empty() ? detectRepoRoot() : repo_root;
        const std::string eff_sut = sut_root.empty() ? detectSutRoot(eff_repo) : sut_root;
        replaceAllInPlace(s, "${TEST_ROOT}", eff_repo);
        replaceAllInPlace(s, "${REPO_ROOT}", eff_repo);
        replaceAllInPlace(s, "${SUT_ROOT}", eff_sut);
        return s;
    }

    static std::string resolvePath(const std::string& raw,
                                   const std::string& repo_root,
                                   const std::string& fallback_rel = "") {
        namespace fs = std::filesystem;
        const std::string eff_repo = repo_root.empty() ? detectRepoRoot() : repo_root;
        std::string target = raw.empty() ? fallback_rel : raw;
        if (target.empty()) return "";
        target = expandTokens(target, eff_repo);
        fs::path p(target);
        if (p.is_relative()) {
            p = fs::path(eff_repo) / p;
        }
        return p.lexically_normal().string();
    }

    static void expandJsonTokensInPlace(nlohmann::json& node,
                                        const std::string& repo_root,
                                        const std::string& sut_root = "") {
        const std::string eff_repo = repo_root.empty() ? detectRepoRoot() : repo_root;
        const std::string eff_sut = sut_root.empty() ? detectSutRoot(eff_repo) : sut_root;
        expandRecursive(node, eff_repo, eff_sut);
    }

    static void normalizeNodeConfigPaths(nlohmann::json& cfg, const std::string& repo_root) {
        if (!cfg.is_object()) return;
        const std::string eff_repo = repo_root.empty() ? detectRepoRoot() : repo_root;
        expandJsonTokensInPlace(cfg, eff_repo);

        static const char* kRelKeys[] = {
            "plugin_dir", "state_file", "command_file",
            "simulator_root", "default_scenario", "crms_bridge_bin", "simulator_repo"
        };
        for (const char* k : kRelKeys) {
            if (cfg.contains(k) && cfg[k].is_string()) {
                std::string v = cfg[k].get<std::string>();
                if (!v.empty()) {
                    cfg[k] = resolvePath(v, eff_repo);
                }
            }
        }
        if (cfg.contains("runtime") && cfg["runtime"].is_object()) {
            auto& rt = cfg["runtime"];
            for (const char* rk : {"workdir", "pid_file"}) {
                if (rt.contains(rk) && rt[rk].is_string()) {
                    std::string v = rt[rk].get<std::string>();
                    if (!v.empty()) {
                        rt[rk] = resolvePath(v, eff_repo);
                    }
                }
            }
        }
    }

private:
    static void replaceAllInPlace(std::string& str,
                                  const std::string& from,
                                  const std::string& to) {
        if (from.empty()) return;
        std::size_t pos = 0;
        while ((pos = str.find(from, pos)) != std::string::npos) {
            str.replace(pos, from.size(), to);
            pos += to.size();
        }
    }

    static void expandRecursive(nlohmann::json& node,
                                const std::string& repo_root,
                                const std::string& sut_root) {
        if (node.is_string()) {
            std::string v = node.get<std::string>();
            if (v.find("${") != std::string::npos) {
                replaceAllInPlace(v, "${TEST_ROOT}", repo_root);
                replaceAllInPlace(v, "${REPO_ROOT}", repo_root);
                replaceAllInPlace(v, "${SUT_ROOT}", sut_root);
                node = std::move(v);
            }
        } else if (node.is_object()) {
            for (auto it = node.begin(); it != node.end(); ++it) {
                expandRecursive(it.value(), repo_root, sut_root);
            }
        } else if (node.is_array()) {
            for (auto& el : node) {
                expandRecursive(el, repo_root, sut_root);
            }
        }
    }
};

}  // namespace thesis
