#pragma once

#include <cstddef>
#include <cstdint>

// Paired Bluetooth devices in /.config/bluetooth.json, in the format CrossPoint reads and writes.
namespace bluetooth_device_list {

constexpr char PATH[] = "/.config/bluetooth.json";
// CrossPoint stores at most this many pairings.
constexpr int MAX_DEVICES = 4;
// Four entries with escaped 31-byte names stay under this; a larger file is not a list of ours.
constexpr size_t MAX_FILE_BYTES = 1024;

struct Device {
  char addr[18] = "";  // "aa:bb:cc:dd:ee:ff"
  char name[32] = "";
  uint8_t addrType = 0;
};

struct List {
  Device devices[MAX_DEVICES];
  int count = 0;
};

enum class FileState { Missing, Loaded, Unreadable };
enum class BootAction { Keep, WriteFile, TakeFile };

// Bounded copies into `out` (name cut at a UTF-8 boundary); false, `out` untouched, for a bad address or type > 3.
bool setDevice(Device& out, const char* addr, const char* name, uint8_t addrType);
// Fills `list` from the file's text; false for invalid JSON or without a "devices" array. Bad entries are skipped.
bool fromJson(const char* text, List& list);
// Writes the file's text into `out`; returns its length, or 0 when it does not fit.
size_t toJson(const List& list, char* out, size_t cap);
int find(const List& list, const char* addr);
// Same addresses and address types in the same order; names are not compared.
bool sameAddresses(const List& a, const List& b);
// What boot does with the file and the stored keyboards (CrossPoint's syncAtBoot rules).
BootAction bootAction(FileState file, const List& fileList, bool storedRead, const List& stored);

// Reads the file into `list` (empty unless Loaded); Unreadable covers a silent card and a file that is no list.
FileState load(List& list);
// Replaces the file with the whole list, creating /.config when needed.
bool save(const List& list);

}  // namespace bluetooth_device_list
