#include <cassert>
#include <cstdio>
#include <cstring>

#include "Dictation.h"
int main() {
  ink::Dictation d;
  assert(!d.supported());
  assert(!d.start(0));
  assert(!d.busy());
  assert(!std::strcmp(d.state(), "unavailable"));
  assert(!*d.text());
  d.stop();
  d.cancel();
  d.close();
  assert(!d.busy());
  assert(!*d.text());
  puts("Unsupported host/simulator production Dictation remains unavailable: PASS");
}
