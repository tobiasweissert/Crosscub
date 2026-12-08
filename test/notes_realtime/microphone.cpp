#include <cassert>
#include <cstdio>

#include "hal/NotesMicrophone.h"
#include "mic_fixture.h"
int main() {
  for (unsigned rate : {0u, 15999u, 16001u, 23999u, 24001u, 48000u}) {
    NotesMicrophone mic;
    assert(!mic.begin(rate));
    assert(!rail && creates == 0 && railPowerUps == 0);
    assert(mic.close());
  }
  {
    NotesMicrophone mic;
    assert(mic.begin(16000));
    assert(sampleRate == 16000 && rail && clk == 19 && data == 20);
    assert(mic.close());
  }
  resetMic();
  {
    NotesMicrophone mic;
    mic.stop();
    assert(!mic.begin());
    assert(!rail && creates == 0 && railPowerUps == 0);
  }
  resetMic();
  {
    NotesMicrophone mic;
    assert(mic.begin());
    assert(rail && sampleRate == 24000 && clk == 19 && data == 20);
    unsigned char bytes[256];
    assert(mic.read(bytes, sizeof(bytes)) == 256);
    mic.stop();
    assert(!rail);
    assert(mic.read(bytes, sizeof(bytes)) == 0);
    assert(mic.close());
    assert(disables == 1 && deletes == 1);
  }
  resetMic();
  initError = true;
  {
    NotesMicrophone mic;
    assert(!mic.begin());
    assert(!rail);
    assert(mic.close());
    assert(deletes == 1);
  }
  resetMic();
  duringCreate = [](NotesMicrophone* p) { p->stop(); };
  {
    NotesMicrophone mic;
    activeMic = &mic;
    assert(!mic.begin());
    assert(!rail);
    assert(mic.close());
    assert(deletes == 1);
  }
  puts("Notes actual Sticky PDM adapter rail/pins/24k/stop/init cancellation OK (scripted IDF)");
}
