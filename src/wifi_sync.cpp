#include "diag/mem_diag.h"
#include "wifi_sync.h"
#include "wifi_store.h"
#include "config.h"
#include "file_manager.h"
#include "i18n.h"
#include "input_handler.h"
#include "radio_switch.h"
#include "sync/cloud_service.h"

#include <Arduino.h>
#include <WiFi.h>

// --- Internal state ---
static bool syncActive = false;
static SyncState syncState = SyncState::SCANNING;
static char statusText[64] = "";

extern bool screenDirty;

// --- Network list ---
static constexpr int MAX_NETWORKS = 20;
struct NetworkInfo {
  char ssid[33];
  int  rssi;
  bool encrypted;
  bool saved;  // In the saved list
};
static NetworkInfo networks[MAX_NETWORKS];
static int networkCount = 0;
static int selectedNet = 0;

// --- Password entry ---
static constexpr int MAX_PASSWORD_LEN = wifi_store::MAX_PASSWORD_BYTES;
static char passwordBuf[MAX_PASSWORD_LEN + 1] = "";
static int  passwordLen = 0;

// --- Saved networks: /.config/wifi.json, shared with CrossPoint ---
static wifi_store::List g_saved;
static wifi_store::FileState savedState = wifi_store::FileState::Missing;
static const char* saveProblem = nullptr;  // why the network just joined was not saved (SAVE_PROMPT)

static void loadSavedCredentials();
static bool getSavedPassword(const char* ssid, char* passBuf, int passBufSize);
static const char* saveCredential(const char* ssid, const char* pass);
static void forgetCredential(const char* ssid);
static void rememberLastConnected(const char* ssid);

// --- Connecting state ---
static unsigned long connectStartMs = 0;
static char connectingSSID[33] = "";
static bool usedSavedPassword = false;
static bool autoConnectAttempted = false;  // True if we tried auto-connect with saved creds
static bool skipAutoConnectOnce = false;   // the user chose "Other network": show the list, do not auto-connect again
static bool addMode = false;               // opened from Settings to add a network (wifiAddStart)
static bool savedLoaded = false;           // g_saved holds the file

// --- Forward declarations ---
static void beginScan();
static void beginConnect(const char* ssid, const char* pass);
static void enterSyncingState();

// =========================================================================
// Saved networks
// =========================================================================

static void savedLoad() {
  if (savedLoaded) return;
  savedLoaded = true;
  savedState = wifi_store::load(g_saved);
}

// False after a failed write too: the next use reads the file again.
static bool storeSaved() {
  if (savedState == wifi_store::FileState::Unreadable) return false;
  if (wifi_store::save(g_saved)) return true;
  savedLoaded = false;
  return false;
}

// nullptr when `ssid` can be saved, otherwise the reason shown on screen.
static const char* saveBlocked(const char* ssid) {
  savedLoad();
  if (savedState == wifi_store::FileState::Unreadable) return tr(StrId::WIFI_LIST_UNREADABLE);
  if (wifi_store::find(g_saved, ssid) < 0 && g_saved.count >= wifi_store::MAX_NETWORKS) {
    return tr(StrId::WIFI_LIST_FULL);
  }
  return nullptr;
}

static void loadSavedCredentials() {
  savedLoad();
  for (int i = 0; i < networkCount; i++) networks[i].saved = wifi_store::find(g_saved, networks[i].ssid) >= 0;
}

static bool getSavedPassword(const char* ssid, char* passBuf, int passBufSize) {
  savedLoad();
  const int i = wifi_store::find(g_saved, ssid);
  if (i < 0) return false;
  snprintf(passBuf, passBufSize, "%s", g_saved.entries[i].password);
  return true;
}

static const char* saveCredential(const char* ssid, const char* pass) {
  if (const char* blocked = saveBlocked(ssid)) return blocked;
  if (wifi_store::upsert(g_saved, ssid, pass) != wifi_store::Upsert::Saved) return tr(StrId::WIFI_TOO_LONG);
  wifi_store::setLastConnected(g_saved, ssid);
  return storeSaved() ? nullptr : tr(StrId::WIFI_SD_FAILED);
}

static void forgetCredential(const char* ssid) {
  savedLoad();
  if (savedState != wifi_store::FileState::Unreadable && wifi_store::remove(g_saved, ssid)) storeSaved();
}

// CrossPoint and quick connect try lastConnectedSsid first.
static void rememberLastConnected(const char* ssid) {
  savedLoad();
  if (savedState != wifi_store::FileState::Unreadable && wifi_store::setLastConnected(g_saved, ssid)) storeSaved();
}

// =========================================================================
// WiFi scanning
// =========================================================================

// X4: Wi-Fi did not start (radio_switch.h): the empty list says why, and Rescan tries again.
static void showRefusal() {
  networkCount = 0;
  syncState = SyncState::NETWORK_LIST;
  const char* why = radio::statusNote();
  snprintf(statusText, sizeof(statusText), "%s", why ? why : tr(StrId::SCAN_FAILED));
  screenDirty = true;
}

static void beginScan() {
  syncState = SyncState::SCANNING;
  snprintf(statusText, sizeof(statusText), "%s", tr(StrId::SCANNING));
  networkCount = 0;
  selectedNet = 0;
  memdiag::stage("Wi-Fi start: network list");
  if constexpr (radio::kExclusive) {
    if (!radio::wifiOn(WIFI_STA, "network list")) { showRefusal(); return; }
    WiFi.disconnect(false);   // disconnect(true) would stop the driver this start just checked
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true);
  }
  WiFi.scanNetworks(true);  // async scan
  screenDirty = true;
  DBG_PRINTLN("[SYNC] WiFi scan started");
}

static void processScanResults() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;  // Still scanning

  if (n <= 0) {
    // Scan failed or no networks found
    networkCount = 0;
    syncState = SyncState::NETWORK_LIST;
    snprintf(statusText, sizeof(statusText), "%s", tr(n == 0 ? StrId::NO_NETWORKS : StrId::SCAN_FAILED));
    WiFi.scanDelete();
    screenDirty = true;
    return;
  }

  // Deduplicate by SSID, keeping strongest signal
  networkCount = 0;
  for (int i = 0; i < n && networkCount < MAX_NETWORKS; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;  // Skip hidden networks

    // Check for duplicate
    bool duplicate = false;
    for (int j = 0; j < networkCount; j++) {
      if (strcmp(networks[j].ssid, ssid.c_str()) == 0) {
        duplicate = true;
        if (WiFi.RSSI(i) > networks[j].rssi) {
          networks[j].rssi = WiFi.RSSI(i);
        }
        break;
      }
    }
    if (duplicate) continue;

    strncpy(networks[networkCount].ssid, ssid.c_str(), 32);
    networks[networkCount].ssid[32] = '\0';
    networks[networkCount].rssi = WiFi.RSSI(i);
    networks[networkCount].encrypted = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    networks[networkCount].saved = false;
    networkCount++;
  }

  WiFi.scanDelete();

  // Mark saved networks
  loadSavedCredentials();

  // Sort: saved networks first, then by signal strength
  for (int i = 0; i < networkCount - 1; i++) {
    for (int j = i + 1; j < networkCount; j++) {
      bool swap = false;
      if (networks[j].saved && !networks[i].saved) {
        swap = true;
      } else if (networks[j].saved == networks[i].saved && networks[j].rssi > networks[i].rssi) {
        swap = true;
      }
      if (swap) {
        NetworkInfo tmp = networks[i];
        networks[i] = networks[j];
        networks[j] = tmp;
      }
    }
  }

  selectedNet = 0;
  syncState = SyncState::NETWORK_LIST;
  statusText[0] = '\0';
  screenDirty = true;
  DBG_PRINTF("[SYNC] Found %d networks\n", networkCount);

  // Intelligent auto-connect: if the strongest available network is saved, auto-connect
  const bool skipAuto = skipAutoConnectOnce;
  skipAutoConnectOnce = false;
  if (!skipAuto && networkCount > 0 && networks[0].saved) {
    char savedPass[MAX_PASSWORD_LEN + 1];
    if (getSavedPassword(networks[0].ssid, savedPass, sizeof(savedPass))) {
      usedSavedPassword = true;
      autoConnectAttempted = true;
      beginConnect(networks[0].ssid, savedPass);
      DBG_PRINTF("[SYNC] Auto-connecting to strongest saved network: %s\n", networks[0].ssid);
      return;
    }
  }
}

// =========================================================================
// Connection
// =========================================================================

static void beginConnect(const char* ssid, const char* pass) {
  strncpy(connectingSSID, ssid, 32);
  connectingSSID[32] = '\0';
  syncState = SyncState::CONNECTING;
  snprintf(statusText, sizeof(statusText), tr(StrId::CONNECTING_TO_FMT), ssid);
  connectStartMs = millis();

  if constexpr (radio::kExclusive) {
    // The password was typed with Wi-Fi off (the keyboard needs the RAM): Wi-Fi comes on again here.
    if (!radio::wifiOn(WIFI_STA, "join")) {
      syncState = SyncState::CONNECT_FAILED;
      const char* why = radio::statusNote();
      snprintf(statusText, sizeof(statusText), "%s", why ? why : tr(StrId::CONNECTION_FAILED));
      screenDirty = true;
      return;
    }
    WiFi.disconnect(false);
  } else {
    WiFi.disconnect(true);
  }
  delay(50);
  WiFi.begin(ssid, pass);
  screenDirty = true;
  DBG_PRINTF("[SYNC] Connecting to %s\n", ssid);
}

// Wi-Fi is up: open the cloud screen (it starts a sync by itself when signed in). The old PC sync over the local
// network (Python script, /api/files) is retired; Transfer replaces it (2026-10-29).
static void enterSyncingState() {
  syncState = SyncState::CLOUD;
  snprintf(statusText, sizeof(statusText), "%s", cloud::providerName());
  cloud::screenOpen();
  screenDirty = true;
}

static void pollConnection() {
  if (WiFi.status() == WL_CONNECTED) {
    if (usedSavedPassword) rememberLastConnected(connectingSSID);
    if (addMode) {
      // Added from Settings: joining it is the test; save it, make it the one tried first, back to Settings.
      saveProblem = usedSavedPassword ? nullptr : saveCredential(connectingSSID, passwordBuf);
      if (!saveProblem) {
        DBG_PRINTF("[WIFI] added %s\n", connectingSSID);
        wifiSyncStop();
        return;
      }
    } else if (!usedSavedPassword) {
      saveProblem = saveBlocked(connectingSSID);
    }
    // If we used a manually entered password, prompt to save first (or say why it cannot be saved)
    if (!usedSavedPassword) {
      syncState = SyncState::SAVE_PROMPT;
      snprintf(statusText, sizeof(statusText), "%s",
               WiFi.localIP().toString().c_str());
      screenDirty = true;
    } else {
      enterSyncingState();
    }
    return;
  }

  if (millis() - connectStartMs > 25000UL) {
    WiFi.disconnect(true);
    snprintf(statusText, sizeof(statusText), "%s", tr(StrId::CONNECTION_FAILED));

    if (usedSavedPassword) {
      syncState = SyncState::FORGET_PROMPT;
    } else {
      syncState = SyncState::CONNECT_FAILED;
    }

    screenDirty = true;
    DBG_PRINTLN("[SYNC] Connection timed out");
  }
}

// =========================================================================
// Input handling — called from input_handler for all key events
// =========================================================================

void syncHandleKey(uint8_t keyCode, uint8_t modifiers) {
  switch (syncState) {
    case SyncState::SCANNING:
      // No input during scan
      if (keyCode == HID_KEY_ESCAPE) {
        wifiSyncStop();
      }
      break;

    case SyncState::NETWORK_LIST:
      if (keyCode == HID_KEY_DOWN && networkCount > 0) {
        selectedNet = (selectedNet + 1) % networkCount;
        screenDirty = true;
      } else if (keyCode == HID_KEY_UP && networkCount > 0) {
        selectedNet = (selectedNet - 1 + networkCount) % networkCount;
        screenDirty = true;
      } else if (keyCode == HID_KEY_ENTER && networkCount > 0) {
        // Try saved password first
        char savedPass[MAX_PASSWORD_LEN + 1];
        if (getSavedPassword(networks[selectedNet].ssid, savedPass, sizeof(savedPass))) {
          usedSavedPassword = true;
          autoConnectAttempted = false;
          beginConnect(networks[selectedNet].ssid, savedPass);
        } else if (!networks[selectedNet].encrypted) {
          // Open network — connect directly; the save prompt must not store an earlier entry
          usedSavedPassword = false;
          autoConnectAttempted = false;
          passwordBuf[0] = '\0';
          passwordLen = 0;
          beginConnect(networks[selectedNet].ssid, "");
        } else {
          // Need password
          usedSavedPassword = false;
          autoConnectAttempted = false;
          passwordBuf[0] = '\0';
          passwordLen = 0;
          syncState = SyncState::PASSWORD_ENTRY;
          // X4: the password is typed on the keyboard, which needs Wi-Fi off. The list stays; Enter starts Wi-Fi.
          if constexpr (radio::kExclusive) radio::wifiOff();
          screenDirty = true;
        }
      } else if (keyCode == HID_KEY_ESCAPE) {
        wifiSyncStop();
      }
      break;

    case SyncState::PASSWORD_ENTRY:
      if (keyCode == HID_KEY_ENTER) {
        if (passwordLen > 0) {
          beginConnect(networks[selectedNet].ssid, passwordBuf);
        }
      } else if (keyCode == HID_KEY_ESCAPE) {
        syncState = SyncState::NETWORK_LIST;
        screenDirty = true;
      } else if (keyCode == HID_KEY_BACKSPACE) {
        if (passwordLen > 0) {
          passwordLen--;
          passwordBuf[passwordLen] = '\0';
          screenDirty = true;
        }
      } else {
        // Printable character — Wi-Fi passwords always use US QWERTY input.
        char c = hidToAscii(keyCode, modifiers);
        if (c != 0 && c >= ' ' && c != '\n' && c != '\t' && passwordLen < MAX_PASSWORD_LEN) {
          passwordBuf[passwordLen++] = c;
          passwordBuf[passwordLen] = '\0';
          screenDirty = true;
        }
      }
      break;

    case SyncState::CONNECTING:
      // No input while connecting (timeout handles failure)
      if (keyCode == HID_KEY_ESCAPE) {
        WiFi.disconnect(true);
        if (autoConnectAttempted) {
          // Was auto-connecting ("Other network"): show the list without connecting to the saved one again
          skipAutoConnectOnce = true;
          beginScan();
        } else {
          syncState = SyncState::NETWORK_LIST;
          screenDirty = true;
        }
      }
      break;

    case SyncState::CLOUD:
      if (cloud::screenKey(keyCode, modifiers)) wifiSyncStop();
      break;

    case SyncState::CONNECT_FAILED:
      if (keyCode == HID_KEY_ENTER) {
        // Back to network list, re-scan
        beginScan();
      } else if (keyCode == HID_KEY_ESCAPE) {
        wifiSyncStop();
      }
      break;

    case SyncState::SAVE_PROMPT: {
      // Up = Yes (save), Down = No (skip); with a problem shown any of them goes on
      const bool yes = keyCode == HID_KEY_UP || keyCode == HID_KEY_ENTER;
      const bool no = keyCode == HID_KEY_DOWN || keyCode == HID_KEY_ESCAPE;
      if (!yes && !no) break;
      if (yes && !saveProblem) {
        saveProblem = saveCredential(connectingSSID, passwordBuf);
        if (saveProblem) {
          DBG_PRINTF("[SYNC] %s not saved: %s\n", connectingSSID, saveProblem);
          screenDirty = true;
          break;
        }
        DBG_PRINTF("[SYNC] Saved credentials for %s\n", connectingSSID);
      }
      saveProblem = nullptr;
      if (addMode) wifiSyncStop();
      else enterSyncingState();
      break;
    }

    case SyncState::FORGET_PROMPT:
      // Up = Yes (forget), Down = No (keep)
      if (keyCode == HID_KEY_UP || keyCode == HID_KEY_ENTER) {
        forgetCredential(connectingSSID);
        DBG_PRINTF("[SYNC] Forgot credentials for %s\n", connectingSSID);
        beginScan();
      } else if (keyCode == HID_KEY_DOWN || keyCode == HID_KEY_ESCAPE) {
        // Keep credentials — go to network list so user can retry manually
        // rather than triggering auto-connect again immediately
        syncState = SyncState::NETWORK_LIST;
        screenDirty = true;
      }
      break;
  }
}

// =========================================================================
// Quick connect to a saved network (no scan, no list) and the no-UI Wi-Fi used by background sync
// =========================================================================

// Saved networks read from the card again, the last one that worked first.
static int loadSavedList(wifi_store::Entry* out) {
  savedLoaded = false;
  savedLoad();
  const int last = wifi_store::find(g_saved, g_saved.lastConnected);
  int n = 0;
  if (last >= 0) out[n++] = g_saved.entries[last];
  for (int i = 0; i < g_saved.count; i++) {
    if (i != last) out[n++] = g_saved.entries[i];
  }
  return n;
}

static struct {
  wifi_store::Entry nets[wifi_store::MAX_NETWORKS];
  int n = 0, idx = 0;
  unsigned long startMs = 0;
  bool scanning = false;
  QuickWifi state = QuickWifi::Idle;
} quick;

static bool g_wifiHeld = false;      // Transfer is using Wi-Fi
static bool g_hotspotOn = false;     // Transfer runs the device's own hotspot

void wifiHold(bool on) { g_wifiHeld = on; }
void wifiSetHotspot(bool on) { g_hotspotOn = on; }
bool wifiHotspotActive() { return g_hotspotOn; }

static void quickAttempt() {
  WiFi.disconnect(!radio::kExclusive);   // X4: the driver stays (it is already up and checked)
  delay(20);
  if (!radio::wifiOn(WIFI_STA, "join")) {   // X4: Wi-Fi went off meanwhile and may not start again
    quick.state = QuickWifi::Failed;
    return;
  }
  WiFi.begin(quick.nets[quick.idx].ssid, quick.nets[quick.idx].password);
  quick.startMs = millis();
  DBG_PRINTF("[WIFI] quick: trying %s\n", quick.nets[quick.idx].ssid);
  memdiag::stagef("Wi-Fi join %d of %d", quick.idx + 1, quick.n);
}

bool wifiQuickBegin() {
#if !defined(RELEASE_BUILD)
  // Why Wi-Fi drops (the 802.11 reason code), so a slow or lost connection shows in the log.
  static bool eventsOn = false;
  if (!eventsOn) {
    eventsOn = true;
    WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
      DBG_PRINTF("[WIFI] disconnected, reason %d\n", (int)info.wifi_sta_disconnected.reason);
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }
#endif
  if (g_hotspotOn) return false;
  if (WiFi.status() == WL_CONNECTED) { quick.state = QuickWifi::Connected; return true; }
  if (quick.state == QuickWifi::Connecting) return true;   // already looking (sync and Transfer share one attempt)
  quick.n = loadSavedList(quick.nets);
  if (quick.n <= 0) return false;
  quick.idx = 0;
  quick.state = QuickWifi::Connecting;
  // Look first: only saved networks that are actually in range are tried (no 10 s wait on one that is not).
  memdiag::stage("Wi-Fi start: saved networks");
  if constexpr (radio::kExclusive) {
    if (!radio::wifiOn(WIFI_STA, "saved networks")) {
      quick.state = QuickWifi::Failed;   // the caller's "no Wi-Fi"; the header says why
      return true;
    }
    WiFi.disconnect(false);
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true);
  }
  WiFi.scanNetworks(true);
  quick.scanning = true;
  quick.startMs = millis();
  memdiag::stage("Wi-Fi scan");
  return true;
}

// The scan finished: keep the saved networks that were seen (the last one that worked stays first).
static void quickFilterVisible(int found) {
  int keep = 0;
  for (int k = 0; k < quick.n; k++) {
    bool seen = false;
    for (int i = 0; i < found && !seen; i++) seen = (WiFi.SSID(i) == quick.nets[k].ssid);
    if (!seen) continue;
    if (keep != k) quick.nets[keep] = quick.nets[k];
    keep++;
  }
  quick.n = keep;
}

QuickWifi wifiQuickPoll() {
  if (quick.state != QuickWifi::Connecting) return quick.state;
  if (quick.scanning) {
    // A full scan takes about 9 s where 20 networks are in range and Bluetooth shares the radio
    // (Sticky and E1001, 2026-10-29); the old 8 s limit cut every scan off at home, so every
    // background sync failed with "No Wi-Fi".
    const int found = WiFi.scanComplete();
    const bool timedOut = millis() - quick.startMs > 20000;
    if (found == WIFI_SCAN_RUNNING && !timedOut) return quick.state;
    quick.scanning = false;
    DBG_PRINTF("[SYNC] Quick scan: %d network(s) in %lu ms%s\n", found > 0 ? found : 0,
               (unsigned long)(millis() - quick.startMs), timedOut ? " (timed out)" : "");
    if (found > 0) quickFilterVisible(found); else quick.n = 0;
    WiFi.scanDelete();
    if (quick.n <= 0) {
      DBG_PRINTF("[WIFI] quick: no saved network in range\n");
      WiFi.disconnect(true);
      radio::wifiOff();
      quick.state = QuickWifi::Failed;
      return quick.state;
    }
    quick.idx = 0;
    quickAttempt();
    return quick.state;
  }
  if (WiFi.status() == WL_CONNECTED) {
    quick.state = QuickWifi::Connected;
    DBG_PRINTF("[WIFI] quick: joined %s after %lu ms, signal %d dBm, channel %d\n", quick.nets[quick.idx].ssid,
               (unsigned long)(millis() - quick.startMs), (int)WiFi.RSSI(), (int)WiFi.channel());
    memdiag::stage("Wi-Fi joined");
    rememberLastConnected(quick.nets[quick.idx].ssid);
    return quick.state;
  }
  if (millis() - quick.startMs > 10000) {
    DBG_PRINTF("[WIFI] quick: %s did not join in 10 s (status %d)\n", quick.nets[quick.idx].ssid, (int)WiFi.status());
    if (++quick.idx >= quick.n) {
      WiFi.disconnect(true);
      radio::wifiOff();
      quick.state = QuickWifi::Failed;
    } else {
      quickAttempt();
    }
  }
  return quick.state;
}

void wifiQuickEnd() {
  if (g_wifiHeld) return;   // the Transfer screen is serving on this network
  quick.state = QuickWifi::Idle;
  quick.scanning = false;
  if (syncActive) return;   // the Sync screen owns Wi-Fi while it is open
  WiFi.disconnect(true);
  radio::wifiOff();
}

// =========================================================================
// Public API
// =========================================================================

void wifiSyncStart() {
  if (syncActive) return;
  syncActive = true;
  savedLoaded = false;

  // Already connected (a recent background sync left Wi-Fi up): go straight to the OneDrive screen.
  if (WiFi.status() == WL_CONNECTED) {
    usedSavedPassword = true;
    enterSyncingState();
    return;
  }
  // Otherwise scan: the strongest saved network in range is connected to automatically, and the list only shows
  // when none is (see processScanResults).
  skipAutoConnectOnce = false;
  beginScan();

  DBG_PRINTLN("[SYNC] WiFi sync started");
}

void wifiSyncStop() {
  if (!syncActive) return;
  const bool adding = addMode;
  addMode = false;

  cloud::screenClose();
  WiFi.disconnect(true);
  radio::wifiOff();

  syncActive = false;
  saveProblem = nullptr;
  networkCount = 0;
  passwordBuf[0] = '\0';
  passwordLen = 0;
  statusText[0] = '\0';

  // Back where it was opened from: Settings (adding a network) or the main menu
  extern UIState currentState;
  currentState = adding ? UIState::SETTINGS : UIState::MAIN_MENU;
  screenDirty = true;

  DBG_PRINTLN("[SYNC] WiFi sync stopped");
}

void wifiSyncLoop() {
  if (!syncActive) return;

  switch (syncState) {
    case SyncState::SCANNING:
      processScanResults();
      break;

    case SyncState::CONNECTING:
      pollConnection();
      break;

    case SyncState::CLOUD:   // the cloud screen runs from cloud::loop()
      break;

    case SyncState::SAVE_PROMPT:
      // Server is NOT running during save prompt (will start after user responds)
      break;

    default:
      break;
  }
}

bool isWifiSyncActive() {
  return syncActive;
}

SyncState getSyncState() {
  return syncState;
}

int getNetworkCount() {
  return networkCount;
}

const char* getNetworkSSID(int i) {
  if (i < 0 || i >= networkCount) return "";
  return networks[i].ssid;
}

int getNetworkRSSI(int i) {
  if (i < 0 || i >= networkCount) return -100;
  return networks[i].rssi;
}

bool isNetworkEncrypted(int i) {
  if (i < 0 || i >= networkCount) return false;
  return networks[i].encrypted;
}

bool isNetworkSaved(int i) {
  if (i < 0 || i >= networkCount) return false;
  return networks[i].saved;
}

int getSelectedNetwork() {
  return selectedNet;
}

int getPasswordLen() {
  return passwordLen;
}

const char* getSyncStatusText() {
  return statusText;
}

bool wifiAutoConnecting() { return syncActive && syncState == SyncState::CONNECTING && autoConnectAttempted; }

// =========================================================================
// Saved networks for Settings, and adding one
// =========================================================================

void wifiSavedRefresh() { savedLoaded = false; }
int wifiSavedCount() { savedLoad(); return g_saved.count; }
const char* wifiSavedSsid(int i) { savedLoad(); return (i >= 0 && i < g_saved.count) ? g_saved.entries[i].ssid : ""; }

bool wifiSavedPreferred(int i) {
  savedLoad();
  if (i < 0 || i >= g_saved.count) return false;
  // No choice made yet: the first one is what is tried first.
  const int last = wifi_store::find(g_saved, g_saved.lastConnected);
  return last >= 0 ? i == last : i == 0;
}

bool wifiSavedConnected(int i) {
  savedLoad();
  if (i < 0 || i >= g_saved.count || g_hotspotOn || WiFi.status() != WL_CONNECTED) return false;
  return WiFi.SSID() == g_saved.entries[i].ssid;
}

void wifiSavedPrefer(int i) {
  savedLoad();
  if (i < 0 || i >= g_saved.count) return;
  char ssid[wifi_store::MAX_SSID_BYTES + 1];
  snprintf(ssid, sizeof(ssid), "%s", g_saved.entries[i].ssid);
  rememberLastConnected(ssid);
}

void wifiSavedForget(int i) {
  savedLoad();
  if (i < 0 || i >= g_saved.count) return;
  char ssid[wifi_store::MAX_SSID_BYTES + 1];
  snprintf(ssid, sizeof(ssid), "%s", g_saved.entries[i].ssid);
  forgetCredential(ssid);
  DBG_PRINTF("[WIFI] forgot %s\n", ssid);
}

const char* wifiSaveProblem() { return syncState == SyncState::SAVE_PROMPT ? saveProblem : nullptr; }

void wifiAddStart() {
  if (syncActive || g_hotspotOn) return;
  if (cloud::wifiInUse()) cloud::radioTakenOver();   // a background sync gives the radio up; its push runs later
  syncActive = true;
  addMode = true;
  savedLoaded = false;
  skipAutoConnectOnce = true;   // show the list; the user picks the network to add
  autoConnectAttempted = false;
  beginScan();
  DBG_PRINTLN("[WIFI] add a network");
}

bool wifiAdding() { return syncActive && addMode; }
