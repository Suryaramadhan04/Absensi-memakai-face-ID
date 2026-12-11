#include "HttpServer.hpp"
#include "Logger.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <iostream>
#include <sstream>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
using socklen_t = int;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace absensi
{

  namespace
  {
    void closeSocketFd(int fd)
    {
      if (fd < 0)
        return;
#if defined(_WIN32)
      closesocket(fd);
#else
      close(fd);
#endif
    }
  } // namespace

  HttpServer::HttpServer(const AppConfig &config, AttendanceService &service)
      : config_(config), service_(service) {}

  HttpServer::~HttpServer()
  {
    stop();
  }

  std::string HttpServer::jsonEscape(const std::string &s)
  {
    std::ostringstream oss;
    for (unsigned char c : s)
    {
      switch (c)
      {
      case '"':
        oss << "\\\"";
        break;
      case '\\':
        oss << "\\\\";
        break;
      case '\b':
        oss << "\\b";
        break;
      case '\f':
        oss << "\\f";
        break;
      case '\n':
        oss << "\\n";
        break;
      case '\r':
        oss << "\\r";
        break;
      case '\t':
        oss << "\\t";
        break;
      default:
        if (c < 0x20)
        {
          oss << ' ';
        }
        else
        {
          oss << c;
        }
      }
    }
    return oss.str();
  }

  std::string HttpServer::extractJsonString(const std::string &json, const std::string &key)
  {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos)
      return "";
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos)
      return "";
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])))
      ++pos;
    if (pos >= json.size() || json[pos] != '"')
      return "";
    ++pos;

    std::string out;
    bool escaped = false;
    while (pos < json.size())
    {
      char c = json[pos++];
      if (escaped)
      {
        if (c == 'n')
          out += '\n';
        else if (c == 'r')
          out += '\r';
        else if (c == 't')
          out += '\t';
        else
          out += c;
        escaped = false;
      }
      else if (c == '\\')
      {
        escaped = true;
      }
      else if (c == '"')
      {
        break;
      }
      else
      {
        out += c;
      }
    }
    return out;
  }

  std::string HttpServer::routeRequest(const std::string &method,
                                       const std::string &path,
                                       const std::string &body,
                                       std::string &out_content_type,
                                       int &out_status_code)
  {
    out_status_code = 200;

    if (method == "GET" && (path == "/" || path == "/index.html"))
    {
      out_content_type = "text/html; charset=utf-8";
      return renderWebAppHtml();
    }

    out_content_type = "application/json; charset=utf-8";

    if (method == "GET" && path == "/api/health")
    {
      return R"({"status":"ok","service":"Absensi Face ID C++ Web","version":"1.0.0"})";
    }

    if (method == "GET" && path == "/api/users")
    {
      auto users = service_.listUsers();
      std::ostringstream oss;
      oss << R"({"count":)" << users.size() << R"(,"users":[)";
      for (size_t i = 0; i < users.size(); ++i)
      {
        if (i > 0)
          oss << ',';
        const auto &u = users[i];
        oss << "{"
            << "\"id\":\"" << jsonEscape(u.id) << "\","
            << "\"employee_code\":\"" << jsonEscape(u.employee_code) << "\","
            << "\"name\":\"" << jsonEscape(u.name) << "\","
            << "\"department\":\"" << jsonEscape(u.department) << "\","
            << "\"role\":\"" << jsonEscape(u.role) << "\","
            << "\"enrolled_at\":\"" << jsonEscape(u.enrolled_at) << "\""
            << "}";
      }
      oss << "]}";
      return oss.str();
    }

    if (method == "POST" && path == "/api/enroll")
    {
      EnrollRequest req;
      req.employee_code = extractJsonString(body, "employee_code");
      req.name = extractJsonString(body, "name");
      req.department = extractJsonString(body, "department");
      req.role = extractJsonString(body, "role");
      req.image_payload = extractJsonString(body, "image_payload");
      req.liveness_challenge = extractJsonString(body, "liveness_challenge");

      UserRecord created;
      std::string err;
      if (!service_.enrollUser(req, created, err))
      {
        out_status_code = 400;
        return R"({"success":false,"error":")" + jsonEscape(err) + R"("})";
      }

      std::ostringstream oss;
      oss << R"({"success":true,"user":{)"
          << "\"id\":\"" << jsonEscape(created.id) << "\","
          << "\"employee_code\":\"" << jsonEscape(created.employee_code) << "\","
          << "\"name\":\"" << jsonEscape(created.name) << "\","
          << "\"department\":\"" << jsonEscape(created.department) << "\","
          << "\"role\":\"" << jsonEscape(created.role) << "\","
          << "\"enrolled_at\":\"" << jsonEscape(created.enrolled_at) << "\""
          << "}}";
      return oss.str();
    }

    if (method == "POST" && path == "/api/attendance/verify")
    {
      VerifyAttendanceRequest req;
      req.image_payload = extractJsonString(body, "image_payload");
      req.event_type = extractJsonString(body, "event_type");
      req.liveness_challenge = extractJsonString(body, "liveness_challenge");

      auto r = service_.verifyAndRecord(req);
      if (!r.success && !r.matched)
      {
        out_status_code = 200;
      }

      std::ostringstream oss;
      oss << "{"
          << "\"success\":" << (r.success ? "true" : "false") << ","
          << "\"matched\":" << (r.matched ? "true" : "false") << ","
          << "\"duplicate_blocked\":" << (r.duplicate_blocked ? "true" : "false") << ","
          << "\"message\":\"" << jsonEscape(r.message) << "\","
          << "\"user_id\":\"" << jsonEscape(r.user_id) << "\","
          << "\"employee_code\":\"" << jsonEscape(r.employee_code) << "\","
          << "\"user_name\":\"" << jsonEscape(r.user_name) << "\","
          << "\"department\":\"" << jsonEscape(r.department) << "\","
          << "\"event_type\":\"" << jsonEscape(r.event_type) << "\","
          << "\"status\":\"" << jsonEscape(r.status) << "\","
          << "\"similarity\":" << r.similarity << ","
          << "\"liveness_score\":" << r.liveness_score << ","
          << "\"timestamp\":\"" << jsonEscape(r.timestamp) << "\""
          << "}";
      return oss.str();
    }

    if (method == "GET" && path == "/api/attendance/logs")
    {
      auto logs = service_.listLogs(100);
      std::ostringstream oss;
      oss << R"({"count":)" << logs.size() << R"(,"logs":[)";
      for (size_t i = 0; i < logs.size(); ++i)
      {
        if (i > 0)
          oss << ',';
        const auto &l = logs[i];
        oss << "{"
            << "\"id\":\"" << jsonEscape(l.id) << "\","
            << "\"user_id\":\"" << jsonEscape(l.user_id) << "\","
            << "\"employee_code\":\"" << jsonEscape(l.employee_code) << "\","
            << "\"user_name\":\"" << jsonEscape(l.user_name) << "\","
            << "\"department\":\"" << jsonEscape(l.department) << "\","
            << "\"event_type\":\"" << jsonEscape(l.event_type) << "\","
            << "\"status\":\"" << jsonEscape(l.status) << "\","
            << "\"similarity\":" << l.similarity << ","
            << "\"timestamp\":\"" << jsonEscape(l.timestamp) << "\""
            << "}";
      }
      oss << "]}";
      return oss.str();
    }

    if (method == "GET" && path == "/api/attendance/export")
    {
      out_content_type = "text/csv; charset=utf-8";
      return service_.exportCsv();
    }

    out_status_code = 404;
    return R"({"error":"Endpoint tidak ditemukan"})";
  }

  void HttpServer::handleClient(int client_fd)
  {
    char buf[8192];
    std::string raw;
    int content_length = 0;
    size_t header_end = std::string::npos;

    while (running_)
    {
      int n = recv(client_fd, buf, sizeof(buf) - 1, 0);
      if (n <= 0)
        break;
      buf[n] = '\0';
      raw.append(buf, static_cast<size_t>(n));

      if (header_end == std::string::npos)
      {
        header_end = raw.find("\r\n\r\n");
        if (header_end != std::string::npos)
        {
          std::string headers = raw.substr(0, header_end);
          std::string lower_headers = headers;
          std::transform(lower_headers.begin(), lower_headers.end(), lower_headers.begin(),
                         [](unsigned char c)
                         { return static_cast<char>(std::tolower(c)); });
          std::string cl_key = "content-length:";
          auto cl_pos = lower_headers.find(cl_key);
          if (cl_pos != std::string::npos)
          {
            auto line_end = lower_headers.find("\r\n", cl_pos);
            std::string val_str = lower_headers.substr(cl_pos + cl_key.size(),
                                                       line_end - (cl_pos + cl_key.size()));
            try
            {
              content_length = std::stoi(val_str);
            }
            catch (...)
            {
              content_length = 0;
            }
          }
        }
      }

      if (header_end != std::string::npos)
      {
        size_t body_start = header_end + 4;
        if (static_cast<int>(raw.size() - body_start) >= content_length)
        {
          break;
        }
      }
    }

    if (header_end == std::string::npos)
    {
      closeSocketFd(client_fd);
      return;
    }

    std::string request_line = raw.substr(0, raw.find("\r\n"));
    std::istringstream rls(request_line);
    std::string method, full_target;
    rls >> method >> full_target;

    std::string path = full_target;
    auto qpos = path.find('?');
    if (qpos != std::string::npos)
    {
      path = path.substr(0, qpos);
    }

    std::string body = raw.substr(header_end + 4);
    if (content_length > 0 && static_cast<int>(body.size()) > content_length)
    {
      body = body.substr(0, static_cast<size_t>(content_length));
    }

    std::string content_type;
    int status_code = 200;
    std::string payload = routeRequest(method, path, body, content_type, status_code);

    std::string status_text = "OK";
    if (status_code == 400)
      status_text = "Bad Request";
    else if (status_code == 404)
      status_text = "Not Found";

    std::ostringstream resp;
    resp << "HTTP/1.1 " << status_code << " " << status_text << "\r\n"
         << "Content-Type: " << content_type << "\r\n"
         << "Content-Length: " << payload.size() << "\r\n"
         << "Access-Control-Allow-Origin: *\r\n"
         << "Connection: close\r\n\r\n"
         << payload;

    std::string resp_str = resp.str();
    size_t sent = 0;
    while (sent < resp_str.size())
    {
      int s = send(client_fd, resp_str.data() + sent,
                   static_cast<int>(resp_str.size() - sent), 0);
      if (s <= 0)
        break;
      sent += static_cast<size_t>(s);
    }

    closeSocketFd(client_fd);
  }

  bool HttpServer::start()
  {
#if defined(_WIN32)
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
      Logger::error("WSAStartup gagal.");
      return false;
    }
#endif

    server_fd_ = static_cast<int>(socket(AF_INET, SOCK_STREAM, 0));
    if (server_fd_ < 0)
    {
      Logger::error("Gagal membuat socket HTTP.");
      return false;
    }

    int opt = 1;
#if !defined(_WIN32)
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#else
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char *>(&opt), sizeof(opt));
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(config_.port));
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd_, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0)
    {
      Logger::error("Gagal bind port " + std::to_string(config_.port));
      closeSocketFd(server_fd_);
      return false;
    }

    if (listen(server_fd_, 64) < 0)
    {
      Logger::error("Gagal listen pada socket.");
      closeSocketFd(server_fd_);
      return false;
    }

    running_ = true;
    Logger::info("Server Web C++ berjalan di http://localhost:" + std::to_string(config_.port));

    while (running_)
    {
      sockaddr_in client_addr{};
      socklen_t client_len = sizeof(client_addr);
      int client_fd = static_cast<int>(accept(server_fd_, reinterpret_cast<sockaddr *>(&client_addr), &client_len));
      if (client_fd < 0)
      {
        if (!running_)
          break;
        continue;
      }
      std::thread(&HttpServer::handleClient, this, client_fd).detach();
    }

    return true;
  }

  void HttpServer::stop()
  {
    running_ = false;
    closeSocketFd(server_fd_);
    server_fd_ = -1;
#if defined(_WIN32)
    WSACleanup();
#endif
  }

  std::string HttpServer::renderWebAppHtml()
  {
    return R"HTML(<!DOCTYPE html>
<html lang="id">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>Absensi Face ID — C++ Web System</title>
  <style>
    :root {
      --bg: #0f172a;
      --card: #1e293b;
      --text: #f8fafc;
      --muted: #94a3b8;
      --accent: #38bdf8;
      --ok: #22c55e;
      --warn: #f59e0b;
      --err: #ef4444;
      --border: #334155;
    }
    * { box-sizing: border-box; font-family: system-ui, -apple-system, sans-serif; }
    body { margin: 0; background: var(--bg); color: var(--text); }
    header {
      background: #020617; border-bottom: 1px solid var(--border);
      padding: 16px 28px; display: flex; justify-content: space-between; align-items: center;
    }
    header h1 { margin: 0; font-size: 1.2rem; }
    .badge { background: rgba(56,189,248,.15); color: var(--accent); padding: 4px 10px; border-radius: 999px; font-size: .8rem; }
    .container { max-width: 1200px; margin: 24px auto; padding: 0 20px; display: grid; grid-template-columns: 1fr 1fr; gap: 20px; }
    .card { background: var(--card); border: 1px solid var(--border); border-radius: 12px; padding: 20px; }
    .full { grid-column: 1 / -1; }
    h2 { margin: 0 0 14px; font-size: 1rem; color: var(--accent); }
    label { display: block; font-size: .85rem; color: var(--muted); margin-top: 10px; margin-bottom: 4px; }
    input, select, textarea {
      width: 100%; padding: 10px; border-radius: 8px; border: 1px solid var(--border);
      background: #0f172a; color: var(--text); font-size: .9rem;
    }
    video, canvas { width: 100%; max-height: 240px; background: #020617; border-radius: 8px; margin-top: 8px; object-fit: cover; transform: scaleX(-1); }
    .row { display: flex; gap: 10px; margin-top: 12px; flex-wrap: wrap; }
    button {
      padding: 10px 16px; border: none; border-radius: 8px; cursor: pointer;
      font-weight: 600; font-size: .88rem; background: var(--accent); color: #020617;
    }
    button.secondary { background: #334155; color: var(--text); }
    .status-box { margin-top: 12px; padding: 12px; border-radius: 8px; background: #0f172a; border: 1px solid var(--border); font-size: .88rem; white-space: pre-wrap; }
    table { width: 100%; border-collapse: collapse; margin-top: 10px; font-size: .86rem; }
    th, td { border-bottom: 1px solid var(--border); padding: 8px 10px; text-align: left; }
    th { color: var(--muted); }
    @media (max-width: 820px) { .container { grid-template-columns: 1fr; } }
  </style>
</head>
<body>
  <header>
    <h1>Sistem Absensi Face ID (Full C++ Backend &amp; Web Server)</h1>
    <span class="badge">C++17 HTTP/1.1 + Face Engine</span>
  </header>

  <div class="container">
    <section class="card">
      <h2>1. Verifikasi Wajah &amp; Absensi</h2>
      <video id="video" autoplay playsinline></video>
      <canvas id="canvas" style="display:none;"></canvas>
      <div class="row">
        <button type="button" class="secondary" onclick="startCamera()">Aktifkan Kamera</button>
        <button type="button" onclick="captureAndVerify()">Scan &amp; Absen Sekarang</button>
      </div>
      <label>Atau masukkan token/frame wajah (untuk uji tanpa kamera)</label>
      <input id="manualFrameVerify" placeholder="Contoh: face_frame_budi_01" />
      <label>Jenis Absensi</label>
      <select id="eventType">
        <option value="AUTO">Otomatis (CHECK_IN / CHECK_OUT)</option>
        <option value="CHECK_IN">CHECK_IN (Masuk)</option>
        <option value="CHECK_OUT">CHECK_OUT (Pulang)</option>
      </select>
      <div id="verifyResult" class="status-box">Menunggu verifikasi wajah...</div>
    </section>

    <section class="card">
      <h2>2. Daftarkan Face ID Pengguna Baru</h2>
      <label>NIM</label>
      <input id="empCode" placeholder="Contoh: EMP-101" />
      <label>Nama Lengkap</label>
      <input id="empName" placeholder="Contoh: Budi Santoso" />
      <label>Departemen / Kelas</label>
      <input id="empDept" placeholder="Contoh: Teknik Informatika" />
      <label>Role</label>
      <input id="empRole" placeholder="Contoh: Pegawai/mahasiswa" />
      <label>Token/Frame Wajah (otomatis terisi jika kamera aktif, atau isi manual)</label>
      <input id="manualFrameEnroll" placeholder="Contoh: face_frame_budi_01" />
      <div class="row">
        <button type="button" class="secondary" onclick="grabFrameToEnroll()">Ambil Frame dari Kamera</button>
        <button type="button" onclick="enrollUser()">Simpan Face ID</button>
      </div>
      <div id="enrollResult" class="status-box">Siap mendaftarkan wajah.</div>
    </section>

    <section class="card full">
      <h2>3. Riwayat Absensi &amp; Pengguna Terdaftar</h2>
      <div class="row">
        <button type="button" class="secondary" onclick="refreshAll()">Refresh Data</button>
        <a href="/api/attendance/export" download="attendance_logs.csv"><button type="button">Export CSV</button></a>
      </div>
      <table>
        <thead>
          <tr>
            <th>Waktu</th><th>Kode</th><th>Nama</th><th>Departemen</th><th>Tipe</th><th>Status</th><th>Similarity</th>
          </tr>
        </thead>
        <tbody id="logsBody"></tbody>
      </table>
      <h2 style="margin-top:20px;">Pengguna Terdaftar</h2>
      <table>
        <thead>
          <tr><th>Kode</th><th>Nama</th><th>Departemen</th><th>Role</th><th>Terdaftar</th></tr>
        </thead>
        <tbody id="usersBody"></tbody>
      </table>
    </section>
  </div>

  <script>
    async function startCamera() {
      try {
        const stream = await navigator.mediaDevices.getUserMedia({ video: true });
        document.getElementById('video').srcObject = stream;
      } catch (e) {
        alert('Kamera tidak tersedia/diizinkan: ' + e.message + '. Anda tetap bisa menguji dengan token frame manual.');
      }
    }

function captureFrameData() {
  const video = document.getElementById('video');
  const canvas = document.getElementById('canvas');
  if (video.srcObject && video.videoWidth > 0) {
    canvas.width = video.videoWidth;
    canvas.height = video.videoHeight;
    const ctx = canvas.getContext('2d');
    ctx.drawImage(video, 0, 0, canvas.width, canvas.height);
    return canvas.toDataURL('image/jpeg', 0.75);
  }
  return '';
}


    function grabFrameToEnroll() {
      const dataUrl = captureFrameData();
      if (dataUrl) {
        document.getElementById('manualFrameEnroll').value = dataUrl;
      } else {
        alert('Kamera belum aktif. Isi token manual pada kolom yang tersedia.');
      }
    }

    async function enrollUser() {
      const payload = {
        employee_code: document.getElementById('empCode').value.trim(),
        name: document.getElementById('empName').value.trim(),
        department: document.getElementById('empDept').value.trim(),
        role: document.getElementById('empRole').value.trim(),
        image_payload: document.getElementById('manualFrameEnroll').value.trim() || captureFrameData(),
        liveness_challenge: 'blink_ok'
      };
      const res = await fetch('/api/enroll', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload)
      });
      const data = await res.json();
      document.getElementById('enrollResult').textContent = JSON.stringify(data, null, 2);
      refreshAll();
    }

    async function captureAndVerify() {
      const payload = {
        image_payload: document.getElementById('manualFrameVerify').value.trim() || captureFrameData(),
        event_type: document.getElementById('eventType').value,
        liveness_challenge: 'blink_ok'
      };
      const res = await fetch('/api/attendance/verify', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload)
      });
      const data = await res.json();
      document.getElementById('verifyResult').textContent = JSON.stringify(data, null, 2);
      refreshAll();
    }

    async function refreshAll() {
      const [logsRes, usersRes] = await Promise.all([
        fetch('/api/attendance/logs'),
        fetch('/api/users')
      ]);
      const logsData = await logsRes.json();
      const usersData = await usersRes.json();

      const logsBody = document.getElementById('logsBody');
      logsBody.innerHTML = (logsData.logs || []).map(l => `
        <tr>
          <td>${l.timestamp}</td>
          <td>${l.employee_code}</td>
          <td>${l.user_name}</td>
          <td>${l.department}</td>
          <td>${l.event_type}</td>
          <td>${l.status}</td>
          <td>${Number(l.similarity).toFixed(4)}</td>
        </tr>
      `).join('');

      const usersBody = document.getElementById('usersBody');
      usersBody.innerHTML = (usersData.users || []).map(u => `
        <tr>
          <td>${u.employee_code}</td>
          <td>${u.name}</td>
          <td>${u.department}</td>
          <td>${u.role}</td>
          <td>${u.enrolled_at}</td>
        </tr>
      `).join('');
    }

    refreshAll();
  </script>
</body>
</html>)HTML";
  }

} // namespace absensi
