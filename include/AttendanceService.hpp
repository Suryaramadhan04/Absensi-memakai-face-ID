#pragma once

#include "Config.hpp"
#include "Database.hpp"
#include "FaceEngine.hpp"
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace absensi {

struct EnrollRequest {
    std::string employee_code;
    std::string name;
    std::string department;
    std::string role;
    std::string image_payload;
    std::string liveness_challenge;
};

struct VerifyAttendanceRequest {
    std::string image_payload;
    std::string event_type; // optional: CHECK_IN / CHECK_OUT / AUTO
    std::string liveness_challenge;
};

struct VerifyAttendanceResponse {
    bool success = false;
    bool matched = false;
    bool duplicate_blocked = false;
    std::string message;
    std::string user_id;
    std::string employee_code;
    std::string user_name;
    std::string department;
    std::string event_type;
    std::string status;
    double similarity = 0.0;
    double liveness_score = 0.0;
    std::string timestamp;
};

class AttendanceService {
public:
    AttendanceService(const AppConfig& config, Database& db, FaceEngine& engine);

    bool enrollUser(const EnrollRequest& req, UserRecord& out_user, std::string& out_error);
    VerifyAttendanceResponse verifyAndRecord(const VerifyAttendanceRequest& req);
    std::vector<UserRecord> listUsers();
    std::vector<AttendanceLog> listLogs(size_t limit = 100);
    std::string exportCsv();

private:
    const AppConfig& config_;
    Database& db_;
    FaceEngine& engine_;
    std::mutex cooldown_mtx_;
    std::unordered_map<std::string, long long> last_attendance_epoch_;

    static std::string nowTimestamp();
    static long long nowEpochSeconds();
    static std::string currentHHMM();
    std::string determineStatus(const std::string& event_type, const std::string& hhmm) const;
    std::string inferEventType(const std::string& requested, const std::string& hhmm) const;
    static std::string generateId(const std::string& prefix);
};

} // namespace absensi
