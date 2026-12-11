#pragma once
// Host stand-in for the little of Arduino that text_editor.cpp uses.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

inline uint32_t millis() { return 1000; }

struct HostSerial {   // DBG_PRINTF goes nowhere
  template <typename... A>
  void printf(const char*, A...) {}
};
inline HostSerial Serial;
