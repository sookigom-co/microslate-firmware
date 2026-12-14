// Host tests for the UI string table (src/i18n.h) against the real UI fonts. Run with: sh test/run-host-tests.sh
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "EpdFont.h"
#include "EpdFontFamily.h"
#include "i18n.h"
#include "transfer/transfer_rules.h"
#include "transfer/sleep_page.h"
#include "transfer/sleep_page_ko.h"
#include "transfer/transfer_page.h"
#include "transfer/transfer_page_ko.h"

#include <builtinFonts/notosans_12_bold.h>
#include <builtinFonts/notosans_12_regular.h>
#include <builtinFonts/notosans_14_bold.h>
#include <builtinFonts/notosans_14_regular.h>
#include <builtinFonts/ridibatang_12_regular.h>
#include <builtinFonts/ridibatang_14_regular.h>
#include <builtinFonts/ubuntu_10_bold.h>
#include <builtinFonts/ubuntu_10_regular.h>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static const char* const kIds[] = {
#define I18N_NAME(id, en, ko) #id,
    I18N_STRINGS(I18N_NAME)
#undef I18N_NAME
};
static constexpr int kCount = static_cast<int>(StrId::COUNT);

// The UI fonts as ui_renderer.cpp builds them: FONT_UI, FONT_SMALL and FONT_BODY with their Hangul fallback.
static const EpdFont rb12(&ridibatang_12_regular), rb14(&ridibatang_14_regular);
static const EpdFont ns12(&notosans_12_regular), ns12b(&notosans_12_bold);
static const EpdFont ns14(&notosans_14_regular), ns14b(&notosans_14_bold);
static const EpdFont u10(&ubuntu_10_regular), u10b(&ubuntu_10_bold);
static const EpdFontFamily kUi(&ns12, &ns12b, nullptr, nullptr, &rb12);
static const EpdFontFamily kSmall(&u10, &u10b, nullptr, nullptr, &rb12);
static const EpdFontFamily kBody(&ns14, &ns14b, nullptr, nullptr, &rb14);

// Next code point, or -1 when the bytes are not valid UTF-8 (overlong, surrogate, past U+10FFFF, cut short).
static long nextCodePoint(const unsigned char*& p) {
  const unsigned c = *p++;
  if (c < 0x80) return c;
  int n;
  unsigned long cp;
  if (c >= 0xC2 && c <= 0xDF) { n = 1; cp = c & 0x1F; }
  else if (c >= 0xE0 && c <= 0xEF) { n = 2; cp = c & 0x0F; }
  else if (c >= 0xF0 && c <= 0xF4) { n = 3; cp = c & 0x07; }
  else return -1;
  for (int i = 0; i < n; i++, p++) {
    if ((*p & 0xC0) != 0x80) return -1;
    cp = (cp << 6) | (*p & 0x3F);
  }
  if ((n == 2 && cp < 0x800) || (n == 3 && cp < 0x10000) || (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) return -1;
  return static_cast<long>(cp);
}

static bool validUtf8(const char* s) {
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p;)
    if (nextCodePoint(p) < 0) return false;
  return true;
}

// The conversion specifications of a printf format, in order ("%-3d", "%02u", "%s"); "%%" is left out.
static std::vector<std::string> formatSpecs(const char* f) {
  std::vector<std::string> out;
  for (const char* p = f; *p; p++) {
    if (*p != '%') continue;
    if (p[1] == '%') { p++; continue; }
    const char* q = p + 1;
    while (*q && strchr("-+ #0123456789.hlLzjt*", *q)) q++;
    out.emplace_back(p, *q ? q + 1 : q);
    if (!*q) break;
    p = q;
  }
  return out;
}

static void testTable() {
  for (int i = 0; i < kCount; i++) {
    const char* en = trIn(Language::ENGLISH, static_cast<StrId>(i));
    const char* ko = trIn(Language::KOREAN, static_cast<StrId>(i));
    const bool ok = en[0] && ko[0] && validUtf8(en) && validUtf8(ko);
    if (!ok) printf("  bad text: %s\n", kIds[i]);
    CHECK(ok);
    const bool same = formatSpecs(en) == formatSpecs(ko);
    if (!same) printf("  format specifiers differ: %s\n", kIds[i]);
    CHECK(same);
    // Only _FMT strings are formats; any other string goes through "%s".
    const bool isFmt = strlen(kIds[i]) > 4 && strcmp(kIds[i] + strlen(kIds[i]) - 4, "_FMT") == 0;
    if (isFmt != !formatSpecs(en).empty()) printf("  _FMT name and format disagree: %s\n", kIds[i]);
    CHECK(isFmt == !formatSpecs(en).empty());
    CHECK(strchr(en, '%') == nullptr || isFmt);
    CHECK(strchr(ko, '%') == nullptr || isFmt);
  }
  CHECK(formatSpecs("%s and %-3d%% %02u").size() == 3);
  CHECK(formatSpecs("a %% b").empty());
  CHECK(!validUtf8("\xED\x95"));       // cut short
  CHECK(!validUtf8("\xC0\x80"));       // overlong
  CHECK(!validUtf8("\xED\xA0\x80"));   // surrogate
  CHECK(validUtf8("한국어"));
}

static void testLanguage() {
  CHECK(getLanguage() == Language::KOREAN);   // the first boot after a full flash shows Korean
  CHECK(strcmp(tr(StrId::SETTINGS), "설정") == 0);
  setLanguage(Language::ENGLISH);
  CHECK(strcmp(tr(StrId::SETTINGS), "Settings") == 0);
  CHECK(languageNext(Language::ENGLISH) == Language::KOREAN);
  CHECK(languageNext(Language::KOREAN) == Language::ENGLISH);
  CHECK(languageFromIndex(1) == Language::KOREAN);
  CHECK(languageFromIndex(0) == Language::ENGLISH);
  CHECK(languageFromIndex(7) == Language::ENGLISH);
  CHECK(strcmp(languageName(Language::KOREAN), "한국어") == 0);
  CHECK(strcmp(languageName(Language::ENGLISH), "English") == 0);
  CHECK(strcmp(trIn(Language::KOREAN, StrId::COUNT), "") == 0);
  setLanguage(Language::KOREAN);

  char cut[] = "a\xED\x95";   // "a" and the first two bytes of 한
  utf8TrimTail(cut);
  CHECK(strcmp(cut, "a") == 0);
  char whole[8] = "a한";
  utf8TrimTail(whole);
  CHECK(strcmp(whole, "a한") == 0);
}

// Every character of every Korean string has a glyph in each UI font a string can be drawn with.
static void testGlyphs() {
  const EpdFontFamily* fonts[] = {&kUi, &kSmall, &kBody};
  const char* names[] = {"FONT_UI", "FONT_SMALL", "FONT_BODY"};
  for (int i = 0; i < kCount; i++) {
    const char* ko = trIn(Language::KOREAN, static_cast<StrId>(i));
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(ko); *p;) {
      const long cp = nextCodePoint(p);
      if (cp == '\n') continue;
      for (int f = 0; f < 3; f++) {
        const bool has = fonts[f]->getGlyph(static_cast<uint32_t>(cp)) != nullptr;
        if (!has) printf("  no glyph U+%04lX in %s: %s\n", cp, names[f], kIds[i]);
        CHECK(has);
      }
    }
  }
}

// ---- Widths: a Korean string drawn in a fixed box must fit it, so it is never cut to "...". ----

enum Font { UI, SMALL, BODY };
static const EpdFontFamily& family(Font f) { return f == UI ? kUi : f == SMALL ? kSmall : kBody; }

// A box on the X4 (classic layout): screen width 480 in portrait, 800 in landscape. The widths copy the expressions
// in ui_renderer.cpp.
struct Slot {
  StrId id;
  Font font;
  bool bold;
  int portrait;
  int landscape;
  const char* arg;   // each %s becomes this ("a|b": a, then b); each number becomes 99 (or 59 for %02u)
};

static std::string expand(const char* f, const char* arg) {
  std::string out;
  for (const char* p = f; *p; p++) {
    if (*p != '%') { out += *p; continue; }
    if (p[1] == '%') { out += '%'; p++; continue; }
    const char* q = p + 1;
    while (*q && strchr("-+ #0123456789.hlLzjt", *q)) q++;
    if (*q == 's') {   // "a|b": the first %s is a, the next b
      const char* bar = arg ? strchr(arg, '|') : nullptr;
      out += arg ? std::string(arg, bar ? bar - arg : strlen(arg)) : "";
      if (bar) arg = bar + 1;
    }
    else out += (q - p >= 3 && p[1] == '0') ? "59" : "99";
    p = q;
  }
  return out;
}

static int textWidth(Font f, bool bold, const std::string& s) {
  int w = 0, h = 0;
  family(f).getTextDimensions(s.c_str(), &w, &h, bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  return w;
}

static constexpr int P = 480, L = 800;   // screen widths

// `n` times the widest character of `chars` in `f`: the widest access code or hotspot name an address can show.
static std::string widest(Font f, const char* chars, int n) {
  char best = chars[0];
  for (const char* c = chars; *c; c++)
    if (textWidth(f, false, std::string(1, *c)) > textWidth(f, false, std::string(1, best))) best = *c;
  return std::string(n, best);
}
static const std::string kIpCodeUi = "192.168.100.100|" + widest(UI, transfer::kCodeAlphabet, transfer::kCodeLen);
static const std::string kIpCodeSmall = "192.168.4.1|" + widest(SMALL, transfer::kCodeAlphabet, transfer::kCodeLen);
static const std::string kHotspotName = "MicroSlate-" + widest(UI, "0123456789ABCDEF", 4);
// Portrait hotspot text under each QR code (drawXferBlock, side = !CLASSIC).
static constexpr int kPageText = P - 40, kJoinText = P - 40;
static const Slot kSlots[] = {
    // Header title: drawScreenHeader, FONT_SMALL bold, sw - 90.
    {StrId::NOTES, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::DELETE_NOTES, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::NOTE_TITLE, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::SD_CARD_REMOVED, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::NOTE_NOT_SAVED, SMALL, true, P - 90, L - 90, nullptr},
    // Main menu: keyboard status (drawBleStatus, sw - 14 - 5) and cards (cw - 50).
    {StrId::KB_CONNECTED, SMALL, false, P - 19, L - 19, nullptr},
    {StrId::KB_DISCONNECTED, SMALL, false, P - 19, L - 19, nullptr},
    {StrId::SCANNING, SMALL, false, P - 19, L - 19, nullptr},
    {StrId::CONNECTING, SMALL, false, P - 19, L - 19, nullptr},
    {StrId::NOTES, UI, false, P - 50, L - 50, nullptr},
    {StrId::TRANSFER, UI, false, P - 50, L - 50, nullptr},
    {StrId::SYNC, UI, false, P - 50, L - 50, nullptr},
    {StrId::SETTINGS, UI, false, P - 50, L - 50, nullptr},
    // Button strip: "< Back" in a half (w - 20) and the confirm hint (FONT_SMALL, sw - 20).
    {StrId::BACK, UI, false, (P - 10) / 2 - 3 - 20 - 20, (L - 10) / 2 - 3 - 20 - 20, nullptr},
    {StrId::HINT_SELECT_ANY_FMT, SMALL, false, P - 20, L - 20, "삭제"},
    // Notes list: confirm prompt (sw - 40), "+ New note" (cw - 40 with the slider), empty list, key guide (sw - 20).
    {StrId::DELETE_THIS_NOTE, UI, true, P - 40, L - 40, nullptr},
    {StrId::DELETE_N_NOTES_FMT, UI, true, P - 40, L - 40, nullptr},
    {StrId::CANNOT_UNDO, UI, false, P - 40, L - 40, nullptr},
    {StrId::HINT_SELECT_SEVERAL, UI, true, P - 40, L - 40, nullptr},
    {StrId::NEW_NOTE_ROW, UI, true, P - 14 - 40, L - 14 - 40, nullptr},
    {StrId::NO_SD_CARD_NOTES, UI, false, P - 40, L - 40, nullptr},
    {StrId::NO_NOTES_YET, UI, false, P - 40, L - 40, nullptr},
    {StrId::HINT_DELETE_MODE_FMT, SMALL, false, P - 20, L - 20, nullptr},
    {StrId::HINT_NEW_NOTE_KEYS, SMALL, false, P - 20, L - 20, nullptr},
    // Editor: find bar (sw - 100), editor menu (box min(sw - 24, 560): title w - 32, labels w / 2 - 20, hint w - 32).
    {StrId::FIND_FMT, UI, false, P - 100, L - 100, ""},
    {StrId::EDITOR, UI, true, P - 24 - 32, 560 - 32, nullptr},
    {StrId::SET_WRITING_MODE, UI, true, (P - 24) / 2 - 20, 560 / 2 - 20, nullptr},
    {StrId::SET_FONT_SIZE, UI, true, (P - 24) / 2 - 20, 560 / 2 - 20, nullptr},
    {StrId::SET_WORD_COUNT, UI, true, (P - 24) / 2 - 20, 560 / 2 - 20, nullptr},
    {StrId::SET_FOCUS_MODE, UI, true, (P - 24) / 2 - 20, 560 / 2 - 20, nullptr},
    {StrId::SET_LAYOUT, UI, true, (P - 24) / 2 - 20, 560 / 2 - 20, nullptr},
    {StrId::SHORTCUTS, UI, true, (P - 24) / 2 - 20, 560 / 2 - 20, nullptr},
    {StrId::HINT_EDITOR_MENU, SMALL, false, P - 24 - 32, 560 - 32, nullptr},
    // Shortcuts page: key column keyW - 8 = 162; text colW - keyW - 8 (one column in portrait, two in landscape).
    {StrId::SHORTCUTS, UI, true, P - 24 - 32, L - 24 - 32, nullptr},
    {StrId::SC_SHIFT_ARROWS, UI, true, 162, 162, nullptr},
    {StrId::SC_THIS_MENU, UI, false, 246, 194, nullptr},
    {StrId::SC_SAVE, UI, false, 246, 194, nullptr},
    {StrId::SC_UNDO, UI, false, 246, 194, nullptr},
    {StrId::SC_REDO, UI, false, 246, 194, nullptr},
    {StrId::SC_SELECT_ALL, UI, false, 246, 194, nullptr},
    {StrId::SC_CLIPBOARD, UI, false, 246, 194, nullptr},
    {StrId::SC_FIND, UI, false, 246, 194, nullptr},
    {StrId::SC_RENAME, UI, false, 246, 194, nullptr},
    {StrId::SC_TYPEWRITER, UI, false, 246, 194, nullptr},
    {StrId::SC_PAGINATION, UI, false, 246, 194, nullptr},
    {StrId::SC_FOCUS, UI, false, 246, 194, nullptr},
    {StrId::SC_WORD_COUNT, UI, false, 246, 194, nullptr},
    {StrId::SC_NEXT_LAYOUT, UI, false, 246, 194, nullptr},
    {StrId::SC_SELECT_TEXT, UI, false, 246, 194, nullptr},
    {StrId::SC_INDENT, UI, false, 246, 194, nullptr},
    {StrId::SC_TRANSFER_EXIT, UI, false, 246, 194, nullptr},
    {StrId::SC_HANGUL, UI, false, 246, 194, nullptr},
    {StrId::HINT_SHORTCUTS_BACK, SMALL, false, P - 24 - 32, L - 24 - 32, nullptr},
    // Exit prompt: buttons bw - 8 (bw = min(150, (sw - 88) / 3)), hint w - 16.
    {StrId::TRANSFER, UI, true, (P - 88) / 3 - 8, 150 - 8, nullptr},
    {StrId::EXIT, UI, true, (P - 88) / 3 - 8, 150 - 8, nullptr},
    {StrId::BACK, UI, true, (P - 88) / 3 - 8, 150 - 8, nullptr},
    {StrId::HINT_EXIT_PROMPT, SMALL, false, 3 * ((P - 88) / 3) + 64 - 16, 3 * 150 + 64 - 16, nullptr},
    // SD card warning (sw - 40).
    {StrId::PUT_SD_BACK, UI, true, P - 40, L - 40, nullptr},
    {StrId::SD_DID_NOT_SAVE, UI, true, P - 40, L - 40, nullptr},
    {StrId::SD_GONE_BODY, UI, false, P - 40, L - 40, nullptr},
    {StrId::SD_FAILED_BODY, UI, false, P - 40, L - 40, nullptr},
    {StrId::SD_POWER_AGAIN, UI, true, P - 40, L - 40, nullptr},
    {StrId::SD_BACK_AGAIN, UI, true, P - 40, L - 40, nullptr},
    {StrId::SD_ANY_BUTTON, UI, false, P - 40, L - 40, nullptr},
    // Note title screen (sw - 28).
    {StrId::TYPE_TITLE, UI, false, P - 28, L - 28, nullptr},
    {StrId::SAVE_AS_MD_KEYS, UI, false, P - 28, L - 28, nullptr},
    {StrId::SAVE_AS_TXT_KEYS, UI, false, P - 28, L - 28, nullptr},
    // Settings: headers, tabs (FONT_SMALL, bold when chosen, (sw - 10) / 5 - 6), the note under the Wi-Fi list.
    {StrId::SETTINGS, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::SET_BLUETOOTH, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::SET_PAIRED, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::SET_EDIT_LAYOUT, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::TAB_EDITOR, SMALL, true, (P - 10) / 5 - 6, (L - 10) / 5 - 6, nullptr},
    {StrId::TAB_WIFI, SMALL, true, (P - 10) / 5 - 6, (L - 10) / 5 - 6, nullptr},
    {StrId::TAB_BLUETOOTH, SMALL, true, (P - 10) / 5 - 6, (L - 10) / 5 - 6, nullptr},
    {StrId::TAB_KEYBOARD, SMALL, true, (P - 10) / 5 - 6, (L - 10) / 5 - 6, nullptr},
    {StrId::TAB_DISPLAY, SMALL, true, (P - 10) / 5 - 6, (L - 10) / 5 - 6, nullptr},
    {StrId::NO_SAVED_NETWORKS, UI, false, P - 40, L - 40, nullptr},
    {StrId::FORGET, UI, false, (P - 10) / 2 - 3 - 20, (L - 10) / 2 - 3 - 20, nullptr},
    // Bluetooth: status (bold, sw - 20), pairing code (sw - 40), details (sw / 2 - 10), device rows, empty list.
    {StrId::BT_CONNECTED_KB, UI, true, P - 20, L - 20, nullptr},
    {StrId::BT_SCANNING, UI, true, P - 20, L - 20, nullptr},
    {StrId::NOT_CONNECTED, UI, true, P - 20, L - 20, nullptr},
    {StrId::BT_UNAVAILABLE, UI, true, P - 20, L - 20, nullptr},
    {StrId::PAIRING_CODE, UI, true, P - 40, L - 40, nullptr},
    {StrId::TYPE_PAIRING_CODE, SMALL, false, P - 40, L - 40, nullptr},
    {StrId::SEARCHING_FMT, SMALL, false, P / 2 - 10, L / 2 - 10, "..."},
    {StrId::FOUND_FMT, SMALL, false, P / 2 - 10, L / 2 - 10, nullptr},
    {StrId::DEVICES_OF_FMT, SMALL, false, P / 2 - 10, L / 2 - 10, nullptr},
    {StrId::KEYBOARDS_COUNT_FMT, SMALL, false, P / 2 - 10, L / 2 - 10, nullptr},
    {StrId::SHOW_OTHER_FMT, UI, false, P - 14 - 40, L - 14 - 40, nullptr},
    {StrId::SHOW_KB_ONLY, UI, false, P - 14 - 40, L - 14 - 40, nullptr},
    {StrId::HIDE_UNNAMED, UI, false, P - 14 - 40, L - 14 - 40, nullptr},
    {StrId::LOOKING_FOR_KB, UI, false, P - 40, L - 40, nullptr},
    {StrId::PAIRING_MODE, SMALL, false, P - 40, L - 40, nullptr},
    {StrId::NO_DEVICES, UI, true, P - 40, L - 40, nullptr},
    {StrId::PAIRING_MODE_SCAN, SMALL, false, P - 40, L - 40, nullptr},
    {StrId::SCAN, UI, false, (P - 10) / 2 - 3 - 20, (L - 10) / 2 - 3 - 20, nullptr},
    {StrId::PAIRED_FMT, SMALL, false, P / 2 - 10, L / 2 - 10, "Keychron K3 Pro"},
    // Paired keyboards: forget prompt, empty list.
    {StrId::FORGET_THIS_KB, UI, true, P - 40, L - 40, nullptr},
    {StrId::NO_PAIRED, UI, true, P - 40, L - 40, nullptr},
    {StrId::OPEN_BT_SETTINGS, UI, false, P - 40, L - 40, nullptr},
    // Layout editor: layout line (sw - 28), prompt (bold, sw - 40), key line (bold, sw - 40), hint and message.
    {StrId::LAYED_KEYS_FMT, UI, false, P - 28, L - 28, "US International"},
    {StrId::LAYED_PRESS_KEY, UI, true, P - 40, L - 40, nullptr},
    {StrId::LAYED_KEY_CHANGED_FMT, UI, true, P - 40, L - 40, "Backslash"},
    {StrId::LAYED_TYPE_HINT_FMT, UI, false, P - 28, L - 28, "Shift+AltGr+Q"},
    {StrId::LAYED_NOT_A_CHAR, UI, true, P - 40, L - 40, nullptr},
    {StrId::SAVE_SD_FAILED, UI, true, P - 40, L - 40, nullptr},
    {StrId::LAYED_TYPES_NOTHING_FMT, UI, true, P - 40, L - 40, "Shift+AltGr+Q"},
    {StrId::LAYED_NOW_TYPES_FMT, UI, true, P - 40, L - 40, "Shift+AltGr+Q|\u00e9\u00e9\u00e9"},
    {StrId::LAYED_NOW_TYPES_HIDDEN_FMT, UI, true, P - 40, L - 40, "Shift+AltGr+Q|\u00e9\u00e9\u00e9"},
    {StrId::LAYED_NOT_CHANGED_FMT, UI, true, P - 40, L - 40, "Shift+AltGr+Q"},
    {StrId::LAYED_RESET_TYPES_FMT, UI, true, P - 40, L - 40, "Shift+AltGr+Q|\u00e9\u00e9\u00e9"},
    // Wi-Fi (drawSyncScreen): headers; big lines (bold, sw - 40); lines (sw - 40); password screen (sw - 28).
    {StrId::ADD_WIFI, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::SYNC, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::SCANNING_NETWORKS, UI, true, P - 40, L - 40, nullptr},
    {StrId::SCANNING, UI, true, P - 40, L - 40, nullptr},
    {StrId::NO_NETWORKS, UI, true, P - 40, L - 40, nullptr},
    {StrId::SCAN_FAILED, UI, true, P - 40, L - 40, nullptr},
    {StrId::CONNECTION_FAILED, UI, true, P - 40, L - 40, nullptr},
    {StrId::SAVED_PW_FAILED, UI, true, P - 40, L - 40, nullptr},
    {StrId::NOT_SAVED, UI, true, P - 40, L - 40, nullptr},
    {StrId::SAVE_PASSWORD, UI, true, P - 40, L - 40, nullptr},
    {StrId::FORGET_PASSWORD, UI, true, P - 40, L - 40, nullptr},
    {StrId::CONNECTING_TO_FMT, UI, false, P - 40, L - 40, "Home-WiFi-5G"},
    {StrId::WIFI_LIST_UNREADABLE, UI, false, P - 40, L - 40, nullptr},
    {StrId::WIFI_LIST_FULL, UI, false, P - 40, L - 40, nullptr},
    {StrId::WIFI_TOO_LONG, UI, false, P - 40, L - 40, nullptr},
    {StrId::WIFI_SD_FAILED, UI, false, P - 40, L - 40, nullptr},
    {StrId::LOCK, SMALL, false, 60, 60, nullptr},
    {StrId::PASSWORD_FOR_FMT, UI, true, P - 28, L - 28, "Home-WiFi-5G"},
    {StrId::TYPE_PASSWORD, UI, false, P - 28, L - 28, nullptr},
    // Cloud screen (cloud::screenModel): title (bold, sw - 40) and lines (sw - 40).
    {StrId::SIGN_OUT_Q, UI, true, P - 40, L - 40, nullptr},
    {StrId::CLOUD_STORAGE, UI, true, P - 40, L - 40, nullptr},
    {StrId::CONNECT_CLOUD_FMT, UI, true, P - 40, L - 40, "OneDrive 2"},
    {StrId::SYNCING, UI, true, P - 40, L - 40, nullptr},
    {StrId::SIGN_OUT_OF_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::SIGN_OUT_NOTES_1, UI, false, P - 40, L - 40, nullptr},
    {StrId::SIGN_OUT_NOTES_2, UI, false, P - 40, L - 40, nullptr},
    {StrId::SIGN_OUT_KEYS, UI, false, P - 40, L - 40, nullptr},
    {StrId::CONTACTING_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::DEVICE_STEP_1, UI, false, P - 40, L - 40, nullptr},
    {StrId::DEVICE_STEP_2, UI, false, P - 40, L - 40, nullptr},
    {StrId::DEVICE_STEP_3, UI, false, P - 40, L - 40, nullptr},
    {StrId::TIME_LEFT_FMT, UI, false, P - 40, L - 40, nullptr},
    {StrId::CONNECTING_WIFI, UI, false, P - 40, L - 40, nullptr},
    {StrId::TRANSFERRING_FMT, UI, false, P - 40, L - 40, nullptr},
    {StrId::CHECKING_NOTES, UI, false, P - 40, L - 40, nullptr},
    {StrId::CHECKING_CLOUD_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::NOT_CONNECTED_TO_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::CONNECT_TO_SYNC_1, UI, false, P - 40, L - 40, nullptr},
    {StrId::CONNECT_TO_SYNC_2_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::CONNECTED_AS_FMT, UI, false, P - 40, L - 40, "kim.minsu@outlook.com"},
    {StrId::LAST_SYNC_FAILED_FMT, UI, false, P - 40, L - 40, "로그인 만료, 다시 연결"},
    {StrId::LAST_SYNC_FMT, UI, false, P - 40, L - 40, "2026-12-10 14:05"},
    {StrId::AUTO_SYNC_EVERY_FMT, UI, false, P - 40, L - 40, nullptr},
    {StrId::AUTO_SYNC_ON, UI, false, P - 40, L - 40, nullptr},
    {StrId::AUTO_SYNC_OFF, UI, false, P - 40, L - 40, nullptr},
    {StrId::AUTO_SYNC_PARTLY, UI, false, P - 40, L - 40, nullptr},
    {StrId::CLOUD_KEYS_SEVERAL, UI, false, P - 40, L - 40, nullptr},
    {StrId::CLOUD_KEYS_ONE, UI, false, P - 40, L - 40, nullptr},
    {StrId::SUM_UP_TO_DATE, UI, false, P - 40, L - 40, nullptr},
    {StrId::SUM_COPIES_END_FMT, UI, false, P - 40, L - 40, "sticky"},
    {StrId::SUM_CONFLICTS_FMT, UI, false, P - 40, L - 40, nullptr},
    {StrId::SUM_WAITING_FMT, UI, false, P - 40, L - 40, nullptr},
    {StrId::SUM_REMOVED_CLOUD_FMT, UI, false, P - 40, L - 40, nullptr},
    // Cloud sync engine messages, shown after "Last sync failed: " or alone (sw - 40); some are cut in English too.
    {StrId::SYNC_NETWORK_BUSY, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_NO_CONNECTION_TO_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::SYNC_BUSY_LATER_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::SYNC_SAVE_SIGN_IN, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_CLOUD_FULL, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_SAVE_STATE, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_TOO_LONG, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_CODE_EXPIRED, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_DECLINED, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_NO_TOKEN, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_NO_ANSWER_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::SYNC_PREPARE_FOLDER, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_READ_FOLDER, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_BAD_LISTING, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_TOO_MANY_FILES, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_READ_NOTES, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_MASS_DELETE, UI, false, P - 40, L - 40, nullptr},
    {StrId::SYNC_LOST_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::SYNC_START_FAILED_FMT, UI, false, P - 40, L - 40, "invalid_grant"},
    {StrId::ERR_SIGN_IN_EXPIRED, UI, false, P - 40, L - 40, nullptr},
    {StrId::ERR_BUSY_FMT, UI, false, P - 40, L - 40, "OneDrive 2"},
    {StrId::NO_SAVED_WIFI, UI, false, P - 40, L - 40, nullptr},
    {StrId::DATE_NOT_SET, UI, false, P - 40, L - 40, nullptr},
    // Notes list header corner (FONT_SMALL, right edge sw - 64, the title on the left) and the note-open notice.
    {StrId::CLOUD_SYNCED_FMT, SMALL, false, P - 64 - 120, L - 64 - 120, "OneDrive 2"},
    {StrId::CLOUD_NOT_SYNCED_FMT, SMALL, false, P - 64 - 120, L - 64 - 120, "OneDrive 2"},
    {StrId::NOT_SYNCED_FMT, SMALL, false, P - 64 - 120, L - 64 - 120, "날짜 미설정"},
    {StrId::SYNCING_WITH_FMT, UI, true, P - 40, L - 40, "OneDrive 2"},
    // "OneDrive 2" is the longest built name; Google Drive (not built, no MS_GOOGLE_CLIENT_ID) would cut these.
    {StrId::HOLD_UNREACHABLE_FMT, UI, true, P - 40, L - 40, "OneDrive 2"},
    {StrId::HOLD_SLOW_FMT, UI, true, P - 40, L - 40, "OneDrive 2"},
    // Transfer: header, big line (bold, sw - 40), lines (sw - 40), the key hint (FONT_SMALL, sw - 20).
    {StrId::TRANSFER, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::ADD_A_PICTURE, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::LOOKING_FOR_WIFI, UI, true, P - 40, L - 40, nullptr},
    {StrId::NO_WIFI, UI, true, P - 40, L - 40, nullptr},
    {StrId::HOTSPOT_FAILED, UI, true, P - 40, L - 40, nullptr},
    {StrId::SHARING_FMT, UI, true, P - 40, L - 40, "모든 노트"},
    {StrId::SEND_SLEEP_PICTURE, UI, true, P - 40, L - 40, nullptr},
    {StrId::NO_SAVED_WIFI_NEAR, UI, false, P - 40, L - 40, nullptr},
    {StrId::HOTSPOT_LINE_1, UI, false, P - 40, L - 40, nullptr},
    {StrId::HOTSPOT_LINE_2, UI, false, P - 40, L - 40, nullptr},
    {StrId::OR_ADD_NETWORK, UI, false, P - 40, L - 40, nullptr},
    {StrId::HINT_SELECT_DOWN_EXIT_FMT, SMALL, false, P - 20, L - 20, "핫스팟|Wi-Fi 설정"},
    {StrId::HINT_SELECT_EXIT_FMT, SMALL, false, P - 20, L - 20, "핫스팟 사용"},
    {StrId::HINT_BACK_EXIT, SMALL, false, P - 20, L - 20, nullptr},
    // Transfer, ready: beside or under a QR code (drawXferBlock); the hotspot password is in testPassword.
    {StrId::PHONE_SCAN, UI, false, P - 40, 370, nullptr},
    {StrId::COMPUTER_OPEN, UI, false, P - 40, 370, nullptr},
    {StrId::OR_ADDRESS_FMT, UI, false, P - 40, 370, kIpCodeUi.c_str()},
    {StrId::SENT_FMT, UI, true, kPageText, 370, nullptr},
    {StrId::RECEIVED_FMT, UI, true, kPageText, 370, nullptr},
    {StrId::JOIN_THIS_WIFI, UI, true, kJoinText, 370, nullptr},
    {StrId::NAME_FMT, UI, false, kJoinText, 370, kHotspotName.c_str()},
    {StrId::OPEN_STEP, UI, true, kPageText, 370, nullptr},
    {StrId::OR_ADDRESS_FMT, SMALL, false, kPageText, 370, kIpCodeSmall.c_str()},
    // Firmware update, as the X4 shows it.
    {StrId::SET_FW_UPDATE, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::NO_UPDATE, UI, true, P - 40, L - 40, nullptr},
    {StrId::HAS_VERSION_FMT, UI, false, P - 40, L - 40, "3.10.10-ko.99"},
    {StrId::UPDATES_LATER, UI, false, P - 40, L - 40, nullptr},
    // Sleep screen setting (drawSleepPictures): header, note (sw - 40), preview band (bold, sw - 24), rows.
    {StrId::SLEEP_SCREEN, SMALL, true, P - 90, L - 90, nullptr},
    {StrId::SLEEP_CHECKED_SHOWS, UI, false, P - 40, L - 40, nullptr},
    {StrId::SLEEP_DELETE_KEYS_FMT, UI, true, P - 24, L - 24, "그림 999"},
    {StrId::SLEEP_IN_USE_FMT, UI, true, P - 24, L - 24, "그림 999"},
    {StrId::SLEEP_USE_KEYS_FMT, UI, true, P - 24, L - 24, "그림 999"},
    {StrId::PICTURE_UNREADABLE, UI, false, P - 40, L - 40, nullptr},
    {StrId::DELETE_THIS_PICTURE, UI, true, P - 40, L - 40, nullptr},
    {StrId::SLEEP_STOCK, UI, true, P - 14 - 54, L - 14 - 54, nullptr},
    {StrId::ADD_PICTURE_ROW, UI, true, P - 14 - 40, L - 14 - 40, nullptr},
    // Stock sleep screen: centred, not clipped.
    {StrId::ASLEEP, UI, false, P, L, nullptr},
    {StrId::HOLD_POWER, SMALL, false, P, L, nullptr},
    // Notices (drawCloudNotice): title (bold, sw - 40) and lines (sw - 40).
    {StrId::NOTE_UNREADABLE, UI, true, P - 40, L - 40, nullptr},
    {StrId::NOTE_TOO_LARGE, UI, true, P - 40, L - 40, nullptr},
    {StrId::SD_CARD_REMOVED, UI, true, P - 40, L - 40, nullptr},
    {StrId::NOTE_UNREADABLE_SUB, UI, false, P - 40, L - 40, nullptr},
    {StrId::NOTE_SIZE_FMT, UI, false, P - 40, L - 40, nullptr},
    {StrId::NOTE_JUST_OVER_FMT, UI, false, P - 40, L - 40, nullptr},
    {StrId::NOTE_TOO_LARGE_SUB, UI, false, P - 40, L - 40, nullptr},
    {StrId::INSERT_SD_CARD, UI, false, P - 40, L - 40, nullptr},
};

// A settings row: the label (regular) and its value (bold) share cw - 62, cw = sw - 14 with the scrollbar.
struct Row {
  StrId label;
  StrId value;
  const char* literal;   // a value that is not in the table (or nullptr)
};
static const Row kRows[] = {
    {StrId::SET_WRITING_MODE, StrId::MODE_TYPEWRITER, nullptr},
    {StrId::SET_WRITING_MODE, StrId::MODE_PAGINATION, nullptr},
    {StrId::SET_FONT_SIZE, StrId::SIZE_MEDIUM, nullptr},
    {StrId::SET_NEW_NOTES, StrId::COUNT, ".txt"},
    {StrId::SET_BLUETOOTH, StrId::NOT_CONNECTED, nullptr},
    {StrId::SET_PAIRED, StrId::KEYBOARDS_FMT, nullptr},
    {StrId::SET_PAIRED, StrId::ONE_KEYBOARD, nullptr},
    {StrId::SET_BLE_POWER, StrId::COUNT, "-12 dBm (절전)"},
    {StrId::SET_LAYOUT, StrId::LAYOUT_PROBLEMS_FMT, nullptr},
    {StrId::SET_EDIT_LAYOUT, StrId::KEYS_CHANGED_FMT, nullptr},
    {StrId::SET_ORIENTATION, StrId::ORIENT_LAND_CCW, nullptr},
    {StrId::SET_DARK_MODE, StrId::LIGHT, nullptr},
    {StrId::SLEEP_SCREEN, StrId::SLEEP_RANDOM, nullptr},
    {StrId::SLEEP_SCREEN, StrId::PICTURE_FMT, nullptr},
    {StrId::SET_LANGUAGE, StrId::COUNT, "English"},
    {StrId::SET_WORD_COUNT, StrId::HIDDEN, nullptr},
    {StrId::SET_FOCUS_MODE, StrId::VALUE_OFF, nullptr},
    {StrId::SET_FW_UPDATE, StrId::COUNT, ""},
    {StrId::ADD_NETWORK_ROW, StrId::COUNT, ""},
};

static void testRows() {
  for (const Row& r : kRows) {
    const std::string label = trIn(Language::KOREAN, r.label);
    const std::string value = r.literal ? r.literal : expand(trIn(Language::KOREAN, r.value), "US Intl");
    const int w = textWidth(UI, false, label) + (value.empty() ? 0 : textWidth(UI, true, value));
    for (int sw : {P, L}) {
      if (w > sw - 14 - 62) printf("  too wide: row %s is %d px in %d\n", kIds[static_cast<int>(r.label)], w, sw - 76);
      CHECK(w <= sw - 14 - 62);
    }
  }
}

// The longest version name planned (3.10.10-ko.99) fits the update screen line and the settings row in both languages.
static void testVersionFits() {
  const char* version = "3.10.10-ko.99";
  for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
    const int line = textWidth(UI, false, expand(trIn(lang, StrId::HAS_VERSION_FMT), version));
    const int row = textWidth(UI, false, trIn(lang, StrId::SET_FW_UPDATE)) + textWidth(UI, true, std::string("v") + version);
    printf("version %s: line %d px in %d, row %d px in %d\n", lang == Language::KOREAN ? "ko" : "en", line, P - 40, row,
           P - 14 - 62);
    CHECK(line <= P - 40);
    CHECK(row <= P - 14 - 62);
  }
}

static void testWidths() {
  for (const Slot& s : kSlots) {
    const std::string text = expand(trIn(Language::KOREAN, s.id), s.arg);
    for (size_t at = 0; at <= text.size();) {   // each line of a hand-wrapped string
      size_t nl = text.find('\n', at);
      if (nl == std::string::npos) nl = text.size();
      const int w = textWidth(s.font, s.bold, text.substr(at, nl - at));
      for (int box : {s.portrait, s.landscape}) {
        if (w > box) printf("  too wide: %s is %d px in a %d px box\n", kIds[static_cast<int>(s.id)], w, box);
        CHECK(w <= box);
      }
      at = nl + 1;
    }
  }
  CHECK(expand("%s 외 %d개 %02u", "a") == "a 외 99개 59");
  CHECK(expand("%s, %s", "a|b") == "a, b");
  printf("%d boxes\n", (int)(sizeof(kSlots) / sizeof(kSlots[0])));
}

static int lineHeight(Font f) { return family(f).getData()->advanceY; }

// The notes list key guide (drawFileBrowser, keyGuideBreak): one line in sw - 20, or two split at a two-space gap.
static std::vector<std::string> keyGuideLines(const std::string& hint, int maxW) {
  if (textWidth(SMALL, false, hint) <= maxW) return {hint};
  size_t brk = 0;
  for (size_t i = 1; i < hint.size(); i++) {
    if (hint[i] != ' ' || i + 1 >= hint.size() || hint[i + 1] != ' ' || hint[i - 1] == ' ') continue;
    if (textWidth(SMALL, false, hint.substr(0, i)) > maxW) break;
    brk = i;
  }
  if (!brk) return {hint};
  return {hint.substr(0, brk), hint.substr(hint.find_first_not_of(' ', brk))};
}

static void testKeyGuide() {
  for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
    for (StrId id : {StrId::HINT_NOTE_KEYS, StrId::HINT_NEW_NOTE_KEYS, StrId::HINT_DELETE_MODE_FMT}) {
      const std::string hint = expand(trIn(lang, id), nullptr);
      for (int sw : {P, L}) {
        const auto lines = keyGuideLines(hint, sw - 20);
        CHECK(lines.size() <= 2);
        for (const std::string& l : lines) {
          if (textWidth(SMALL, false, l) > sw - 20) printf("  key guide cut: %s in %d\n", l.c_str(), sw - 20);
          CHECK(textWidth(SMALL, false, l) <= sw - 20);
        }
        if (lines.size() == 2) CHECK(lines[0] + "  " == hint.substr(0, lines[0].size() + 2));
      }
    }
    // Every key stays: portrait takes two lines, landscape one.
    const std::string keys = trIn(lang, StrId::HINT_NOTE_KEYS);
    CHECK(keyGuideLines(keys, P - 20).size() == 2);
    CHECK(keyGuideLines(keys, L - 20).size() == 1);
  }
}

// Hotspot address under the page code (bold FONT_UI): portrait sw - 40, landscape a half (sw - 60) / 2.
static void testHotspotAddress() {
  std::string code(transfer::kCodeLen, transfer::kCodeAlphabet[0]);
  for (const char* c = transfer::kCodeAlphabet; *c; c++)
    if (textWidth(UI, true, std::string(1, *c)) > textWidth(UI, true, std::string(1, code[0]))) code.assign(code.size(), *c);
  const int w = textWidth(UI, true, "microslate.local/" + code);
  printf("hotspot address %d px in %d / %d\n", w, P - 40, (L - 60) / 2);
  CHECK(w <= P - 40);
  CHECK(w <= (L - 60) / 2);
}

// drawWrappedText: words joined by one space, a new line when the next word does not fit.
static std::vector<std::string> wrapWords(Font f, const std::string& text, int maxW) {
  std::vector<std::string> lines;
  std::string line, word;
  for (size_t i = 0; i <= text.size(); i++) {
    if (i < text.size() && text[i] != ' ') { word += text[i]; continue; }
    if (word.empty()) continue;
    const std::string joined = line.empty() ? word : line + " " + word;
    if (!line.empty() && textWidth(f, false, joined) > maxW) { lines.push_back(line); line = word; }
    else line = joined;
    word.clear();
  }
  if (!line.empty()) lines.push_back(line);
  return lines;
}

// Rows a code sign-in line takes (drawCodeEntry): one when it fits, else up to two wrapped rows that each fit.
static int codeEntryRows(Font f, const std::string& text, int maxW) {
  if (textWidth(f, false, text) <= maxW) return 1;
  const auto rows = wrapWords(f, text, maxW);
  for (const std::string& r : rows) {
    if (textWidth(f, false, r) > maxW) printf("  sign-in row cut: %s in %d\n", r.c_str(), maxW);
    CHECK(textWidth(f, false, r) <= maxW);
  }
  if (rows.size() > 2) printf("  sign-in line takes %zu rows: %s\n", rows.size(), text.c_str());
  CHECK(rows.size() <= 2);
  return static_cast<int>(rows.size());
}

// Code sign-in on the X4 (drawCodeEntry): every line fits, and the text ends above the bar in both orientations.
static void testCodeEntry() {
  // QR codes at 5 px with 2 quiet modules: the Dropbox address (197 bytes) has 53 modules, the relay address 41.
  constexpr int kHdrH = 36, kBarH = 34, kBarMargin = 4, kQrCode = (53 + 4) * 5, kQrRelay = (41 + 4) * 5;
  const int y = kHdrH + 16 + lineHeight(UI) + 14, lh = lineHeight(UI);
  const StrId notes[] = {StrId::CODE_CHECKING, StrId::SYNC_CODE_WRONG, StrId::SYNC_CODE_UNREACHABLE_FMT,
                         StrId::SYNC_CODE_REFUSED_FMT, StrId::CODE_TYPED_FMT, StrId::CODE_APPROVED,
                         StrId::SYNC_RELAY_DOWN, StrId::TIME_LEFT_FMT};
  for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
    for (const char* cloud : {"OneDrive", "Dropbox", "OneDrive 2"}) {
      for (bool relay : {false, true}) {
        for (int sw : {P, L}) {
          const int sh = sw == P ? L : P, qr = relay ? kQrRelay : kQrCode;
          const bool below = sw < sh;
          const int tw = below ? sw - 40 : sw - 20 - qr - 24 - 20;
          int h = 0;
          for (StrId id : {StrId::QR_STEP_1, StrId::QR_STEP_2, relay ? StrId::QR_STEP_3_WAIT : StrId::QR_STEP_3_CODE_FMT})
            h += codeEntryRows(UI, expand(trIn(lang, id), cloud), tw) * lh + 4;
          int last = 0;
          for (StrId id : notes) last = std::max(last, codeEntryRows(UI, expand(trIn(lang, id), cloud), tw));
          h += last * lh + 4;
          if (!relay) h += 2 + 2 * (lh + 4) + 10;   // the typed code box
          const int bottom = y + (below ? qr + 16 : 0) + h;
          if (bottom > sh - kBarH - kBarMargin - 8) printf("  sign-in text ends at %d in %dx%d\n", bottom, sw, sh);
          CHECK(bottom <= sh - kBarH - kBarMargin - 8);
        }
      }
    }
  }
}

// SD card warning (drawSdWarning): the last line ends on the screen in both orientations.
static void testSdWarning() {
  constexpr int kHdrH = 36;
  const int lh = lineHeight(UI) + 6;
  auto lines = [](const char* s) { return 1 + static_cast<int>(std::count(s, s + strlen(s), '\n')); };
  for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
    for (StrId body : {StrId::SD_GONE_BODY, StrId::SD_FAILED_BODY}) {
      for (int warn = 1; warn <= 3; warn++) {
        for (int sh : {L, P}) {
          int y = kHdrH + 30 + lineHeight(UI) + 18 + lines(trIn(lang, body)) * lh;
          if (warn > 1) y += lh / 2 + lines(trIn(lang, warn == 2 ? StrId::SD_POWER_AGAIN : StrId::SD_BACK_AGAIN)) * lh;
          y += y + 2 * lh - 6 <= sh ? lh : lh / 2;
          if (y + lineHeight(UI) > sh) printf("  SD warning ends at %d in %d\n", y + lineHeight(UI), sh);
          CHECK(y + lineHeight(UI) <= sh);
        }
      }
    }
  }
}

// ---- Buffers: the Korean text, with its arguments at their longest, fits the buffer it is formatted into. ----

struct Buf {
  StrId id;
  int size;      // the buffer, in bytes
  int sBytes;    // the longest %s argument
  int digits;    // the longest number
};

static std::string expandMax(const char* f, int sBytes, int digits) {
  std::string out;
  for (const char* p = f; *p; p++) {
    if (*p != '%') { out += *p; continue; }
    if (p[1] == '%') { out += '%'; p++; continue; }
    const char* q = p + 1;
    while (*q && strchr("-+ #0123456789.hlLzjt", *q)) q++;
    out += std::string(*q == 's' ? sBytes : digits, *q == 's' ? 'x' : '9');
    p = q;
  }
  return out;
}

static const Buf kBufs[] = {
    // ui_renderer.cpp
    {StrId::HINT_SELECT_ANY_FMT, 64, 6, 0},     // hint, button labels
    {StrId::DELETE_THIS_NOTE, 40, 0, 0},        // question
    {StrId::DELETE_N_NOTES_FMT, 40, 0, 4},
    {StrId::NOTE_AND_MORE_FMT, 40 + 24, 39, 4}, // subject, a title
    {StrId::HINT_DELETE_MODE_FMT, 96, 0, 4},    // hint
    {StrId::HINT_NOTE_KEYS, 96, 0, 0},
    {StrId::HINT_NEW_NOTE_KEYS, 96, 0, 0},
    {StrId::NOTE_FULL, 24, 0, 0},               // wcBuf
    {StrId::WORDS_FMT, 24, 0, 6},
    {StrId::PAGE_FMT, 16, 0, 4},                // pageStr
    {StrId::FIND_FMT, 72, 48, 0},               // line, the find query
    {StrId::CLOUD_SYNCING_FMT, 40, 12, 0},      // syncing, a cloud name
    {StrId::SEARCHING_FMT, 48, 3, 0},           // scanningStr, dots
    {StrId::FOUND_FMT, 32, 0, 3},               // foundStr
    {StrId::DEVICES_FMT, 40, 0, 3},             // countStr
    {StrId::KEYBOARDS_COUNT_FMT, 40, 0, 3},
    {StrId::DEVICES_OF_FMT, 40, 0, 3},
    {StrId::CONNECTING, 24, 0, 0},              // rightStr
    {StrId::CONNECTED, 24, 0, 0},
    {StrId::SHOW_OTHER_FMT, 40, 0, 3},          // toggleStr
    {StrId::SHOW_KB_ONLY, 40, 0, 0},
    {StrId::HIDE_UNNAMED, 40, 0, 0},
    {StrId::LAYED_ONE_KEY_FMT, 96, 39, 3},      // sub, the layout name
    {StrId::LAYED_KEYS_FMT, 96, 39, 3},
    {StrId::LAYED_KEY_FMT, 64, 15, 0},          // keyLine, a key name
    {StrId::LAYED_KEY_CHANGED_FMT, 64, 15, 0},
    {StrId::LAYED_NOTHING, 40, 0, 0},           // val
    {StrId::LAYED_SPACE, 24, 0, 0},             // shown
    {StrId::LAYED_ACCENT_FMT, 40, 23, 0},       // val, shown
    {StrId::LAYED_TYPE_HINT_FMT, 80, 27, 0},    // hint, a row name ("Shift+AltGr+" and a key name)
    {StrId::FORGET_IT, 40, 0, 0},               // val
    // input_handler.cpp: layoutEdMessage, a row name and what it types
    {StrId::LAYED_NOT_A_CHAR, 96, 0, 0},
    {StrId::SAVE_SD_FAILED, 96, 0, 0},
    {StrId::LAYED_TYPES_NOTHING_FMT, 96, 27, 0},
    {StrId::LAYED_NOW_TYPES_FMT, 96, 27, 0},
    {StrId::LAYED_NOW_TYPES_HIDDEN_FMT, 96, 27, 0},
    {StrId::LAYED_NOT_CHANGED_FMT, 96, 27, 0},
    {StrId::LAYED_RESET_TYPES_FMT, 96, 27, 0},
    {StrId::LAYED_RESET_FMT, 96, 27, 0},
    // settings_menu.cpp: the value column (val[40]); ble_keyboard.cpp: "%+d dBm" and a tag in 20 bytes
    {StrId::LAYOUT_PROBLEMS_FMT, 40, 12, 0},
    {StrId::KEYBOARDS_FMT, 40, 0, 3},
    {StrId::KEYS_CHANGED_FMT, 40, 0, 3},
    {StrId::TRIED_FIRST, 40, 0, 0},
    {StrId::BLE_TX_BATTERY, 20 - 7, 0, 0},
    {StrId::BLE_TX_MAX, 20 - 7, 0, 0},
    // wifi_sync.cpp: statusText[64], an SSID (32 bytes); ui_renderer.cpp: label[48] (SSID + tag), heading[64]
    {StrId::SCANNING, 64, 0, 0},
    {StrId::NO_NETWORKS, 64, 0, 0},
    {StrId::SCAN_FAILED, 64, 0, 0},
    {StrId::CONNECTION_FAILED, 64, 0, 0},
    {StrId::CONNECTING_TO_FMT, 64, 32, 0},
    {StrId::SAVED_TAG, 48 - 32, 0, 0},
    {StrId::PASSWORD_FOR_FMT, 64, 32, 0},
    // cloud_service.cpp: the screen model (title[24], lines[60], codeNote[64]), a cloud name ("OneDrive 2")
    {StrId::SIGN_OUT_Q, 24, 0, 0},
    {StrId::CLOUD_STORAGE, 24, 0, 0},
    {StrId::CONNECT_CLOUD_FMT, 24, 10, 0},
    {StrId::SYNCING, 24, 0, 0},
    {StrId::SIGN_OUT_OF_FMT, 60, 10, 0},
    {StrId::SIGN_OUT_NOTES_1, 60, 0, 0},
    {StrId::SIGN_OUT_NOTES_2, 60, 0, 0},
    {StrId::SIGN_OUT_KEYS, 60, 0, 0},
    {StrId::QR_STEP_1, 60, 0, 0},
    {StrId::QR_STEP_2, 60, 0, 0},
    {StrId::QR_STEP_3_WAIT, 60, 0, 0},
    {StrId::TIME_LEFT_FMT, 60, 0, 2},
    {StrId::QR_STEP_3_CODE_FMT, 60, 10, 0},
    {StrId::CODE_TYPED_FMT, 60, 0, 2},
    {StrId::CONTACTING_FMT, 60, 10, 0},
    {StrId::DEVICE_STEP_1, 60, 0, 0},
    {StrId::DEVICE_STEP_2, 60, 0, 0},
    {StrId::DEVICE_STEP_3, 60, 0, 0},
    {StrId::CONNECTING_WIFI, 60, 0, 0},
    {StrId::TRANSFERRING_FMT, 60, 0, 4},
    {StrId::CHECKING_NOTES, 60, 0, 0},
    {StrId::CHECKING_CLOUD_FMT, 60, 10, 0},
    {StrId::NOT_CONNECTED_TO_FMT, 60, 10, 0},
    {StrId::CONNECT_TO_SYNC_1, 60, 0, 0},
    {StrId::CONNECT_TO_SYNC_2_FMT, 60, 10, 0},
    {StrId::LAST_SYNC_FMT, 60, 16, 0},
    {StrId::AUTO_SYNC_EVERY_FMT, 60, 0, 3},
    {StrId::AUTO_SYNC_ON, 60, 0, 0},
    {StrId::AUTO_SYNC_OFF, 60, 0, 0},
    {StrId::AUTO_SYNC_PARTLY, 60, 0, 0},
    {StrId::CLOUD_KEYS_SEVERAL, 60, 0, 0},
    {StrId::CLOUD_KEYS_ONE, 60, 0, 0},
    {StrId::SUM_UP_TO_DATE, 60, 0, 0},
    {StrId::CODE_APPROVED, 64, 0, 0},
    {StrId::CODE_CHECKING, 64, 0, 0},
    {StrId::SYNC_RELAY_DOWN, 64, 0, 0},
    {StrId::SYNC_CODE_UNREACHABLE_FMT, 64, 10, 0},
    {StrId::SYNC_CODE_REFUSED_FMT, 64, 10, 0},
    {StrId::SYNC_CODE_WRONG, 64, 0, 0},
    // cloud_service.cpp: g_listMsg[48] (a cloud name, or the longest reason a sync did not start), busy[48],
    // g_holdText[64], when[24], g_lastMessage[80] (messages without a note name)
    {StrId::CLOUD_SYNCED_FMT, 48, 10, 0},
    {StrId::CLOUD_NOT_SYNCED_FMT, 48, 10, 0},
    {StrId::NOT_SYNCED_FMT, 48, 23, 0},
    {StrId::ERR_BUSY_FMT, 48, 10, 0},
    {StrId::SYNCING_WITH_FMT, 64, 10, 0},
    {StrId::HOLD_UNREACHABLE_FMT, 64, 10, 0},
    {StrId::HOLD_SLOW_FMT, 64, 10, 0},
    {StrId::NEVER, 24, 0, 0},
    {StrId::SYNC_NETWORK_BUSY, 80, 0, 0},
    {StrId::SYNC_NO_CONNECTION_TO_FMT, 80, 10, 0},
    {StrId::SYNC_BUSY_LATER_FMT, 80, 10, 0},
    {StrId::SYNC_SAVE_SIGN_IN, 80, 0, 0},
    {StrId::SYNC_SAVE_STATE, 80, 0, 0},
    {StrId::SYNC_TOO_LONG, 80, 0, 0},
    {StrId::SYNC_NO_TOKEN, 80, 0, 0},
    {StrId::SYNC_NO_ANSWER_FMT, 80, 10, 0},
    {StrId::SYNC_PREPARE_FOLDER, 80, 0, 0},
    {StrId::SYNC_READ_FOLDER, 80, 0, 0},
    {StrId::SYNC_TOO_MANY_FILES, 80, 0, 0},
    {StrId::SYNC_READ_NOTES, 80, 0, 0},
    {StrId::SYNC_MASS_DELETE, 80, 0, 0},
    {StrId::SYNC_LOST_FMT, 80, 10, 0},
    {StrId::SYNC_SIGNED_IN_AS_FMT, 80, 0, 0},
    // ui_renderer.cpp, Transfer: what[64] (a title, 43 bytes), sent[32], ipText[40], netName[48], pass[40],
    // hint[96] (the longest button name); transfer_service.cpp: g_what[44]
    {StrId::SHARING_FMT, 64, 43, 0},
    {StrId::SEND_SLEEP_PICTURE, 64, 0, 0},
    {StrId::SENT_FMT, 32, 0, 4},
    {StrId::RECEIVED_FMT, 32, 0, 4},
    {StrId::OR_ADDRESS_FMT, 40, 15, 0},
    {StrId::NAME_FMT, 48, 32, 0},
    {StrId::PASSWORD_FMT, 40, 8, 0},
    {StrId::HINT_SELECT_DOWN_EXIT_FMT, 96, 16, 0},
    {StrId::HINT_SELECT_EXIT_FMT, 64, 16, 0},
    {StrId::HINT_BACK_EXIT, 64, 0, 0},
    {StrId::ALL_NOTES, 44, 0, 0},
    {StrId::SLEEP_PICTURE, 44, 0, 0},
    // Firmware update: title[64], line[96], message[96]
    {StrId::NO_UPDATE, 64, 0, 0},
    {StrId::HAS_VERSION_FMT, 96, 16, 0},
    {StrId::UPDATES_LATER, 96, 0, 0},
    // Sleep: top[96] (a picture label, 12 bytes); sleep_rules.cpp: pictureLabel buf[32]
    {StrId::SLEEP_DELETE_KEYS_FMT, 96, 12, 0},
    {StrId::SLEEP_IN_USE_FMT, 96, 12, 0},
    {StrId::SLEEP_USE_KEYS_FMT, 96, 12, 0},
    {StrId::PICTURE_FMT, 32, 0, 11},
};

static void testSharedLines() {
  const std::string random = trIn(Language::KOREAN, StrId::SLEEP_RANDOM_ROW);
  const std::string needs = trIn(Language::KOREAN, StrId::NEEDS_TWO_PICTURES);
  for (int sw : {P, L}) CHECK(textWidth(UI, true, random) + 16 + textWidth(SMALL, false, needs) <= sw - 14 - 24 - 30);
  for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
    const size_t a = expandMax(trIn(lang, StrId::NOTE_SIZE_FMT), 0, 5).size();
    const size_t b = expandMax(trIn(lang, StrId::NOTE_JUST_OVER_FMT), 0, 5).size();
    CHECK((a > b ? a : b) + strlen(trIn(lang, StrId::NOTE_TOO_LARGE_SUB)) + 1 <= 200);
  }
}

static void testBuffers() {
  for (const Buf& b : kBufs) {
    for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
      const size_t n = expandMax(trIn(lang, b.id), b.sBytes, b.digits).size();
      if (n + 1 > static_cast<size_t>(b.size))
        printf("  too long: %s needs %zu bytes, the buffer has %d\n", kIds[static_cast<int>(b.id)], n + 1, b.size);
      CHECK(n + 1 <= static_cast<size_t>(b.size));
    }
  }
}

// A hand-wrapped Korean string has no more lines than the English one, so the screen keeps its height.
static void testLineCounts() {
  for (int i = 0; i < kCount; i++) {
    const std::string en = trIn(Language::ENGLISH, static_cast<StrId>(i));
    const std::string ko = trIn(Language::KOREAN, static_cast<StrId>(i));
    CHECK(std::count(ko.begin(), ko.end(), '\n') <= std::count(en.begin(), en.end(), '\n'));
    // Each line fits the 128-byte line buffer of drawTextLines and drawCloudNotice.
    for (size_t at = 0; at <= ko.size();) {
      size_t nl = ko.find('\n', at);
      if (nl == std::string::npos) nl = ko.size();
      CHECK(nl - at < 128);
      at = nl + 1;
    }
  }
}

// Hangul in FONT_SMALL comes from RIDIBatang 12: it starts no higher than the line top and ends at most 1 px under the
// line height, which the screens with stacked small lines allow for.
static void testSmallHeight() {
  const EpdFontData* small = kSmall.getData();
  int top = -100, bottom = 100;
  for (uint32_t cp = 0xAC00; cp <= 0xD7A3; cp++) {
    const EpdGlyph* g = kSmall.getGlyph(cp);
    if (!g) continue;
    top = std::max(top, static_cast<int>(g->top));
    bottom = std::min(bottom, g->top - g->height);
  }
  CHECK(top <= small->ascender);
  CHECK(small->ascender - bottom <= small->advanceY + 1);
}

// X4 settings tabs (drawSettingsTabs): names keep kGap blank rows inside the frame; the list keeps its rows.
static void testTabStrip() {
  constexpr int kTabH = 30, kGap = 2, kListGap = 5, kHdrH = 36, kPitch = 30, kBarH = 34, kBarMargin = 4;
  const EpdFontData* small = kSmall.getData();
  const int baseline = (kTabH - small->advanceY) / 2 + small->ascender;
  for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
    for (StrId id : {StrId::TAB_EDITOR, StrId::TAB_WIFI, StrId::TAB_BLUETOOTH, StrId::TAB_KEYBOARD, StrId::TAB_DISPLAY}) {
      for (auto style : {EpdFontFamily::REGULAR, EpdFontFamily::BOLD}) {
        const unsigned char* p = reinterpret_cast<const unsigned char*>(trIn(lang, id));
        while (*p) {
          const EpdGlyph* g = kSmall.getGlyph(static_cast<uint32_t>(nextCodePoint(p)), style);
          if (!g || !g->height) continue;
          const int first = baseline - g->top, last = first + g->height - 1;
          if (first < 1 + kGap || last > kTabH - 1 - kGap)
            printf("  tab %s: ink on rows %d-%d\n", kIds[static_cast<int>(id)], first, last);
          CHECK(first >= 1 + kGap && last <= kTabH - 1 - kGap);
        }
      }
    }
  }
  // listGeom(): rows = (bar top - 6 - list top + 1) / pitch, for portrait (800) and landscape (480).
  const int top = kHdrH + 6 + kTabH + kListGap;
  CHECK((800 - kBarH - kBarMargin - 6 - top + 1) / kPitch == 22);
  CHECK((480 - kBarH - kBarMargin - 6 - top + 1) / kPitch == 12);
}

// Share of hotspot passwords whose portrait line is cut (earlier characters add advance, the last adds its ink).
static double passwordCutShare(const char* fmt) {
  const std::string label = expand(fmt, "");
  const char* a = transfer::kCodeAlphabet;
  const double n = static_cast<double>(strlen(a));
  std::vector<double> share(1, 1.0);   // share[x]: the first characters advance x px
  for (int i = 0; i < transfer::kHotspotPassLen - 1; i++) {
    std::vector<double> next(share.size() + 64, 0.0);
    for (size_t x = 0; x < share.size(); x++)
      for (const char* c = a; *c; c++) next[x + kUi.getGlyph(static_cast<uint32_t>(*c))->advanceX] += share[x] / n;
    share.swap(next);
  }
  double cut = 0;
  for (const char* c = a; *c; c++) {
    const int last = textWidth(UI, false, label + *c);
    for (size_t x = 0; x < share.size(); x++)
      if (last + static_cast<int>(x) > kJoinText) cut += share[x] / n;
  }
  return cut;
}

static void testPassword() {
  // The width model matches a measured line.
  const std::string w = widest(UI, transfer::kCodeAlphabet, 1);
  const int advance = kUi.getGlyph(static_cast<uint32_t>(w[0]))->advanceX;
  CHECK(textWidth(UI, false, "x" + w) + (transfer::kHotspotPassLen - 1) * advance ==
        textWidth(UI, false, "x" + std::string(transfer::kHotspotPassLen, w[0])));
  CHECK(passwordCutShare("Password: %s") < 1e-5);
  const double ko = passwordCutShare(trIn(Language::KOREAN, StrId::PASSWORD_FMT));
  if (ko >= 1e-5) printf("  hotspot password cut on %.6f of devices\n", ko);
  CHECK(ko < 1e-5);
}

// ---- Browser pages: the Korean copy has the same element ids, request paths and script names as the English one. ----

// Every word that follows `before` and ends at `end`, in page order.
static std::vector<std::string> after(const std::string& page, const char* before, char end) {
  std::vector<std::string> out;
  const size_t n = strlen(before);
  for (size_t at = page.find(before); at != std::string::npos; at = page.find(before, at + n)) {
    const size_t from = at + n, to = page.find(end, from);
    if (to == std::string::npos) continue;
    const std::string w = page.substr(from, to - from);
    out.push_back(w.substr(0, w.find('"')));   // a path inside a link ends at its closing quote
  }
  return out;
}

static void comparePages(const char* en, const char* ko, int minIds) {
  const std::string e = en, k = ko;
  CHECK(e.find("<html lang=\"en\">") != std::string::npos);
  CHECK(k.find("<html lang=\"ko\">") != std::string::npos);
  int ids = 0;
  for (const auto& w : {std::make_pair("id=\"", '"'), std::make_pair("for=\"", '"'), std::make_pair("$('", '\''),
                        std::make_pair("getElementById('", '\''), std::make_pair("base+'", '\''),
                        std::make_pair("function ", '('), std::make_pair("const ", '='), std::make_pair("class=\"", '"')}) {
    const auto a = after(e, w.first, w.second), b = after(k, w.first, w.second);
    if (a != b) printf("  pages differ after %s\n", w.first);
    CHECK(a == b);
    if (w.first[0] == 'i' || w.first[0] == '$') ids += (int)a.size();
  }
  CHECK(ids >= minIds);   // the scan found the ids at all
  CHECK(strstr(ko, "\xEB\xB6\x88\xEB\x9F\xAC\xEC\x98\xA4\xEB\x8A\x94") != nullptr);   // "불러오는": the copy is translated
}

// X4, one radio at a time: each line fits its box in both languages (they show in either).
static void testRadioNotes() {
  for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
    auto w = [&](Font f, bool bold, StrId id) { return textWidth(f, bold, trIn(lang, id)); };
    // The header note sits left of the battery (drawHeaderNote): the Wi-Fi screens' titles stay whole beside it, and
    // the main menu's keyboard status line (sw - 19) holds it too.
    for (StrId note : {StrId::KB_OFF_WIFI, StrId::WIFI_LOW_MEMORY, StrId::WIFI_KB_BUSY}) {
      for (StrId title : {StrId::SYNC, StrId::ADD_WIFI, StrId::TRANSFER, StrId::ADD_A_PICTURE, StrId::SET_FW_UPDATE}) {
        const int room = P - 90 - (w(SMALL, false, note) + 12);
        if (w(SMALL, true, title) > room) printf("  header: %s beside %s\n", kIds[(int)title], kIds[(int)note]);
        CHECK(w(SMALL, true, title) <= room);
      }
      CHECK(w(SMALL, false, note) <= P - 19);
      // The Sync screen's empty network list shows the reason (LIST_FONT_L bold, sw - 40).
      CHECK(w(UI, true, note) <= P - 40);
    }
    // The full-screen notices (drawCloudNotice: title LIST_FONT_L bold, lines FONT_UI, sw - 40).
    for (StrId title : {StrId::KB_OFF_FOR_WIFI, StrId::WIFI_FAILED}) CHECK(w(UI, true, title) <= P - 40);
    for (StrId sub : {StrId::KB_BACK_AFTER_WIFI, StrId::WIFI_FAILED_RESTART}) CHECK(w(UI, false, sub) <= P - 40);
    // The password screen's hint line (FONT_UI, sw - 28).
    CHECK(w(UI, false, StrId::WAITING_KEYBOARD) <= P - 28);
    printf("radio notes (%s): KB_OFF_WIFI %d px, KB_OFF_FOR_WIFI %d px, WAITING_KEYBOARD %d px\n",
           lang == Language::KOREAN ? "ko" : "en", w(SMALL, false, StrId::KB_OFF_WIFI), w(UI, true, StrId::KB_OFF_FOR_WIFI),
           w(UI, false, StrId::WAITING_KEYBOARD));
  }
}

static void testPages() {
  comparePages(kTransferPage, kTransferPageKo, 3);
  comparePages(kSleepPage, kSleepPageKo, 10);
}

// X4 button hints (drawButtonHints): each label fits a 106 px cell less 2 px a side; the hold guide fits one line.
static void testButtonHints() {
  static const StrId kLabels[] = {
      StrId::BACK, StrId::CANCEL, StrId::DELETE, StrId::FORGET, StrId::ADD, StrId::SCAN, StrId::TRY_AGAIN, StrId::EXIT,
      StrId::BTN_HOTSPOT, StrId::BTN_WIFI, StrId::BTN_SELECT, StrId::BTN_UP,
      StrId::BTN_DOWN, StrId::BTN_PREV, StrId::BTN_NEXT, StrId::BTN_PREV_TAB, StrId::BTN_NEXT_TAB, StrId::BTN_OPEN,
      StrId::BTN_NEW_NOTE, StrId::BTN_TICK, StrId::BTN_DELETE_N_FMT, StrId::BTN_CHANGE, StrId::BTN_PREFER,
      StrId::BTN_CONNECT, StrId::BTN_USE, StrId::BTN_VIEW, StrId::BTN_REMOVE, StrId::BTN_SAVE, StrId::BTN_FORMAT,
      StrId::BTN_CLOSE, StrId::BTN_OK, StrId::BTN_YES, StrId::BTN_NO, StrId::BTN_CONTINUE,
      StrId::BTN_OTHER_NETWORK, StrId::BTN_TYPE_CODE, StrId::BTN_SYNC_NOW, StrId::BTN_SIGN_OUT, StrId::BTN_INSTALL,
      StrId::BTN_UPDATE, StrId::BTN_KEEP,
  };
  constexpr int kCell = 106 - 4;
  int widest = 0;
  for (Language lang : {Language::ENGLISH, Language::KOREAN}) {
    for (StrId id : kLabels) {
      const std::string text = expand(trIn(lang, id), nullptr);
      const int w = textWidth(SMALL, false, text);
      if (w > kCell) printf("  hint too wide: %s \"%s\" is %d px in %d\n", kIds[static_cast<int>(id)], text.c_str(), w, kCell);
      CHECK(w <= kCell);
      widest = w > widest ? w : widest;
    }
    // Delete mode counts up to MAX_FILES (2000) marked notes, into drawFileBrowser's 24-byte label.
    char del[24];
    CHECK(snprintf(del, sizeof(del), trIn(lang, StrId::BTN_DELETE_N_FMT), 2000) < (int)sizeof(del));
    const int delW = textWidth(SMALL, false, del);
    if (delW > kCell) printf("  hint too wide: \"%s\" is %d px in %d\n", del, delW, kCell);
    CHECK(delW <= kCell);
    const int guide = textWidth(SMALL, false, trIn(lang, StrId::BTN_HOLD_GUIDE));
    if (guide > P - 20) printf("  hold guide is %d px in %d\n", guide, P - 20);
    CHECK(guide <= P - 20);
  }
  printf("%d hint labels, widest %d of %d px\n", (int)(sizeof(kLabels) / sizeof(kLabels[0])), widest, kCell);
}

int main() {
  testTable();
  testLanguage();
  testGlyphs();
  testWidths();
  testKeyGuide();
  testHotspotAddress();
  testCodeEntry();
  testSdWarning();
  testRows();
  testVersionFits();
  testBuffers();
  testSharedLines();
  testLineCounts();
  testSmallHeight();
  testTabStrip();
  testPassword();
  testPages();
  testRadioNotes();
  testButtonHints();
  printf("%d strings, %d checks, %d failed\n", kCount, g_checks, g_fail);
  return g_fail ? 1 : 0;
}
