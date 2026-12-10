// Host tests for the real editor (src/text_editor.cpp), built with the stubs in test/editor/stubs.
// Key sequences that left an empty selection anchor behind an edit, then random edits checking after every step that
// an edit ends the selection, the selection stays inside the text, and the text holds no 0 byte.
#include "text_editor.cpp"

#include "hangul_ime.h"

#include <cstdio>
#include <random>
#include <string>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static std::string text() { return std::string(editorGetBuffer(), editorGetLength()); }

// The composer state input_handler.cpp keeps: the syllable goes on only while its character is still before the cursor.
static uint32_t g_composeGen = 0;
static int g_composeCursor = -1;
static void composeIn() {
  if (editorChangeCount() != g_composeGen || editorGetCursorPosition() != g_composeCursor || editorHasSelection())
    hangulCommit();
}
static void applyHangul(const HangulEdit& e) {   // applyHangulToEditor
  char t[sizeof(e.commit) + sizeof(e.preedit)];
  snprintf(t, sizeof(t), "%s%s", e.commit, e.preedit);
  if (!editorReplaceBeforeCursor(e.hadPreedit, t)) hangulCommit();
  g_composeGen = editorChangeCount();
  g_composeCursor = editorGetCursorPosition();
}
static void jamo(char key) {   // a letter key in Hangul mode
  composeIn();
  applyHangul(hangulInput(hangulJamoForKey((uint8_t)(0x04 + key - 'a'), false)));
}
static void backspace() {
  composeIn();
  HangulEdit e;
  if (hangulBackspace(&e)) applyHangul(e);
  else editorDeleteChar();
}
static void ko(const char* keys) {   // Hangul letters, '<' is Backspace
  for (const char* p = keys; *p; p++) *p == '<' ? backspace() : jamo(*p);
}
static void type(const char* s) {
  hangulCommit();
  for (const char* p = s; *p; p++) {
    const char c[2] = {*p, 0};
    editorInsertText(c);
  }
}
static void left(bool shift) { hangulCommit(); editorMoveCursorLeft(shift); }
static void right(bool shift) { hangulCommit(); editorMoveCursorRight(shift); }

static void fresh() {
  editorInit();
  hangulCommit();
  g_composeGen = 0;
  g_composeCursor = -1;
}

// An empty selection (Shift+Left, Shift+Right) does not turn into a real one when typing moves the cursor.
static void testEmptySelectionThenTyping() {
  fresh();
  type("hello");
  left(true);
  right(true);
  type("xy");
  CHECK(text() == "helloxy");
  CHECK(selectionAnchor == -1);
}

// Shift+Right at the end, Backspace, a key, two undos: the text comes back with no byte past its end.
static void testUndoAfterEmptySelectionAtEnd() {
  fresh();
  type("ab");
  right(true);
  backspace();
  type("x");
  CHECK(text() == "a" "x");
  CHECK(editorUndo() && text() == "a");
  CHECK(editorUndo() && text() == "ab");
  CHECK(editorGetLength() == 2 && strlen(editorGetBuffer()) == 2);
}

// A jamo after Backspace inside the text goes in at the cursor, without taking the next syllable.
static void testHangulInsideText() {
  fresh();
  ko("rkskekfk");
  CHECK(text() == "가나다라");
  left(false);
  left(false);
  left(true);
  right(true);
  backspace();
  ko("r");
  CHECK(text() == "가ㄱ다라");
}

// The same at the end of the note: the selection used to reach past the text and crash the replace.
static void testHangulAtEnd() {
  fresh();
  ko("rkskek");
  right(true);
  backspace();
  ko("r");
  CHECK(text() == "가나ㄱ");
  CHECK(editorGetCursorPosition() == (int)editorGetLength());
}

static void checkState(uint32_t genBefore, int op) {
  const int len = (int)editorGetLength();
  const char* b = editorGetBuffer();
  const bool ok = b[len] == '\0' && memchr(b, 0, (size_t)len) == nullptr && editorGetCursorPosition() >= 0 &&
                  editorGetCursorPosition() <= len && selectionAnchor >= -1 && selectionAnchor <= len &&
                  (editorChangeCount() == genBefore || selectionAnchor == -1);
  g_checks++;
  if (!ok) {
    g_fail++;
    printf("FAIL op %d: len %d cursor %d anchor %d\n", op, len, editorGetCursorPosition(), selectionAnchor);
  }
}

static const char* const kPieces[] = {"a", "Z", " ", "\n", "é", "한", "😀", "word ", "two\nlines", "ünï 코드 "};

static bool fuzz(unsigned seed, int steps) {
  std::mt19937 r(seed);
  fresh();
  const int failBefore = g_fail;
  for (int i = 0; i < steps && g_fail == failBefore; i++) {
    const uint32_t gen = editorChangeCount();
    const bool shift = r() % 2;
    const int op = (int)(r() % 23);
    switch (op) {
      case 0: case 1: case 2: type(kPieces[r() % 10]); break;
      case 3: hangulCommit(); editorInsertText(kPieces[r() % 10]); break;
      case 4: case 5: jamo("rskhjbg"[r() % 7]); break;
      case 6: backspace(); break;
      case 7: hangulCommit(); editorDeleteForward(); break;
      case 8: left(shift); break;
      case 9: right(shift); break;
      case 10: hangulCommit(); editorMoveCursorUp(shift); break;
      case 11: hangulCommit(); editorMoveCursorDown(shift); break;
      case 12: hangulCommit(); editorMoveCursorHome(shift); break;
      case 13: hangulCommit(); editorMoveCursorEnd(shift); break;
      case 14: hangulCommit(); editorSetCursorPosition((int)(r() % (editorGetLength() + 2)), shift); break;
      case 15: hangulCommit(); editorSelectAll(); break;
      case 16: hangulCommit(); editorSelectWordAt((int)(r() % (editorGetLength() + 1))); break;
      case 17: hangulCommit(); editorCopy(); break;
      case 18: hangulCommit(); editorCut(); break;
      case 19: hangulCommit(); editorPaste(); break;
      case 20: hangulCommit(); editorUndo(); break;
      case 21: hangulCommit(); editorRedo(); break;
      default: hangulCommit(); editorFindNext(kPieces[r() % 10]); break;
    }
    checkState(gen, op);
  }
  if (g_fail != failBefore) printf("  seed %u\n", seed);
  return g_fail == failBefore;
}

int main() {
  editorSetCharsPerLine(20);
  testEmptySelectionThenTyping();
  testUndoAfterEmptySelectionAtEnd();
  testHangulInsideText();
  testHangulAtEnd();
  int runs = 0;
  for (unsigned seed = 1; seed <= 300; seed++) runs += fuzz(seed, 600);
  printf("%d random edit runs passed\n", runs);
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
