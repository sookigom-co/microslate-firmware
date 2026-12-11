#include <Arduino.h>

#include "bluetooth_device_list.h"
#include "config.h"
#include "shared_json_file.h"

namespace bluetooth_device_list {

FileState load(List& list) {
  list.count = 0;
  char text[MAX_FILE_BYTES];
  switch (shared_json_file::read(PATH, text, sizeof(text))) {
    case shared_json_file::ReadResult::Missing:
      return FileState::Missing;
    case shared_json_file::ReadResult::Error:
      DBG_PRINTLN("[BLE] bluetooth.json could not be read");
      return FileState::Unreadable;
    case shared_json_file::ReadResult::Loaded:
      break;
  }
  if (!fromJson(text, list)) {
    DBG_PRINTLN("[BLE] bluetooth.json is not a device list");
    return FileState::Unreadable;
  }
  return FileState::Loaded;
}

bool save(const List& list) {
  char text[MAX_FILE_BYTES];
  const size_t len = toJson(list, text, sizeof(text));
  const bool ok = len > 0 && shared_json_file::write(PATH, text, len);
  if (!ok) DBG_PRINTLN("[BLE] bluetooth.json write failed");
  return ok;
}

}  // namespace bluetooth_device_list
