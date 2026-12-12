#include "radio_switch.h"

#include "ble_keyboard.h"
#include "config.h"
#include "diag/mem_diag.h"
#include "file_manager.h"
#include "i18n.h"
#include "radio_rules.h"
#include "text_editor.h"

#include <Arduino.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>

void showRadioNotice(const char* text, const char* sub);
extern UIState currentState;   // main.cpp: a full-screen notice, drawn at once

namespace radio {
namespace {

// A connection being made is left to finish (it is never stopped inside NimBLE): the longest normal one is a
// reconnect, 3.5 s to connect plus encryption.
constexpr uint32_t kBluetoothDownBudgetMs = 8000;
// Bluetooth comes back this long after Wi-Fi went off, so a stop followed by another start does not cycle it.
constexpr uint32_t kBluetoothBackDelayMs = 1000;
constexpr uint32_t kRefusalShownMs = 10000;
constexpr uint32_t kFailedMagic = 0x57464931u;   // "WFI1"

enum class Refusal : uint8_t { None, BluetoothBusy, LowMemory };

RTC_NOINIT_ATTR uint32_t g_failedMemo;   // survives esp_restart(); anything but the magic is "no failure"
bool g_failedThisBoot = false;
bool g_bluetoothDown = false;            // taken down for Wi-Fi, not yet back
uint32_t g_wifiOffAt = 0;                // millis() of the last wifiOff(), 0 while Wi-Fi is on
uint32_t g_bluetoothUpAt = 0;            // millis() Bluetooth last came up (boot or after Wi-Fi)
Refusal g_refusal = Refusal::None;
uint32_t g_refusedAt = 0;
bool g_restart = false;
bool g_sleeping = false;                 // the sleep screen is up: no notice over it

size_t freeInternal() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL); }

void refuse(Refusal r) {
  g_refusal = r;
  g_refusedAt = millis();
  g_wifiOffAt = millis();   // Bluetooth comes back
}

// Bluetooth down for Wi-Fi. The note is saved first: the keyboard is gone until Wi-Fi is off again.
bool takeBluetoothDown(const char* why) {
  if (g_bluetoothDown) return true;
  if (editorHasUnsavedChanges() && editorGetCurrentFile()[0] && !sdLost()) saveCurrentFile(false);
  const bool inUse = isKeyboardConnected() || bleConnectBusy();
  if (inUse && !g_sleeping) showRadioNotice(tr(StrId::KB_OFF_FOR_WIFI), tr(StrId::KB_BACK_AFTER_WIFI));
  memdiag::stagef("radio: before Bluetooth off (%s)", why);
  if (!bleSuspend(kBluetoothDownBudgetMs)) {
    DBG_PRINTF("[RADIO] Bluetooth did not stop in %lu ms: no Wi-Fi\n", (unsigned long)kBluetoothDownBudgetMs);
    refuse(Refusal::BluetoothBusy);
    return false;
  }
  g_bluetoothDown = true;
  memdiag::stage("radio: Bluetooth off");
  return true;
}

}  // namespace

void begin() {
  g_failedThisBoot = g_failedMemo == kFailedMagic;
  g_failedMemo = 0;
  g_bluetoothUpAt = millis();
  if (g_failedThisBoot) DBG_PRINTLN("[RADIO] restarted after a failed Wi-Fi start: no automatic Wi-Fi until asked");
}

bool wifiOn(wifi_mode_t mode, const char* why) {
  if (!kExclusive) {
    WiFi.mode(mode);
    return true;
  }
  if (WiFi.getMode() != WIFI_OFF) {   // already on: Bluetooth is down
    g_wifiOffAt = 0;
    return WiFi.mode(mode);
  }
  if (!takeBluetoothDown(why)) return false;
  const size_t before = freeInternal();
  if (radiorules::wifiStart(before) != radiorules::Start::Ok) {
    DBG_PRINTF("[RADIO] %u B free, %u B needed: Wi-Fi not started\n", (unsigned)before,
               (unsigned)radiorules::kWifiStartFreeBytes);
    refuse(Refusal::LowMemory);
    return false;
  }
  g_wifiOffAt = 0;
  if (WiFi.mode(mode)) {
    g_failedThisBoot = false;
    g_refusal = Refusal::None;
    memdiag::stagef("radio: Wi-Fi on (%s)", why);
    return true;
  }
  // The driver did not start with enough RAM free, and it can keep what it allocated (2026-12-11: about 17 KB, deinit
  // 0x3001). What a first start leaves for good (network tasks) cannot be told apart from that, so always restart.
  WiFi.mode(WIFI_OFF);
  DBG_PRINTF("[RADIO] Wi-Fi driver did not start: %u B free before, %u B after\n", (unsigned)before,
             (unsigned)freeInternal());
  g_restart = true;
  refuse(Refusal::LowMemory);
  return false;
}

void wifiOff() {
  WiFi.mode(WIFI_OFF);
  memdiag::wifiOff();
  if (kExclusive && g_bluetoothDown && !g_wifiOffAt) g_wifiOffAt = millis();
}

void loop() {
  if (!kExclusive || !g_bluetoothDown || !g_wifiOffAt || g_restart) return;
  if (WiFi.getMode() != WIFI_OFF || millis() - g_wifiOffAt < kBluetoothBackDelayMs) return;
  g_bluetoothDown = false;
  g_wifiOffAt = 0;
  memdiag::stage("radio: before Bluetooth on");
  const bool up = bleResume();
  g_bluetoothUpAt = millis();
  memdiag::stage(up ? "radio: Bluetooth on" : "radio: Bluetooth did not start");
}

bool backgroundAllowed() {
  if (!kExclusive) return true;
  const bool wifiOn = WiFi.getMode() != WIFI_OFF;
  // The Bluetooth screens search and pair: that is a keyboard in use too.
  const bool pairing = bleConnectBusy() || isDeviceScanning() || currentState == UIState::BLUETOOTH_SETTINGS ||
                       currentState == UIState::PAIRED_KEYBOARDS;
  return radiorules::backgroundWifi({wifiOn, g_bluetoothDown, isKeyboardConnected(), pairing,
                                     getPairedKeyboardCount() > 0, millis() - g_bluetoothUpAt, g_failedThisBoot});
}

bool keyboardOff() { return kExclusive && g_bluetoothDown; }

const char* statusNote() {
  if (!kExclusive) return nullptr;
  if (g_refusal != Refusal::None) {
    if (millis() - g_refusedAt < kRefusalShownMs)
      return tr(g_refusal == Refusal::LowMemory ? StrId::WIFI_LOW_MEMORY : StrId::WIFI_KB_BUSY);
    g_refusal = Refusal::None;
  }
  return g_bluetoothDown ? tr(StrId::KB_OFF_WIFI) : nullptr;
}

bool restartWanted() { return g_restart; }

void beforeSleep() {
  g_sleeping = true;
  bleSuspend(kBluetoothDownBudgetMs);
}

void restarting() { g_failedMemo = kFailedMagic; }

}  // namespace radio
