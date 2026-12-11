#include "AttendanceService.hpp"
#include "Config.hpp"
#include "Database.hpp"
#include "FaceEngine.hpp"
#include "HttpServer.hpp"
#include "Logger.hpp"
#include <csignal>
#include <memory>

namespace
{
    absensi::HttpServer *g_server = nullptr;

    void signalHandler(int sig)
    {
        absensi::Logger::warn("Menerima sinyal " + std::to_string(sig) + ", menghentikan server...");
        if (g_server)
        {
            g_server->stop();
        }
    }
} // namespace

int main()
{
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    absensi::AppConfig config = absensi::AppConfig::loadFromEnv();
    absensi::Logger::info("Memulai Sistem Absensi Face ID C++ pada port " + std::to_string(config.port));

    absensi::Database db(config.db_path, config.users_store_path, config.logs_store_path);
    if (!db.init())
    {
        absensi::Logger::error("Inisialisasi database gagal.");
        return 1;
    }

    absensi::FaceEngine engine(config.models_dir);
    absensi::AttendanceService service(config, db, engine);
    absensi::HttpServer server(config, service);
    g_server = &server;

    if (!server.start())
    {
        return 1;
    }

    return 0;
}
