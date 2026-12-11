#pragma once

#include <string>

namespace absensi
{

    struct AppConfig
    {
        std::string host = "0.0.0.0";
        int port = 8080;
        int worker_threads = 8;
        std::string data_dir = "./data";
        std::string models_dir = "./models";
        std::string db_path = "./data/absensi.db";
        std::string users_store_path = "./data/users.dat";
        std::string logs_store_path = "./data/attendance_logs.csv";
        double similarity_threshold = 0.40;
        int duplicate_cooldown_seconds = 60;
        std::string work_start_time = "08:00";
        std::string check_out_start_time = "12:00";

        static AppConfig loadFromEnv();
    };

} // namespace absensi
