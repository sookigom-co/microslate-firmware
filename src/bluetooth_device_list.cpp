#include "bluetooth_device_list.h"

#include <cJSON.h>

#include <cctype>
#include <cmath>
#include <cstring>
#include <strings.h>

namespace bluetooth_device_list {

namespace {

constexpr uint8_t MAX_ADDR_TYPE = 3;

// "aa:bb:cc:dd:ee:ff", hex digits in either case.
bool validAddress(const char* addr) {
  if (!addr || strlen(addr) != sizeof(Device::addr) - 1) return false;
  for (size_t i = 0; i < sizeof(Device::addr) - 1; i++) {
    const bool colon = i % 3 == 2;
    if (colon ? addr[i] != ':' : !isxdigit(static_cast<unsigned char>(addr[i]))) return false;
  }
  return true;
}

// Copies at most outSize - 1 bytes without cutting a UTF-8 sequence.
void copyUtf8(char* out, const size_t outSize, const char* value) {
  size_t len = strnlen(value, outSize);
  if (len >= outSize) {
    len = outSize - 1;
    while (len > 0 && (static_cast<unsigned char>(value[len]) & 0xC0) == 0x80) len--;
  }
  memcpy(out, value, len);
  out[len] = '\0';
}

// A JSON number holding an integer from 0 to `max`.
bool readAddrType(const cJSON* item, uint8_t& out) {
  if (!cJSON_IsNumber(item)) return false;
  const double v = item->valuedouble;
  if (v < 0 || v > MAX_ADDR_TYPE || std::floor(v) != v) return false;
  out = static_cast<uint8_t>(v);
  return true;
}

}  // namespace

bool setDevice(Device& out, const char* addr, const char* name, const uint8_t addrType) {
  if (!validAddress(addr) || addrType > MAX_ADDR_TYPE) return false;
  copyUtf8(out.addr, sizeof(out.addr), addr);
  copyUtf8(out.name, sizeof(out.name), name ? name : "");
  out.addrType = addrType;
  return true;
}

bool fromJson(const cJSON* doc, List& list) {
  list.count = 0;
  const cJSON* devices = cJSON_GetObjectItemCaseSensitive(doc, "devices");
  if (!cJSON_IsArray(devices)) return false;
  const cJSON* entry = nullptr;
  cJSON_ArrayForEach(entry, devices) {
    if (list.count >= MAX_DEVICES) break;
    const char* addr = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "addr"));
    if (!addr || find(list, addr) >= 0) continue;
    uint8_t addrType = 0;
    if (!readAddrType(cJSON_GetObjectItemCaseSensitive(entry, "addrType"), addrType)) continue;
    const char* name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "name"));
    if (setDevice(list.devices[list.count], addr, name, addrType)) list.count++;
  }
  return true;
}

cJSON* toJson(const List& list) {
  cJSON* root = cJSON_CreateObject();
  if (!root) return nullptr;
  cJSON* devices = cJSON_AddArrayToObject(root, "devices");
  bool ok = devices != nullptr;
  for (int i = 0; ok && i < list.count && i < MAX_DEVICES; i++) {
    cJSON* entry = cJSON_CreateObject();
    if (!entry) {
      ok = false;
      break;
    }
    cJSON_AddItemToArray(devices, entry);
    const Device& d = list.devices[i];
    ok = cJSON_AddStringToObject(entry, "addr", d.addr) != nullptr &&
         cJSON_AddStringToObject(entry, "name", d.name) != nullptr &&
         cJSON_AddNumberToObject(entry, "addrType", d.addrType) != nullptr;
  }
  if (!ok) {
    cJSON_Delete(root);
    return nullptr;
  }
  return root;
}

int find(const List& list, const char* addr) {
  for (int i = 0; i < list.count; i++) {
    if (strcasecmp(list.devices[i].addr, addr) == 0) return i;
  }
  return -1;
}

bool sameAddresses(const List& a, const List& b) {
  if (a.count != b.count) return false;
  for (int i = 0; i < a.count; i++) {
    if (strcasecmp(a.devices[i].addr, b.devices[i].addr) != 0 || a.devices[i].addrType != b.devices[i].addrType) {
      return false;
    }
  }
  return true;
}

bool addMissing(List& into, const List& from) {
  bool added = false;
  for (int i = 0; i < from.count && into.count < MAX_DEVICES; i++) {
    if (find(into, from.devices[i].addr) >= 0) continue;
    into.devices[into.count++] = from.devices[i];
    added = true;
  }
  return added;
}

}  // namespace bluetooth_device_list
