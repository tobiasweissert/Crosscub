#include <cassert>
#include <iostream>

#include "activities/util/KeyboardEntryActivity.h"
#include "src/activities/apps/lua/LuaTextEntryModal.h"
int main() {
  GfxRenderer renderer;
  MappedInputManager input;
  Activity app;
  auto session = std::make_shared<ink::TextEntrySession>();
  auto id = session->request("URL", "https://example.org/é", 512, "url");
  assert(ink::openTextEntryModal(app, renderer, input, session));
  auto* key = dynamic_cast<KeyboardEntryActivity*>(app.child.get());
  assert(key && key->value == "https://example.org/é" && key->limit == 512 && key->mode == InputType::Url);
  assert(!ink::openTextEntryModal(app, renderer, input, session));
  auto stale = app.callback;
  app.callback(ActivityResult{false, KeyboardResult{"https://new.example"}});
  assert(session->poll(id).value == "https://new.example");
  auto next = session->request("Next", "old", 32, "text");
  stale(ActivityResult{false, KeyboardResult{"late"}});
  assert(session->poll(next).status == ink::TextEntryStatus::Pending);
  assert(ink::openTextEntryModal(app, renderer, input, session));
  app.callback(ActivityResult{true, {}});
  assert(session->poll(next).status == ink::TextEntryStatus::Cancelled);
  auto dead = session->request("Dead", "old", 32, "password");
  assert(ink::openTextEntryModal(app, renderer, input, session));
  auto afterExit = app.callback;
  session->invalidate();
  afterExit(ActivityResult{false, KeyboardResult{"late"}});
  assert(session->poll(dead).status == ink::TextEntryStatus::Missing);
  session.reset();
  afterExit(ActivityResult{false, KeyboardResult{"destroyed"}});
  std::cout << "production modal: native modes, pending, cancel, stale result, invalidated/destroyed VM passed\n";
}