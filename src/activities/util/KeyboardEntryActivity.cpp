#include "KeyboardEntryActivity.h"

#include <BidiUtils.h>
#include <FreeInkUIIcon.h>
#include <HalGPIO.h>
#include <I18n.h>

#include <algorithm>
#include <cstring>

#include "DeviceCapabilities.h"
#include "KeyboardLayoutSet.h"
#include "MappedInputManager.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {

constexpr fui::ActionId ACTION_KEY = 1;

// ---------------------------------------------------------------------------
// URL layers. The SDK builtin layouts have no URL variant (":", "/", ".", the
// snippet panel), so these are app-defined tables over the same public
// KeyboardLayout structs. URLs are ASCII, so the letter rows are EN-arranged
// regardless of UI language.
// ---------------------------------------------------------------------------

#define UK(label, output, value) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, 1, true, nullptr }
#define UKA(label, output, value, alt) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, 1, true, alt }
#define UKW(label, output, value, units) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, units, true, nullptr }
#define UKS(label, kind, value, units) \
  fui::KeyboardKey { label, nullptr, kind, fui::StateNormal, value, units, true, nullptr }

constexpr int16_t URL_PANEL_VALUE = -3;  // mirrors KeyboardEntryActivity::URL_PANEL_KEY

const fui::KeyboardKey URL_NUM_ROW[] = {UKA("1", "1", '1', "!"), UKA("2", "2", '2', "@"), UKA("3", "3", '3', "#"),
                                        UKA("4", "4", '4', "$"), UKA("5", "5", '5', "%"), UKA("6", "6", '6', "^"),
                                        UKA("7", "7", '7', "&"), UKA("8", "8", '8', "*"), UKA("9", "9", '9', "("),
                                        UKA("0", "0", '0', ")")};

const fui::KeyboardKey URL_ROW1[] = {UK("q", "q", 'q'), UK("w", "w", 'w'), UK("e", "e", 'e'), UK("r", "r", 'r'),
                                     UK("t", "t", 't'), UK("y", "y", 'y'), UK("u", "u", 'u'), UK("i", "i", 'i'),
                                     UK("o", "o", 'o'), UK("p", "p", 'p')};
const fui::KeyboardKey URL_ROW2[] = {UK("a", "a", 'a'), UK("s", "s", 's'), UK("d", "d", 'd'),
                                     UK("f", "f", 'f'), UK("g", "g", 'g'), UK("h", "h", 'h'),
                                     UK("j", "j", 'j'), UK("k", "k", 'k'), UK("l", "l", 'l')};
const fui::KeyboardKey URL_ROW3[] = {UKS("Shift", fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT, 2),
                                     UK("z", "z", 'z'),
                                     UK("x", "x", 'x'),
                                     UK("c", "c", 'c'),
                                     UK("v", "v", 'v'),
                                     UK("b", "b", 'b'),
                                     UK("n", "n", 'n'),
                                     UK("m", "m", 'm'),
                                     UKS("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE, 2)};
// URLs have no spaces, so the URL bottom row spends the space slot on ":",
// "/", "." and the snippet-panel toggle instead (the legacy keyboard did the
// same with its "URL" key).
const fui::KeyboardKey URL_BOTTOM[] = {UKS("?123", fui::KeyKind::Mode, fui::QWERTY_KEY_MODE, 2),
                                       UK(":", ":", ':'),
                                       UK("/", "/", '/'),
                                       UK(".", ".", '.'),
                                       UKW("URL", nullptr, URL_PANEL_VALUE, 2),
                                       UKS("OK", fui::KeyKind::Ok, fui::QWERTY_KEY_ENTER, 2)};

const fui::KeyboardKey URL_SHIFT_ROW1[] = {UK("Q", "Q", 'Q'), UK("W", "W", 'W'), UK("E", "E", 'E'), UK("R", "R", 'R'),
                                           UK("T", "T", 'T'), UK("Y", "Y", 'Y'), UK("U", "U", 'U'), UK("I", "I", 'I'),
                                           UK("O", "O", 'O'), UK("P", "P", 'P')};
const fui::KeyboardKey URL_SHIFT_ROW2[] = {UK("A", "A", 'A'), UK("S", "S", 'S'), UK("D", "D", 'D'),
                                           UK("F", "F", 'F'), UK("G", "G", 'G'), UK("H", "H", 'H'),
                                           UK("J", "J", 'J'), UK("K", "K", 'K'), UK("L", "L", 'L')};
const fui::KeyboardKey URL_SHIFT_ROW3[] = {UKS("Shift", fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT, 2),
                                           UK("Z", "Z", 'Z'),
                                           UK("X", "X", 'X'),
                                           UK("C", "C", 'C'),
                                           UK("V", "V", 'V'),
                                           UK("B", "B", 'B'),
                                           UK("N", "N", 'N'),
                                           UK("M", "M", 'M'),
                                           UKS("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE, 2)};

// Snippet keys: multi-character outputs, stable ids above the localized-key
// range so they never collide with layout key ids.
const fui::KeyboardKey URL_SNIP_ROW1[] = {UK("https://", "https://", 2001), UK("www.", "www.", 2002),
                                          UK(".com", ".com", 2003)};
const fui::KeyboardKey URL_SNIP_ROW2[] = {UK("http://", "http://", 2004), UK("192.168.", "192.168.", 2005),
                                          UK(".org", ".org", 2006)};
const fui::KeyboardKey URL_SNIP_ROW3[] = {UK("/opds", "/opds", 2007), UK(":8080", ":8080", 2008),
                                          UK(".net", ".net", 2009)};
const fui::KeyboardKey URL_SNIP_BOTTOM[] = {UKS("abc", fui::KeyKind::Mode, fui::QWERTY_KEY_MODE, 2),
                                            UKW("URL", nullptr, URL_PANEL_VALUE, 2),
                                            UKS("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE, 2),
                                            UKS("OK", fui::KeyKind::Ok, fui::QWERTY_KEY_ENTER, 2)};

#undef UK
#undef UKA
#undef UKW
#undef UKS

const fui::KeyboardRow URL_ROWS[] = {
    {URL_NUM_ROW, 10, 0}, {URL_ROW1, 10, 0}, {URL_ROW2, 9, 1}, {URL_ROW3, 9, 0}, {URL_BOTTOM, 6, 0}};
const fui::KeyboardRow URL_SHIFT_ROWS[] = {
    {URL_NUM_ROW, 10, 0}, {URL_SHIFT_ROW1, 10, 0}, {URL_SHIFT_ROW2, 9, 1}, {URL_SHIFT_ROW3, 9, 0}, {URL_BOTTOM, 6, 0}};
const fui::KeyboardRow URL_SNIP_ROWS[] = {
    {URL_SNIP_ROW1, 3, 0}, {URL_SNIP_ROW2, 3, 0}, {URL_SNIP_ROW3, 3, 0}, {URL_SNIP_BOTTOM, 4, 0}};

const fui::KeyboardLayout URL_LAYOUT{URL_ROWS, 5};
const fui::KeyboardLayout URL_SHIFT_LAYOUT{URL_SHIFT_ROWS, 5};
const fui::KeyboardLayout URL_SNIPPET_LAYOUT{URL_SNIP_ROWS, 4};

}  // namespace

void KeyboardEntryActivity::paintSnapshot(size_t cursor, bool shift, bool symbolLayer, int focus, int language,
                                          size_t selection, bool masked, int top) {
  snapshotSelection = selection;
  if (snapshotSelection != std::string::npos) {
    snapshotSelection = std::min(snapshotSelection, text.size());
    while (snapshotSelection > 0 && snapshotSelection < text.size() &&
           (static_cast<uint8_t>(text[snapshotSelection]) & 0xc0) == 0x80)
      --snapshotSelection;
  }
  snapshotFocus = focus >= 0;
  snapshotMasked = masked;
  snapshotTop = top;
  cursorPos = std::min(cursor, text.size());
  while (cursorPos > 0 && cursorPos < text.size() && (static_cast<uint8_t>(text[cursorPos]) & 0xc0) == 0x80)
    --cursorPos;
  layoutId = language >= 0 && language < keyboard_layouts::COUNT ? keyboard_layouts::ALL[language].id
                                                                 : keyboard_layouts::startingLayout();
  const auto enabled = keyboard_layouts::enabled();
  showLangKey = (enabled & (enabled - 1)) != 0;
  shifted = shift;
  symbols = symbolLayer;
  const auto& layout = currentLayout();
  int index = std::max(0, focus);
  selRow = 0;
  while (selRow + 1 < layout.rowCount && index >= layout.rows[selRow].count) index -= layout.rows[selRow++].count;
  selCol = index;
  clampSelection();
  paint();
}

int KeyboardEntryActivity::snapshotTouch(size_t cursor, bool symbolLayer, int x, int y, int language, bool masked,
                                         int top) {
  snapshotMasked = masked;
  snapshotTop = top;
  cursorPos = std::min(cursor, text.size());
  layoutId = language >= 0 && language < keyboard_layouts::COUNT ? keyboard_layouts::ALL[language].id
                                                                 : keyboard_layouts::startingLayout();
  while (cursorPos > 0 && cursorPos < text.size() && (static_cast<uint8_t>(text[cursorPos]) & 0xc0) == 0x80)
    --cursorPos;
  const auto enabled = keyboard_layouts::enabled();
  showLangKey = (enabled & (enabled - 1)) != 0;
  symbols = symbolLayer;
  const auto& m = UITheme::getInstance().getMetrics();
  const auto back = TouchHeaderBackButton::layout(
                        Rect{0, m.topPadding, renderer.getScreenWidth(), TouchHeaderBackButton::height(m, mappedInput)})
                        .touchRect;
  if (!snapshotNotes && x >= back.x && x < back.x + back.width && y >= back.y && y < back.y + back.height) return -2;
  size_t position = 0;
  if (inputFieldTouchTargetFromPoint(x, y, position) == InputFieldTouchTarget::Cursor)
    return static_cast<int>(position);
  return -1;
}

int KeyboardEntryActivity::snapshotVertical(size_t cursor, bool symbolLayer, int direction, int language, bool masked,
                                            int top) {
  snapshotTouch(cursor, symbolLayer, 0, 0, language, masked, top);
  auto s = displayTextForCurrentState();
  const auto& m = UITheme::getInstance().getMetrics();
  const int pageWidth = renderer.getScreenWidth();
  const int available = pageWidth - (deviceUsesSideButtonHintGutters(gpio) ? 2 * m.sideButtonHintsWidth : 0);
  const int width = snapshotNotes
                        ? pageWidth - 36
                        : pageWidth - 2 * ((pageWidth - available * m.keyboardTextFieldWidthPercent / 100) / 2);
  int start = 0, previous = 0, end;
  bool endsWithNewline;
  while (true) {
    end = lineBreakEnd(s, start, width);
    endsWithNewline = static_cast<size_t>(end) < s.size() && s[end] == '\n';
    if (cursorPos < static_cast<size_t>(end) || (cursorPos == static_cast<size_t>(end) && endsWithNewline) ||
        end == static_cast<int>(s.size()))
      break;
    previous = start;
    start = end + (endsWithNewline ? 1 : 0);
  }
  if (snapshotNotes) {
    if ((direction < 0 && start == 0) || (direction > 0 && end == static_cast<int>(s.size()))) return cursorPos;
    const int target = direction < 0 ? previous : end + (endsWithNewline ? 1 : 0);
    return lineHit(s, target, lineBreakEnd(s, target, width), lineCaretX(s, start, end, cursorPos));
  }
  const int lineWidth = measureRange(s, start, end);
  int x = measureRange(s, start, static_cast<int>(cursorPos));
  if (rangeIsRtl(s, start, end)) x = lineWidth - x;
  if (m.keyboardCenteredText) x += (width - lineWidth) / 2;
  int target = direction < 0 ? previous : end + (endsWithNewline ? 1 : 0);
  if ((direction < 0 && start == 0) || (direction > 0 && end == static_cast<int>(s.size())))
    return static_cast<int>(cursorPos);
  const int targetEnd = lineBreakEnd(s, target, width);
  const int targetWidth = measureRange(s, target, targetEnd);
  if (m.keyboardCenteredText) x -= (width - targetWidth) / 2;
  if (rangeIsRtl(s, target, targetEnd)) x = targetWidth - x;
  int before = 0;
  for (int p = target; p < targetEnd;) {
    const int next = static_cast<int>(utf8Next(s, p));
    const int through = measureRange(s, target, next);
    if (x < (before + through) / 2) return p;
    before = through;
    p = next;
  }
  return targetEnd;
}

int KeyboardEntryActivity::snapshotLayoutIndex(bool next) const {
  const auto id = next ? keyboard_layouts::next(layoutId) : layoutId;
  for (int i = 0; i < keyboard_layouts::COUNT; ++i)
    if (keyboard_layouts::ALL[i].id == id) return i;
  return 0;
}

const fui::KeyboardKey* KeyboardEntryActivity::paintedKey(int16_t value) const {
  const auto& layout = currentLayout();
  for (int r = 0; r < layout.rowCount; ++r)
    for (int c = 0; c < layout.rows[r].count; ++c)
      if (layout.rows[r].keys[c].value == value) return &layout.rows[r].keys[c];
  return nullptr;
}

void KeyboardEntryActivity::onEnter() {
  Activity::onEnter();
  cursorPos = text.length();
  layoutId = inputType == InputType::Url ? fui::KeyboardLayoutId::QwertyEn : keyboard_layouts::startingLayout();
  const uint16_t enabledLayouts = keyboard_layouts::enabled();
  showLangKey = (enabledLayouts & (enabledLayouts - 1)) != 0;
  shifted = false;
  symbols = false;
  urlPanel = false;
  cursorMode = false;
  togglePos = false;
  passwordVisible = false;
  selRow = 0;
  selCol = 0;
  delPressCount = 0;
  hintVisible = false;
  hintShowTime = 0;
  rightHeld = false;
  rightLongHandled = false;
  savedCursorPos = 0;
  rightStartCursorPos = 0;
  touchRouter.reset();
  touchRouter.holdMs = TOUCH_LONG_PRESS_MS;
  touchRouter.overrideHoldMs = TOUCH_DEL_LONG_PRESS_MS;
  interactionsReady = false;
  requestUpdate();
}

void KeyboardEntryActivity::onExit() { Activity::onExit(); }

const fui::KeyboardLayout& KeyboardEntryActivity::currentLayout() const {
  if (symbols) return fui::builtinKeyboardLayout(layoutId, shifted, true);
  if (inputType == InputType::Url) {
    if (urlPanel) return URL_SNIPPET_LAYOUT;
    return shifted ? URL_SHIFT_LAYOUT : URL_LAYOUT;
  }
  return fui::builtinKeyboardLayout(layoutId, shifted, false, /*numberRow=*/true, showLangKey);
}

const fui::KeyboardKey* KeyboardEntryActivity::selectedKey() const {
  const fui::KeyboardLayout& layout = currentLayout();
  if (selRow < 0 || selRow >= layout.rowCount) return nullptr;
  const fui::KeyboardRow& row = layout.rows[selRow];
  if (selCol < 0 || selCol >= row.count) return nullptr;
  return &row.keys[selCol];
}

int KeyboardEntryActivity::selectedLogicalIndex() const {
  const fui::KeyboardLayout& layout = currentLayout();
  int index = 0;
  for (int r = 0; r < selRow && r < layout.rowCount; r++) {
    index += layout.rows[r].count;
  }
  return index + selCol;
}

void KeyboardEntryActivity::clampSelection() {
  const fui::KeyboardLayout& layout = currentLayout();
  if (layout.rowCount == 0) {
    selRow = 0;
    selCol = 0;
    return;
  }
  if (selRow < 0) selRow = 0;
  if (selRow >= layout.rowCount) selRow = layout.rowCount - 1;
  const int cols = layout.rows[selRow].count;
  if (selCol < 0) selCol = 0;
  if (selCol >= cols) selCol = cols > 0 ? cols - 1 : 0;
}

void KeyboardEntryActivity::moveSelectionRow(const int delta) {
  const fui::KeyboardLayout& layout = currentLayout();
  if (layout.rowCount == 0) return;
  const int oldCols = selRow < layout.rowCount ? layout.rows[selRow].count : 1;
  selRow = (selRow + delta + layout.rowCount) % layout.rowCount;
  const int newCols = layout.rows[selRow].count;
  // Proportional column mapping keeps vertical travel intuitive between rows
  // of different key counts (e.g. a 10-key letter row over a 6-key bottom row).
  if (oldCols > 0 && newCols > 0 && oldCols != newCols) {
    selCol = selCol * newCols / oldCols;
  }
  clampSelection();
}

void KeyboardEntryActivity::moveSelectionCol(const int delta) {
  const fui::KeyboardLayout& layout = currentLayout();
  if (selRow < 0 || selRow >= layout.rowCount) return;
  const int cols = layout.rows[selRow].count;
  if (cols <= 0) return;
  selCol = (selCol + delta + cols) % cols;
}

bool KeyboardEntryActivity::syncSelectionToValue(const int16_t value) {
  const fui::KeyboardLayout& layout = currentLayout();
  for (int r = 0; r < layout.rowCount; r++) {
    for (int c = 0; c < layout.rows[r].count; c++) {
      if (layout.rows[r].keys[c].value == value) {
        selRow = r;
        selCol = c;
        return true;
      }
    }
  }
  return false;
}

size_t KeyboardEntryActivity::utf8Prev(const std::string& s, size_t pos) {
  if (pos == 0) return 0;
  pos--;
  while (pos > 0 && (static_cast<uint8_t>(s[pos]) & 0xC0) == 0x80) pos--;
  return pos;
}

size_t KeyboardEntryActivity::utf8Next(const std::string& s, size_t pos) {
  if (pos >= s.length()) return s.length();
  pos++;
  while (pos < s.length() && (static_cast<uint8_t>(s[pos]) & 0xC0) == 0x80) pos++;
  return pos;
}

void KeyboardEntryActivity::insertUtf8(const char* out) {
  if (!out || !*out) return;
  const size_t n = strlen(out);
  if (maxLength != 0 && text.length() + n > maxLength) return;
  if (cursorPos > text.length()) cursorPos = text.length();
  text.insert(cursorPos, out, n);
  cursorPos += n;
}

bool KeyboardEntryActivity::backspaceUtf8() {
  if (text.empty() || cursorPos == 0) return false;
  const size_t prev = utf8Prev(text, cursorPos);
  text.erase(prev, cursorPos - prev);
  cursorPos = prev;
  return true;
}

bool KeyboardEntryActivity::activateValue(const int16_t value, const bool longPress) {
  switch (value) {
    case fui::QWERTY_KEY_SHIFT:
      delPressCount = 0;
      hintVisible = false;
      // Letters: case toggle. Symbols: pages between "?123" and "#+=".
      shifted = !shifted;
      clampSelection();
      return true;
    case fui::QWERTY_KEY_MODE:
      delPressCount = 0;
      hintVisible = false;
      if (urlPanel) {
        urlPanel = false;
      } else {
        symbols = !symbols;
        shifted = false;
      }
      clampSelection();
      return true;
    case fui::QWERTY_KEY_LANG: {
      delPressCount = 0;
      hintVisible = false;
      const auto nextLayout = keyboard_layouts::next(layoutId);
      if (nextLayout == layoutId) return false;
      layoutId = nextLayout;
      shifted = false;
      clampSelection();
      return true;
    }
    case URL_PANEL_KEY:
      delPressCount = 0;
      hintVisible = false;
      urlPanel = !urlPanel;
      symbols = false;
      shifted = false;
      clampSelection();
      return true;
    case fui::QWERTY_KEY_ENTER:
      if (text.length() < minLength) return true;
      onComplete(text);
      return false;
    case fui::QWERTY_KEY_BACKSPACE:
      if (longPress) {
        text.clear();
        cursorPos = 0;
        return true;
      }
      delPressCount++;
      if (delPressCount >= 2) {
        hintVisible = true;
        hintShowTime = millis();
      }
      backspaceUtf8();
      return true;
    default: {
      delPressCount = 0;
      hintVisible = false;
      const fui::KeyboardLayout& layer = currentLayout();
      // keyboardAltOutputFor covers explicit alts and the letter case-flip.
      const char* out = longPress ? fui::keyboardAltOutputFor(layer, value) : nullptr;
      if (!out) out = fui::keyboardOutputFor(layer, value);
      if (!out) return false;
      insertUtf8(out);
      if (shifted && !symbols) {
        shifted = false;  // shift auto-releases after one character
        clampSelection();
      }
      return true;
    }
  }
}

bool KeyboardEntryActivity::clearAllOrAltOnSelected() {
  const fui::KeyboardKey* key = selectedKey();
  if (!key) return false;
  if (key->value == fui::QWERTY_KEY_BACKSPACE) {
    text.clear();
    cursorPos = 0;
    return true;
  }
  // Explicit alts and the letter case-flip, same as touch long-press.
  const char* alt = fui::keyboardAltOutputFor(currentLayout(), key->value);
  if (alt) {
    insertUtf8(alt);
    return true;
  }
  return false;
}

std::string KeyboardEntryActivity::displayTextForCurrentState() const {
  if (snapshotMasked) return std::string(text.size(), '*');
  std::string displayText = text;
  if (inputType != InputType::Password || passwordVisible) {
    return displayText;
  }

  size_t revealPos;
  if (cursorMode) {
    revealPos = text.length();  // no reveal in displayText; block draws actual char directly
  } else {
    revealPos = (text.length() > 0 && cursorPos > 0) ? cursorPos - 1 : std::string::npos;
  }
  for (size_t i = 0; i < displayText.length(); i++) {
    if (i != revealPos) {
      displayText[i] = '*';
    }
  }
  return displayText;
}

std::vector<KeyboardEntryActivity::LineGlyph> KeyboardEntryActivity::lineGlyphs(std::string& s, int start,
                                                                                int end) const {
  std::string logical = s.substr(start, end - start), visual;
  std::vector<BidiUtils::VisualOrigin> origins;
  std::vector<LineGlyph> glyphs;
  if (BidiUtils::applyBidiVisual(logical.c_str(), visual, -1, &origins)) {
    for (const auto& g : origins) {
      const int next = static_cast<int>(utf8Next(visual, g.visualByte));
      const int right = measureRange(visual, 0, next);
      const int left = right - measureRange(visual, g.visualByte, next);
      glyphs.push_back({start + static_cast<int>(g.logicalByte), start + static_cast<int>(g.logicalEnd),
                        g.rtl ? right : left, g.rtl ? left : right});
    }
  } else {
    // The renderer also retains logical text if bidi workspace/line admission fails.
    for (int p = start; p < end;) {
      const int next = static_cast<int>(utf8Next(s, p));
      const int right = measureRange(s, start, next), left = right - measureRange(s, p, next);
      glyphs.push_back({p, next, left, right});
      p = next;
    }
  }
  return glyphs;
}
int KeyboardEntryActivity::lineCaretX(std::string& s, int start, int end, int position) const {
  const auto glyphs = lineGlyphs(s, start, end);
  const auto first =
      std::find_if(glyphs.begin(), glyphs.end(), [position](const auto& g) { return g.first == position; });
  if (first != glyphs.end()) return first->leading;
  const auto last =
      std::find_if(glyphs.begin(), glyphs.end(), [position](const auto& g) { return g.last == position; });
  if (last != glyphs.end()) return last->trailing;
  int nearest = 0, distance = 0x7fffffff;
  for (const auto& g : glyphs) {
    if (std::abs(g.first - position) < distance) {
      distance = std::abs(g.first - position);
      nearest = g.leading;
    }
    if (std::abs(g.last - position) < distance) {
      distance = std::abs(g.last - position);
      nearest = g.trailing;
    }
  }
  return nearest;
}
int KeyboardEntryActivity::lineHit(std::string& s, int start, int end, int x) const {
  int best = start, distance = 0x7fffffff;
  const auto glyphs = lineGlyphs(s, start, end);
  for (const auto& g : glyphs) {
    if (std::abs(x - g.leading) < distance) {
      distance = std::abs(x - g.leading);
      best = g.first;
    }
    if (g.last == end && std::abs(x - g.trailing) < distance) {
      distance = std::abs(x - g.trailing);
      best = g.last;
    }
  }
  return best;
}
int KeyboardEntryActivity::measureRange(std::string& s, const int start, const int end) const {
  if (end <= start) return 0;
  // s[end] is writable even at s.length() (the terminator slot); only '\0' may
  // be written there, which is exactly what the measurement needs.
  const char saved = s[end];
  s[end] = '\0';
  const int width = renderer.getTextAdvanceX(UI_12_FONT_ID, s.c_str() + start, EpdFontFamily::REGULAR);
  s[end] = saved;
  return width;
}

bool KeyboardEntryActivity::rangeIsRtl(std::string& s, const int start, const int end) const {
  if (end <= start) return false;
  const char saved = s[end];
  s[end] = '\0';
  const bool isRtl = BidiUtils::detectParagraphLevel(s.c_str() + start, 0, end - start) != 0;
  s[end] = saved;
  return isRtl;
}

int KeyboardEntryActivity::lineBreakEnd(std::string& s, const int start, const int maxWidth) const {
  const size_t newline = s.find('\n', start);
  const int len = static_cast<int>(newline == std::string::npos ? s.length() : newline);
  if (start == len) return len;
  if (measureRange(s, start, len) <= maxWidth) return len;
  int lo = start + 1;
  int hi = len - 1;
  int best = start + 1;
  while (lo <= hi) {
    const int mid = lo + (hi - lo) / 2;
    if (measureRange(s, start, mid) <= maxWidth) {
      best = mid;
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }

  // The byte-index search can stop inside a character; snap back to a boundary,
  // keeping one whole character so the wrap loop always advances.
  const int firstCharEnd = static_cast<int>(utf8Next(s, static_cast<size_t>(start)));
  while (best > start && (static_cast<uint8_t>(s[best]) & 0xC0) == 0x80) best--;
  // Widths measured mid-character are unreliable, so the search can overshoot.
  while (best > firstCharEnd && measureRange(s, start, best) > maxWidth) {
    best = static_cast<int>(utf8Prev(s, static_cast<size_t>(best)));
  }
  return best < firstCharEnd ? firstCharEnd : best;
}

KeyboardEntryActivity::InputFieldTouchTarget KeyboardEntryActivity::inputFieldTouchTargetFromPoint(
    const int x, const int y, size_t& position) const {
  // Key taps are the overwhelmingly common case; they land on the keyboard,
  // never the text field, so skip the wrap/measure work entirely.
  if (y >= snapshotFieldBottom() || (snapshotNotes && y < inputStartY())) return InputFieldTouchTarget::None;

  const int pageWidth = renderer.getScreenWidth();
  const auto& metrics = UITheme::getInstance().getMetrics();

  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int inputTopY = this->inputStartY();

  int availableWidth = pageWidth;
  // Clear the side-button hint gutters, which only render on edge-button boards without touch.
  if (deviceUsesSideButtonHintGutters(gpio)) {
    availableWidth -= 2 * metrics.sideButtonHintsWidth;
  }
  const int effectiveMargin =
      snapshotNotes ? 18 : (pageWidth - availableWidth * metrics.keyboardTextFieldWidthPercent / 100) / 2;
  const int toggleGap = inputType == InputType::Password ? 4 : 0;
  const int toggleReserve = inputType == InputType::Password ? std::max(renderer.getTextWidth(UI_12_FONT_ID, "[abc]"),
                                                                        renderer.getTextWidth(UI_12_FONT_ID, "[***]")) +
                                                                   toggleGap
                                                             : 0;
  const int textAreaWidth = pageWidth - 2 * effectiveMargin - toggleReserve;
  const int maxLineWidth = textAreaWidth;
  const bool centerText = !snapshotNotes && metrics.keyboardCenteredText;
  std::string displayText = displayTextForCurrentState();

  int lineStartIdx = inputViewportStart(displayText, maxLineWidth);
  int lineY = inputTopY;
  int lastLineStartIdx = 0;
  int lastLineEndIdx = static_cast<int>(displayText.length());
  int lastLineStartX = effectiveMargin;
  int lastLineWidth = 0;

  while (true) {
    const int lineEndIdx = lineBreakEnd(displayText, lineStartIdx, maxLineWidth);
    const int textWidth = measureRange(displayText, lineStartIdx, lineEndIdx);
    const bool isLastLine = lineEndIdx == static_cast<int>(displayText.length());
    if (isLastLine && inputType == InputType::Password && x >= effectiveMargin + maxLineWidth &&
        x < pageWidth - effectiveMargin && y >= lineY - metrics.verticalSpacing &&
        y < lineY + lineHeight + metrics.verticalSpacing) {
      return InputFieldTouchTarget::PasswordToggle;
    }

    const int lineStartX = centerText ? effectiveMargin + (maxLineWidth - textWidth) / 2 : effectiveMargin;
    const bool isRtl = rangeIsRtl(displayText, lineStartIdx, lineEndIdx);
    lastLineStartIdx = lineStartIdx;
    lastLineEndIdx = lineEndIdx;
    lastLineStartX = lineStartX;
    lastLineWidth = textWidth;

    if (y >= lineY - (snapshotNotes ? 0 : metrics.verticalSpacing) &&
        y < lineY + lineHeight + (snapshotNotes ? 0 : metrics.verticalSpacing)) {
      if (snapshotNotes) {
        position = lineHit(displayText, lineStartIdx, lineEndIdx, x - lineStartX);
        return InputFieldTouchTarget::Cursor;
      }
      if (x <= lineStartX) {
        position = static_cast<size_t>(isRtl ? lineEndIdx : lineStartIdx);
        return InputFieldTouchTarget::Cursor;
      }
      if (x >= lineStartX + textWidth) {
        position = static_cast<size_t>(isRtl ? lineStartIdx : lineEndIdx);
        return InputFieldTouchTarget::Cursor;
      }

      int previousWidth = 0;
      for (int i = lineStartIdx; i < lineEndIdx;) {
        const int next = static_cast<int>(utf8Next(displayText, static_cast<size_t>(i)));
        const int nextWidth = measureRange(displayText, lineStartIdx, next);
        const int halfAdvance = (nextWidth - previousWidth) / 2;
        const int midpoint =
            isRtl ? lineStartX + textWidth - previousWidth - halfAdvance : lineStartX + previousWidth + halfAdvance;
        if ((isRtl && x >= midpoint) || (!isRtl && x < midpoint)) {
          position = static_cast<size_t>(i);
          return InputFieldTouchTarget::Cursor;
        }
        previousWidth = nextWidth;
        i = next;
      }
      position = static_cast<size_t>(lineEndIdx);
      return InputFieldTouchTarget::Cursor;
    }

    if (lineEndIdx == static_cast<int>(displayText.length())) {
      break;
    }
#if defined(FREEINK_DEVICE_STICKY) && FREEINK_DEVICE_STICKY
    if (lineY + 2 * lineHeight + metrics.verticalSpacing + 12 > snapshotFieldBottom()) break;
#endif

    lineY += lineHeight;
    lineStartIdx = lineEndIdx + (displayText[lineEndIdx] == '\n' ? 1 : 0);
  }

  const int underlineBottom = lineY + lineHeight + metrics.verticalSpacing + 8;
  if (y >= inputTopY - metrics.verticalSpacing && y < underlineBottom && x >= effectiveMargin &&
      x < effectiveMargin + maxLineWidth + toggleReserve) {
    const bool isRtl = rangeIsRtl(displayText, lastLineStartIdx, lastLineEndIdx);
    const bool insideText = x < lastLineStartX + lastLineWidth;
    position = static_cast<size_t>(insideText == isRtl ? lastLineEndIdx : lastLineStartIdx);
    return InputFieldTouchTarget::Cursor;
  }

  return InputFieldTouchTarget::None;
}

int KeyboardEntryActivity::inputStartY() const {
  const auto& m = UITheme::getInstance().getMetrics();
  const int top = m.topPadding + TouchHeaderBackButton::height(m, mappedInput) + m.verticalSpacing;
#if defined(FREEINK_DEVICE_STICKY) && FREEINK_DEVICE_STICKY
  return snapshotNotes ? snapshotTop : std::max(top, snapshotTop);
#else
  return top + m.verticalSpacing * 4 + m.keyboardVerticalOffset;
#endif
}

int KeyboardEntryActivity::inputViewportStart(std::string& s, int width) const {
#if defined(FREEINK_DEVICE_STICKY) && FREEINK_DEVICE_STICKY
  const auto& m = UITheme::getInstance().getMetrics();
  const int lh = renderer.getLineHeight(UI_12_FONT_ID);
  const int lines = std::max(1, (snapshotFieldBottom() - inputStartY() - m.verticalSpacing - 12) / lh);
  int cursorLine = 0;
  int start = 0;
  while (start < static_cast<int>(s.size())) {
    const int end = lineBreakEnd(s, start, width);
    if (cursorPos < static_cast<size_t>(end) || (cursorPos == static_cast<size_t>(end) && s[end] == '\n') ||
        end == static_cast<int>(s.size()))
      break;
    ++cursorLine;
    start = end + (s[end] == '\n' ? 1 : 0);
  }
  int first = 0;
  for (int i = 0; i <= cursorLine - lines; ++i) {
    first = lineBreakEnd(s, first, width);
    if (s[first] == '\n') ++first;
  }
  return first;
#else
  return 0;
#endif
}

fui::Rect KeyboardEntryActivity::keyboardRect() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  if (snapshotNotes) {
    const int height = pageHeight >= 600 ? 255 : 244;
    return fui::Rect{12, static_cast<int16_t>(pageHeight - 16 - height), static_cast<int16_t>(pageWidth - 24),
                     static_cast<int16_t>(height)};
  }
  const int rows = currentLayout().rowCount;
  const int gap = metrics.keyboardKeySpacing;
  const int height = rows * metrics.keyboardKeyHeight + (rows > 1 ? (rows - 1) * gap : 0);
  const int width = pageWidth * metrics.keyboardWidthPercent / 100;
  const int x = (pageWidth - width) / 2;
  const int y =
      pageHeight - metrics.buttonHintsHeight - metrics.verticalSpacing - height + metrics.keyboardVerticalOffset;
  return fui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(width),
                   static_cast<int16_t>(height)};
}

void KeyboardEntryActivity::loop() {
#if CROSSSMUDGE_APP_CAP_TOUCH
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    onCancel();
    return;
  }

  int tx = 0;
  int ty = 0;

#if defined(FREEINK_DEVICE_STICKY) && FREEINK_DEVICE_STICKY
  // Sticky has no Left/Right buttons; field swipes reach every accepted row.
  const auto swipe = mappedInput.wasSwipe(&tx, &ty);
  size_t fieldPosition = 0;
  if (inputType == InputType::Text && swipe != MappedInputManager::SwipeDir::None &&
      inputFieldTouchTargetFromPoint(tx, ty, fieldPosition) == InputFieldTouchTarget::Cursor) {
    if (swipe == MappedInputManager::SwipeDir::Right) {
      cursorPos = utf8Next(text, cursorPos);
    } else if (swipe == MappedInputManager::SwipeDir::Left) {
      cursorPos = utf8Prev(text, cursorPos);
    } else {
      auto displayText = displayTextForCurrentState();
      const auto& m = UITheme::getInstance().getMetrics();
      const int pageWidth = renderer.getScreenWidth();
      const int available = pageWidth - (deviceUsesSideButtonHintGutters(gpio) ? 2 * m.sideButtonHintsWidth : 0);
      const int width = snapshotNotes
                            ? pageWidth - 36
                            : pageWidth - 2 * ((pageWidth - available * m.keyboardTextFieldWidthPercent / 100) / 2);
      int start = 0, previous = 0;
      while (true) {
        const int end = lineBreakEnd(displayText, start, width);
        const bool newline = static_cast<size_t>(end) < displayText.size() && displayText[end] == '\n';
        if (cursorPos < static_cast<size_t>(end) || end == static_cast<int>(displayText.size()) ||
            (newline && cursorPos == static_cast<size_t>(end))) {
          cursorPos = swipe == MappedInputManager::SwipeDir::Down ? previous : end + (newline ? 1 : 0);
          break;
        }
        previous = start;
        start = end + (newline ? 1 : 0);
      }
      while (cursorPos > 0 && cursorPos < text.size() && (static_cast<uint8_t>(text[cursorPos]) & 0xc0) == 0x80)
        --cursorPos;
    }
    cursorMode = false;
    togglePos = false;
    touchRouter.reset();
    requestUpdate();
    return;
  }
#endif

  if (mappedInput.wasScreenTapped(tx, ty)) {
    size_t touchedCursorPos = 0;
    const InputFieldTouchTarget inputTarget = inputFieldTouchTargetFromPoint(tx, ty, touchedCursorPos);
    if (inputTarget == InputFieldTouchTarget::PasswordToggle) {
      passwordVisible = !passwordVisible;
      togglePos = false;
      hintVisible = false;
      requestUpdate();
      return;
    }
    if (inputTarget == InputFieldTouchTarget::Cursor) {
      cursorPos = std::min(touchedCursorPos, text.length());
      cursorMode = false;
      togglePos = false;
      hintVisible = false;
      // The masked text field maps taps per byte; snap back to a boundary so
      // the cursor never lands inside a multi-byte character.
      while (cursorPos > 0 && cursorPos < text.length() && (static_cast<uint8_t>(text[cursorPos]) & 0xC0) == 0x80) {
        cursorPos--;
      }
      touchRouter.reset();
      requestUpdate();
      return;
    }
  }

  if (!cursorMode && interactionsReady.load(std::memory_order_acquire)) {
    unsigned long touchHeldMs = 0;
    const bool tapCandidate = mappedInput.isScreenTouchTapCandidate(tx, ty, touchHeldMs);
    int tapX = 0;
    int tapY = 0;
    const bool tapped = mappedInput.wasScreenTapped(tapX, tapY);
    int hx = 0;
    int hy = 0;
    const bool inContact = mappedInput.isScreenTouchHeld(hx, hy);

    const fui::TouchHoldRouter::Result result =
        touchRouter.update(interactions, tapCandidate, static_cast<int16_t>(tx), static_cast<int16_t>(ty), tapped,
                           static_cast<int16_t>(tapX), static_cast<int16_t>(tapY), inContact, millis());
    if (result.event) {
      syncSelectionToValue(result.event.value);
      if (activateValue(result.event.value, result.event.longPress)) {
        requestUpdate();
      }
      return;
    }
    if (result.activeChanged) {
      requestUpdate();
    }
    if (tapCandidate || tapped) {
      return;
    }
  }
#endif

  if (!cursorMode && mappedInput.wasPressed(MappedInputManager::Button::Up)) {
    upHeld = true;
    upLongHandled = false;
  }

  if (upHeld && !upLongHandled && mappedInput.isPressed(MappedInputManager::Button::Up) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    cursorMode = true;
    upLongHandled = true;
    hintVisible = true;
    hintShowTime = millis();
    requestUpdate();
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    if (upHeld && !upLongHandled && !cursorMode) {
      moveSelectionRow(-1);
      requestUpdate();
    }
    upHeld = false;
    upLongHandled = false;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Down)) {
    downHeld = true;
    if (cursorMode) {
      togglePos = false;
      passwordVisible = false;
      cursorMode = false;
      hintVisible = false;
      downLongHandled = true;
      requestUpdate();
    } else {
      downLongHandled = false;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    if (downHeld && !downLongHandled && !cursorMode) {
      moveSelectionRow(1);
      requestUpdate();
    }
    downHeld = false;
    downLongHandled = false;
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [this] {
    if (cursorMode) return;
    moveSelectionCol(-1);
    requestUpdate();
  });

  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    if (cursorMode) {
      if (togglePos) {
        cursorPos = savedCursorPos;
        togglePos = false;
        requestUpdate();
      } else if (cursorPos > 0) {
        cursorPos = utf8Prev(text, cursorPos);
        requestUpdate();
      }
    }
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    if (cursorMode && inputType == InputType::Password && !togglePos) {
      rightHeld = true;
      rightLongHandled = false;
      rightStartCursorPos = cursorPos;
    }
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right}, [this] {
    if (cursorMode) return;
    moveSelectionCol(1);
    requestUpdate();
  });

  if (rightHeld && !rightLongHandled && mappedInput.isPressed(MappedInputManager::Button::Right) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    if (cursorMode && inputType == InputType::Password && !togglePos) {
      savedCursorPos = rightStartCursorPos;
      togglePos = true;
      rightLongHandled = true;
      requestUpdate();
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    if (cursorMode && inputType == InputType::Password) {
      rightHeld = false;
      rightLongHandled = false;
    }
    if (cursorMode && !togglePos && cursorPos < text.length()) {
      cursorPos = utf8Next(text, cursorPos);
      requestUpdate();
    }
    if (cursorMode) return;
    rightHeld = false;
    rightLongHandled = false;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    confirmHeld = true;
    confirmLongHandled = false;
  }

  const fui::KeyboardKey* selKey = selectedKey();
  const bool selectedDel = selKey && selKey->value == fui::QWERTY_KEY_BACKSPACE;

  if (confirmHeld && !confirmLongHandled && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() > DEL_LONG_PRESS_MS && selectedDel) {
    clearAllOrAltOnSelected();
    confirmLongHandled = true;
    requestUpdate();
  }

  if (confirmHeld && !confirmLongHandled && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    if (!selectedDel && clearAllOrAltOnSelected()) {
      requestUpdate();
      confirmLongHandled = true;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (confirmHeld && !confirmLongHandled && !cursorMode) {
      if (selKey && activateValue(selKey->value, false)) {
        requestUpdate();
      }
    } else if (confirmHeld && !confirmLongHandled && cursorMode && inputType == InputType::Password && togglePos) {
      passwordVisible = !passwordVisible;
      requestUpdate();
    }
    confirmHeld = false;
    confirmLongHandled = false;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    mappedInput.suppressNextBackRelease();
    onCancel();
  }

  if (hintVisible && !cursorMode && millis() - hintShowTime > 4000) {
    hintVisible = false;
    requestUpdate();
  }
}

void KeyboardEntryActivity::render(RenderLock&&) {
  paint();
  renderer.displayBuffer();
}

void KeyboardEntryActivity::paint() {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto& metrics = UITheme::getInstance().getMetrics();

  const Rect header{0, metrics.topPadding, pageWidth, TouchHeaderBackButton::height(metrics, mappedInput)};
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, header, title.c_str(), false);
  } else {
    GUI.drawHeader(renderer, header, title.c_str());
  }

  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int inputTopY = this->inputStartY();
  int inputHeight = 0;

  std::string displayText = displayTextForCurrentState();

  const bool isPassword = (inputType == InputType::Password);
  int availableWidth = pageWidth;
  // Clear the side-button hint gutters, which only render on edge-button boards without touch.
  if (deviceUsesSideButtonHintGutters(gpio)) {
    availableWidth -= 2 * metrics.sideButtonHintsWidth;
  }
  const int effectiveMargin =
      snapshotNotes ? 18 : (pageWidth - availableWidth * metrics.keyboardTextFieldWidthPercent / 100) / 2;
  const int toggleGap = isPassword ? 4 : 0;
  const int toggleReserve = isPassword ? std::max(renderer.getTextWidth(UI_12_FONT_ID, "[abc]"),
                                                  renderer.getTextWidth(UI_12_FONT_ID, "[***]")) +
                                             toggleGap
                                       : 0;
  const int textAreaWidth = pageWidth - 2 * effectiveMargin - toggleReserve;
  const int maxLineWidth = textAreaWidth;
  const bool centerText = !snapshotNotes && metrics.keyboardCenteredText;

  // The cursor spans a whole code point: a lone byte of it renders as a replacement glyph.
  // Masking is per byte, so displayText keeps text's length and the same span applies to both.
  const size_t cursorCharBytes = (cursorPos < text.length()) ? utf8Next(text, cursorPos) - cursorPos : 0;
  char cursorChar[8] = {};         // the character under the cursor
  char displayCursorChar[8] = {};  // same span of displayText, masked for passwords
  if (cursorCharBytes > 0) {
    const size_t n = std::min(cursorCharBytes, sizeof(cursorChar) - 1);
    memcpy(cursorChar, (snapshotMasked ? displayText.data() : text.data()) + cursorPos, n);
    memcpy(displayCursorChar, displayText.data() + cursorPos, n);
  }

  int cursorCharWidth = 6;
  if (cursorCharBytes > 0) {
    int w = renderer.getTextWidth(UI_12_FONT_ID, cursorChar);
    if (w > cursorCharWidth) cursorCharWidth = w;
  }

  int lineStartIdx = inputViewportStart(displayText, maxLineWidth);
  int textWidth = 0;
  int cursorPixelX = effectiveMargin;
  int cursorLineY = inputTopY;
  bool cursorDrawn = false;

  while (true) {
    const int lineEndIdx = lineBreakEnd(displayText, lineStartIdx, maxLineWidth);
    const std::string lineText = displayText.substr(lineStartIdx, lineEndIdx - lineStartIdx);
    textWidth = renderer.getTextAdvanceX(UI_12_FONT_ID, lineText.c_str(), EpdFontFamily::REGULAR);
    {
      const bool isRtl = rangeIsRtl(displayText, lineStartIdx, lineEndIdx);
      const int lineStartX = centerText ? effectiveMargin + (maxLineWidth - textWidth) / 2 : effectiveMargin;
      const bool isLastLine = (lineEndIdx == static_cast<int>(displayText.length()));
      bool isCursorLine = false;
      if (!cursorDrawn && cursorPos >= lineStartIdx &&
          (isLastLine || displayText[lineEndIdx] == '\n' ? cursorPos <= lineEndIdx : cursorPos < lineEndIdx)) {
        std::string beforeCursor;
        if (isPassword && !passwordVisible && cursorMode) {
          beforeCursor = std::string(cursorPos - lineStartIdx, '*');
        } else {
          beforeCursor = displayText.substr(lineStartIdx, cursorPos - lineStartIdx);
        }
        int beforeWidth = renderer.getTextAdvanceX(UI_12_FONT_ID, beforeCursor.c_str(), EpdFontFamily::REGULAR);
        int throughCursorWidth = beforeWidth;
        int kernOffset = 0;
        if (cursorCharBytes > 0) {
          std::string beforeAndCursor = beforeCursor + displayCursorChar;
          throughCursorWidth = renderer.getTextAdvanceX(UI_12_FONT_ID, beforeAndCursor.c_str(), EpdFontFamily::REGULAR);
          int charAdvance = renderer.getTextAdvanceX(UI_12_FONT_ID, displayCursorChar, EpdFontFamily::REGULAR);
          kernOffset = throughCursorWidth - beforeWidth - charAdvance;
        }
        if (isRtl) {
          const int logicalWidth = cursorMode && cursorCharBytes > 0 ? throughCursorWidth : beforeWidth;
          cursorPixelX = lineStartX + textWidth - logicalWidth;
        } else {
          cursorPixelX = lineStartX + beforeWidth + kernOffset;
        }
        if (snapshotNotes) cursorPixelX = lineStartX + lineCaretX(displayText, lineStartIdx, lineEndIdx, cursorPos);
        cursorLineY = inputTopY + inputHeight;
        cursorDrawn = true;
        isCursorLine = true;
      }

      if (isCursorLine && cursorMode && isPassword && !passwordVisible && !togglePos) {
        // Draw text in 3 parts to avoid block cursor overflowing onto next char.
        // displayText uses '*' for all chars; actual char may be wider than '*'.
        // Part 1: chars before cursor position
        const std::string part1 = displayText.substr(lineStartIdx, cursorPos - lineStartIdx);
        renderer.drawText(UI_12_FONT_ID, lineStartX, inputTopY + inputHeight, part1.c_str());
        // Part 2: skip cursor slot (block + actual char drawn later)
        // Part 3: chars after cursor position (skip char under cursor), starting at cursorPixelX + cursorCharWidth
        const int afterStart = static_cast<int>(cursorPos + cursorCharBytes);
        const int afterEnd = lineEndIdx;
        if (afterStart < afterEnd) {
          const std::string part3 = displayText.substr(afterStart, afterEnd - afterStart);
          renderer.drawText(UI_12_FONT_ID, cursorPixelX + cursorCharWidth, inputTopY + inputHeight, part3.c_str());
        }
      } else {
        renderer.drawText(UI_12_FONT_ID, lineStartX, inputTopY + inputHeight, lineText.c_str());
      }
      if (snapshotSelection != std::string::npos && snapshotSelection != cursorPos) {
        const int first =
            static_cast<int>(std::max(std::min(snapshotSelection, cursorPos), static_cast<size_t>(lineStartIdx)));
        const int last =
            static_cast<int>(std::min(std::max(snapshotSelection, cursorPos), static_cast<size_t>(lineEndIdx)));
        const bool newlineSelected = displayText[lineEndIdx] == '\n' &&
                                     std::min(snapshotSelection, cursorPos) <= static_cast<size_t>(lineEndIdx) &&
                                     std::max(snapshotSelection, cursorPos) > static_cast<size_t>(lineEndIdx);
        if (first < last || newlineSelected) {
          if (snapshotNotes) {
            for (const auto& g : lineGlyphs(displayText, lineStartIdx, lineEndIdx))
              if (g.first >= first && g.first < last)
                renderer.invertRect(lineStartX + std::min(g.leading, g.trailing), inputTopY + inputHeight,
                                    std::max(1, std::abs(g.trailing - g.leading)), lineHeight);
            if (newlineSelected)
              renderer.invertRect(lineStartX + lineCaretX(displayText, lineStartIdx, lineEndIdx, lineEndIdx),
                                  inputTopY + inputHeight, 6, lineHeight);
          } else {
            const int before = measureRange(displayText, lineStartIdx, first);
            const int through = measureRange(displayText, lineStartIdx, last);
            const int x = isRtl ? lineStartX + textWidth - through : lineStartX + before;
            renderer.invertRect(x, inputTopY + inputHeight, std::max(2, through - before + (newlineSelected ? 6 : 0)),
                                lineHeight);
          }
        }
      }
      if (lineEndIdx == static_cast<int>(displayText.length())) {
        break;
      }
#if defined(FREEINK_DEVICE_STICKY) && FREEINK_DEVICE_STICKY
      if (inputTopY + inputHeight + 2 * lineHeight + metrics.verticalSpacing + 12 > snapshotFieldBottom()) break;
#endif

      inputHeight += lineHeight;
      lineStartIdx = lineEndIdx + (displayText[lineEndIdx] == '\n' ? 1 : 0);
    }
  }

  const int fieldWidth = (inputHeight > 0) ? maxLineWidth : textWidth;
  const int lineMargin = effectiveMargin;
  if (!snapshotNotes)
    GUI.drawTextField(renderer, Rect{0, inputTopY, pageWidth, inputHeight}, fieldWidth, cursorMode, lineMargin,
                      pageWidth - 2 * lineMargin);

  if (cursorMode && !togglePos && cursorPos <= displayText.length()) {
    static constexpr int blockPadding = 1;
    renderer.fillRect(cursorPixelX - blockPadding, cursorLineY, cursorCharWidth + blockPadding * 2, lineHeight, true);
    if (cursorCharBytes > 0) {
      renderer.drawText(UI_12_FONT_ID, cursorPixelX, cursorLineY, cursorChar, false);
    }
  } else if (cursorPos <= displayText.length()) {
    static constexpr int serifW = 3;
    const bool caretBlack = snapshotSelection == std::string::npos || cursorPos >= snapshotSelection;
    const int cX = cursorPixelX;
    const int cY = cursorLineY;
    const int cBottom = cursorLineY + lineHeight - 1;
    renderer.fillRect(cX, cY, 2, lineHeight, caretBlack);
    renderer.drawLine(cX - serifW, cY, cX - 1, cY, 2, caretBlack);
    renderer.drawLine(cX + 1, cY, cX + serifW, cY, 2, caretBlack);
    renderer.drawLine(cX - serifW, cBottom, cX - 1, cBottom, 2, caretBlack);
    renderer.drawLine(cX + 1, cBottom, cX + serifW, cBottom, 2, caretBlack);
  }

  if (snapshotNotes) renderer.fillRect(6, cursorLineY + 3, 3, std::max(2, lineHeight - 6), true);

  if (isPassword) {
    const char* toggleLabel = passwordVisible ? "[***]" : "[abc]";
    const int toggleWidth = renderer.getTextWidth(UI_12_FONT_ID, toggleLabel);
    const int toggleX = pageWidth - effectiveMargin - toggleWidth;
    const int toggleY = inputTopY + inputHeight;
    const bool toggleSelected = cursorMode && togglePos;

    if (toggleSelected) {
      renderer.fillRect(toggleX - 2, toggleY, toggleWidth + 5, lineHeight + 3, true);
      renderer.drawText(UI_12_FONT_ID, toggleX, toggleY, toggleLabel, false);
    } else {
      renderer.drawText(UI_12_FONT_ID, toggleX, toggleY, toggleLabel, true);
    }
  }

  if (!mappedInput.hasTouchHardware() && hintVisible && !text.empty()) {
    const int hintLh = renderer.getLineHeight(SMALL_FONT_ID);
    const int underlineY = inputTopY + inputHeight + lineHeight + metrics.verticalSpacing;
    const int hintY = underlineY + 4;
    if (cursorMode) {
      int hintLineY = hintY;
      if (inputType == InputType::Password && togglePos) {
        renderer.drawCenteredText(
            SMALL_FONT_ID, hintLineY,
            passwordVisible ? tr(STR_KB_HINT_TOGGLE_HIDE_PASSWORD) : tr(STR_KB_HINT_TOGGLE_SHOW_PASSWORD), true);
        hintLineY += hintLh;
        renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, tr(STR_KB_HINT_RETURN_CURSOR), true);
      } else {
        renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, tr(STR_KB_HINT_MOVE_CURSOR), true);
        hintLineY += hintLh;
        if (inputType == InputType::Password) {
          const char* passTip = passwordVisible ? tr(STR_KB_HINT_HIDE_PASSWORD) : tr(STR_KB_HINT_SHOW_PASSWORD);
          renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, passTip, true);
        }
      }
    } else {
      renderer.drawCenteredText(SMALL_FONT_ID, hintY, tr(STR_KB_HINT_EDIT_ENTRY), true);
    }
  }

  const fui::Rect kbRect = keyboardRect();

  const int tipsLh = renderer.getLineHeight(SMALL_FONT_ID);
  const int underlineBottom = inputTopY + inputHeight + lineHeight + metrics.verticalSpacing + 4;
  auto drawTip = [&](const char* tip, int y) { renderer.drawCenteredText(SMALL_FONT_ID, y, tip, true); };

  int tipCount = 0;
  if (cursorMode) {
    tipCount = 1;
  } else if (urlPanel) {
    tipCount = 1 + (!text.empty() ? 1 : 0);
  } else if (symbols) {
    tipCount = !text.empty() ? 1 : 0;
  } else {
    tipCount = 1 + (inputType == InputType::Url ? 1 : 0) + (!text.empty() ? 1 : 0);
  }

  if (!mappedInput.hasTouchHardware() && tipCount > 0) {
    int y = (underlineBottom + kbRect.y) / 2 - (tipCount + 1) * tipsLh / 2;
    drawTip(tr(STR_KB_TIPS), y);
    y += tipsLh;
    if (cursorMode) {
      drawTip(tr(STR_KB_HINT_RETURN_KEYBOARD), y);
    } else if (urlPanel) {
      drawTip(tr(STR_KB_HINT_EXIT_URL_MODE), y);
      y += tipsLh;
      if (!text.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    } else if (symbols) {
      if (!text.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    } else {
      const char* altCharTip;
      if (inputType == InputType::Url) {
        altCharTip = tr(STR_KB_HINT_SECONDARY_CHAR);
      } else if (shifted) {
        altCharTip = tr(STR_KB_HINT_LOWER_SECONDARY);
      } else {
        altCharTip = tr(STR_KB_HINT_UPPER_SECONDARY);
      }
      drawTip(altCharTip, y);
      y += tipsLh;
      if (inputType == InputType::Url) {
        drawTip(tr(STR_KB_HINT_URL_SNIPPETS), y);
        y += tipsLh;
      }
      if (!text.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    }
  }

  // The FreeInkUI keyboard draws the keys and registers their hit rects into
  // `interactions`; loop() routes touch snapshots against the last published
  // table while this render builds the next generation.
  fui::GfxRendererTarget target(renderer);
  target.setFont(fui::GfxRendererTarget::FONT_SMALL, SMALL_FONT_ID);
  target.setFont(fui::GfxRendererTarget::FONT_BODY, UI_12_FONT_ID);
  const fui::DeviceContext device = target.deviceContext();
  const fui::InputSnapshot noInput{};
  interactions.beginPublishCycle();
  fui::Frame<56> frame(target, device, noInput, interactions);

  fui::KeyboardProps props;
#if defined(FREEINK_DEVICE_STICKY) && FREEINK_DEVICE_STICKY
  props.background = fui::Paint::solid(fui::Color::White);
#endif
  const fui::KeyboardLayout& layout = currentLayout();
  props.layout = &layout;
  props.keyAction = ACTION_KEY;  // one action id; loop() dispatches on key value
  props.okLabel = snapshotNotes ? "Enter" : tr(STR_OK_BUTTON);
  props.shiftLabel = tr(STR_KEY_SHIFT);
  // Match the label to the layer the mode key leads back from: the symbols
  // layer and the URL snippet panel both label it "abc" in the static tables.
  props.modeLabel =
      (symbols || (inputType == InputType::Url && urlPanel)) ? tr(STR_KEY_MODE_ABC) : tr(STR_KEY_MODE_SYMBOLS);
  props.inputMask = static_cast<uint16_t>(fui::InputTouch | fui::InputLongPress);
  props.selectedIndex = cursorMode || !snapshotFocus ? -1 : static_cast<int16_t>(selectedLogicalIndex());
  props.labelText.font = fui::GfxRendererTarget::FONT_BODY;
  props.altText.font = fui::GfxRendererTarget::FONT_SMALL;
  props.gap = static_cast<int16_t>(snapshotNotes ? 6 : metrics.keyboardKeySpacing);
  props.padding = fui::Insets{0, 0, 0, 0};
  // Fingers land low on the bottom row (occlusion) and there is no key below
  // to catch the miss — extend its hit band down to the button hints bar.
  const int hintsTop = renderer.getScreenHeight() - metrics.buttonHintsHeight;
  props.bottomHitOverflow =
      snapshotNotes ? 0 : static_cast<int16_t>(std::max(0, hintsTop - (kbRect.y + kbRect.height)));
  fui::keyboard(frame, kbRect, props);
  interactions.publish();
  interactionsReady.store(true, std::memory_order_release);

  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_LEFT),
                                            tr(STR_DIR_RIGHT));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  GUI.drawSideButtonHints(renderer, ">", "<");
}

void KeyboardEntryActivity::onComplete(std::string text) {
  setResult(KeyboardResult{std::move(text)});
  finish();
}

void KeyboardEntryActivity::onCancel() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}
