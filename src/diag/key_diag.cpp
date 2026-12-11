#include "key_diag.h"

#if !defined(RELEASE_BUILD)

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstring>

namespace keydiag {
namespace {

// Counts since boot; a lost increment from two tasks at once only under-counts.
volatile uint32_t g_dropped = 0;
volatile uint32_t g_disconnects = 0;
volatile int g_lastReason = 0;
volatile uint32_t g_allocFails = 0;
volatile uint32_t g_bleAllocFails = 0;

// Maxima of the current 30 s window, written and reset by the loop task only.
uint32_t g_loopMaxMs = 0;
uint32_t g_queueMaxMs = 0;

bool inBleTask() {
  const char* name = pcTaskGetName(nullptr);
  return name && (strcmp(name, "nimble_host") == 0 || strcmp(name, "ble_conn") == 0);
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
}

void allocFailed() {
  g_allocFails = g_allocFails + 1;
  if (inBleTask()) g_bleAllocFails = g_bleAllocFails + 1;
}

void tick() {
  static unsigned long next = 30000;
  const unsigned long now = millis();
  if (now < next) return;
  next = now + 30000;
  // Serial.printf allocates for lines of 64 bytes or more; this buffer is on the loop task's stack.
  char line[160];
  int n = snprintf(line, sizeof(line),
                   "[KEYDIAG] up=%lus drop=%lu disc=%lu reason=0x%X loop_max=%lums queue_max=%lums alloc_fail=%lu "
                   "ble_alloc_fail=%lu\n",
                   now / 1000, (unsigned long)g_dropped, (unsigned long)g_disconnects, (unsigned)g_lastReason,
                   (unsigned long)g_loopMaxMs, (unsigned long)g_queueMaxMs, (unsigned long)g_allocFails,
                   (unsigned long)g_bleAllocFails);
  if (n < 0) return;
  if (n >= (int)sizeof(line)) n = sizeof(line) - 1;
  Serial.write(reinterpret_cast<const uint8_t*>(line), n);
  g_loopMaxMs = 0;
  g_queueMaxMs = 0;
}

}  // namespace keydiag

#endif
