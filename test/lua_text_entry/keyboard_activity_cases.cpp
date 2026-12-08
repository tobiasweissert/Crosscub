struct View {
  int margin, top, width, first;
};
static View view(KeyboardEntryActivity& a, std::string& text) {
  const auto& m = UITheme::getInstance().getMetrics();
  int page = a.renderer.getScreenWidth();
  int available = page - (deviceUsesSideButtonHintGutters(gpio) ? 2 * m.sideButtonHintsWidth : 0);
  int margin = (page - available * m.keyboardTextFieldWidthPercent / 100) / 2;
  int reserve = a.inputType == InputType::Password
                    ? std::max(a.renderer.getTextWidth(12, "[abc]"), a.renderer.getTextWidth(12, "[***]")) + 4
                    : 0;
  int width = page - 2 * margin - reserve;
  return {margin, a.inputStartY(), width, a.inputViewportStart(text, width)};
}
static int failures = 0;
static void check(bool yes, const char* message) {
  if (!yes) {
    fprintf(stderr, "FAIL %s\n", message);
    failures++;
  }
}
static void capture(KeyboardEntryActivity& a, const std::string& path) {
  a.render(Activity::RenderLock{});
  auto& r = a.renderer;
  FILE* f = fopen(path.c_str(), "wb");
  int w = r.getScreenWidth(), h = r.getScreenHeight();
  fprintf(f, "P5\n%d %d\n255\n", w, h);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) fputc(r.isPixelBlack(x, y) ? 0 : 255, f);
  fclose(f);
}
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  std::string out = argv[1];
  for (auto wh : {std::pair<int, int>{480, 800}, {800, 480}}) {
    prod_bounds(wh.first, wh.second);
    auto& r = runner.renderer_;
    MappedInputManager input;
    std::string draft;
    while (draft.size() < 3000) draft += "A long note keeps every word available while the cursor follows the draft. ";
    draft.resize(3072);
    KeyboardEntryActivity a(r, input, "New note", draft, 3072);
    a.onEnter();
    capture(a, out + "/activity-long-" + std::to_string(wh.first) + ".pgm");
    fprintf(stderr, "bounds width=%d cursorY=%d textBottom=%d keysY=%d\n", wh.first, observedCursorY, observedBottom,
            a.keyboardRect().y);
    check(observedCursorY >= 0 && observedCursorY + r.getLineHeight(12) <= a.keyboardRect().y,
          "long draft cursor must stay above keys");
    check(observedBottom <= a.keyboardRect().y, "all rendered text must stay above keys");
    check(observedCursorFound, "actual cursor row rendered");
    check(a.text == draft, "draft preserved");
    input.swipe = MappedInputManager::SwipeDir::Down;
    input.sy = 130;
    input.sx = 100;
    const auto before = a.cursorPos;
    a.loop();
    check(a.cursorPos < before, "text swipe reaches preceding wrapped row even in one-row landscape");
    for (int i = 0; i < 200 && a.cursorPos; i++) a.loop();
    check(a.cursorPos == 0, "full 3072-byte soft-wrap draft reaches beginning");
    input.swipe = MappedInputManager::SwipeDir::Up;
    for (int i = 0; i < 200 && a.cursorPos < draft.size(); i++) a.loop();
    check(a.cursorPos == draft.size(), "full 3072-byte soft-wrap draft reaches end");
    input.swipe = MappedInputManager::SwipeDir::None;
    auto displayed = a.displayTextForCurrentState();
    auto v = view(a, displayed);
    size_t touched = 0;
    check(a.inputFieldTouchTargetFromPoint(v.margin, v.top + 15, touched) ==
                  KeyboardEntryActivity::InputFieldTouchTarget::Cursor &&
              touched == size_t(v.first),
          "scrolled field touch uses global byte offset");
    check(a.inputFieldTouchTargetFromPoint(v.margin, a.keyboardRect().y, touched) ==
              KeyboardEntryActivity::InputFieldTouchTarget::None,
          "keys excluded from field hit testing");
    // Actual Activity loop consumes controlled mapped input, including every LF.
    std::string lines;
    for (int i = 0; i < 96; i++) lines += "é note\n";
    lines += "tail";
    KeyboardEntryActivity lf(r, input, "New note", lines, 3072);
    lf.onEnter();
    input.sy = v.top + 5;
    input.sx = v.margin + 5;
    input.swipe = MappedInputManager::SwipeDir::Down;
    for (int i = 0; i < 110 && lf.cursorPos; i++) lf.loop();
    check(lf.cursorPos == 0, "swipe navigation reaches beginning of 97-line UTF8 draft");
    input.swipe = MappedInputManager::SwipeDir::Up;
    for (int i = 0; i < 110 && lf.cursorPos < lines.size(); i++) lf.loop();
    check(lf.cursorPos == lines.size(), "swipe navigation reaches end past explicit LF");
    input.swipe = MappedInputManager::SwipeDir::None;
    lf.cursorMode = true;
    input.released = int(MappedInputManager::Button::Left);
    lf.loop();
    check(lf.cursorPos == lines.size() - 1, "physical cursor Left preserved");
    input.released = int(MappedInputManager::Button::Right);
    lf.loop();
    check(lf.cursorPos == lines.size(), "physical cursor Right preserved");
    input.released = -1;
    capture(lf, out + "/activity-lines-" + std::to_string(wh.first) + ".pgm");
    check(observedBottom <= lf.keyboardRect().y, "97-line text remains bounded");
    KeyboardEntryActivity shortField(r, input, "New note", "Remember the notebook.", 3072);
    shortField.onEnter();
    capture(shortField, out + "/activity-short-" + std::to_string(wh.first) + ".pgm");
    auto shortText = shortField.displayTextForCurrentState();
    check(view(shortField, shortText).first == 0, "short field unscrolled");
    shortField.insertUtf8("é");
    check(shortField.backspaceUtf8() && shortField.text == "Remember the notebook.", "Unicode insert/delete preserved");
    KeyboardEntryActivity limit(r, input, "New note", draft, 3072);
    limit.onEnter();
    limit.insertUtf8("x");
    check(limit.text == draft, "3072-byte limit preserved without truncation");
    KeyboardEntryActivity password(r, input, "Password", std::string(700, 's'), 0, InputType::Password);
    password.onEnter();
    password.cursorMode = true;
    auto masked = password.displayTextForCurrentState();
    check(masked == std::string(700, '*'), "password remains masked");
    password.render(Activity::RenderLock{});
    check(observedBottom <= password.keyboardRect().y, "long password bounded");
    auto pv = view(password, masked);
    int rows = (observedBottom - pv.top) / r.getLineHeight(12);
    check(password.inputFieldTouchTargetFromPoint(wh.first - pv.margin - 1,
                                                  pv.top + (rows - 1) * r.getLineHeight(12) + 15, touched) ==
              KeyboardEntryActivity::InputFieldTouchTarget::PasswordToggle,
          "scrolled password toggle reachable");
    password.passwordVisible = true;
    check(password.displayTextForCurrentState() == password.text, "password toggle preserves full value");
    KeyboardEntryActivity rtl(r, input, "New note", "שלום עולם שלום עולם שלום עולם", 3072);
    rtl.onEnter();
    rtl.render(Activity::RenderLock{});
    auto rt = rtl.displayTextForCurrentState();
    auto rv = view(rtl, rt);
    int re = rtl.lineBreakEnd(rt, rv.first, rv.width);
    check(rtl.inputFieldTouchTargetFromPoint(rv.margin, rv.top + 15, touched) ==
                  KeyboardEntryActivity::InputFieldTouchTarget::Cursor &&
              touched == size_t(re),
          "RTL left edge maps to logical row end");
    check(rtl.text == "שלום עולם שלום עולם שלום עולם", "RTL text preserved");
    KeyboardEntryActivity url(r, input, "URL", "https://example.com", 160, InputType::Url);
    url.onEnter();
    url.activateValue(-3, false);
    url.activateValue(2003, false);
    check(url.text == "https://example.com.com", "URL snippets preserved");
  }
  return failures ? 1 : 0;
}
