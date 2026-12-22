#pragma once

#include <iostream>
#include <mutex>
#include <string>
#include "common/time_utils.hpp"

namespace thesis {

class Logger {
public:
    static void log(const char* level, const std::string& component, const std::string& msg) {
        static std::mutex mtx;
        std::lock_guard<std::mutex> lk(mtx);
        std::ostream& out = (std::string(level) == "ERROR") ? std::cerr : std::cout;
        out << "[" << nowIso8601() << "] [" << level << "] [" << component << "] " << msg << std::endl;
    }
};

}  // namespace thesis

#define LOG_INFO(comp, msg)  ::thesis::Logger::log("INFO",  (comp), (msg))
#define LOG_WARN(comp, msg)  ::thesis::Logger::log("WARN",  (comp), (msg))
#define LOG_ERROR(comp, msg) ::thesis::Logger::log("ERROR", (comp), (msg))
