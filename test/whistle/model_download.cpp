#include <HalLuaHttp.h>

#include <cassert>
#include <iostream>

#include "LuaWhistleModel.h"
#include "WhistleModelDownload.h"
#include "WhistleModelLease.h"
#include "host.h"
#include "network/HttpDownloader.h"
extern "C" {
#include <lualib.h>
}
const char* finalPath = "/.crosscub/models/whistle_d4.cact";
const char* partPath = "/.crosscub/models/whistle_d4.cact.download";
const char* backupPath = "/.crosscub/models/whistle_d4.cact.previous";
std::string read(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
void put(const char* p, const std::string& b) {
  std::filesystem::create_directories(std::filesystem::path(disk(p)).parent_path());
  std::ofstream(disk(p), std::ios::binary).write(b.data(), b.size());
}
int main(int argc, char** argv) {
  assert(argc == 3);
  sdRoot = argv[1];
  const auto model = read(argv[2]);
  assert(model.size() == 14515887);
  auto reset = [&] {
    std::filesystem::remove_all(sdRoot);
    std::filesystem::create_directories(sdRoot);
    fixture({});
    mounted = wifi = true;
    readonly = shortWrite = renameFail = taskFail = false;
    capacity = 100000000;
    onRead = nullptr;
  };
  auto run = [&](ink::WhistleModelDownload& d, bool download) {
    assert(d.start(download));
    assert(d.busy());
    assert(!d.start(download));
    vTaskDelay(1);
    assert(!d.busy());
  };
  reset();
  {
    ink::WhistleModelDownload d;
    networkAllowed = false;
    auto* L = luaL_newstate();
    luaL_openlibs(L);
    lua_newtable(L);
    ink::registerWhistleModel(L, d);
    lua_setglobal(L, "smudge");
    auto lua = [&](const char* s) {
      int rc = luaL_dostring(L, s);
      if (rc) std::cerr << lua_tostring(L, -1) << "\n";
      assert(!rc);
    };
    lua("assert(not smudge.whistle_model_download()); assert(smudge.whistle_model_check());local "
        "s,n,t,e,b=smudge.whistle_model_poll();assert(s=='checking' and n==0 and t==14515887 and "
        "b);smudge.whistle_model_cancel()");
    d.close();
    assert(requests.empty());
    networkAllowed = true;
    lua("assert(smudge.whistle_model_download());smudge.whistle_model_cancel()");
    d.close();
    lua("local s=smudge.whistle_model_poll();assert(s=='cancelled')");
    lua_close(L);
  }
  reset();
  {
    ink::WhistleModelDownload d;
    run(d, false);
    assert(std::string(d.state()) == "error");
    assert(requests.empty());
  }
  reset();
  fixture({{302, "", "https://release-assets.githubusercontent.com/fixture", "", true}, {200, model, "", "", true}});
  {
    ink::WhistleModelDownload d;
    run(d, true);
    assert(std::string(d.state()) == "ready");
    assert(read(disk(finalPath)) == model);
    assert(d.downloaded() == model.size());
    assert(requests.size() == 2);
    for (auto& r : requests) {
      assert(r.config.crt_bundle_attach == esp_crt_bundle_attach && !r.config.skip_cert_common_name_check &&
             r.config.disable_auto_redirect);
      assert(r.headers.count("Authorization") == 0);
    }
  }
  {
    ink::WhistleModelDownload d;
    fixture({});
    run(d, true);
    assert(std::string(d.state()) == "ready");
    assert(requests.empty());
  }
  // Real expected model bytes, actual SHA implementation and local files, not a synthetic digest.
  for (auto body : {model.substr(0, model.size() - 1), model + "x", std::string(model.size(), 'x')}) {
    reset();
    put(finalPath, "recoverable-corrupt-file");
    fixture({{200, std::move(body), "", "", true}});
    ink::WhistleModelDownload d;
    run(d, true);
    assert(std::string(d.state()) == "error");
    assert(read(disk(finalPath)) == "recoverable-corrupt-file");
    assert(!Storage.exists(partPath));
  }
  for (int fault = 0; fault < 8; fault++) {
    reset();
    put(finalPath, "previous-bytes");
    fixture({{200, model, "", "", true}});
    ink::WhistleModelDownload d;
    if (fault == 0) wifi = false;
    if (fault == 1) mounted = false;
    if (fault == 2) capacity = 1;
    if (fault == 3) readonly = true;
    if (fault == 4) shortWrite = true;
    if (fault == 5) renameFail = true;
    if (fault == 6) onRead = [&] { d.cancel(); };
    if (fault == 7) onRead = [] { mounted = false; };
    run(d, true);
    assert(std::string(d.state()) != "ready");
    mounted = true;
    assert(read(disk(finalPath)) == "previous-bytes");
    onRead = nullptr;
  }
  reset();
  put(backupPath, model);
  put(partPath, "abandoned");
  {
    ink::WhistleModelDownload d;
    run(d, false);
    assert(std::string(d.state()) == "ready");
    assert(read(disk(finalPath)) == model);
    assert(!Storage.exists(partPath));
    assert(requests.empty());
  }
  reset();
  put(backupPath, model);
  put(finalPath, "torn final");
  {
    ink::WhistleModelDownload d;
    run(d, false);
    assert(std::string(d.state()) == "ready");
    assert(read(disk(finalPath)) == model);
  }
  reset();
  {
    ink::WhistleModelDownload d;
    assert(ink::whistleModel::acquire());
    assert(!d.start(true));
    ink::whistleModel::release();
    taskFail = true;
    assert(!d.start(true));
    assert(!ink::whistleModel::held.load());
    taskFail = false;
    assert(d.start(true));
    d.close();
    assert(!d.busy());
    assert(std::string(d.state()) == "cancelled");
  }
  reset();
  fixture({{302, "", "http://github.com/insecure", "", true}});
  {
    ink::WhistleModelDownload d;
    run(d, true);
    assert(std::string(d.state()) == "error");
    assert(requests.size() == 1);
  }
  reset();
  fixture({{302, "", "https://cdn.example.org/file", "", true}, {200, "bounded", "", "", true}});
  HttpDownloader::DownloadOptions opts;
  opts.maxBytes = 3;
  opts.bearer = "canary-secret";
  opts.headers = {{"X-Secret", "canary"}};
  assert(HttpDownloader::downloadToFile("https://example.org/start", partPath, nullptr, nullptr, "", "", opts) !=
         HttpDownloader::OK);
  assert(!Storage.exists(partPath));
  assert(requests[0].headers.at("Authorization") == "Bearer canary-secret");
  assert(!requests[1].headers.count("Authorization") && !requests[1].headers.count("X-Secret"));
  std::cout << "PASS production async installer + HTTP: real 14515887-byte SHA install, progress, short/long/corrupt, "
               "preservation, WiFi/SD/full/read-only/write/rename/unmount/cancel, restart, lease, task failure, "
               "TLS/redirect/auth/byte bounds; hardware+HTTP fixture\n";
}
