#include "Logger.hpp"
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace absensi {

std::mutex Logger::mtx_;

std::string Logger::currentTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#if defined(_WIN32)
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(mtx_);
    const char* lvl = "INFO";
    std::ostream* out = &std::cout;
    if (level == LogLevel::WARN) {
        lvl = "WARN";
    } else if (level == LogLevel::ERROR) {
        lvl = "ERROR";
        out = &std::cerr;
    }
    *out << "[" << currentTimestamp() << "] [" << lvl << "] " << message << "\n";
}

void Logger::info(const std::string& message) { log(LogLevel::INFO, message); }
void Logger::warn(const std::string& message) { log(LogLevel::WARN, message); }
void Logger::error(const std::string& message) { log(LogLevel::ERROR, message); }

} // namespace absensi
