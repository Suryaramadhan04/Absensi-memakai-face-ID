#pragma once

#include <mutex>
#include <string>

namespace absensi {

enum class LogLevel {
    INFO,
    WARN,
    ERROR
};

class Logger {
public:
    static void log(LogLevel level, const std::string& message);
    static void info(const std::string& message);
    static void warn(const std::string& message);
    static void error(const std::string& message);

private:
    static std::mutex mtx_;
    static std::string currentTimestamp();
};

} // namespace absensi
