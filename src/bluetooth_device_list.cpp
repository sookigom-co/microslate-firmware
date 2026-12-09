#include "bluetooth_device_list.h"

#include <strings.h>

#include <cctype>
#include <cstring>

#include "small_json.h"

namespace bluetooth_device_list {

namespace {

constexpr uint8_t MAX_ADDR_TYPE = 3;
// The file nests 3 deep: object, array, object.
constexpr int MAX_JSON_DEPTH = 3;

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

// One entry of "devices"; false when the JSON is broken. `valid` is false for an entry to skip.
bool readEntry(small_json::Reader& in, Device& out, bool& valid) {
  valid = false;
  if (in.peek() != small_json::Type::Object) return in.skipValue();
  char addr[sizeof(Device::addr) + 1] = "";
  char name[4 * sizeof(Device::name)] = "";
  bool haveType = false;
  double type = 0;
  char key[16];
  in.beginObject();
  while (in.nextMember(key, sizeof(key))) {
    const small_json::Type t = in.peek();
    bool integral = false;
    if (strcmp(key, "addr") == 0 && t == small_json::Type::String) {
      in.readString(addr, sizeof(addr));
    } else if (strcmp(key, "name") == 0 && t == small_json::Type::String) {
      in.readString(name, sizeof(name));
    } else if (strcmp(key, "addrType") == 0 && t == small_json::Type::Number) {
      in.readNumber(type, &integral);
      haveType = integral && type >= 0 && type <= MAX_ADDR_TYPE;
    } else {
      in.skipValue();
    }
  }
  if (!in.ok()) return false;
  valid = haveType && setDevice(out, addr, name, static_cast<uint8_t>(type));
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

bool fromJson(const char* text, List& list) {
  list.count = 0;
  small_json::Reader in(text, MAX_JSON_DEPTH);
  bool haveDevices = false;
  char key[16];
  if (!in.beginObject()) return false;
  while (in.nextMember(key, sizeof(key))) {
    if (strcmp(key, "devices") != 0 || in.peek() != small_json::Type::Array || haveDevices) {
      in.skipValue();
      continue;
    }
    haveDevices = true;
    in.beginArray();
    while (in.nextElement()) {
      Device d;
      bool valid = false;
      if (!readEntry(in, d, valid)) break;
      if (valid && list.count < MAX_DEVICES && find(list, d.addr) < 0) list.devices[list.count++] = d;
    }
  }
  if (!in.finish() || !haveDevices) {
    list.count = 0;
    return false;
  }
  return true;
}

size_t toJson(const List& list, char* out, const size_t cap) {
  size_t n = small_json::appendf(out, cap, 0, "{\"devices\":[");
  for (int i = 0; n && i < list.count && i < MAX_DEVICES; i++) {
    const Device& d = list.devices[i];
    n = small_json::appendf(out, cap, n, "%s{\"addr\":", i ? "," : "");
    if (n) n = small_json::appendString(out, cap, n, d.addr);
    if (n) n = small_json::appendf(out, cap, n, ",\"name\":");
    if (n) n = small_json::appendString(out, cap, n, d.name);
    if (n) n = small_json::appendf(out, cap, n, ",\"addrType\":%u}", static_cast<unsigned>(d.addrType));
  }
  if (n) n = small_json::appendf(out, cap, n, "]}");
  return n;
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

BootAction bootAction(const FileState file, const List& fileList, const bool storedRead, const List& stored) {
  switch (file) {
    case FileState::Unreadable:
      return BootAction::Keep;
    case FileState::Missing:
      // An empty list from a failed read would make the other app forget every pairing.
      return storedRead ? BootAction::WriteFile : BootAction::Keep;
    case FileState::Loaded:
      break;
  }
  return sameAddresses(fileList, stored) ? BootAction::Keep : BootAction::TakeFile;
}

}  // namespace bluetooth_device_list
