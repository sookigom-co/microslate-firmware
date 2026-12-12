#pragma once
// When Wi-Fi may start on a board where Bluetooth and Wi-Fi do not fit in RAM together (the X4: no PSRAM).
// Pure, so the host tests run them (test/radio).

#include <cstddef>
#include <cstdint>

namespace radiorules {

// Free internal RAM the Wi-Fi driver needs to start, with Bluetooth already down. The driver took 35 to 60 KB on the
// S3 (platformio.ini, Wi-Fi buffers) and its network tasks (tiT, sys_evt) take 6 KB; the upper value is used. With
// 25.6 KB free the X4 could not start it (2026-12-11, "wifi:alloc pm_beacon_offset fail") and lost about 17 KB.
inline constexpr size_t kWifiStartFreeBytes = (60 + 6) * 1024;

// After Bluetooth comes back (or at boot), a stored keyboard gets this long to reconnect before automatic Wi-Fi may
// take the radio from it.
inline constexpr uint32_t kReconnectGraceMs = 60000;

enum class Start : uint8_t { Ok, LowMemory };

constexpr Start wifiStart(size_t freeBytes) { return freeBytes >= kWifiStartFreeBytes ? Start::Ok : Start::LowMemory; }

struct Background {
  bool wifiOn;          // Wi-Fi is on (Bluetooth is down for it)
  bool bluetoothDown;   // Bluetooth is down: for Wi-Fi, or Wi-Fi went off and it is about to come back
  bool keyboardLinked;  // a keyboard is connected
  bool connectBusy;     // a keyboard connection or pairing is in progress
  bool hasPaired;       // at least one keyboard is stored
  uint32_t upMs;        // since Bluetooth last came up (or since boot)
  bool failedThisBoot;  // this boot follows a restart after Wi-Fi failed to start
};

// May a sync, update check or other automatic job turn Wi-Fi on now? Never while a keyboard is in use.
constexpr bool backgroundWifi(const Background& b) {
  if (b.failedThisBoot) return false;  // until the writer starts Wi-Fi themselves
  if (b.wifiOn) return true;           // nothing more is cut
  if (b.bluetoothDown) return false;   // the keyboard is coming back after Wi-Fi
  if (b.keyboardLinked || b.connectBusy) return false;
  return !b.hasPaired || b.upMs >= kReconnectGraceMs;
}

}  // namespace radiorules
