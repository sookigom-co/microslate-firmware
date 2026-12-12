// Host tests for when Wi-Fi may start on the X4, where Bluetooth and Wi-Fi do not fit in RAM together.
// Run with: sh test/run-host-tests.sh
#include "radio_rules.h"

#include <cstdio>

using namespace radiorules;

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static void testWifiStart() {
  CHECK(wifiStart(kWifiStartFreeBytes) == Start::Ok);
  CHECK(wifiStart(kWifiStartFreeBytes - 1) == Start::LowMemory);
  // 2026-12-11, X4 with a keyboard connected: 25,600 B free and the driver did not start.
  CHECK(wifiStart(25600) == Start::LowMemory);
  // 2026-12-12, X4 with a keyboard connected (r4): 57,780 B free; the radio switch takes Bluetooth down first.
  CHECK(wifiStart(57780) == Start::LowMemory);
  // Bluetooth down, as calculated for the r4 ROM (SOO-835): about 107 KB.
  CHECK(wifiStart(107 * 1024) == Start::Ok);
}

static Background idleKeyboardless() { return {false, false, false, false, false, 0, false}; }

static void testBackground() {
  CHECK(backgroundWifi(idleKeyboardless()));   // no keyboard stored: nothing to cut

  Background typing = idleKeyboardless();
  typing.hasPaired = true;
  typing.keyboardLinked = true;
  typing.upMs = 10 * 60 * 1000;
  CHECK(!backgroundWifi(typing));               // a keyboard in use is never cut

  Background pairing = idleKeyboardless();
  pairing.connectBusy = true;
  CHECK(!backgroundWifi(pairing));              // nor one connecting or pairing

  Background back = idleKeyboardless();
  back.hasPaired = true;
  back.upMs = kReconnectGraceMs - 1;
  CHECK(!backgroundWifi(back));                 // a stored keyboard first gets its chance to reconnect
  back.upMs = kReconnectGraceMs;
  CHECK(backgroundWifi(back));                  // it did not come: the keyboard is off or away

  Background wifiOn = typing;
  wifiOn.wifiOn = true;
  wifiOn.bluetoothDown = true;
  wifiOn.keyboardLinked = false;
  CHECK(backgroundWifi(wifiOn));                // Wi-Fi is on already: a job may ride on it

  Background coming = wifiOn;
  coming.wifiOn = false;
  CHECK(!backgroundWifi(coming));               // Wi-Fi just went off: the keyboard comes back first

  Background failed = idleKeyboardless();
  failed.failedThisBoot = true;
  CHECK(!backgroundWifi(failed));               // after a restart for a failed start, only the writer starts Wi-Fi
  failed.wifiOn = true;
  CHECK(!backgroundWifi(failed));
}

int main() {
  testWifiStart();
  testBackground();
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
