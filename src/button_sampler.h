#pragma once
// Xteink button ladder: button state read once a pass and every 10 ms while the loop is blocked, so no press is lost.

#include <cstdint>

namespace btnsample {

void begin();
bool active();   // false: the board's buttons stay with HalGPIO's debounced state

// Loop task: held around a call that blocks the loop (screen draw, refresh wait); nests.
class Busy {
 public:
  Busy();
  ~Busy();
  Busy(const Busy&) = delete;
  Busy& operator=(const Busy&) = delete;
};

// Loop task, once per pass while active(): BTN_* mask of the buttons to treat as held.
uint8_t poll();

uint32_t latched();   // presses read while the loop was blocked, since boot
uint32_t lost();      // presses dropped because the queue was full

}  // namespace btnsample
