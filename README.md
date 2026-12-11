# Sistem Absensi Menggunakan Face ID (Full C++17 Web System)

Proyek ini merupakan implementasi sistem web absensi berbasis pengenalan wajah (**Face ID**) yang dibangun secara modular menggunakan **C++17**, dilengkapi embedded multi-threaded HTTP/1.1 server, REST API JSON, antarmuka web HTML/JS yang dilayani langsung oleh server C++, ekstraksi/pencocokan vektor embedding wajah (cosine similarity), pemeriksaan liveness dasar, pencegahan absensi ganda (*cooldown*), penentuan status ketepatan waktu (`ON_TIME` / `LATE`), serta ekspor laporan CSV.

## Struktur Direktori

- `CMakeLists.txt` — Konfigurasi build CMake (mendukung integrasi opsional OpenCV DNN).
- `include/` — Header file (`Config.hpp`, `Logger.hpp`, `FaceEngine.hpp`, `Database.hpp`, `AttendanceService.hpp`, `HttpServer.hpp`).
- `src/` — Implementasi C++ (`main.cpp`, `Config.cpp`, `Logger.cpp`, `FaceEngine.cpp`, `Database.cpp`, `AttendanceService.cpp`, `HttpServer.cpp`).
- `data/` — Penyimpanan data pengguna (`users.dat`) dan log absensi (`attendance_logs.csv`).
- `models/` — Direktori opsional untuk model DNN (mis. `deploy.prototxt`, `res10_300x300_ssd_iter_140000.caffemodel`, atau `face_recognition.onnx`).

## Cara Build & Jalankan (Linux / macOS / WSL)

```bash
mkdir build && cd build
cmake ..
cmake --build . -j
./absensi_face_id
```

Setelah berjalan, buka browser ke `http://localhost:8080`.

### Build dengan OpenCV (Opsional)

```bash
cmake -DUSE_OPENCV=ON ..
cmake --build . -j
```

### Variabel Lingkungan Opsional

- `ABSENSI_PORT` (default: `8080`)
- `ABSENSI_THRESHOLD` (default: `0.62`)
- `ABSENSI_COOLDOWN_SEC` (default: `60`)
- `ABSENSI_WORK_START` (default: `08:00`)
- `ABSENSI_CHECKOUT_START` (default: `15:00`)
