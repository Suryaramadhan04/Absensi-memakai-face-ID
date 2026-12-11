#include "Config.hpp"
#include <cstdlib>
#include <iostream>

namespace absensi
{

    namespace
    {
        std::string getEnvStr(const char *key, const std::string &fallback)
        {
            const char *val = std::getenv(key);
            return (val && *val) ? std::string(val) : fallback;
        }

        int getEnvInt(const char *key, int fallback)
        {
            const char *val = std::getenv(key);
            if (!val || !*val)
                return fallback;
            try
            {
                return std::stoi(val);
            }
            catch (...)
            {
                return fallback;
            }
        }

        double getEnvDouble(const char *key, double fallback)
        {
            const char *val = std::getenv(key);
            if (!val || !*val)
                return fallback;
            try
            {
                return std::stod(val);
            }
            catch (...)
            {
                return fallback;
            }
        }
    } // namespace

    AppConfig AppConfig::loadFromEnv()
    {
        AppConfig cfg;
        cfg.host = getEnvStr("ABSENSI_HOST", cfg.host);
        cfg.port = getEnvInt("ABSENSI_PORT", cfg.port);
        cfg.worker_threads = getEnvInt("ABSENSI_THREADS", cfg.worker_threads);
        cfg.data_dir = getEnvStr("ABSENSI_DATA_DIR", cfg.data_dir);
        cfg.models_dir = getEnvStr("ABSENSI_MODELS_DIR", cfg.models_dir);
        cfg.db_path = cfg.data_dir + "/absensi.db";
        cfg.users_store_path = cfg.data_dir + "/users.dat";
        cfg.logs_store_path = cfg.data_dir + "/attendance_logs.csv";
        cfg.similarity_threshold = getEnvDouble("ABSENSI_THRESHOLD", cfg.similarity_threshold);
        cfg.duplicate_cooldown_seconds = getEnvInt("ABSENSI_COOLDOWN_SEC", cfg.duplicate_cooldown_seconds);
        cfg.work_start_time = getEnvStr("ABSENSI_WORK_START", cfg.work_start_time);
        cfg.check_out_start_time = getEnvStr("ABSENSI_CHECKOUT_START", cfg.check_out_start_time);
        return cfg;
    }

} // namespace absensi
