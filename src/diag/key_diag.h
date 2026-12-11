#pragma once
// Missed-key counters for the debug ROM, one [KEYDIAG] line every 30 s; every call is empty in a release build.

#include <cstdint>

namespace keydiag {

#if defined(RELEASE_BUILD)
inline void queueDropped() {}
inline void queueLatency(uint32_t) {}
inline void disconnected(int) {}
inline void loopTime(uint32_t) {}
inline void allocFailed() {}
inline void tick() {}
#else
void queueDropped();               // a key event lost because the input queue was full
void queueLatency(uint32_t ms);    // time from enqueue to dequeue of one key event
void disconnected(int reason);     // NimBLE onDisconnect reason
void loopTime(uint32_t ms);        // one main-loop pass, without its closing delay
void allocFailed();                // from the failed-allocation hook
void tick();                       // prints the line when 30 s have passed and resets the window maxima
#endif

}  // namespace keydiag
