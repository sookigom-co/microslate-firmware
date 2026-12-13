#pragma once
// Button presses and releases from raw readings, queued with their times and played back to the main loop in order.

#include <atomic>
#include <cstdint>

class ButtonLatch {
 public:
  static constexpr uint8_t kCapacity = 16;
  static constexpr uint8_t kButtons = 8;

  // One raw reading, from one context at a time; a change counts after two equal readings in a row.
  void sample(uint8_t rawMask, uint32_t nowMs, bool loopBlocked);
  // Loop task, once per pass: buttons to treat as held; one event per pass, a release held back until its press lasted.
  uint8_t replay(uint32_t nowMs);

  uint32_t latched() const { return latched_.load(); }   // presses read while the loop was blocked
  uint32_t lost() const { return lost_.load(); }         // presses dropped because the queue was full

 private:
  struct Event {
    uint8_t button;
    bool down;
    uint32_t ms;
  };
  void push(const Event& e);
  uint8_t used() const;

  uint8_t stable_ = 0;
  uint8_t candidate_ = 0;
  uint8_t open_ = 0;      // queued presses whose release is not queued yet
  uint8_t dropped_ = 0;   // buttons whose press was dropped, so their release is dropped too

  Event events_[kCapacity] = {};
  std::atomic<uint8_t> head_{0};
  std::atomic<uint8_t> tail_{0};

  uint8_t held_ = 0;
  uint32_t appliedAt_[kButtons] = {};
  uint32_t downAt_[kButtons] = {};

  std::atomic<uint32_t> latched_{0};
  std::atomic<uint32_t> lost_{0};
};
