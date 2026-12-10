#pragma once
// Host stand-in: no PSRAM, as on the X4, so every request is served from the heap.
#include <cstdint>
#include <cstdlib>

#define MALLOC_CAP_8BIT 0x4u
#define MALLOC_CAP_SPIRAM 0x400u

inline void* heap_caps_calloc(size_t n, size_t size, uint32_t caps) {
  return (caps & MALLOC_CAP_SPIRAM) ? nullptr : calloc(n, size);
}
inline void* heap_caps_realloc(void* p, size_t size, uint32_t caps) {
  return (caps & MALLOC_CAP_SPIRAM) ? nullptr : realloc(p, size);
}
