#pragma once

#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <nlohmann/json.hpp>

namespace thesis {

inline const nlohmann::json* lookupNestedJsonField(const nlohmann::json& obj, const std::string& dotted_path) {
    if (dotted_path.empty()) return nullptr;
    if (obj.is_object() && obj.contains(dotted_path)) {
        return &obj[dotted_path];
    }
    const nlohmann::json* cur = &obj;
    std::stringstream ss(dotted_path);
    std::string seg;
    char delim = (dotted_path.find('/') != std::string::npos) ? '/' : '.';
    while (std::getline(ss, seg, delim)) {
        if (seg.empty()) continue;
        if (!cur->is_object()) return nullptr;
        auto it = cur->find(seg);
        if (it == cur->end()) return nullptr;
        cur = &(*it);
    }
    return cur;
}

inline bool extractDoubleScalar(const nlohmann::json& v, double& out) {
    if (v.is_number()) {
        out = v.get<double>();
        return true;
    }
    if (v.is_string()) {
        try {
            out = std::stod(v.get<std::string>());
            return true;
        } catch (...) {
            return false;
        }
    }
    return false;
}

// Normalizes heterogeneous SUT source timestamps (ms, us, ns, s, or ROS2 sec + nanosec)
// declared in `binding["source_time"]` into integer milliseconds.
inline void normalizeRowSourceTimeMs(nlohmann::json& row, const nlohmann::json& binding) {
    if (!row.is_object() || !binding.is_object() || !binding.contains("source_time")) return;
    const auto& spec = binding["source_time"];
    if (!spec.is_object()) return;

    int64_t normalized_ms = 0;
    bool converted = false;

    const std::string sec_field = spec.value("sec_field", "");
    const std::string nsec_field = spec.value("nanosec_field", "");
    if (!sec_field.empty()) {
        const auto* sec_v = lookupNestedJsonField(row, sec_field);
        double sec_d = 0.0, nsec_d = 0.0;
        if (sec_v && extractDoubleScalar(*sec_v, sec_d)) {
            if (!nsec_field.empty()) {
                const auto* ns_v = lookupNestedJsonField(row, nsec_field);
                if (ns_v) extractDoubleScalar(*ns_v, nsec_d);
            }
            normalized_ms = static_cast<int64_t>(std::llround(sec_d * 1000.0 + nsec_d / 1.0e6));
            converted = true;
        }
    }

    if (!converted) {
        const std::string field = spec.value("field", "");
        const std::string unit = spec.value("unit", "ms");
        const auto* raw_v = lookupNestedJsonField(row, field);
        double raw_d = 0.0;
        if (raw_v && extractDoubleScalar(*raw_v, raw_d)) {
            if (unit == "ns" || unit == "nanoseconds") {
                normalized_ms = static_cast<int64_t>(std::llround(raw_d / 1.0e6));
            } else if (unit == "us" || unit == "microseconds") {
                normalized_ms = static_cast<int64_t>(std::llround(raw_d / 1.0e3));
            } else if (unit == "s" || unit == "sec" || unit == "seconds") {
                normalized_ms = static_cast<int64_t>(std::llround(raw_d * 1000.0));
            } else {
                normalized_ms = static_cast<int64_t>(std::llround(raw_d));
            }
            converted = true;
        }
    }

    if (converted) {
        const std::string target_col = spec.value("target_col", "");
        if (!target_col.empty()) {
            row[target_col] = normalized_ms;
        }
        if (spec.value("emit_canonical_col", false)) {
            row["_t_src_ms"] = normalized_ms;
        }
    }
}

}  // namespace thesis
