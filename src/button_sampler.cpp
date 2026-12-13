#include "button_sampler.h"

#include <Arduino.h>
#include <BoardConfig.h>
#include <HalGPIO.h>
#include <esp_timer.h>
#include <soc/soc_caps.h>

#include "button_latch.h"

namespace btnsample {
namespace {

constexpr uint64_t kPeriodUs = 10 * 1000;

ButtonLatch g_latch;
esp_timer_handle_t g_timer = nullptr;
int g_depth = 0;

void onTimer(void*) {
  uint8_t mask = 0;
  if (gpio.readButtonsNow(mask)) g_latch.sample(mask, millis(), true);
}

}  // namespace

void begin() {
// The ADC guard relies on this timer's task never running alongside the loop task: one core only.
#if SOC_CPU_CORES_NUM == 1
  if (g_timer || BoardConfig::ACTIVE.inputStyle != BoardConfig::InputStyle::XteinkAdcLadder) return;
  esp_timer_create_args_t a = {};
  a.callback = onTimer;
  a.name = "btnsample";
  a.skip_unhandled_events = true;
  if (esp_timer_create(&a, &g_timer) != ESP_OK) g_timer = nullptr;
#endif
}

bool active() { return g_timer != nullptr; }

Busy::Busy() {
  if (g_timer && g_depth++ == 0) esp_timer_start_periodic(g_timer, kPeriodUs);
}

Busy::~Busy() {
  if (g_timer && --g_depth == 0) esp_timer_stop(g_timer);
}

uint8_t poll() {
  uint8_t mask = 0;
  if (gpio.readButtonsNow(mask)) g_latch.sample(mask, millis(), false);
  return g_latch.replay(millis());
}

uint32_t latched() { return g_latch.latched(); }

uint32_t lost() { return g_latch.lost(); }

}  // namespace btnsample
