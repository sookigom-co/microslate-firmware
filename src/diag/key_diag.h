#pragma once
// Missed-key counters for the debug ROM, [KEYDIAG] and [KEYPATH] lines every 30 s; every call is empty in a release build.

#include <cstdint>

namespace keydiag {

enum class Phase : uint8_t { Screen, Poll, Save };   // timed parts of one main-loop pass

// Host tests (no ARDUINO) compile the editor with these empty too.
#if defined(RELEASE_BUILD) || !defined(ARDUINO)
inline void queueDropped() {}
inline void queueLatency(uint32_t) {}
inline void disconnected(int) {}
inline void loopTime(uint32_t) {}
inline void allocFailed() {}
inline void tick() {}
inline void notifyRx() {}
inline void keyQueued() {}
inline void keyDispatched() {}
inline void edited(uint32_t, uint32_t) {}
inline void setScreenBusy(bool) {}
inline void phaseTime(Phase, uint32_t) {}
inline void connParams(int, uint16_t, uint16_t, uint16_t) {}
inline void buttonsPressed(int) {}
#else
void queueDropped();               // a key event lost because the input queue was full
void queueLatency(uint32_t ms);    // time from enqueue to dequeue of one key event
void disconnected(int reason);     // NimBLE onDisconnect reason
void loopTime(uint32_t ms);        // one main-loop pass, without its closing delay
void allocFailed();                // from the failed-allocation hook
void tick();                       // prints the lines when 30 s have passed and resets the window maxima
void notifyRx();                   // a notification on a keyboard input handle (BLE host task)
void keyQueued();                  // a key press put in the input queue
void keyDispatched();              // a key press taken from the queue and dispatched, key repeat not counted
void edited(uint32_t inserted, uint32_t removed);   // code points into and out of the note text
void setScreenBusy(bool busy);     // the loop task is drawing or refreshing the screen
void phaseTime(Phase p, uint32_t ms);               // one timed part of the current loop pass
void connParams(int status, uint16_t itvl, uint16_t latency, uint16_t timeout);   // BLE host task; itvl 1.25 ms, timeout 10 ms units
void buttonsPressed(int n);        // built-in button press edges the loop acted on, caught taps included
#endif

}  // namespace keydiag
