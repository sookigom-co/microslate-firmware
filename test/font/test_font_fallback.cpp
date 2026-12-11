// Host tests for the fallback font in EpdFontFamily. Run with: sh test/run-host-tests.sh
#include <cstdio>
#include <cstring>

#include "EpdFont.h"
#include "EpdFontFamily.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static const uint8_t kBitmap[1] = {0};

// Main font: 'A' and 'B', 2-bit, like NotoSans.
static const EpdGlyph kMainGlyphs[] = {
    {5, 7, 6, 0, 7, 0, 0},  // A
    {5, 7, 6, 1, 7, 0, 0},  // B
};
static const EpdUnicodeInterval kMainIntervals[] = {{0x41, 0x42, 0}};
static const EpdFontData kMainData = {kBitmap, kMainGlyphs, kMainIntervals, 1, 20, 15, -5, true};

// Fallback font: 'B', U+AC00 and U+FFFD, 1-bit, like RIDIBatang.
static const EpdGlyph kFallbackGlyphs[] = {
    {9, 9, 10, 0, 9, 0, 0},   // B
    {10, 9, 12, 1, 8, 0, 0},  // U+AC00
    {8, 8, 9, 0, 8, 0, 0},    // U+FFFD
};
static const EpdUnicodeInterval kFallbackIntervals[] = {{0x42, 0x42, 0}, {0xAC00, 0xAC00, 1}, {0xFFFD, 0xFFFD, 2}};
static const EpdFontData kFallbackData = {kBitmap, kFallbackGlyphs, kFallbackIntervals, 3, 18, 14, -4, false};

// Fallback font without U+FFFD.
static const EpdUnicodeInterval kBareIntervals[] = {{0x42, 0x42, 0}, {0xAC00, 0xAC00, 1}};
static const EpdFontData kBareData = {kBitmap, kFallbackGlyphs, kBareIntervals, 2, 18, 14, -4, false};

static const EpdFont kMain(&kMainData);
static const EpdFont kFallback(&kFallbackData);
static const EpdFont kBare(&kBareData);

static void testGlyphLookup() {
  const EpdFontFamily family(&kMain, nullptr, nullptr, nullptr, &kFallback);
  const EpdFontData* data = nullptr;

  const EpdGlyph* g = family.getGlyph('A', EpdFontFamily::REGULAR, &data);
  CHECK(g == &kMainGlyphs[0] && data == &kMainData && data->is2Bit);

  data = nullptr;
  g = family.getGlyph(0xAC00, EpdFontFamily::REGULAR, &data);
  CHECK(g == &kFallbackGlyphs[1] && data == &kFallbackData && !data->is2Bit);

  g = family.getGlyph('B', EpdFontFamily::REGULAR, &data);
  CHECK(g == &kMainGlyphs[1] && data == &kMainData);

  CHECK(family.getGlyph(0x3042, EpdFontFamily::REGULAR, &data) == nullptr);
  CHECK(family.getGlyph(0xAC00) == &kFallbackGlyphs[1]);
  // Bold falls back to the regular face, then to the fallback font.
  CHECK(family.getGlyph(0xAC00, EpdFontFamily::BOLD, &data) == &kFallbackGlyphs[1] && data == &kFallbackData);

  const EpdFontFamily plain(&kMain);
  CHECK(plain.getGlyph(0xAC00, EpdFontFamily::REGULAR, &data) == nullptr && data == &kMainData);
}

static void dims(const EpdFontFamily& family, const char* s, int& w, int& h) {
  w = h = -1;
  family.getTextDimensions(s, &w, &h);
}

static void testTextDimensions() {
  const EpdFontFamily family(&kMain, nullptr, nullptr, nullptr, &kFallback);
  int w, h;

  dims(family, "", w, h);
  CHECK(w == 0 && h == 0);
  dims(family, "A", w, h);
  CHECK(w == 5 && h == 7);
  // A at x 0..5, U+AC00 at 6+1..6+1+10, y from -1 to 8.
  dims(family, "A\xEA\xB0\x80", w, h);
  CHECK(w == 17 && h == 9);
  // U+3042 is in neither font and draws as U+FFFD from the fallback.
  dims(family, "A\xE3\x81\x82", w, h);
  CHECK(w == 14 && h == 8);
  // Then the text after it moves by U+FFFD's advance.
  dims(family, "\xE3\x81\x82" "A", w, h);
  CHECK(w == 14 && h == 8);

  const EpdFontFamily bare(&kMain, nullptr, nullptr, nullptr, &kBare);
  dims(bare, "A\xE3\x81\x82", w, h);
  CHECK(w == 5 && h == 7);
  dims(bare, "\xE3\x81\x82", w, h);
  CHECK(w == 0 && h == 0);

  // Without a fallback the family measures as the font itself does.
  const EpdFontFamily plain(&kMain);
  const char* samples[] = {"", "A", "AB", "BA", "A\xEA\xB0\x80"};
  for (const char* s : samples) {
    int fw = -1, fh = -1;
    kMain.getTextDimensions(s, &fw, &fh);
    dims(plain, s, w, h);
    CHECK(w == fw && h == fh);
  }
}

static void testPrintable() {
  const EpdFontFamily family(&kMain, nullptr, nullptr, nullptr, &kFallback);
  const EpdFontFamily bare(&kMain, nullptr, nullptr, nullptr, &kBare);
  const EpdFontFamily plain(&kMain);
  CHECK(family.hasPrintableChars("\xEA\xB0\x80"));
  CHECK(!plain.hasPrintableChars("\xEA\xB0\x80"));
  CHECK(family.hasPrintableChars("\xE3\x81\x82"));
  CHECK(!bare.hasPrintableChars("\xE3\x81\x82"));
  CHECK(!family.hasPrintableChars(""));
  CHECK(plain.hasPrintableChars("A"));
}

int main() {
  testGlyphLookup();
  testTextDimensions();
  testPrintable();
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
