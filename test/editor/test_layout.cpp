// Host tests for the editor line layout. Run with: sh test/editor/run-on-hinton.sh
//
// The main check: after any edit, update() must leave exactly the table a full rebuild() gives. Random texts (words,
// spaces, newlines, long words, 2- to 4-byte UTF-8, Hangul, cut-off UTF-8 at the end) and random inserts, deletes and
// replacements, in pixel and character wrapping, with narrow and wide lines, a small scratch area (so the fall-back to
// a full layout runs) and a table that cannot grow past a ceiling.
//
// Why update() may restart two lines before the change: a line's break is decided at its overflow character i; the next
// line starts at or before i and fits everything before i, so the line after that starts at or after i. The decision
// that ended line L-3 therefore lies before line L-1 starts, which is before a change in line L.
#include "editor_layout.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace edlayout;

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static int g_ceiling = 1 << 30;   // largest table the grow callback allows

static bool growTable(LineTable& t, int need) {
  if (need > g_ceiling) return false;
  int cap = t.cap ? t.cap : 4;
  while (cap < need) cap *= 2;
  if (cap > g_ceiling) cap = g_ceiling;
  int* p = (int*)realloc(t.pos, (size_t)cap * sizeof(int));
  if (!p) return false;
  t.pos = p;
  t.cap = cap;
  return true;
}

struct Table {
  LineTable t;
  Table() { t.grow = growTable; }
  ~Table() { free(t.pos); }
  std::vector<int> v() const { return std::vector<int>(t.pos, t.pos + t.count); }
};

static uint16_t g_w[128];

// Hangul syllables 27, 28 or 29 px as in RIDIBatang 14, other code points 12 px.
static int hangulAdvance(uint32_t cp) { return cp >= 0xAC00 && cp <= 0xD7A3 ? 27 + (int)(cp % 3) : 12; }

static int g_maxLineBytes = 0;

static WrapParams params(bool px, int width, int (*advance)(uint32_t) = nullptr) {
  WrapParams p;
  p.maxLineBytes = g_maxLineBytes;
  if (px) {
    p.pxMax = width;
    p.pxW = g_w;
    p.pxFallback = 9;
    p.advance = advance;
  } else {
    p.charsPerLine = width;
  }
  return p;
}

static std::string randomPiece(std::mt19937& r, int maxLen) {
  static const char* bits[] = {"the", "a", "of", "writing", "MicroSlate", "x", "  ", " ", " ", " ", "\n", "\n\n",
                               "caf\xC3\xA9", "\xE2\x80\x94", "\xF0\x9F\x99\x82", "supercalifragilisticexpialidocious",
                               "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "iiiiiiiiii", ".", ",", "don't", "\t", "\n\t",
                               "\xED\x95\x9C\xEA\xB8\x80", "\xEB\x82\x98",
                               "\xEA\xB0\x80\xEB\x82\x98\xEB\x8B\xA4\xEB\x9D\xBC\xEB\xA7\x88\xEB\xB0\x94\xEC\x82\xAC"};
  std::string s;
  const int n = (int)(r() % (unsigned)maxLen);
  while ((int)s.size() < n) s += bits[r() % (sizeof(bits) / sizeof(bits[0]))];
  return s;
}

// Plain wrapping facts on a short text.
static void testBasics() {
  Table a;
  const WrapParams p = params(false, 10);
  const char* s = "hello world this is\nshort";
  rebuild(a.t, s, (int)strlen(s), p);
  // "hello " (6) + "world " -> wraps after the space before "world"? 10 columns: "hello worl" overflows at 'l'.
  CHECK(a.t.count >= 3);
  CHECK(a.t.pos[0] == 0);
  CHECK(a.t.pos[1] == 6);                         // "world" starts the second line
  for (int i = 1; i < a.t.count; i++) CHECK(a.t.pos[i] > a.t.pos[i - 1]);
  CHECK(lineOf(a.t, 0) == 0);
  CHECK(lineOf(a.t, 5) == 0);
  CHECK(lineOf(a.t, 6) == 1);
  CHECK(lineOf(a.t, (int)strlen(s)) == a.t.count - 1);

  Table e;
  rebuild(e.t, "", 0, p);
  CHECK(e.t.count == 1 && e.t.pos[0] == 0);
  rebuild(e.t, "\n", 1, p);
  CHECK(e.t.count == 2 && e.t.pos[1] == 1);       // the empty line after a final newline exists
}

// A tab is one byte with its own fixed width (the device gives it four spaces): an indent pushes the line's words along.
static void testTabs() {
  Table a;
  const WrapParams p = params(true, 50);   // tab 20, letters 9, space 5
  rebuild(a.t, "\taa b", 5, p);            // 20 + 18 + 5 + 9 = 52: "b" wraps (as a space it would fit)
  CHECK(a.t.count == 2 && a.t.pos[1] == 4);
  rebuild(a.t, "aa b", 4, p);              // the same words with no indent fit on one line
  CHECK(a.t.count == 1);
  rebuild(a.t, "\t\taaaa", 6, p);          // 40 + 9 + 9: no space on the line, so it breaks before the letter past 50
  CHECK(a.t.count == 2 && a.t.pos[1] == 3);
}

// The note-full check, done before a selection is deleted (cap 16 holds at most 15 bytes).
static void testReplacementFits() {
  CHECK(replacementFits(14, 0, 1, 16));     // the 15th byte fits
  CHECK(!replacementFits(15, 0, 1, 16));    // the 16th does not
  CHECK(replacementFits(15, 3, 3, 16));     // typing over a selection the same size: still 15
  CHECK(!replacementFits(15, 2, 3, 16));    // a paste one byte longer than the selection it replaces
  CHECK(replacementFits(15, 15, 15, 16));   // select all, paste the same amount
  CHECK(replacementFits(0, 0, 0, 1));
  CHECK(!replacementFits(524287, 0, 1, 524288));   // the S3 limit: a full 512 KB note takes no more
}

static uint16_t g_w10[128];   // every ASCII byte 10 px
static std::vector<uint32_t> g_seen;

// Latin 10 px, Hangul 20 px, anything else 10 px; records what it was asked.
static int simpleAdvance(uint32_t cp) {
  g_seen.push_back(cp);
  return cp >= 0xAC00 && cp <= 0xD7A3 ? 20 : 10;
}

static std::vector<std::string> wrapLines(const std::string& text, const WrapParams& p) {
  Table a;
  std::vector<char> exact(text.begin(), text.end());   // no terminating zero: reading past len is an ASan error
  rebuild(a.t, exact.data(), (int)exact.size(), p);
  std::vector<std::string> out;
  for (int i = 0; i < a.t.count; i++) {
    const int end = i + 1 < a.t.count ? a.t.pos[i + 1] : (int)text.size();
    out.push_back(text.substr((size_t)a.t.pos[i], (size_t)(end - a.t.pos[i])));
  }
  return out;
}

// The v2.1 wrap cases, 100 px wide: ten Latin letters or five Hangul syllables.
static void testHangulWrap() {
  WrapParams p;
  p.pxMax = 100;
  p.pxW = g_w10;
  p.advance = simpleAdvance;
  using V = std::vector<std::string>;
  CHECK(wrapLines("hello world again", p) == (V{"hello ", "world ", "again"}));
  CHECK(wrapLines("가나다 라마바사", p) == (V{"가나다 ", "라마바사"}));
  // A word wider than the line breaks between syllables.
  CHECK(wrapLines("가나다라마바사아자", p) == (V{"가나다라마", "바사아자"}));
  CHECK(wrapLines("ab\n가나", p) == (V{"ab\n", "가나"}));
  // Hangul and Latin on one line.
  CHECK(wrapLines("한글 English 섞어", p) == (V{"한글 ", "English ", "섞어"}));
  // Without advance() every non-ASCII character counts pxFallback.
  WrapParams q = p;
  q.advance = nullptr;
  q.pxFallback = 10;
  CHECK(wrapLines("가나다라마바사", q).size() == 1);
}

// advance() gets the code point the renderer would draw, and nothing past len is read.
static void testCodepoints() {
  WrapParams p;
  p.pxMax = 1000;
  p.pxW = g_w10;
  p.advance = simpleAdvance;
  g_seen.clear();
  wrapLines("\xEA\xB0\x80" "a\xC3\xA9\xF0\x9F\x99\x82", p);
  CHECK(g_seen == (std::vector<uint32_t>{0xAC00, 0xE9, 0x1F642}));
  // A character cut off at the end: each byte left is measured on its own.
  g_seen.clear();
  CHECK(wrapLines("\xEA\xB0\x80\xEA\xB0", p).size() == 1);
  CHECK(g_seen == (std::vector<uint32_t>{0xAC00, 0xEA, 0xB0}));
  g_seen.clear();
  wrapLines("\xF0\x9F\x99", p);
  CHECK(g_seen == (std::vector<uint32_t>{0xF0, 0x9F, 0x99}));
  // Stray continuation and invalid lead bytes stand for themselves.
  g_seen.clear();
  wrapLines("\x80\xFF" "a\xBF", p);
  CHECK(g_seen == (std::vector<uint32_t>{0x80, 0xFF, 0xBF}));
  // A cut-off character still counts toward the width (20 + 10 > 25).
  p.pxMax = 25;
  CHECK(wrapLines("\xEA\xB0\x80\xEA\xB0", p) == (std::vector<std::string>{"\xEA\xB0\x80", "\xEA\xB0"}));
}

// Zero-width characters (combining marks) add no pixels; the byte cap still ends the line.
static int zeroAdvance(uint32_t) { return 0; }

static void testByteCap() {
  WrapParams p;
  p.pxMax = 454;
  p.pxW = g_w10;
  p.advance = zeroAdvance;
  p.maxLineBytes = 511;
  std::string marks;
  for (int k = 0; k < 400; k++) marks += "\xCC\x81";   // U+0301, 800 bytes
  std::vector<std::string> lines = wrapLines(marks, p);
  CHECK(lines.size() == 2 && lines[0].size() == 510 && lines[1].size() == 290);
  lines = wrapLines("ab\n" + marks + "\n", p);
  CHECK(lines.size() == 4 && lines[1].size() == 510 && lines[2] == marks.substr(510) + "\n");
  // A 3-byte character that would end past byte 511 starts the next line.
  std::string zw;
  for (int k = 0; k < 171; k++) zw += "\xE2\x80\x8B";   // U+200B
  lines = wrapLines("x" + zw, p);
  CHECK(lines.size() == 2 && lines[0].size() == 511 && lines[1].size() == 3);
  p.maxLineBytes = 0;
  CHECK(wrapLines(marks, p).size() == 1);
}

static int unitWidth(const std::string& s, size_t i, size_t* next) {
  const unsigned char c = (unsigned char)s[i];
  const size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : 4;
  *next = i + n;
  if (c < 0x80) return g_w[c];
  const uint32_t cp = ((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F);
  return hangulAdvance(n == 3 ? cp : 0);
}

// Real Hangul widths (27 to 29 px) on a 454 px line: no line is wider, and none ends early.
static void testRealWidths() {
  std::mt19937 r(11);
  std::string text;
  while (text.size() < 20000) {
    const int kind = (int)(r() % 10);
    if (kind == 0) text += "MicroSlate";
    else if (kind == 1) text += "\n";
    else if (kind == 2) for (int k = 0; k < 20; k++) text += "\xED\x9E\xA3";   // one word wider than the line
    else {
      const int n = 1 + (int)(r() % 5);
      for (int k = 0; k < n; k++) {
        const uint32_t cp = 0xAC00 + r() % 11172;
        text += (char)(0xE0 | (cp >> 12));
        text += (char)(0x80 | ((cp >> 6) & 0x3F));
        text += (char)(0x80 | (cp & 0x3F));
      }
    }
    text += " ";
  }
  const int pxMax = 454;
  const std::vector<std::string> lines = wrapLines(text, params(true, pxMax, hangulAdvance));
  bool narrow = true, full = true;
  for (size_t l = 0; l < lines.size(); l++) {
    const std::string& s = lines[l];
    int w = 0, wTrim = 0, chars = 0;
    for (size_t i = 0; i < s.size();) {
      size_t next;
      if (s[i] == '\n') break;
      w += unitWidth(s, i, &next);
      chars++;
      if (s[i] != ' ') wTrim = w;
      i = next;
    }
    if (wTrim > pxMax && chars > 1) narrow = false;
    // A wrapped line plus the next line's first word (or character, inside a long word) is wider than the line.
    if (l + 1 < lines.size() && (s.empty() || s.back() != '\n')) {
      const std::string& t = lines[l + 1];
      int add = 0;
      for (size_t i = 0; i < t.size() && t[i] != ' ' && t[i] != '\n';) {
        size_t next;
        add += unitWidth(t, i, &next);
        i = next;
        if (s.back() != ' ') break;
      }
      if (w + add <= pxMax) full = false;
    }
  }
  CHECK(lines.size() > 100);
  CHECK(narrow);
  CHECK(full);
}

static long g_edits = 0;

// The Hangul composer's edit: the character before at becomes one or two characters (a jamo or a syllable each).
static void composeEdit(std::mt19937& r, const std::string& text, int* at, int* del, std::string* ins) {
  static const char* chars[] = {"\xE3\x84\xB1", "\xEA\xB0\x80", "\xEA\xB0\x81", "\xED\x9E\xA3", "\xE3\x85\x8F"};
  int a = *at;
  while (a > 0 && a < (int)text.size() && ((unsigned char)text[(size_t)a] & 0xC0) == 0x80) a--;
  int start = a;
  if (start > 0) {
    start--;
    while (start > 0 && ((unsigned char)text[(size_t)start] & 0xC0) == 0x80) start--;
  }
  *at = start;
  *del = a - start;
  *ins = chars[r() % 5];
  if (r() % 2) *ins += chars[r() % 5];
}

static void fuzz(unsigned seed, bool px, int width, int scratchCap, int ceiling, int rounds,
                 int (*advance)(uint32_t) = nullptr, bool composing = false) {
  std::mt19937 r(seed);
  g_ceiling = ceiling;
  const WrapParams p = params(px, width, advance);
  std::string text = randomPiece(r, 400);
  Table inc;
  rebuild(inc.t, text.data(), (int)text.size(), p);
  std::vector<int> scratch((size_t)scratchCap + 1);
  for (int k = 0; k < rounds; k++) {
    const int len = (int)text.size();
    int at = len ? (int)(r() % (unsigned)(len + 1)) : 0;
    const int maxDel = len - at;
    int del = 0;
    std::string ins;
    switch (r() % 4) {
      case 0: ins = randomPiece(r, 3) + (r() % 2 ? "a" : ""); break;   // typing
      case 1: del = maxDel ? 1 + (int)(r() % (unsigned)std::min(maxDel, 3)) : 0; break;   // backspace / delete
      case 2: del = maxDel ? (int)(r() % (unsigned)(maxDel + 1)) : 0; ins = randomPiece(r, 60); break;   // replace
      default: ins = randomPiece(r, 300); break;   // paste
    }
    if (composing && r() % 2) composeEdit(r, text, &at, &del, &ins);
    // Edits may land inside a UTF-8 character: the layout must still agree with a full rebuild.
    text.replace((size_t)at, (size_t)del, ins);
    if (text.size() > 6000) text.resize(3000);
    const bool trimmed = (int)text.size() != len - del + (int)ins.size();
    if (trimmed) {
      rebuild(inc.t, text.data(), (int)text.size(), p);
    } else {
      update(inc.t, text.data(), (int)text.size(), at, del, (int)ins.size(), p, scratch.data(), scratchCap);
    }
    Table full;
    rebuild(full.t, text.data(), (int)text.size(), p);
    g_edits++;
    if (inc.v() != full.v()) {
      g_fail++;
      printf("FAIL fuzz seed=%u px=%d width=%d round=%d at=%d del=%d ins=%d: %d lines vs %d\n", seed, (int)px, width,
             k, at, del, (int)ins.size(), inc.t.count, full.t.count);
      return;
    }
    // Starts are increasing and inside the text.
    bool ok = inc.t.count >= 1 && inc.t.pos[0] == 0;
    for (int i = 1; i < inc.t.count; i++) ok = ok && inc.t.pos[i] > inc.t.pos[i - 1] && inc.t.pos[i] <= (int)text.size();
    CHECK(ok);
  }
  g_ceiling = 1 << 30;
}

// A syllable being composed at the end of a full line grows wider and moves to the next line, and back.
static void testComposeAtLineEnd() {
  const WrapParams p = params(true, 100, hangulAdvance);
  std::string text = "\xEA\xB0\x80\xEA\xB0\x80\xEA\xB0\x80\xE3\x84\xB1";   // 가가가ㄱ: 84 + 12 px
  Table t;
  rebuild(t.t, text.data(), (int)text.size(), p);
  CHECK(t.t.count == 1);
  int scratch[16];
  text.replace(9, 3, "\xEA\xB0\x81");   // ㄱ becomes 각 (29 px): 113 px
  update(t.t, text.data(), (int)text.size(), 9, 3, 3, p, scratch, 16);
  Table full;
  rebuild(full.t, text.data(), (int)text.size(), p);
  CHECK(t.v() == full.v() && t.t.count == 2 && t.t.pos[1] == 9);
  text.replace(9, 3, "\xE3\x84\xB1");   // back to ㄱ
  update(t.t, text.data(), (int)text.size(), 9, 3, 3, p, scratch, 16);
  CHECK(t.t.count == 1);
}

// A long paragraph of ordinary prose: one keystroke in the middle touches only a few lines (the point of the change).
// Lines that are all exactly full (the same word over and over) cannot absorb a change, so there a keystroke pushes a
// word down every following line to the end of the paragraph; the result must still be right.
static void testWorkStaysLocal() {
  static const char* words[] = {"the", "quiet", "house", "on", "a", "hill", "where", "nobody", "had", "written",
                                "anything", "for", "years", "and", "then", "she", "came", "back", "with", "letters"};
  std::mt19937 r(7);
  std::string text;
  while (text.size() < 100000) text += std::string(words[r() % 20]) + " ";
  const WrapParams p = params(false, 40);
  Table t;
  rebuild(t.t, text.data(), (int)text.size(), p);
  CHECK(t.t.count > 2000);
  int scratch[8];
  const int at = 50000;
  text.insert((size_t)at, "x");
  CHECK(update(t.t, text.data(), (int)text.size(), at, 0, 1, p, scratch, 8));   // stayed local
  Table full;
  rebuild(full.t, text.data(), (int)text.size(), p);
  CHECK(t.v() == full.v());

  std::string same;
  for (int i = 0; i < 20000; i++) same += "word ";
  Table u;
  rebuild(u.t, same.data(), (int)same.size(), p);
  same.insert(50000, "x");
  update(u.t, same.data(), (int)same.size(), 50000, 0, 1, p, scratch, 8);   // falls back to a full layout
  Table full2;
  rebuild(full2.t, same.data(), (int)same.size(), p);
  CHECK(u.v() == full2.v());
}

int main() {
  for (int c = 0; c < 128; c++) g_w[c] = (uint16_t)(c == 'W' ? 17 : c == 'i' || c == '.' || c == ',' ? 4 : c == ' ' ? 5 : 9);
  g_w['\t'] = 20;
  testBasics();
  testTabs();
  testReplacementFits();
  testWorkStaysLocal();
  for (int c = 0; c < 128; c++) g_w10[c] = 10;
  testHangulWrap();
  testCodepoints();
  testRealWidths();
  testByteCap();
  testComposeAtLineEnd();
  unsigned seed = 1;
  for (int width : {1, 2, 5, 9, 40, 100}) {
    fuzz(seed++, false, width, 512, 1 << 30, 1500);
    fuzz(seed++, false, width, 3, 1 << 30, 600);
  }
  for (int width : {3, 9, 30, 120, 400, 774}) {
    fuzz(seed++, true, width, 512, 1 << 30, 1500);
    fuzz(seed++, true, width, 3, 1 << 30, 600);
    fuzz(seed++, true, width, 512, 40, 600);   // the table cannot grow past 40 lines
    fuzz(seed++, true, width, 512, 1 << 30, 1500, hangulAdvance);
    fuzz(seed++, true, width, 3, 1 << 30, 600, hangulAdvance);
  }
  g_maxLineBytes = 7;   // the byte cap breaks lines too
  for (int width : {30, 400}) {
    fuzz(seed++, false, width, 512, 1 << 30, 1000);
    fuzz(seed++, true, width, 512, 1 << 30, 1000, hangulAdvance);
    fuzz(seed++, true, width, 3, 1 << 30, 600, zeroAdvance);
  }
  fuzz(seed++, true, 120, 512, 1 << 30, 1000, hangulAdvance, true);
  g_maxLineBytes = 0;
  for (int width : {30, 120, 454}) {   // the composer's edits before the cursor
    fuzz(seed++, true, width, 512, 1 << 30, 1500, hangulAdvance, true);
    fuzz(seed++, true, width, 3, 1 << 30, 600, hangulAdvance, true);
  }
  g_checks++;   // the fuzz rounds, counted once
  printf("%ld random edits compared with a full layout\n", g_edits);
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
