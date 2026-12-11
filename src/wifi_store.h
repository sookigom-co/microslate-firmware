#pragma once

#include <cstddef>
#include <cstdint>

#include "shared_json_file.h"

// Saved Wi-Fi networks in /.config/wifi.json, in the format CrossPoint reads and writes.
namespace wifi_store {

constexpr char PATH[] = "/.config/wifi.json";
constexpr char TMP_PATH[] = "/.config/wifi.json.tmp";
// CrossPoint's limits (WifiCredentialStore.h) and the 802.11 SSID length.
constexpr int MAX_NETWORKS = 8;
constexpr size_t MAX_SSID_BYTES = 32;
constexpr size_t MAX_PASSWORD_BYTES = 64;
constexpr size_t MAC_BYTES = 6;
// Holds the largest file toJson() writes (8 entries, every SSID byte escaped); a larger file is refused.
constexpr size_t MAX_FILE_BYTES = 3200;

struct Entry {
  char ssid[MAX_SSID_BYTES + 1] = "";
  char password[MAX_PASSWORD_BYTES + 1] = "";
};

struct List {
  Entry entries[MAX_NETWORKS];
  int count = 0;
  char lastConnected[MAX_SSID_BYTES + 1] = "";
};

enum class FileState { Missing, Loaded, Unreadable };
enum class Upsert { Saved, Full, Invalid };
// What reading one copy (wifi.json or wifi.json.tmp) gave.
enum class Copy { Missing, Empty, Parsed, Broken, Error };
enum class Source { Main, Tmp, None, Unreadable };

// Fills `list` from the file's text; false (list empty) when it is not a JSON object. Bad entries are skipped.
bool fromJson(const char* text, const uint8_t (&mac)[MAC_BYTES], List& list);
// Writes the file's text into `out` in CrossPoint's layout; returns its length, or 0 when it does not fit.
size_t toJson(const List& list, const uint8_t (&mac)[MAC_BYTES], char* out, size_t cap);
// IEEE CRC-32, as CrossPoint stores it in password_crc32.
uint32_t crc32(const char* data, size_t len);

Copy classify(shared_json_file::ReadResult read, const char* text, bool parsed);
// Which copy load() keeps: the .tmp only stands in for a missing or empty wifi.json (a save cut before its rename).
Source chooseSource(Copy main, Copy tmp);

int find(const List& list, const char* ssid);
Upsert upsert(List& list, const char* ssid, const char* password);
bool remove(List& list, const char* ssid);
// False when it was already `ssid` (nothing to write).
bool setLastConnected(List& list, const char* ssid);

// Reads the file (or a complete .tmp left by a cut-short save) into `list`, empty unless Loaded.
FileState load(List& list);
// Replaces the file with the whole list through wifi.json.tmp, creating /.config when needed.
bool save(const List& list);

}  // namespace wifi_store
