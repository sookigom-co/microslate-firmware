#pragma once

#include "shared_json_file.h"

// Saved Wi-Fi networks in /.config/wifi.json, in the format CrossPoint reads and writes.
namespace wifi_store {

constexpr char PATH[] = "/.config/wifi.json";
constexpr int MAX_NETWORKS = 8;
constexpr int MAX_SSID_BYTES = 32;
constexpr int MAX_PASSWORD_BYTES = 64;

struct Entry {
  char ssid[MAX_SSID_BYTES + 1];
  char password[MAX_PASSWORD_BYTES + 1];
};

struct List {
  Entry entries[MAX_NETWORKS];
  int count = 0;
  char lastConnected[MAX_SSID_BYTES + 1] = "";
};

using LoadResult = shared_json_file::ReadResult;

// Fills `list` from the file; the list stays empty unless Loaded. Error covers a card that did not answer.
LoadResult load(List& list);
// Replaces the file with the whole list, creating /.config when needed.
bool save(const List& list);

int find(const List& list, const char* ssid);
// Adds or updates a network; false when the list is full or a value is too long.
bool upsert(List& list, const char* ssid, const char* password);
bool remove(List& list, const char* ssid);
void setLastConnected(List& list, const char* ssid);

}  // namespace wifi_store
