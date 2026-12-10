// Host tests for the 2-set composer (src/hangul_ime). Run with: sh test/run-host-tests.sh
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "hangul_ime.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static void dropLastChar(std::string& s) {
  if (s.empty()) return;
  size_t i = s.size() - 1;
  while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) i--;
  s.erase(i);
}

static void applyEdit(std::string& s, const HangulEdit& e) {
  if (e.hadPreedit) dropLastChar(s);
  s += e.commit;
  s += e.preedit;
}

static void backspace(std::string& s) {
  HangulEdit e;
  if (hangulBackspace(&e)) applyEdit(s, e);
  else dropLastChar(s);
}

// Letters type jamo (uppercase = Shift), '<' is Backspace, ' ' commits and adds a space.
static std::string type(const char* keys) {
  hangulCommit();
  std::string s;
  for (const char* k = keys; *k; k++) {
    if (*k == '<') {
      backspace(s);
    } else if (*k == ' ') {
      hangulCommit();
      s += ' ';
    } else {
      const bool shift = *k >= 'A' && *k <= 'Z';
      const char lower = shift ? (char)(*k + 32) : *k;
      applyEdit(s, hangulInput(hangulJamoForKey((uint8_t)(0x04 + lower - 'a'), shift)));
    }
  }
  return s;
}

static void check(const char* keys, const char* want) {
  const std::string got = type(keys);
  g_checks++;
  if (got != want) {
    printf("FAIL %-16s got [%s] want [%s]\n", keys, got.c_str(), want);
    g_fail++;
  }
}

// The v2.1 cases (test/host/hangul_ime_test.cpp at db4b1a5).
static void testWords() {
  check("dkssudgktpdy", "안녕하세요");
  check("gksrmf", "한글");
  check("rkqt", "값");
  check("rkqtk", "갑사");      // cluster splits when a vowel follows
  check("rkqk", "가바");       // final moves to the next syllable
  check("dhk", "와");
  check("dnjs", "원");
  check("dmldml", "의의");
  check("Tkd", "쌍");
  check("Ekfrl", "딸기");
  check("dkQk", "아빠");       // ㅃ cannot be a final
  check("rk Rk", "가 까");
  check("k", "ㅏ");
  check("hk", "ㅘ");           // lone compound vowel
  check("rr", "ㄱㄱ");
  check("ehfr", "돍");
  check("ekfr", "닭");
  check("ekfrk", "달가");
  check("dhkd", "왕");
  check("ekfr<", "달");       // backspace removes one jamo
  check("ekfr<<", "다");
  check("ekfr<<<", "ㄷ");
  check("ekfr<<<<", "");
  check("dhk<", "오");
  check("rkqtk<", "갑ㅅ");
  check("gks<<<<", "");
  check("gksrmf<<<", "한");    // preedit 글 is undone jamo by jamo
  check("gksrmf<<<<", "");     // then Backspace deletes whole syllables
  check("dO", "얘");
  check("vP", "폐");
  check("qnfrhrl", "불고기");
  check("dlfrdj", "읽어");
  check("Whr", "쪽");
  check("rhkswl", "관지");
}

// Standard 2-set layout, written out here so the table test does not read the composer's own table.
static const char* const kPlain[26] = {"ㅁ", "ㅠ", "ㅊ", "ㅇ", "ㄷ", "ㄹ", "ㅎ", "ㅗ", "ㅑ", "ㅓ", "ㅏ", "ㅣ", "ㅡ",
                                       "ㅜ", "ㅐ", "ㅔ", "ㅂ", "ㄱ", "ㄴ", "ㅅ", "ㅕ", "ㅍ", "ㅈ", "ㅌ", "ㅛ", "ㅋ"};
static const char* const kShift[26] = {"ㅁ", "ㅠ", "ㅊ", "ㅇ", "ㄸ", "ㄹ", "ㅎ", "ㅗ", "ㅑ", "ㅓ", "ㅏ", "ㅣ", "ㅡ",
                                       "ㅜ", "ㅒ", "ㅖ", "ㅃ", "ㄲ", "ㄴ", "ㅆ", "ㅕ", "ㅍ", "ㅉ", "ㅌ", "ㅛ", "ㅋ"};

static uint32_t decode3(const char* s) {
  const unsigned char* u = (const unsigned char*)s;
  return ((u[0] & 0x0F) << 12) | ((u[1] & 0x3F) << 6) | (u[2] & 0x3F);
}

static std::string encode(uint32_t cp) {
  std::string s;
  s += (char)(0xE0 | (cp >> 12));
  s += (char)(0x80 | ((cp >> 6) & 0x3F));
  s += (char)(0x80 | (cp & 0x3F));
  return s;
}

static void testKeyTable() {
  for (int k = 0; k < 26; k++) {
    CHECK(hangulJamoForKey((uint8_t)(0x04 + k), false) == decode3(kPlain[k]));
    CHECK(hangulJamoForKey((uint8_t)(0x04 + k), true) == decode3(kShift[k]));
  }
  int nonzero = 0;
  for (int key = 0; key < 256; key++) {
    if (key >= 0x04 && key <= 0x1D) continue;
    if (hangulJamoForKey((uint8_t)key, false) || hangulJamoForKey((uint8_t)key, true)) nonzero++;
  }
  CHECK(nonzero == 0);
}

// A key press: letter index 0..25 and Shift.
struct Key {
  int letter;
  bool shift;
};

static bool keyFor(uint32_t jamo, Key* out) {
  for (int k = 0; k < 26; k++) {
    if (decode3(kPlain[k]) == jamo) { *out = {k, false}; return true; }
  }
  for (int k = 0; k < 26; k++) {
    if (decode3(kShift[k]) == jamo) { *out = {k, true}; return true; }
  }
  return false;
}

// Jamo typed for each part of a syllable, by Unicode syllable index.
static const char* const kCho[19] = {"ㄱ", "ㄲ", "ㄴ", "ㄷ", "ㄸ", "ㄹ", "ㅁ", "ㅂ", "ㅃ", "ㅅ",
                                     "ㅆ", "ㅇ", "ㅈ", "ㅉ", "ㅊ", "ㅋ", "ㅌ", "ㅍ", "ㅎ"};
static const char* const kJung[21] = {"ㅏ", "ㅐ", "ㅑ", "ㅒ", "ㅓ", "ㅔ", "ㅕ", "ㅖ", "ㅗ", "ㅗㅏ", "ㅗㅐ",
                                      "ㅗㅣ", "ㅛ", "ㅜ", "ㅜㅓ", "ㅜㅔ", "ㅜㅣ", "ㅠ", "ㅡ", "ㅡㅣ", "ㅣ"};
static const char* const kJong[28] = {"",   "ㄱ", "ㄲ", "ㄱㅅ", "ㄴ", "ㄴㅈ", "ㄴㅎ", "ㄷ", "ㄹ", "ㄹㄱ",
                                      "ㄹㅁ", "ㄹㅂ", "ㄹㅅ", "ㄹㅌ", "ㄹㅍ", "ㄹㅎ", "ㅁ", "ㅂ", "ㅂㅅ", "ㅅ",
                                      "ㅆ", "ㅇ", "ㅈ", "ㅊ", "ㅋ", "ㅌ", "ㅍ", "ㅎ"};

static void appendKeys(const char* jamo, std::vector<Key>& keys) {
  for (const char* p = jamo; *p; p += 3) {
    Key k;
    if (keyFor(decode3(p), &k)) keys.push_back(k);
    else keys.push_back({-1, false});
  }
}

// Every modern syllable typed alone comes out as itself, and as many Backspaces as keys leave nothing.
static void testAllSyllables() {
  int syllables = 0;
  for (int c = 0; c < 19; c++) {
    for (int v = 0; v < 21; v++) {
      for (int j = 0; j < 28; j++) {
        std::vector<Key> keys;
        appendKeys(kCho[c], keys);
        appendKeys(kJung[v], keys);
        appendKeys(kJong[j], keys);
        bool ok = true;
        for (const Key& k : keys) ok = ok && k.letter >= 0;
        CHECK(ok);
        if (!ok) continue;

        hangulCommit();
        std::string s;
        for (const Key& k : keys) applyEdit(s, hangulInput(hangulJamoForKey((uint8_t)(0x04 + k.letter), k.shift)));
        const uint32_t syllable = 0xAC00 + (uint32_t)((c * 21 + v) * 28 + j);
        CHECK(s == encode(syllable));
        for (size_t n = 0; n < keys.size(); n++) backspace(s);
        CHECK(s.empty() && !hangulIsComposing());
        syllables++;
      }
    }
  }
  CHECK(syllables == 11172);
}

int main() {
  testWords();
  testKeyTable();
  testAllSyllables();
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
