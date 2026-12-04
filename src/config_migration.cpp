#include "config_migration.h"

#include <Arduino.h>
#include <SDCardManager.h>

#include "config.h"
#include "sd_backup.h"

namespace {

constexpr char LEGACY_DIR[] = "/microslate";
constexpr char CONFIG_DIR[] = "/.config";

bool isDirectory(const char* path) {
  FsFile entry = SdMan.open(path, O_RDONLY);
  if (!entry) return false;
  const bool isDir = entry.isDirectory();
  entry.close();
  return isDir;
}

// Removes what an interrupted earlier move can leave at `path`: an empty folder or a 0-byte file.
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

}  // namespace

void configMigrateLegacyLayout() {
  moveAppDir();
}
