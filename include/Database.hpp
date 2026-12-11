#pragma once

#include "FaceEngine.hpp"
#include <mutex>
#include <string>
#include <vector>

namespace absensi {

struct UserRecord {
    std::string id;
    std::string employee_code;
    std::string name;
    std::string department;
    std::string role;
    std::string enrolled_at;
    Embedding face_embedding;
};

struct AttendanceLog {
    std::string id;
    std::string user_id;
    std::string employee_code;
    std::string user_name;
    std::string department;
    std::string event_type; // CHECK_IN or CHECK_OUT
    std::string status;     // ON_TIME, LATE, NORMAL
    double similarity = 0.0;
    std::string timestamp;
};

class Database {
public:
    Database(const std::string& db_path, const std::string& users_store_path, const std::string& logs_store_path);
    ~Database();

    bool init();

    bool upsertUser(const UserRecord& user);
    std::vector<UserRecord> getAllUsers();
    bool findUserById(const std::string& id, UserRecord& out);

    bool appendAttendanceLog(const AttendanceLog& log);
    std::vector<AttendanceLog> getAttendanceLogs(size_t limit = 100);
    std::string exportLogsCsv();

private:
    std::string db_path_;
    std::string users_store_path_;
    std::string logs_store_path_;
    mutable std::mutex mtx_;

    std::vector<UserRecord> users_;
    std::vector<AttendanceLog> logs_;

    void loadFromDisk();
    void saveUsersToDisk() const;
    void appendLogToDisk(const AttendanceLog& log) const;
};

} // namespace absensi
