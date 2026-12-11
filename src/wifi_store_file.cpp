#include <Arduino.h>
#include <SDCardManager.h>
#include <esp_mac.h>

#include <cstring>
#include <memory>
#include <new>

#include "config.h"
#include "shared_json_file.h"
#include "wifi_store.h"

namespace wifi_store {

namespace {

// CrossPoint's obfuscation key (ObfuscationUtils.cpp): the factory MAC address.
void macKey(uint8_t (&mac)[MAC_BYTES]) {
  memset(mac, 0, sizeof(mac));
  esp_efuse_mac_get_default(mac);
}

Copy readCopy(const char* path, char* text, const uint8_t (&mac)[MAC_BYTES], List& list) {
  const shared_json_file::ReadResult read = shared_json_file::read(path, text, MAX_FILE_BYTES);
  const bool parsed = read == shared_json_file::ReadResult::Loaded && fromJson(text, mac, list);
  return classify(read, text, parsed);
}

}  // namespace

FileState load(List& list) {
  list = List{};
  // Freed before returning: the text is only needed while it is parsed.
  std::unique_ptr<char[]> text(new (std::nothrow) char[MAX_FILE_BYTES]);
  if (!text) {
    DBG_PRINTLN("[WIFI] no memory to read wifi.json");
    return FileState::Unreadable;
  }
  text[0] = '\0';
  uint8_t mac[MAC_BYTES];
  macKey(mac);
  const Copy main = readCopy(PATH, text.get(), mac, list);
  Copy tmp = Copy::Missing;
  if (main == Copy::Missing || main == Copy::Empty) tmp = readCopy(TMP_PATH, text.get(), mac, list);
  switch (chooseSource(main, tmp)) {
    case Source::Main:
      return FileState::Loaded;
    case Source::Tmp:
      DBG_PRINTLN("[WIFI] wifi.json taken from the .tmp of a cut-short save");
      // The .tmp is the only good copy: it is renamed, never removed.
      if ((SdMan.exists(PATH) && !SdMan.remove(PATH)) || !SdMan.rename(TMP_PATH, PATH)) {
        DBG_PRINTLN("[WIFI] wifi.json.tmp could not be renamed");
      }
      return FileState::Loaded;
    case Source::None:
      list = List{};
      return FileState::Missing;
    case Source::Unreadable:
      break;
  }
  list = List{};
  DBG_PRINTLN("[WIFI] wifi.json unreadable; networks will not be saved");
  return FileState::Unreadable;
}

bool save(const List& list) {
  std::unique_ptr<char[]> text(new (std::nothrow) char[MAX_FILE_BYTES]);
  if (!text) {
    DBG_PRINTLN("[WIFI] no memory to write wifi.json");
    return false;
  }
  uint8_t mac[MAC_BYTES];
  macKey(mac);
  const size_t len = toJson(list, mac, text.get(), MAX_FILE_BYTES);
  const bool ok = len > 0 && shared_json_file::write(PATH, text.get(), len);
  if (!ok) DBG_PRINTLN("[WIFI] wifi.json write failed");
  return ok;
}

}  // namespace wifi_store
