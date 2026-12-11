#include "Database.hpp"
#include "Logger.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace absensi
{

    namespace fs = std::filesystem;

    namespace
    {
        std::string escapeCsv(const std::string &s)
        {
            bool needs_quotes = s.find(',') != std::string::npos ||
                                s.find('"') != std::string::npos ||
                                s.find('\n') != std::string::npos;
            if (!needs_quotes)
                return s;
            std::string out = "\"";
            for (char c : s)
            {
                if (c == '"')
                    out += "\"\"";
                else
                    out += c;
            }
            out += "\"";
            return out;
        }

        std::vector<std::string> splitPipe(const std::string &line, char delim = '|')
        {
            std::vector<std::string> parts;
            std::stringstream ss(line);
            std::string item;
            while (std::getline(ss, item, delim))
            {
                parts.push_back(item);
            }
            return parts;
        }
    } // namespace

    Database::Database(const std::string &db_path,
                       const std::string &users_store_path,
                       const std::string &logs_store_path)
        : db_path_(db_path),
          users_store_path_(users_store_path),
          logs_store_path_(logs_store_path) {}

    Database::~Database() = default;

    bool Database::init()
    {
        std::lock_guard<std::mutex> lock(mtx_);
        try
        {
            fs::path p(users_store_path_);
            if (p.has_parent_path())
            {
                fs::create_directories(p.parent_path());
            }
            fs::path lp(logs_store_path_);
            if (lp.has_parent_path())
            {
                fs::create_directories(lp.parent_path());
            }
        }
        catch (const std::exception &e)
        {
            Logger::error(std::string("Gagal membuat direktori data: ") + e.what());
            return false;
        }

        loadFromDisk();

        if (!fs::exists(logs_store_path_))
        {
            std::ofstream ofs(logs_store_path_);
            ofs << "sep=;\n";
            ofs << "id;user_id;employee_code;user_name;department;event_type;status;similarity;timestamp\n";
        }

        Logger::info("Database siap. Total pengguna terdaftar: " + std::to_string(users_.size()));
        return true;
    }

    void Database::loadFromDisk()
    {
        users_.clear();
        std::ifstream ifs(users_store_path_);
        if (ifs.is_open())
        {
            std::string line;
            while (std::getline(ifs, line))
            {
                if (line.empty())
                    continue;
                // Format: id|employee_code|name|department|role|enrolled_at|emb_csv
                auto parts = splitPipe(line, '|');
                if (parts.size() >= 7)
                {
                    UserRecord u;
                    u.id = parts[0];
                    u.employee_code = parts[1];
                    u.name = parts[2];
                    u.department = parts[3];
                    u.role = parts[4];
                    u.enrolled_at = parts[5];
                    u.face_embedding = FaceEngine::deserializeEmbedding(parts[6]);
                    users_.push_back(u);
                }
            }
        }

        logs_.clear();
        std::ifstream lifs(logs_store_path_);
        if (lifs.is_open())
        {
            std::string line;
            while (std::getline(lifs, line))
            {
                if (line.empty() || line == "sep=;" || line.rfind("id;", 0) == 0)
                {
                    continue;
                }
                std::vector<std::string> cols;
                std::stringstream ss(line);
                std::string cell;
                while (std::getline(ss, cell, ';'))
                {
                    cols.push_back(cell);
                }
                if (cols.size() >= 9)
                {
                    AttendanceLog log;
                    log.id = cols[0];
                    log.user_id = cols[1];
                    log.employee_code = cols[2];
                    log.user_name = cols[3];
                    log.department = cols[4];
                    log.event_type = cols[5];
                    log.status = cols[6];
                    try
                    {
                        log.similarity = std::stod(cols[7]);
                    }
                    catch (...)
                    {
                        log.similarity = 0.0;
                    }
                    log.timestamp = cols[8];
                    logs_.push_back(log);
                }
            }
        }
    }
    void Database::saveUsersToDisk() const
    {
        std::ofstream ofs(users_store_path_, std::ios::trunc);
        for (const auto &u : users_)
        {
            ofs << u.id << '|'
                << u.employee_code << '|'
                << u.name << '|'
                << u.department << '|'
                << u.role << '|'
                << u.enrolled_at << '|'
                << FaceEngine::serializeEmbedding(u.face_embedding) << '\n';
        }
    }

    void Database::appendLogToDisk(const AttendanceLog &log) const
    {
        std::ofstream ofs(logs_store_path_, std::ios::app);
        ofs << escapeCsv(log.id) << ';'
            << escapeCsv(log.user_id) << ';'
            << escapeCsv(log.employee_code) << ';'
            << escapeCsv(log.user_name) << ';'
            << escapeCsv(log.department) << ';'
            << escapeCsv(log.event_type) << ';'
            << escapeCsv(log.status) << ';'
            << log.similarity << ';'
            << escapeCsv(log.timestamp) << '\n';
    }

    bool Database::upsertUser(const UserRecord &user)
    {
        std::lock_guard<std::mutex> lock(mtx_);
        for (auto &existing : users_)
        {
            if (existing.id == user.id || existing.employee_code == user.employee_code)
            {
                existing = user;
                saveUsersToDisk();
                return true;
            }
        }
        users_.push_back(user);
        saveUsersToDisk();
        return true;
    }

    std::vector<UserRecord> Database::getAllUsers()
    {
        std::lock_guard<std::mutex> lock(mtx_);
        return users_;
    }

    bool Database::findUserById(const std::string &id, UserRecord &out)
    {
        std::lock_guard<std::mutex> lock(mtx_);
        for (const auto &u : users_)
        {
            if (u.id == id)
            {
                out = u;
                return true;
            }
        }
        return false;
    }

    bool Database::appendAttendanceLog(const AttendanceLog &log)
    {
        std::lock_guard<std::mutex> lock(mtx_);
        logs_.push_back(log);
        appendLogToDisk(log);
        return true;
    }

    std::vector<AttendanceLog> Database::getAttendanceLogs(size_t limit)
    {
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<AttendanceLog> res;
        if (logs_.empty())
            return res;
        size_t start = logs_.size() > limit ? logs_.size() - limit : 0;
        for (size_t i = logs_.size(); i > start; --i)
        {
            res.push_back(logs_[i - 1]);
        }
        return res;
    }

    std::string Database::exportLogsCsv()
    {
        std::lock_guard<std::mutex> lock(mtx_);
        std::ifstream ifs(logs_store_path_);
        if (!ifs.is_open())
            return "";
        std::ostringstream oss;
        oss << ifs.rdbuf();
        return oss.str();
    }

} // namespace absensi
