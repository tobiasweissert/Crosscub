#include <Arduino.h>
#include <HalStorage.h>
#include <esp_heap_caps.h>
#include <freertos/task.h>

#include <cassert>
#include <cstdio>
#include <cstring>
#include <new>

#include "Dictation.h"
#include "WhistleOffline.h"
#include "mic_fixture.h"
#include "network/NotesDictation.h"
#include "util/PluginHttp.h"

static int failNothrowAfter = -1;
void* operator new(size_t n, const std::nothrow_t&) noexcept {
  if (failNothrowAfter == 0) return nullptr;
  if (failNothrowAfter > 0) --failNothrowAfter;
  try {
    return ::operator new(n);
  } catch (...) {
    return nullptr;
  }
}
// Production workers + production checked HAL; only hardware/provider/model boundaries are scripted.
extern "C" int whistle_offline_session(WhistleRead, WhistleCancel, void*, const float*, size_t, int, char* out, size_t,
                                       WhistleMetrics*, const WhistleModelDirectory*) {
  assert(!rail);
  strcpy(out, "fixture");
  return WHISTLE_OK;
}
static void waitFor(const std::function<bool()>& ready) {
  for (int i = 0; i < 5000 && !ready(); ++i) delay(1);
  assert(ready());
}
int main(int argc, char** argv) {
  assert(argc == 2);
  const bool liveFirst = strstr(argv[1], "live") != nullptr;
  const bool failDisable = strstr(argv[1], "disable") != nullptr;
  const bool failDelete = strstr(argv[1], "delete") != nullptr;
  std::atomic<bool> releaseNetwork{false};
  unsigned networkCalls = 0;
  pluginhttp::fixture = [&](auto&, auto& outgoing, auto& incoming, auto& cancel) {
    ++networkCalls;
    std::string out;
    assert(outgoing(out));
    assert(incoming(R"({"type":"session.updated"})"));
    out.clear();
    if (!outgoing(out)) return false;
    while (!releaseNetwork.load() && !cancel()) delay(1);
    return false;
  };
  extraFiles["/.crosscub/models/whistle_d4.cact"] = "fixture";
  NotesDictation live;
  ink::Dictation offline;
  if (!strcmp(argv[1], "controls")) {
    // Every pre-capture failure must hand back a healthy lease.
    for (int allocation : {0, 1}) {
      failNothrowAfter = allocation;
      assert(!live.start());
      failNothrowAfter = -1;
      assert(offline.start(0));
      offline.close();
    }
    failAllocation = true;
    assert(!live.start());
    assert(offline.start(0));
    waitFor([&] { return !offline.busy(); });
    failAllocation = false;
    for (const char* name : {"whistle", "notes-stt"}) {
      failTaskName = name;
      if (!strcmp(name, "whistle"))
        assert(!offline.start(0));
      else
        assert(!live.start());
      failTaskName = "";
      assert(offline.start(0));
      offline.cancel();
      offline.close();
      assert(!rail);
    }
    failTaskName = "notes-pdm";
    releaseNetwork = true;
    assert(live.start());
    waitFor([&] { return !live.snapshot().busy; });
    failTaskName = "";
    releaseNetwork = false;
    initError = true;
    assert(offline.start(0));
    waitFor([&] { return !offline.busy(); });
    assert(!rail && *offline.error());
    assert(live.start());
    waitFor([&] { return !live.snapshot().busy; });
    initError = false;
    for (bool* fault : {&createError, &enableError}) {
      *fault = true;
      assert(offline.start(0));
      waitFor([&] { return !offline.busy(); });
      assert(!rail && *offline.error());
      assert(live.start());
      waitFor([&] { return !live.snapshot().busy; });
      assert(!rail);
      *fault = false;
    }
    // Lifecycle/sleep close must drain an admitted but pending worker, not just clear busy.
    holdTasks = true;
    assert(offline.start(0));
    std::atomic<bool> closed{false};
    std::thread closer([&] {
      offline.close();
      closed = true;
    });
    delay(20);
    assert(!closed && offline.busy());
    holdTasks = false;
    closer.join();
    assert(closed && !offline.busy() && !rail);
    assert(offline.start(0));
    offline.stop();
    offline.close();
    assert(!rail);
    releaseNetwork = false;
    assert(live.start());
    waitFor([&] { return std::string(live.snapshot().status) == "Listening"; });
    live.cancel();
    releaseNetwork = true;
    live.close();
    assert(!rail);
    holdTasks = true;
    assert(live.start());
    live.cancel();
    holdTasks = false;
    waitFor([&] { return !live.snapshot().busy; });
    assert(offline.start(0));
    waitFor([&] { return !strcmp(offline.state(), "recording"); });
    live.stop();
    assert(rail);
    offline.close();
    assert(offline.start(0));
    waitFor([&] { return !offline.busy(); });
    assert(!strcmp(offline.state(), "ready"));
    puts("shared microphone allocation/task/begin/cancel/stop/sleep drain controls PASS");
    return 0;
  }
  disableError = failDisable;
  deleteError = failDelete;
  if (liveFirst) {
    assert(live.start());
    waitFor([&] { return std::string(live.snapshot().status) == "Listening"; });
    live.stop();
    releaseNetwork = true;
    waitFor([&] { return !live.snapshot().busy; });
    assert(!rail);
    const unsigned before = creates, openedBefore = modelOpens, poweredBefore = railPowerUps;
    if (failDisable || failDelete) {
      assert(!offline.start(0));  // RED: completed live worker still owns quarantined I2S.
      assert(!live.start());
      assert(railPowerUps == poweredBefore && modelOpens == openedBefore && creates == before && !rail &&
             networkCalls == 1);
    } else {
      assert(offline.start(0));
      waitFor([&] { return !strcmp(offline.state(), "recording"); });
      live.stop();  // A completed former owner must not power down its successor.
      assert(rail);
      assert(!live.start());
      waitFor([&] { return !offline.busy(); });
      assert(!strcmp(offline.state(), "ready") && sampleRate == 16000 && !rail);
    }
  } else {
    assert(offline.start(0));
    waitFor([&] { return !offline.busy(); });
    assert(!rail);
    const unsigned before = creates, openedBefore = modelOpens, poweredBefore = railPowerUps;
    if (failDisable || failDelete) {
      assert(!live.start());
      assert(!offline.start(0));
      assert(railPowerUps == poweredBefore && modelOpens == openedBefore && creates == before && !rail &&
             networkCalls == 0);
      assert(!strcmp(offline.state(), "error"));
    } else {
      assert(live.start());
      waitFor([&] { return std::string(live.snapshot().status) == "Listening"; });
      live.stop();
      releaseNetwork = true;
      waitFor([&] { return !live.snapshot().busy; });
      assert(!rail && sampleRate == 24000);
    }
  }
  assert(disables >= 1);
  if (failDisable) assert(deletes == 0);
  if (failDelete) assert(deletes == 1);
  printf("shared production microphone admission: %s PASS\n", argv[1]);
}
