#pragma once

#include <cstdint>

#include "shared_json_file.h"

struct cJSON;

// Paired Bluetooth devices in /.config/bluetooth.json, in the format CrossPoint reads and writes.
namespace bluetooth_device_list {

constexpr char PATH[] = "/.config/bluetooth.json";
// CrossPoint stores at most this many pairings.
constexpr int MAX_DEVICES = 4;

struct Device {
  char addr[18] = "";  // "aa:bb:cc:dd:ee:ff"
  char name[32] = "";
  uint8_t addrType = 0;
};

struct List {
  Device devices[MAX_DEVICES];
  int count = 0;
};

using LoadResult = shared_json_file::ReadResult;

// Bounded copies into `out` (name cut at a UTF-8 boundary); false, `out` untouched, for a bad address or type > 3.
bool setDevice(Device& out, const char* addr, const char* name, uint8_t addrType);
// Fills `list` from a parsed document; false without a "devices" array. Invalid and repeated entries are skipped.
bool fromJson(const cJSON* doc, List& list);
// The document for `list`, or nullptr when an allocation failed; the caller deletes it.
cJSON* toJson(const List& list);
int find(const List& list, const char* addr);
// Same addresses and address types in the same order; names are not compared.
bool sameAddresses(const List& a, const List& b);
// Appends the devices of `from` that `into` lacks while there is room; true when any was added.
bool addMissing(List& into, const List& from);

// Fills `list` from the file (empty unless Loaded); Error covers a silent card and a file that is no device list.
LoadResult load(List& list);
// Replaces the file with the whole list, creating /.config when needed.
bool save(const List& list);

}  // namespace bluetooth_device_list
