#pragma once
// One radio at a time on boards without PSRAM (the X4): Bluetooth and Wi-Fi do not fit in RAM together
// (2026-12-11: with a keyboard connected the Wi-Fi driver could not start). Every Wi-Fi start and stop goes through
// here. On boards with PSRAM wifiOn()/wifiOff() are WiFi.mode() as before and nothing else changes.

#include <WiFi.h>
#include <sdkconfig.h>

namespace radio {

#if defined(CONFIG_SPIRAM)
inline constexpr bool kExclusive = false;
#else
inline constexpr bool kExclusive = true;
#endif

// Wi-Fi on in `mode`. X4, Wi-Fi off before: saves the open note, takes Bluetooth down, then starts the driver only
// with enough free RAM. False: Wi-Fi stays off and statusNote() says why (a failed driver start may also ask for a
// restart, restartWanted()).
bool wifiOn(wifi_mode_t mode, const char* why);

// Wi-Fi off. X4: Bluetooth comes back from loop() a moment later.
void wifiOff();

// X4: automatic Wi-Fi (sync, update check) may start now without cutting a keyboard in use.
bool backgroundAllowed();

// X4: Bluetooth is down because Wi-Fi is on, or about to come back.
bool keyboardOff();

// A short line for the header and the main menu's keyboard status, or nullptr.
const char* statusNote();

// The Wi-Fi driver failed to start and kept RAM it could not give back: main restarts the device.
bool restartWanted();
// Called right before that restart: the next boot starts no automatic Wi-Fi until the writer starts it.
void restarting();

// The sleep screen is up: Bluetooth goes now, and a push's Wi-Fi start draws no notice over the screen.
void beforeSleep();

void begin();   // at boot, after bleSetup()
void loop();    // main loop: brings Bluetooth back once Wi-Fi is off

}  // namespace radio
