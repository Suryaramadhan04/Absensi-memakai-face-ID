#pragma once

#include "AttendanceService.hpp"
#include "Config.hpp"
#include <atomic>
#include <string>

namespace absensi {

class HttpServer {
public:
    HttpServer(const AppConfig& config, AttendanceService& service);
    ~HttpServer();

    bool start();
    void stop();

private:
    const AppConfig& config_;
    AttendanceService& service_;
    std::atomic<bool> running_{false};
    int server_fd_ = -1;

    void handleClient(int client_fd);
    std::string routeRequest(const std::string& method,
                             const std::string& path,
                             const std::string& body,
                             std::string& out_content_type,
                             int& out_status_code);

    static std::string renderWebAppHtml();
    static std::string jsonEscape(const std::string& s);
    static std::string extractJsonString(const std::string& json, const std::string& key);
};

} // namespace absensi
