#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
using String = std::string;
class Stream {
 public:
  virtual ~Stream() = default;
  virtual size_t write(const uint8_t*, size_t) = 0;
};
template <class... T>
void logIgnore(T&&...) {}
#define LOG_ERR(...) logIgnore(__VA_ARGS__)
#define LOG_DBG(...) logIgnore(__VA_ARGS__)
#define LOG_INF(...) logIgnore(__VA_ARGS__)
#define CROSSSMUDGE_VERSION "test"
#define WL_CONNECTED 1
inline uint32_t clockMs = 0;
inline uint32_t millis() { return clockMs++; }
inline void delay(int n) { clockMs += n; }
inline struct {
  unsigned getFreeHeap() { return 100000; }
  unsigned getMaxAllocHeap() { return 100000; }
} ESP;
inline bool wifi = true;
inline struct {
  int status() { return wifi ? 1 : 0; }
  int RSSI() { return -40; }
} WiFi;
class WifiPowerSaveGuard {};
template <class T>
auto makeUniqueNoThrow(size_t n) {
  return std::make_unique<T>(n);
}
namespace base64 {
inline String encode(const char* s) { return std::string("encoded:") + s; }
}  // namespace base64
constexpr int O_WRONLY = 1, O_APPEND = 2;
#include <filesystem>
#include <fstream>
inline std::string sdRoot;
inline bool mounted = true, readonly = false, shortWrite = false, renameFail = false;
inline uint64_t capacity = 100000000;
inline unsigned removeCalls = 0;
inline bool renameAcknowledged = true;
inline std::map<std::string, std::string> files;  // unused legacy fixture reset
inline std::function<void()> onRead;
inline std::string disk(const char* p) { return sdRoot + p; }
class HalFile {
  std::fstream f;
  std::string path;

 public:
  HalFile() = default;
  HalFile(HalFile&&) = default;
  HalFile& operator=(HalFile&&) = default;
  explicit HalFile(const char* p, bool write = false, bool append = false) : path(disk(p)) {
    if (mounted)
      f.open(path, std::ios::binary | (append  ? std::ios::out | std::ios::app
                                       : write ? std::ios::out | std::ios::trunc
                                               : std::ios::in));
  }
  explicit operator bool() const { return f.is_open() && mounted; }
  size_t size() { return fileSize(); }
  size_t fileSize() { return mounted && std::filesystem::exists(path) ? std::filesystem::file_size(path) : 0; }
  int read(void* p, size_t n) {
    if (!mounted) return -1;
    f.read((char*)p, n);
    return f.gcount();
  }
  size_t write(const uint8_t* p, size_t n) {
    if (!mounted || readonly || shortWrite) return 0;
    f.write((const char*)p, n);
    return f ? n : 0;
  }
  bool sync() {
    f.flush();
    return bool(f) && mounted;
  }
  bool close() {
    bool ok = mounted;
    f.close();
    return ok;
  }
  bool rename(const char* p) {
    f.close();
    if (renameFail || readonly || !mounted || std::filesystem::exists(disk(p))) return false;
    std::filesystem::rename(path, disk(p));
    return true;
  }
};
inline struct StorageFake {
  bool ready() const { return mounted; }
  bool exists(const char* p) { return mounted && std::filesystem::exists(disk(p)); }
  bool remove(const char* p) {
    ++removeCalls;
    return mounted && !readonly && std::filesystem::remove(disk(p));
  }
  bool openFileForRead(const char*, const char* p, HalFile& out) {
    out = HalFile(p);
    return bool(out);
  }
  bool openFileForWrite(const char*, const char* p, HalFile& out) {
    if (readonly || !mounted) return false;
    out = HalFile(p, true);
    return bool(out);
  }
  HalFile open(const char* p, int flags = 0) { return HalFile(p, flags & O_WRONLY, flags & O_APPEND); }
  bool ensureDirectoryExists(const char* p) {
    if (!mounted || readonly) return false;
    std::filesystem::create_directories(disk(p));
    return true;
  }
  uint64_t totalBytes() { return capacity; }
  uint64_t usedBytes() { return 0; }
  bool rename(const char* a, const char* b) {
    if (!mounted || readonly || renameFail || exists(b)) return false;
    std::filesystem::rename(disk(a), disk(b));
    return true;
  }
} Storage;
inline void (*queued)(void*) = nullptr;
inline void* queuedArg = nullptr;
inline bool taskFail = false;
inline void vTaskDelete(void*) {}
inline unsigned taskSleeps = 0;
inline void vTaskDelay(unsigned n) {
  if (n) ++taskSleeps;
  clockMs += n;
  if (queued) {
    auto f = queued;
    queued = nullptr;
    f(queuedArg);
  }
}
inline int xTaskCreate(void (*f)(void*), const char*, unsigned, void* p, int, void*) {
  if (taskFail) return 0;
  queued = f;
  queuedArg = p;
  return 1;
}
#define pdPASS 1
#define pdMS_TO_TICKS(n) (n)
using esp_err_t = int;
constexpr int ESP_OK = 0, HTTP_EVENT_ON_HEADER = 1, HTTP_METHOD_POST = 1, HTTP_METHOD_PUT = 2;
struct esp_http_client_event_t {
  int event_id;
  void* user_data;
  const char* header_key;
  const char* header_value;
};
inline int esp_crt_bundle_attach(void*) { return 0; }
inline const char* esp_err_to_name(int) { return "fixture"; }
struct esp_http_client_config_t {
  const char* url = nullptr;
  int buffer_size = 0, buffer_size_tx = 0, timeout_ms = 0;
  int (*crt_bundle_attach)(void*) = nullptr;
  bool keep_alive_enable = false, disable_auto_redirect = false, skip_cert_common_name_check = false;
  int (*event_handler)(esp_http_client_event_t*) = nullptr;
  void* user_data = nullptr;
};
struct Response {
  int status = 200;
  std::string body = "body", location, auth;
  bool complete = true;
  int64_t reportedLength = -2;  // -2 reports body size; 0 is chunked/absent length, -1 is SDK header error.
  std::string contentRange;
  bool stallAtEnd = false;
};
inline std::vector<Response> responses;
inline size_t nextResponse = 0;
struct Client {
  esp_http_client_config_t config;
  Response response;
  size_t read = 0;
  std::map<std::string, std::string> headers;
  std::string sent;
  int method = 0;
  size_t openedBodySize = 0;
};
using esp_http_client_handle_t = Client*;
#define ESP_ERR_HTTP_EAGAIN 11
inline int esp_http_client_set_timeout_ms(Client*, int) { return 0; }
inline std::vector<Client> requests;
inline esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t* c) {
  if (nextResponse >= responses.size()) return nullptr;
  return new Client{*c, responses[nextResponse++], 0, {}, "", 0};
}
inline int esp_http_client_set_header(Client* c, const char* k, const char* v) {
  c->headers[k] = v;
  return 0;
}
inline int esp_http_client_set_method(Client* c, int m) {
  c->method = m;
  return 0;
}
inline int esp_http_client_open(Client* c, size_t bodySize) {
  c->openedBodySize = bodySize;
  return 0;
}
inline int esp_http_client_write(Client* c, const char* b, size_t n) {
  c->sent.append(b, n);
  return static_cast<int>(n);
}
inline int64_t esp_http_client_fetch_headers(Client* c) {
  auto send = [&](const char* k, const std::string& v) {
    if (!v.empty()) {
      esp_http_client_event_t e{HTTP_EVENT_ON_HEADER, c->config.user_data, k, v.c_str()};
      c->config.event_handler(&e);
    }
  };
  send("Location", c->response.location);
  send("WWW-Authenticate", c->response.auth);
  send("Content-Range", c->response.contentRange);
  return c->response.reportedLength == -2 ? static_cast<int64_t>(c->response.body.size()) : c->response.reportedLength;
}
inline int esp_http_client_get_status_code(Client* c) { return c->response.status; }
inline int esp_http_client_read(Client* c, char* p, size_t n) {
  if (onRead) onRead();
  if (c->response.stallAtEnd && c->read == c->response.body.size()) {
    clockMs += 5000;
    return -ESP_ERR_HTTP_EAGAIN;
  }
  n = std::min(n, c->response.body.size() - c->read);
  memcpy(p, c->response.body.data() + c->read, n);
  c->read += n;
  return static_cast<int>(n);
}
inline bool esp_http_client_is_complete_data_received(Client* c) { return c->response.complete; }
inline void esp_http_client_cleanup(Client* c) {
  requests.push_back(*c);
  delete c;
}
inline int esp_http_client_get_and_clear_last_tls_error(Client*, int*, int*) { return 0; }
inline void fixture(std::vector<Response> r) {
  responses = std::move(r);
  nextResponse = 0;
  requests.clear();
  files.clear();
  removeCalls = 0;
  renameAcknowledged = true;
}