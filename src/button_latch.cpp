#include "button_latch.h"

uint8_t ButtonLatch::used() const {
  return static_cast<uint8_t>((head_.load() + kCapacity - tail_.load()) % kCapacity);
}

void ButtonLatch::push(const Event& e) {
  const uint8_t head = head_.load();
  events_[head] = e;
  head_.store(static_cast<uint8_t>((head + 1) % kCapacity));
}

void ButtonLatch::sample(uint8_t rawMask, uint32_t nowMs, bool loopBlocked) {
  if (rawMask != candidate_) {
    candidate_ = rawMask;
    return;
  }
  const uint8_t changed = candidate_ ^ stable_;
  stable_ = candidate_;
  for (uint8_t b = 0; b < kButtons; ++b) {
    const uint8_t bit = static_cast<uint8_t>(1u << b);
    if (!(changed & bit)) continue;
    if (stable_ & bit) {
      // Room for this press, its release and the release of every press still open.
      const uint8_t free = static_cast<uint8_t>(kCapacity - 1 - used());
      if (free < open_ + 2) {
        dropped_ |= bit;
        lost_.fetch_add(1);
        continue;
      }
      push({b, true, nowMs});
      ++open_;
      if (loopBlocked) latched_.fetch_add(1);
    } else if (dropped_ & bit) {
      dropped_ &= static_cast<uint8_t>(~bit);
    } else {
      push({b, false, nowMs});
      --open_;
    }
  }
}

uint8_t ButtonLatch::replay(uint32_t nowMs) {
  const uint8_t tail = tail_.load();
  if (tail == head_.load()) return held_;
  const Event& e = events_[tail];
  const uint8_t bit = static_cast<uint8_t>(1u << e.button);
  if (e.down) {
    held_ |= bit;
    appliedAt_[e.button] = nowMs;
    downAt_[e.button] = e.ms;
  } else {
    if (nowMs - appliedAt_[e.button] < e.ms - downAt_[e.button]) return held_;
    held_ &= static_cast<uint8_t>(~bit);
  }
  tail_.store(static_cast<uint8_t>((tail + 1) % kCapacity));
  return held_;
}
