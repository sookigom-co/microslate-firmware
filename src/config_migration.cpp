#include "config_migration.h"

#include <Arduino.h>
#include <Preferences.h>
#include <SDCardManager.h>

#include <memory>
#include <new>

#include "config.h"
#include "sd_backup.h"
#include "wifi_store.h"

namespace {

constexpr char LEGACY_DIR[] = "/microslate";
constexpr char CONFIG_DIR[] = "/.config";
// The old plaintext Wi-Fi backup, after the folder move or when the move did not happen.
constexpr const char* LEGACY_WIFI_BACKUPS[] = {"/.config/microslate/wifi.json", "/microslate/wifi.json"};
constexpr char LEGACY_WIFI_NAMESPACE[] = "wifi_creds";
constexpr int LEGACY_MAX_NETWORKS = 4;
constexpr size_t LEGACY_BACKUP_BYTES = 512;

bool isDirectory(const char* path) {
  FsFile entry = SdMan.open(path, O_RDONLY);
  if (!entry) return false;
  const bool isDir = entry.isDirectory();
  entry.close();
  return isDir;
}

// Removes an empty folder or a 0-byte file at `path`; true when removed.
bool removeStub(const char* path) {
  FsFile entry = SdMan.open(path, O_RDONLY);
  if (!entry) return false;
  const bool isDir = entry.isDirectory();
  bool empty = false;
  if (isDir) {
    FsFile child = entry.openNextFile();
    empty = !child;
    if (child) child.close();
  } else {
    empty = entry.fileSize() == 0;
  }
  entry.close();
  if (!empty) return false;
  return isDir ? SdMan.rmdir(path) : SdMan.remove(path);
}

void moveAppDir() {
  if (!SdMan.exists(LEGACY_DIR)) return;
  if (!isDirectory(LEGACY_DIR)) {
    DBG_PRINTF("[CFG] %s is not a folder; not moved\n", LEGACY_DIR);
    return;
  }
  if (SdMan.exists(MICROSLATE_DIR) && !removeStub(MICROSLATE_DIR)) {
    DBG_PRINTF("[CFG] %s kept: %s already has content\n", LEGACY_DIR, MICROSLATE_DIR);
    return;
  }
  // rename() does not create the new parent folder.
  if (!SdMan.exists(CONFIG_DIR) && !SdMan.mkdir(CONFIG_DIR)) {
    DBG_PRINTF("[CFG] Failed to create %s\n", CONFIG_DIR);
    return;
  }
  // Retried once for a transient card error; a failed attempt can leave an empty new folder behind.
  if (!SdMan.rename(LEGACY_DIR, MICROSLATE_DIR)) {
    removeStub(MICROSLATE_DIR);
    if (!SdMan.rename(LEGACY_DIR, MICROSLATE_DIR)) {
      DBG_PRINTF("[CFG] Failed to move %s to %s\n", LEGACY_DIR, MICROSLATE_DIR);
      return;
    }
  }
  DBG_PRINTF("[CFG] Moved %s to %s\n", LEGACY_DIR, MICROSLATE_DIR);
}

// True when the network was added.
bool addNetwork(wifi_store::List& list, const char* ssid, const char* password) {
  if (!ssid[0] || wifi_store::find(list, ssid) >= 0) return false;
  if (!wifi_store::upsert(list, ssid, password)) {
    DBG_PRINTF("[CFG] %s not imported: list full or value too long\n", ssid);
    return false;
  }
  return true;
}

// Entries of the old NVS namespace; true when any was added.
bool addNvsNetworks(Preferences& prefs, wifi_store::List& list) {
  bool added = false;
  const int count = prefs.getInt("wifi_count", 0);
  for (int i = 0; i < count && i < LEGACY_MAX_NETWORKS; i++) {
    char sKey[24], pKey[24];
    snprintf(sKey, sizeof(sKey), "wifi_ssid_%d", i);
    snprintf(pKey, sizeof(pKey), "wifi_pass_%d", i);
    const String ssid = prefs.getString(sKey, "");
    const String pass = prefs.getString(pKey, "");
    added |= addNetwork(list, ssid.c_str(), pass.c_str());
  }
  return added;
}

// True when `key` has a whole string value: a closing quote, then ',' or '}'.
bool hasClosedString(const char* json, const char* key) {
  char needle[32];
  snprintf(needle, sizeof(needle), "\"%s\":\"", key);
  const char* p = strstr(json, needle);
  if (!p) return false;
  for (p += strlen(needle); *p && *p != '"'; p++) {
    if (*p == '\\' && p[1]) p++;
  }
  return *p == '"' && (p[1] == ',' || p[1] == '}');
}

// Adds entries of the old flat-JSON backup file; false, adding nothing, when it is unreadable or incomplete.
bool addBackupNetworks(const char* path, wifi_store::List& list, bool& added) {
  std::unique_ptr<char[]> buf(new (std::nothrow) char[LEGACY_BACKUP_BYTES]);
  if (!buf || !sdReadFile(path, buf.get(), LEGACY_BACKUP_BYTES)) return false;
  const int count = jsonGetInt(buf.get(), "count");
  if (count < 0) return false;
  const int n = count < LEGACY_MAX_NETWORKS ? count : LEGACY_MAX_NETWORKS;
  // "p" follows "s" in the file, so a whole "p" value means the entry is whole.
  for (int i = 0; i < n; i++) {
    char pKey[16];
    snprintf(pKey, sizeof(pKey), "p%d", i);
    if (!hasClosedString(buf.get(), pKey)) return false;
  }
  for (int i = 0; i < n; i++) {
    char sKey[16], pKey[16], ssid[64] = "", pass[128] = "";
    snprintf(sKey, sizeof(sKey), "s%d", i);
    snprintf(pKey, sizeof(pKey), "p%d", i);
    jsonGetStr(buf.get(), sKey, ssid, sizeof(ssid));
    jsonGetStr(buf.get(), pKey, pass, sizeof(pass));
    added |= addNetwork(list, ssid, pass);
  }
  return true;
}

void importLegacyWifi() {
  Preferences prefs;
  const bool hasNvs = prefs.begin(LEGACY_WIFI_NAMESPACE, true);
  const bool nvsHasNetworks = hasNvs && prefs.getInt("wifi_count", 0) > 0;
  const char* backup = nullptr;
  for (const char* candidate : LEGACY_WIFI_BACKUPS) {
    // A 0-byte backup holds nothing to import.
    if (!SdMan.exists(candidate) || removeStub(candidate)) continue;
    backup = candidate;
    break;
  }
  if (!nvsHasNetworks && !backup) {
    if (hasNvs) prefs.end();
    return;
  }

  std::unique_ptr<wifi_store::List> list(new (std::nothrow) wifi_store::List);
  // Never overwrite a shared file that cannot be read; the old data waits for a later boot.
  if (!list || wifi_store::load(*list) == wifi_store::LoadResult::Error) {
    DBG_PRINTLN("[CFG] wifi.json unreadable; old Wi-Fi networks kept");
    if (hasNvs) prefs.end();
    return;
  }
  bool changed = false;
  if (nvsHasNetworks) changed |= addNvsNetworks(prefs, *list);
  if (hasNvs) prefs.end();
  const bool backupDone = backup && addBackupNetworks(backup, *list, changed);

  // Like CrossPoint, rewrite the shared file only when an entry was added.
  if (changed && !wifi_store::save(*list)) {
    DBG_PRINTLN("[CFG] wifi.json write failed; old Wi-Fi networks kept");
    return;
  }
  if (nvsHasNetworks && prefs.begin(LEGACY_WIFI_NAMESPACE, false)) {
    prefs.clear();
    prefs.end();
  }
  if (backupDone) {
    SdMan.remove(backup);
  } else if (backup) {
    DBG_PRINTF("[CFG] %s unreadable or incomplete, left in place\n", backup);
  }
  if (changed) {
    DBG_PRINTF("[CFG] Wi-Fi networks moved to %s\n", wifi_store::PATH);
  }
}

}  // namespace

void configMigrateLegacyLayout() {
  moveAppDir();
  importLegacyWifi();
}
