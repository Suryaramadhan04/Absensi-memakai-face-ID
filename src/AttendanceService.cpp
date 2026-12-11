#include "AttendanceService.hpp"
#include "Logger.hpp"
#include <atomic>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace absensi {

namespace {
std::atomic<uint64_t> g_seq{1000};
}

AttendanceService::AttendanceService(const AppConfig& config, Database& db, FaceEngine& engine)
    : config_(config), db_(db), engine_(engine) {}

std::string AttendanceService::nowTimestamp() {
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

long long AttendanceService::nowEpochSeconds() {
    return static_cast<long long>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
}

std::string AttendanceService::currentHHMM() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#if defined(_WIN32)
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%H:%M");
    return oss.str();
}

std::string AttendanceService::generateId(const std::string& prefix) {
    uint64_t seq = ++g_seq;
    return prefix + "-" + std::to_string(nowEpochSeconds()) + "-" + std::to_string(seq);
}

std::string AttendanceService::determineStatus(const std::string& event_type, const std::string& hhmm) const {
    if (event_type == "CHECK_IN") {
        return (hhmm <= config_.work_start_time) ? "ON_TIME" : "LATE";
    }
    return "NORMAL";
}

std::string AttendanceService::inferEventType(const std::string& requested, const std::string& hhmm) const {
    if (requested == "CHECK_IN" || requested == "CHECK_OUT") {
        return requested;
    }
    return (hhmm >= config_.check_out_start_time) ? "CHECK_OUT" : "CHECK_IN";
}

bool AttendanceService::enrollUser(const EnrollRequest& req, UserRecord& out_user, std::string& out_error) {
    if (req.employee_code.empty() || req.name.empty()) {
        out_error = "Kode pegawai/mahasiswa dan nama wajib diisi.";
        return false;
    }
    if (req.image_payload.empty()) {
        out_error = "Data citra wajah / frame kamera wajib disertakan untuk pendaftaran Face ID.";
        return false;
    }

    auto analysis = engine_.analyzeFrame(req.image_payload, req.liveness_challenge);
    if (!analysis.face_detected || analysis.embedding.empty()) {
        out_error = "Wajah tidak berhasil diekstraksi: " + analysis.message;
        return false;
    }

    UserRecord user;
    user.id = generateId("USR");
    user.employee_code = req.employee_code;
    user.name = req.name;
    user.department = req.department.empty() ? "Umum" : req.department;
    user.role = req.role.empty() ? "Pegawai" : req.role;
    user.enrolled_at = nowTimestamp();
    user.face_embedding = analysis.embedding;

    if (!db_.upsertUser(user)) {
        out_error = "Gagal menyimpan data pengguna ke database.";
        return false;
    }

    out_user = user;
    Logger::info("Enrolled Face ID untuk: " + user.name + " (" + user.employee_code + ")");
    return true;
}

VerifyAttendanceResponse AttendanceService::verifyAndRecord(const VerifyAttendanceRequest& req) {
    VerifyAttendanceResponse resp;
    resp.timestamp = nowTimestamp();

    auto analysis = engine_.analyzeFrame(req.image_payload, req.liveness_challenge);
    resp.liveness_score = analysis.liveness_score;

    if (!analysis.face_detected || analysis.embedding.empty()) {
        resp.message = "Wajah tidak terdeteksi pada frame.";
        return resp;
    }

    if (!analysis.liveness_passed) {
        resp.message = "Verifikasi liveness gagal (kemungkinan foto/spoof).";
        return resp;
    }

    auto users = db_.getAllUsers();
    if (users.empty()) {
        resp.message = "Belum ada data wajah yang terdaftar di sistem.";
        return resp;
    }

    const UserRecord* best_user = nullptr;
    double best_sim = -1.0;

    for (const auto& u : users) {
        double sim = FaceEngine::cosineSimilarity(analysis.embedding, u.face_embedding);
        if (sim > best_sim) {
            best_sim = sim;
            best_user = &u;
        }
    }

    resp.similarity = best_sim;

    if (!best_user || best_sim < config_.similarity_threshold) {
        resp.matched = false;
        resp.message = "Wajah tidak cocok dengan pengguna terdaftar (similarity tertinggi: " +
                       std::to_string(best_sim) + ").";
        return resp;
    }

    long long now_sec = nowEpochSeconds();
    {
        std::lock_guard<std::mutex> lock(cooldown_mtx_);
        auto it = last_attendance_epoch_.find(best_user->id);
        if (it != last_attendance_epoch_.end()) {
            long long elapsed = now_sec - it->second;
            if (elapsed < config_.duplicate_cooldown_seconds) {
                resp.matched = true;
                resp.duplicate_blocked = true;
                resp.user_id = best_user->id;
                resp.employee_code = best_user->employee_code;
                resp.user_name = best_user->name;
                resp.department = best_user->department;
                resp.message = "Absensi terdeteksi ganda dalam jeda cooldown (" +
                               std::to_string(config_.duplicate_cooldown_seconds - elapsed) + "s tersisa).";
                return resp;
            }
        }
        last_attendance_epoch_[best_user->id] = now_sec;
    }

    std::string hhmm = currentHHMM();
    std::string event_type = inferEventType(req.event_type, hhmm);
    std::string status = determineStatus(event_type, hhmm);

    AttendanceLog log;
    log.id = generateId("ATT");
    log.user_id = best_user->id;
    log.employee_code = best_user->employee_code;
    log.user_name = best_user->name;
    log.department = best_user->department;
    log.event_type = event_type;
    log.status = status;
    log.similarity = best_sim;
    log.timestamp = resp.timestamp;

    db_.appendAttendanceLog(log);

    resp.success = true;
    resp.matched = true;
    resp.user_id = best_user->id;
    resp.employee_code = best_user->employee_code;
    resp.user_name = best_user->name;
    resp.department = best_user->department;
    resp.event_type = event_type;
    resp.status = status;
    resp.message = "Absensi " + event_type + " berhasil tercatat untuk " + best_user->name + ".";
    return resp;
}

std::vector<UserRecord> AttendanceService::listUsers() {
    return db_.getAllUsers();
}

std::vector<AttendanceLog> AttendanceService::listLogs(size_t limit) {
    return db_.getAttendanceLogs(limit);
}

std::string AttendanceService::exportCsv() {
    return db_.exportLogsCsv();
}

} // namespace absensi
