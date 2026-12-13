#include "key_diag.h"

#if !defined(RELEASE_BUILD) && defined(ARDUINO)

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstring>

#include "../button_sampler.h"

namespace keydiag {
namespace {

// Counts since boot; a lost increment from two tasks at once only under-counts.
volatile uint32_t g_dropped = 0;
volatile uint32_t g_disconnects = 0;
volatile int g_lastReason = 0;
volatile uint32_t g_allocFails = 0;
volatile uint32_t g_bleAllocFails = 0;
volatile uint32_t g_notifies = 0;
volatile uint32_t g_queued = 0;
volatile uint32_t g_queuedBusy = 0;
volatile bool g_screenBusy = false;

// Counts since boot, loop task only.
uint32_t g_dispatched = 0;
uint32_t g_inserted = 0;
uint32_t g_removed = 0;
uint32_t g_buttons = 0;

// Maxima of the current 30 s window, written and reset by the loop task only.
uint32_t g_loopMaxMs = 0;
uint32_t g_queueMaxMs = 0;
uint32_t g_phaseMaxMs[3] = {};
uint32_t g_otherMaxMs = 0;
uint32_t g_passPhaseMs = 0;

// Last link parameters from the BLE host task; g_connSeq changes after the other fields.
volatile uint32_t g_connSeq = 0;
volatile uint32_t g_connAtMs = 0;
volatile int g_connStatus = 0;
volatile uint16_t g_connItvl = 0;
volatile uint16_t g_connLatency = 0;
volatile uint16_t g_connTimeout = 0;

bool inBleTask() {
  const char* name = pcTaskGetName(nullptr);
  return name && (strcmp(name, "nimble_host") == 0 || strcmp(name, "ble_conn") == 0);
}

// Serial.printf allocates for lines of 64 bytes or more; the caller's buffer is on the loop task's stack.
void writeLine(const char* line, int n, size_t size) {
  if (n < 0) return;
  if (n >= (int)size) n = (int)size - 1;
  Serial.write(reinterpret_cast<const uint8_t*>(line), n);
}

void printConnParams() {
  static uint32_t printed = 0;
  if (g_connSeq == printed) return;
  noInterrupts();
  const uint32_t seq = g_connSeq;
  const unsigned long at = g_connAtMs;
  const int status = g_connStatus;
  const unsigned itvl = g_connItvl, latency = g_connLatency, timeout = g_connTimeout;
  interrupts();
  printed = seq;
  char line[112];
  const int n = snprintf(line, sizeof(line), "[KEYCONN] at=%lums status=%d itvl=%u.%02ums lat=%u tmo=%ums n=%lu\n",
                         at, status, itvl * 5 / 4, itvl * 125 % 100, latency, timeout * 10, (unsigned long)seq);
  writeLine(line, n, sizeof(line));
}

}  // namespace

void queueDropped() { g_dropped = g_dropped + 1; }

void queueLatency(uint32_t ms) {
  if (ms > g_queueMaxMs) g_queueMaxMs = ms;
}

void disconnected(int reason) {
  g_disconnects = g_disconnects + 1;
  g_lastReason = reason;
}

void loopTime(uint32_t ms) {
  if (ms > g_loopMaxMs) g_loopMaxMs = ms;
  const uint32_t other = ms > g_passPhaseMs ? ms - g_passPhaseMs : 0;
  if (other > g_otherMaxMs) g_otherMaxMs = other;
  g_passPhaseMs = 0;
}

void allocFailed() {
  g_allocFails = g_allocFails + 1;
  if (inBleTask()) g_bleAllocFails = g_bleAllocFails + 1;
}

void notifyRx() { g_notifies = g_notifies + 1; }

void keyQueued() {
  g_queued = g_queued + 1;
  if (g_screenBusy) g_queuedBusy = g_queuedBusy + 1;
}

void keyDispatched() { g_dispatched++; }

void edited(uint32_t inserted, uint32_t removed) {
  g_inserted += inserted;
  g_removed += removed;
}

void setScreenBusy(bool busy) { g_screenBusy = busy; }

void phaseTime(Phase p, uint32_t ms) {
  const int i = static_cast<int>(p);
  if (ms > g_phaseMaxMs[i]) g_phaseMaxMs[i] = ms;
  g_passPhaseMs += ms;
}

void buttonsPressed(int n) { g_buttons += n; }

void connParams(int status, uint16_t itvl, uint16_t latency, uint16_t timeout) {
  noInterrupts();
  g_connAtMs = millis();
  g_connStatus = status;
  g_connItvl = itvl;
  g_connLatency = latency;
  g_connTimeout = timeout;
  g_connSeq = g_connSeq + 1;
  interrupts();
}

void tick() {
  printConnParams();
  static unsigned long next = 30000;
  const unsigned long now = millis();
  if (now < next) return;
  next = now + 30000;
  char line[224];
  int n = snprintf(line, sizeof(line),
                   "[KEYDIAG] up=%lus drop=%lu disc=%lu reason=0x%X loop_max=%lums queue_max=%lums alloc_fail=%lu "
                   "ble_alloc_fail=%lu btn=%lu btn_late=%lu btn_lost=%lu\n",
                   now / 1000, (unsigned long)g_dropped, (unsigned long)g_disconnects, (unsigned)g_lastReason,
                   (unsigned long)g_loopMaxMs, (unsigned long)g_queueMaxMs, (unsigned long)g_allocFails,
                   (unsigned long)g_bleAllocFails, (unsigned long)g_buttons, (unsigned long)btnsample::latched(),
                   (unsigned long)btnsample::lost());
  writeLine(line, n, sizeof(line));
  n = snprintf(line, sizeof(line),
               "[KEYPATH] up=%lus rx=%lu kq=%lu kq_busy=%lu kd=%lu ins=%lu del=%lu screen_max=%lums poll_max=%lums "
               "save_max=%lums other_max=%lums\n",
               now / 1000, (unsigned long)g_notifies, (unsigned long)g_queued, (unsigned long)g_queuedBusy,
               (unsigned long)g_dispatched, (unsigned long)g_inserted, (unsigned long)g_removed,
               (unsigned long)g_phaseMaxMs[0], (unsigned long)g_phaseMaxMs[1], (unsigned long)g_phaseMaxMs[2],
               (unsigned long)g_otherMaxMs);
  writeLine(line, n, sizeof(line));
  g_loopMaxMs = 0;
  g_queueMaxMs = 0;
  memset(g_phaseMaxMs, 0, sizeof(g_phaseMaxMs));
  g_otherMaxMs = 0;
}

}  // namespace keydiag

#endif
