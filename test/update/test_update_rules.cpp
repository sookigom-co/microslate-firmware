// Host tests for the update rules (reader releases on the SSD2677 Sticky).
// Run with: sh test/update/run-on-hinton.sh
#include "update_rules.h"

#include <cstdio>

using namespace updrules;

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static void testTagNumber() {
  CHECK(tagNumber("v3.0.6") == tagNumber("3.0.6"));
  CHECK(tagNumber("v3.0.10") > tagNumber("v3.0.9"));   // numbers, not text
  CHECK(tagNumber("v3.1.0") > tagNumber("v3.0.99"));
  CHECK(tagNumber("v10.0.0") > tagNumber("v9.9.9"));
  CHECK(tagNumber("v2.0.0-ms2") > tagNumber("v2.0.0-ms1"));
  CHECK(tagNumber("v2.0.0-ms10") > tagNumber("v2.0.0-ms9"));
  CHECK(tagNumber("v2.0.1-ms1") > tagNumber("v2.0.0-ms5"));
  CHECK(tagNumber("v2.0.0-ms1") > tagNumber("v2.0.0"));
  CHECK(tagNumber("v1.6.1-ms1") < tagNumber("v2.0.0-ms1"));
  CHECK(tagNumber("v2.0.0-rc3") == tagNumber("v2.0.0"));   // anything else after the version is ignored
  CHECK(tagNumber("3.0.5-ko.1") == tagNumber("3.0.5"));
  CHECK(tagNumber("") == 0);
  CHECK(tagNumber(nullptr) == 0);
  CHECK(tagNumber("latest") == 0);
  CHECK(tagNumber("v3.0") == 0);   // a version has three parts
  CHECK(tagNumber("v3.-1.0") == 0);
}

static void testReaderFitsScreen() {
  // Older Sticky (SSD1677): anything goes.
  CHECK(readerFitsScreen("crossink", "v1.6.1-ms1", false));
  CHECK(readerFitsScreen("crossink", "", false));
  // SSD2677 Sticky.
  CHECK(readerFitsScreen("crosspoint", "v2.0.0-ms1", true));
  CHECK(readerFitsScreen("crosspoint", "v2.0.0-ms2", true));
  CHECK(readerFitsScreen("crosspoint", "v2.1.0-ms1", true));
  CHECK(!readerFitsScreen("crosspoint", "v1.9.9-ms3", true));
  CHECK(!readerFitsScreen("crossink", "v1.6.1-ms1", true));   // the released CrossInk freezes the new screen
  CHECK(readerFitsScreen("crossink", "v2.0.0-ms1", true));
  CHECK(!readerFitsScreen("crosspoint", "v2.0.0", true));   // an upstream tag is older than our -ms1 build
  CHECK(!readerFitsScreen("crosspoint", "", true));        // unknown release
  CHECK(!readerFitsScreen("other", "v9.0.0-ms1", true));   // unknown reader
  CHECK(!readerFitsScreen(nullptr, "v9.0.0-ms1", true));
}

int main() {
  testTagNumber();
  testReaderFitsScreen();
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
