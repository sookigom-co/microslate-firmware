#include "bluetooth_device_list.h"

#include <Arduino.h>
#include <cJSON.h>

#include <memory>
#include <new>

#include "config.h"

namespace bluetooth_device_list {

namespace {

constexpr char TMP_PATH[] = "/.config/bluetooth.json.tmp";
// Four entries stay under 400 bytes; anything larger is not a file of ours.
constexpr size_t MAX_FILE_BYTES = 1024;
// The file nests 3 deep: object, array, object.
constexpr int MAX_JSON_DEPTH = 3;

}  // namespace

LoadResult load(List& list) {
  list.count = 0;
  std::unique_ptr<char[]> buf(new (std::nothrow) char[MAX_FILE_BYTES]);
  if (!buf) return LoadResult::Error;
  const LoadResult read = shared_json_file::read(PATH, buf.get(), MAX_FILE_BYTES);
  if (read != LoadResult::Loaded) return read;
  cJSON* root = shared_json_file::parseObject(buf.get(), MAX_JSON_DEPTH);
  buf.reset();
  const bool ok = root && fromJson(root, list);
  cJSON_Delete(root);
  if (!ok) {
    DBG_PRINTLN("[BLE] bluetooth.json is not a device list");
    list.count = 0;
    return LoadResult::Error;
  }
  return LoadResult::Loaded;
}

bool save(const List& list) {
  cJSON* root = toJson(list);
  if (!root) {
    DBG_PRINTLN("[BLE] out of memory building bluetooth.json");
    return false;
  }
  char* text = cJSON_PrintUnformatted(root);
  cJSON_Delete(root);
  if (!text) return false;
  const bool ok = shared_json_file::writeReplacing(PATH, TMP_PATH, text);
  cJSON_free(text);
  if (!ok) {
    DBG_PRINTLN("[BLE] bluetooth.json write failed");
  }
  return ok;
}

}  // namespace bluetooth_device_list
