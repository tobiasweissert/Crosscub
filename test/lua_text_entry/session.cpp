#include <cassert>
#include <iostream>

#include "src/activities/apps/lua/LuaTextEntry.h"
int main() {
  auto s = std::make_shared<ink::TextEntrySession>();
  auto id = s->request("Title", "Grüße", 32, "text");
  assert(id > 0);
  assert(!s->request("Other", "", 32, "text"));
  ink::TextEntryRequest r;
  assert(s->take(r) && r.id == id && r.value == "Grüße");
  assert(!s->take(r));
  assert(s->poll(id).status == ink::TextEntryStatus::Pending);
  assert(!s->complete(id + 1, false, "stale"));
  assert(s->complete(id, false, "你好"));
  assert(!s->complete(id, false, "twice"));
  auto result = s->poll(id);
  assert(result.status == ink::TextEntryStatus::Done && result.value == "你好");
  assert(s->poll(id).status == ink::TextEntryStatus::Missing);
  auto next = s->request("URL", "https://example.org", 512, "url");
  assert(next != id);
  assert(s->cancel(next));
  assert(!s->complete(next, false, "late"));
  assert(s->poll(next).status == ink::TextEntryStatus::Cancelled);
  assert(!s->request("Bad", "é", 1, "text"));
  assert(!s->request("Bad", "", 0, "text"));
  assert(!s->request("Bad", "", 4097, "text"));
  assert(!s->request(std::string(129, 'x'), "", 32, "text"));
  assert(!s->request("Bad", "", 32, "number"));
  assert(!s->request("Bad", std::string("x\0y", 3), 32, "text"));
  assert(!s->request("Bad", "\xc0\x80", 32, "text"));
  auto limited = s->request("Limit", "", 2, "password");
  assert(s->complete(limited, false, "你好"));
  assert(s->poll(limited).status == ink::TextEntryStatus::Cancelled);
  auto dead = s->request("Dead", "", 32, "text");
  s->invalidate();
  assert(!s->complete(dead, false, "late"));
  assert(!s->request("Dead", "", 32, "text"));
  assert(s->poll(dead).status == ink::TextEntryStatus::Missing);
  std::cout << "text-entry session: admission, UTF8 bounds, once-only completion, cancel, invalidation passed\n";
}