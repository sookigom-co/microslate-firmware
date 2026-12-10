// Host tests for the UI string table (src/i18n.h) against the real UI fonts. Run with: sh test/run-host-tests.sh
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "EpdFont.h"
#include "EpdFontFamily.h"
#include "i18n.h"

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

int main() {
  testTable();
  testLanguage();
  testGlyphs();
  printf("%d strings, %d checks, %d failed\n", kCount, g_checks, g_fail);
  return g_fail ? 1 : 0;
}
