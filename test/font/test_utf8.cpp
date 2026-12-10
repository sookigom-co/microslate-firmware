// Host tests for utf8NextCodepoint and its agreement with the editor layout. Run with: sh test/run-host-tests.sh
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "Utf8.h"
#include "editor_layout.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

// Decodes s, held in a heap block of exactly strlen(s) + 1 bytes, and returns the code points.
static std::vector<uint32_t> decodeExact(const char* s, size_t* endOffset) {
  const size_t n = strlen(s);
  unsigned char* block = (unsigned char*)malloc(n + 1);
  memcpy(block, s, n + 1);
  std::vector<uint32_t> out;
  const unsigned char* p = block;
  uint32_t cp;
  while ((cp = utf8NextCodepoint(&p))) {
    out.push_back(cp);
    if (p > block + n) break;
  }
  *endOffset = (size_t)(p - block);
  free(block);
  return out;
}

static void testTruncated() {
  struct Case {
    const char* s;
    std::vector<uint32_t> want;
  };
  const Case cases[] = {
      {"\xC3", {0xC3}},
      {"\xEA", {0xEA}},
      {"\xEA\xB0", {0xEA, 0xB0}},
      {"\xF0", {0xF0}},
      {"\xF0\x9F", {0xF0, 0x9F}},
      {"\xF0\x9F\x98", {0xF0, 0x9F, 0x98}},
      {"\xEA\xB0\x80\xEA\xB0", {0xAC00, 0xEA, 0xB0}},
      {"A\xEA\xB0\x80", {'A', 0xAC00}},
  };
  for (const Case& c : cases) {
    size_t end = 0;
    const std::vector<uint32_t> got = decodeExact(c.s, &end);
    CHECK(end == strlen(c.s));
    CHECK(got == c.want);
  }
  // The pointer stays on the terminating zero.
  const unsigned char z[1] = {0};
  const unsigned char* p = z;
  CHECK(utf8NextCodepoint(&p) == 0 && p == z);
  // An overlong zero does not end the string.
  size_t end = 0;
  CHECK(decodeExact("\xC0\x80" "A", &end) == std::vector<uint32_t>({REPLACEMENT_GLYPH, 'A'}) && end == 3);
}

static std::vector<uint32_t> g_asked;
static int recordAdvance(uint32_t cp) {
  g_asked.push_back(cp);
  return 10;
}

// The layout asks for the width of every non-ASCII character the renderer draws, as the same code point.
static void testMatchesLayout() {
  static uint16_t pxW[128];
  for (int i = 0; i < 128; i++) pxW[i] = 5;
  edlayout::WrapParams p;
  p.pxMax = 1 << 30;
  p.pxW = pxW;
  p.advance = recordAdvance;
  static int pos[4096];
  edlayout::LineTable t;
  t.pos = pos;
  t.cap = 4096;

  srand(815);
  int mismatches = 0;
  for (int round = 0; round < 20000; round++) {
    const int n = 1 + rand() % 24;
    std::vector<char> buf(n + 1);
    for (int i = 0; i < n; i++) {
      int b = rand() % 256;
      if (b == 0) b = 0x80 + rand() % 128;
      if (rand() % 4 == 0) b = (int)"\xC3\xEA\xF0\x80\xB0\x9F"[rand() % 6] & 0xFF;
      buf[i] = (char)b;
    }
    buf[n] = 0;

    g_asked.clear();
    edlayout::rebuild(t, buf.data(), n, p);

    std::vector<uint32_t> drawn;
    unsigned char* block = (unsigned char*)malloc(n + 1);
    memcpy(block, buf.data(), n + 1);
    const unsigned char* q = block;
    for (;;) {
      const unsigned char lead = *q;
      const uint32_t cp = utf8NextCodepoint(&q);
      if (!cp) break;
      if (lead >= 0x80) drawn.push_back(cp);
    }
    const bool atEnd = q == block + n;
    free(block);
    if (drawn != g_asked || !atEnd) mismatches++;
  }
  CHECK(mismatches == 0);
}

// Titles are cut and erased a whole character at a time.
static void testBoundaries() {
  const char* s = "A\xC3\xA9\xEA\xB0\x80\xF0\x9F\x98\x80";   // A, U+00E9, U+AC00, U+1F600: ends at 1, 3, 6, 10
  const size_t want[11] = {0, 1, 1, 3, 3, 3, 6, 6, 6, 6, 10};
  for (size_t len = 0; len <= 10; len++) CHECK(utf8CompleteLen(s, len) == want[len]);
  CHECK(utf8PrevCharStart(s, 10) == 6);
  CHECK(utf8PrevCharStart(s, 6) == 3);
  CHECK(utf8PrevCharStart(s, 3) == 1);
  CHECK(utf8PrevCharStart(s, 1) == 0);
  CHECK(utf8PrevCharStart(s, 0) == 0);
  CHECK(utf8CompleteLen("\x80\x80", 2) == 2);   // stray continuation bytes stay
  CHECK(utf8CompleteLen("\xEA\xB0\x80\x80", 4) == 4);
}

int main() {
  testTruncated();
  testBoundaries();
  testMatchesLayout();
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
