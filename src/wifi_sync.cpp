#include "wifi_sync.h"
#include "config.h"
#include "file_manager.h"
#include "wifi_store.h"
#include "i18n.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <SDCardManager.h>

#include <memory>
#include <new>

// --- Internal state ---
static WebServer* server = nullptr;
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
  bool saved;  // Has a saved password
};
static NetworkInfo networks[MAX_NETWORKS];
static int networkCount = 0;
static int selectedNet = 0;

// --- Password entry ---
static constexpr int MAX_PASSWORD_LEN = wifi_store::MAX_PASSWORD_BYTES;
static char passwordBuf[MAX_PASSWORD_LEN + 1] = "";
static int  passwordLen = 0;

// --- Saved networks (/.config/wifi.json, shared with CrossPoint), held only while sync runs ---
static std::unique_ptr<wifi_store::List> savedList;
static bool savedListWritable = false;  // false while the file cannot be read, so a save cannot wipe it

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

// --- Sync activity tracking ---
static int filesSent = 0;       // Files downloaded by PC (GET)
static int filesReceived = 0;  // Files uploaded by PC (POST)
static int totalFilesToSync = 0; // Total .txt files on device

static constexpr int MAX_LOG_LINES = 6;
static char syncLog[MAX_LOG_LINES][48];
static int syncLogCount = 0;

static bool pcConnected = false;

static unsigned long lastHttpActivityMs = 0;
static constexpr unsigned long SYNC_TIMEOUT_MS = 60000;  // 60s no HTTP → auto-disconnect
static bool syncCompletePending = false;  // Set by handler, acted on in wifiSyncLoop

// --- DONE state ---
static unsigned long doneStartMs = 0;
static constexpr unsigned long DONE_DISPLAY_MS = 3000;  // 3s before returning to menu

// --- Forward declarations ---
static void startHttpServer();
static void stopHttpServer();
static void beginScan();
static void beginConnect(const char* ssid, const char* pass);
static void enterSyncingState();
static void enterDoneState();
static void addSyncLogEntry(const char* fmt, const char* filename);

// =========================================================================
// Sync log helpers
// =========================================================================

static void resetSyncTracking() {
  filesSent = 0;
  filesReceived = 0;
  totalFilesToSync = getFileCount();
  syncLogCount = 0;
  syncCompletePending = false;
  pcConnected = false;
  for (int i = 0; i < MAX_LOG_LINES; i++) syncLog[i][0] = '\0';
}

int getSyncTotalFiles() { return totalFilesToSync; }

static void addSyncLogEntry(const char* fmt, const char* filename) {
  // Shift entries up if full
  if (syncLogCount >= MAX_LOG_LINES) {
    for (int i = 0; i < MAX_LOG_LINES - 1; i++) {
      strncpy(syncLog[i], syncLog[i + 1], sizeof(syncLog[i]) - 1);
      syncLog[i][sizeof(syncLog[i]) - 1] = '\0';
    }
    syncLogCount = MAX_LOG_LINES - 1;
  }
  snprintf(syncLog[syncLogCount], sizeof(syncLog[syncLogCount]), fmt, filename);
  syncLogCount++;
  screenDirty = true;
}

// =========================================================================
// Saved networks
// =========================================================================

static void loadSavedList() {
  savedList.reset(new (std::nothrow) wifi_store::List);
  if (!savedList) {
    savedListWritable = false;
    return;
  }
  savedListWritable = wifi_store::load(*savedList) != wifi_store::LoadResult::Error;
  if (!savedListWritable) {
    DBG_PRINTLN("[SYNC] wifi.json unreadable; networks will not be saved");
  }
}

static bool storeSavedList() {
  return savedList && savedListWritable && wifi_store::save(*savedList);
}

static void loadSavedCredentials() {
  for (int i = 0; i < networkCount; i++) {
    networks[i].saved = savedList && wifi_store::find(*savedList, networks[i].ssid) >= 0;
  }
}

static bool getSavedPassword(const char* ssid, char* passBuf, int passBufSize) {
  if (!savedList) return false;
  const int idx = wifi_store::find(*savedList, ssid);
  if (idx < 0) return false;
  strncpy(passBuf, savedList->entries[idx].password, passBufSize - 1);
  passBuf[passBufSize - 1] = '\0';
  return true;
}

// nullptr when saved, otherwise the reason shown on screen.
static const char* saveCredential(const char* ssid, const char* pass) {
  if (!savedList) return tr(StrId::SAVE_ERR_MEMORY);
  if (!savedListWritable) return tr(StrId::SAVE_ERR_UNREADABLE);
  if (!wifi_store::upsert(*savedList, ssid, pass)) return tr(StrId::SAVE_ERR_FULL);
  wifi_store::setLastConnected(*savedList, ssid);
  return storeSavedList() ? nullptr : tr(StrId::SAVE_ERR_WRITE);
}

static void forgetCredential(const char* ssid) {
  if (savedList && wifi_store::remove(*savedList, ssid)) storeSavedList();
}

// CrossPoint tries lastConnectedSsid first on its next connection.
static void rememberLastConnected(const char* ssid) {
  if (!savedList || strcmp(savedList->lastConnected, ssid) == 0) return;
  wifi_store::setLastConnected(*savedList, ssid);
  storeSavedList();
}

// =========================================================================
// WiFi scanning
// =========================================================================

static void beginScan() {
  syncState = SyncState::SCANNING;
  snprintf(statusText, sizeof(statusText), "%s", tr(StrId::SCANNING));
  networkCount = 0;
  selectedNet = 0;
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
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
  if (networkCount > 0 && networks[0].saved) {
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

  WiFi.disconnect(true);
  delay(50);
  WiFi.begin(ssid, pass);
  screenDirty = true;
  DBG_PRINTF("[SYNC] Connecting to %s\n", ssid);
}

static void enterSyncingState() {
  resetSyncTracking();
  startHttpServer();
  snprintf(statusText, sizeof(statusText), "%s",
           WiFi.localIP().toString().c_str());
  syncState = SyncState::SYNCING;
  lastHttpActivityMs = millis();
  screenDirty = true;
  DBG_PRINTF("[SYNC] Syncing — server at %s\n", statusText);
}

static void enterDoneState() {
  stopHttpServer();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  syncState = SyncState::DONE;
  doneStartMs = millis();

  if (filesSent == 0 && filesReceived == 0) {
    snprintf(statusText, sizeof(statusText), "%s", tr(StrId::NO_CHANGES));
  } else {
    snprintf(statusText, sizeof(statusText), tr(StrId::SENT_RECV_FMT),
             filesSent, filesReceived);
  }
  screenDirty = true;
  DBG_PRINTF("[SYNC] Done — %s\n", statusText);
}

static void pollConnection() {
  if (WiFi.status() == WL_CONNECTED) {
    if (usedSavedPassword) rememberLastConnected(connectingSSID);
    // If we used a manually entered password, prompt to save first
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

  if (millis() - connectStartMs > 25000) {
    WiFi.disconnect(true);
    snprintf(statusText, sizeof(statusText), "%s", tr(StrId::CONN_FAILED));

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
// HTTP Server
// =========================================================================

static void handleFileList() {
  lastHttpActivityMs = millis();
  if (!pcConnected) {
    pcConnected = true;
    screenDirty = true;
  }

  auto dir = SdMan.open("/notes");
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    server->send(500, "application/json", "[]");
    return;
  }

  String json = "[";
  bool first = true;
  char name[256];

  dir.rewindDirectory();
  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    file.getName(name, sizeof(name));
    if (name[0] == '.') { file.close(); continue; }

    int nameLen = strlen(name);
    if (nameLen > 4 && strcmp(name + nameLen - 4, ".txt") == 0) {
      if (!first) json += ",";
      first = false;
      json += "{\"name\":\"";
      json += name;
      json += "\",\"size\":";
      json += String((unsigned long)file.size());
      json += "}";
    }
    file.close();
  }
  dir.close();

  json += "]";
  server->send(200, "application/json", json);
}

static void handleFileDownload() {
  lastHttpActivityMs = millis();

  String uri = server->uri();
  if (!uri.startsWith("/notes/") || uri.length() <= 7) {
    server->send(400, "text/plain", "Bad request");
    return;
  }

  String filename = uri.substring(7);
  char path[320];
  snprintf(path, sizeof(path), "/notes/%s", filename.c_str());

  auto file = SdMan.open(path, O_RDONLY);
  if (!file) {
    server->send(404, "text/plain", "Not found");
    return;
  }

  size_t fileSize = file.size();
  server->setContentLength(fileSize);
  server->send(200, "text/plain", "");

  uint8_t buf[512];
  while (file.available()) {
    int bytesRead = file.read(buf, sizeof(buf));
    if (bytesRead <= 0) break;
    server->client().write(buf, bytesRead);
  }
  file.close();

  // Track: PC downloaded a file from device = "sent"
  filesSent++;
  screenDirty = true;
  DBG_PRINTF("[SYNC] Sent file: %s\n", filename.c_str());
}

static void handleSyncComplete() {
  lastHttpActivityMs = millis();
  server->send(200, "text/plain", "OK");
  DBG_PRINTLN("[SYNC] PC signaled sync complete");
  syncCompletePending = true;  // enterDoneState() called from wifiSyncLoop, not here
}

static void handleNotFound() {
  String uri = server->uri();

  if (uri.startsWith("/notes/") && uri.length() > 7 && server->method() == HTTP_GET) {
    handleFileDownload();
    return;
  }

  server->send(404, "text/plain", "Not found");
}

static void startHttpServer() {
  if (server) return;
  server = new WebServer(80);
  server->on("/api/files", HTTP_GET, handleFileList);
  server->on("/api/sync-complete", HTTP_POST, handleSyncComplete);
  server->onNotFound(handleNotFound);
  server->begin();
  MDNS.begin("microslate");
  DBG_PRINTF("[SYNC] HTTP server started at %s\n", WiFi.localIP().toString().c_str());
}

static void stopHttpServer() {
  if (server) {
    server->stop();
    delete server;
    server = nullptr;
  }
  MDNS.end();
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
        extern char hidToAscii(uint8_t hid, uint8_t modifiers);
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
          // Was auto-connecting — fall back to scan
          beginScan();
        } else {
          syncState = SyncState::NETWORK_LIST;
          screenDirty = true;
        }
      }
      break;

    case SyncState::SYNCING:
      if (keyCode == HID_KEY_ESCAPE) {
        wifiSyncStop();
      }
      break;

    case SyncState::DONE:
      // Any key press returns to menu immediately
      wifiSyncStop();
      break;

    case SyncState::CONNECT_FAILED:
      if (keyCode == HID_KEY_ENTER) {
        // Back to network list, re-scan
        beginScan();
      } else if (keyCode == HID_KEY_ESCAPE) {
        wifiSyncStop();
      }
      break;

    case SyncState::SAVE_PROMPT:
      // Up = Yes (save), Down = No (skip)
      if (keyCode == HID_KEY_UP || keyCode == HID_KEY_ENTER) {
        const char* error = saveCredential(connectingSSID, passwordBuf);
        enterSyncingState();
        if (error) {
          // The IP stays first: the PC needs it.
          const size_t ipLen = strlen(statusText);
          snprintf(statusText + ipLen, sizeof(statusText) - ipLen, tr(StrId::NOT_SAVED_FMT), error);
          DBG_PRINTF("[SYNC] %s not saved: %s\n", connectingSSID, error);
        } else {
          DBG_PRINTF("[SYNC] Saved credentials for %s\n", connectingSSID);
        }
      } else if (keyCode == HID_KEY_DOWN || keyCode == HID_KEY_ESCAPE) {
        enterSyncingState();
      }
      break;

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
// Public API
// =========================================================================

void wifiSyncStart() {
  if (syncActive) return;
  syncActive = true;
  loadSavedList();
  resetSyncTracking();

  beginScan();

  DBG_PRINTLN("[SYNC] WiFi sync started");
}

void wifiSyncStop() {
  if (!syncActive) return;

  stopHttpServer();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  savedList.reset();
  savedListWritable = false;
  syncActive = false;
  networkCount = 0;
  passwordBuf[0] = '\0';
  passwordLen = 0;
  statusText[0] = '\0';

  // Return to main menu
  extern UIState currentState;
  currentState = UIState::MAIN_MENU;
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

    case SyncState::SYNCING:
      if (server) server->handleClient();
      if (syncCompletePending) {
        syncCompletePending = false;
        enterDoneState();
      } else if (millis() - lastHttpActivityMs > SYNC_TIMEOUT_MS) {
        DBG_PRINTLN("[SYNC] Timeout — no HTTP activity for 60s");
        enterDoneState();
      }
      break;

    case SyncState::DONE:
      // Auto-return to menu after 3 seconds
      if (millis() - doneStartMs > DONE_DISPLAY_MS) {
        wifiSyncStop();
      }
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

const char* getPasswordBuffer() {
  return passwordBuf;
}

int getPasswordLen() {
  return passwordLen;
}

const char* getSyncStatusText() {
  return statusText;
}

int getSyncFilesSent() {
  return filesSent;
}

int getSyncFilesReceived() {
  return filesReceived;
}

bool isPcConnected() {
  return pcConnected;
}
