#include "wifi_store.h"

#include <Arduino.h>
#include <SDCardManager.h>
#include <cJSON.h>
#include <esp_mac.h>
#include <mbedtls/base64.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>

#include "config.h"

namespace wifi_store {

namespace {

constexpr char CONFIG_DIR[] = "/.config";
constexpr char TMP_PATH[] = "/.config/wifi.json.tmp";
// Eight entries stay under 2 KB; anything larger is not a file of ours.
constexpr size_t MAX_FILE_BYTES = 4096;
constexpr size_t MAC_LEN = 6;
// Base64 of MAX_PASSWORD_BYTES bytes plus the terminator.
constexpr size_t MAX_OBF_LEN = 4 * ((MAX_PASSWORD_BYTES + 2) / 3) + 1;
// Deepest nesting accepted before parsing; the file itself nests 3 deep.
constexpr int MAX_JSON_DEPTH = 4;

enum class Decoded { Ok, Invalid, TooLong };

// IEEE CRC-32 of the plaintext password, as CrossPoint stores it.
uint32_t crc32(const char* data, size_t len) {
  uint32_t crc = 0xFFFFFFFFU;
  for (size_t i = 0; i < len; i++) {
    crc ^= static_cast<uint8_t>(data[i]);
    for (unsigned bit = 0; bit < 8; ++bit) {
      const uint32_t mask = 0U - (crc & 1U);
      crc = (crc >> 1U) ^ (0xEDB88320U & mask);
    }
  }
  return ~crc;
}

void xorWithMac(uint8_t* data, size_t len) {
  uint8_t mac[MAC_LEN] = {0};
  esp_efuse_mac_get_default(mac);
  for (size_t i = 0; i < len; i++) data[i] ^= mac[i % MAC_LEN];
}

// Writes the "password_obf" value of `password` into `out` ("" for an open network).
void obfuscate(const char* password, char* out, size_t outSize) {
  out[0] = '\0';
  const size_t len = strlen(password);
  if (len == 0 || len > MAX_PASSWORD_BYTES) return;
  uint8_t tmp[MAX_PASSWORD_BYTES];
  memcpy(tmp, password, len);
  xorWithMac(tmp, len);
  size_t written = 0;
  if (mbedtls_base64_encode(reinterpret_cast<unsigned char*>(out), outSize, &written, tmp, len) != 0) out[0] = '\0';
}

// Decodes a non-empty "password_obf" value into `out` (NUL-terminated).
Decoded deobfuscate(const char* encoded, char* out, size_t outSize, size_t& outLen) {
  const size_t encodedLen = strlen(encoded);
  if (encodedLen == 0) return Decoded::Invalid;
  size_t decodedLen = 0;
  int ret = mbedtls_base64_decode(nullptr, 0, &decodedLen, reinterpret_cast<const unsigned char*>(encoded), encodedLen);
  if (ret != 0 && ret != MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL) return Decoded::Invalid;
  if (decodedLen >= outSize) return Decoded::TooLong;
  ret = mbedtls_base64_decode(reinterpret_cast<unsigned char*>(out), outSize - 1, &decodedLen,
                              reinterpret_cast<const unsigned char*>(encoded), encodedLen);
  if (ret != 0) return Decoded::Invalid;
  xorWithMac(reinterpret_cast<uint8_t*>(out), decodedLen);
  out[decodedLen] = '\0';
  outLen = decodedLen;
  return Decoded::Ok;
}

void copyString(char* out, size_t outSize, const char* value) {
  strncpy(out, value ? value : "", outSize - 1);
  out[outSize - 1] = '\0';
}

const char* stringField(const cJSON* obj, const char* key) {
  return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj, key));
}

// A JSON number holding an unsigned integer up to `max`.
bool readUnsigned(const cJSON* item, double max, uint32_t& out) {
  if (!cJSON_IsNumber(item)) return false;
  const double v = item->valuedouble;
  if (v < 0 || v > max || std::floor(v) != v) return false;
  out = static_cast<uint32_t>(v);
  return true;
}

// One "credentials" element; false (entry dropped) where CrossPoint would drop it too.
bool parseEntry(const cJSON* obj, Entry& out) {
  const char* ssid = stringField(obj, "ssid");
  if (!ssid || !ssid[0] || strlen(ssid) > MAX_SSID_BYTES) return false;

  const char* obf = stringField(obj, "password_obf");
  size_t len = 0;
  const Decoded decoded = obf ? deobfuscate(obf, out.password, sizeof(out.password), len) : Decoded::Invalid;
  if (decoded == Decoded::TooLong) return false;
  if (decoded == Decoded::Invalid) {
    // Like CrossPoint, fall back to a plaintext "password" (hand-made files).
    const char* plain = stringField(obj, "password");
    if (plain && strlen(plain) > MAX_PASSWORD_BYTES) return false;
    copyString(out.password, sizeof(out.password), plain);
    len = strlen(out.password);
  }

  const cJSON* lenItem = cJSON_GetObjectItemCaseSensitive(obj, "password_len");
  uint32_t expected = 0;
  if (lenItem && (!readUnsigned(lenItem, MAX_PASSWORD_BYTES, expected) || expected != len)) return false;
  const cJSON* crcItem = cJSON_GetObjectItemCaseSensitive(obj, "password_crc32");
  if (crcItem && (!readUnsigned(crcItem, UINT32_MAX, expected) || expected != crc32(out.password, len))) return false;
  // A wrong MAC can decode to a NUL byte, which the C string cannot hold.
  if (strlen(out.password) != len) return false;

  copyString(out.ssid, sizeof(out.ssid), ssid);
  return true;
}

// Reads the whole file into `buf` (NUL-terminated, "" for 0 bytes); Error when too large or unreadable.
LoadResult readFile(const char* path, char* buf, size_t cap) {
  // exists() is also false when the card fails to wake from sleep().
  if (!SdMan.exists(path)) return SdMan.ready() ? LoadResult::Missing : LoadResult::Error;
  auto file = SdMan.open(path, O_RDONLY);
  if (!file.isOpen()) return LoadResult::Error;
  const uint64_t size = file.fileSize();
  int n = 0;
  if (size >= cap) n = -1;
  else if (size > 0) n = file.read(buf, static_cast<size_t>(size));
  file.close();
  if (n < 0 || static_cast<uint64_t>(n) != size) return LoadResult::Error;
  buf[n] = '\0';
  return LoadResult::Loaded;
}

// False when arrays or objects nest deeper than MAX_JSON_DEPTH outside string literals.
bool nestingWithinLimit(const char* text) {
  int depth = 0;
  bool inString = false;
  for (const char* p = text; *p; p++) {
    if (inString) {
      if (*p == '\\' && p[1]) p++;
      else if (*p == '"') inString = false;
    } else if (*p == '"') {
      inString = true;
    } else if (*p == '[' || *p == '{') {
      if (++depth > MAX_JSON_DEPTH) return false;
    } else if (*p == ']' || *p == '}') {
      if (--depth < 0) return false;
    }
  }
  return true;
}

// The parsed document, or nullptr unless `text` is a JSON object within the nesting limit.
cJSON* parseObject(const char* text) {
  if (!nestingWithinLimit(text)) return nullptr;
  cJSON* root = cJSON_Parse(text);
  if (cJSON_IsObject(root)) return root;
  cJSON_Delete(root);
  return nullptr;
}

// Loads a complete .tmp left by an interrupted save and renames it into place.
LoadResult recoverTmp(char* buf, size_t cap, cJSON*& root) {
  const LoadResult read = readFile(TMP_PATH, buf, cap);
  if (read != LoadResult::Loaded) return read;
  // An unparsable .tmp counts as missing; the next save overwrites it.
  root = parseObject(buf);
  if (!root) return LoadResult::Missing;
  // Deletes the empty wifi.json, then renames the .tmp into place.
  if (SdMan.exists(PATH) && !SdMan.remove(PATH)) {
    DBG_PRINTLN("[WIFI] empty wifi.json remove failed");
  } else if (!SdMan.rename(TMP_PATH, PATH)) {
    DBG_PRINTLN("[WIFI] wifi.json.tmp rename failed");
  }
  return LoadResult::Loaded;
}

// The whole document, or nullptr when an allocation failed.
cJSON* buildDocument(const List& list) {
  cJSON* root = cJSON_CreateObject();
  if (!root) return nullptr;
  cJSON* arr = nullptr;
  bool ok = cJSON_AddStringToObject(root, "lastConnectedSsid", list.lastConnected) != nullptr &&
            (arr = cJSON_AddArrayToObject(root, "credentials")) != nullptr;
  char obf[MAX_OBF_LEN];
  for (int i = 0; ok && i < list.count; i++) {
    const Entry& e = list.entries[i];
    const size_t len = strlen(e.password);
    cJSON* obj = cJSON_CreateObject();
    if (!obj) {
      ok = false;
      break;
    }
    cJSON_AddItemToArray(arr, obj);
    obfuscate(e.password, obf, sizeof(obf));
    ok = cJSON_AddStringToObject(obj, "ssid", e.ssid) != nullptr &&
         cJSON_AddStringToObject(obj, "password_obf", obf) != nullptr &&
         cJSON_AddNumberToObject(obj, "password_len", static_cast<double>(len)) != nullptr &&
         cJSON_AddNumberToObject(obj, "password_crc32", static_cast<double>(crc32(e.password, len))) != nullptr;
  }
  if (!ok) {
    cJSON_Delete(root);
    return nullptr;
  }
  return root;
}

// Same order as CrossPoint: write .tmp, delete the old file, rename.
bool writeReplacing(const char* text) {
  if (!SdMan.exists(CONFIG_DIR) && !SdMan.mkdir(CONFIG_DIR)) return false;
  // remove() needs the same write access; check it before the .tmp is truncated.
  if (SdMan.exists(PATH)) {
    auto existing = SdMan.open(PATH, O_WRONLY);
    if (!existing.isOpen()) return false;
    existing.close();
  }
  auto file = SdMan.open(TMP_PATH, O_WRONLY | O_CREAT | O_TRUNC);
  if (!file.isOpen()) return false;
  const size_t len = strlen(text);
  const bool written = file.write(text, len) == len;
  if (!file.close() || !written) {
    SdMan.remove(TMP_PATH);
    return false;
  }
  if (SdMan.exists(PATH) && !SdMan.remove(PATH)) return false;
  return SdMan.rename(TMP_PATH, PATH);
}

}  // namespace

LoadResult load(List& list) {
  list.count = 0;
  list.lastConnected[0] = '\0';
  std::unique_ptr<char[]> buf(new (std::nothrow) char[MAX_FILE_BYTES]);
  if (!buf) return LoadResult::Error;
  const LoadResult read = readFile(PATH, buf.get(), MAX_FILE_BYTES);
  if (read == LoadResult::Error) return read;
  cJSON* root = nullptr;
  if (read == LoadResult::Missing || !buf[0]) {
    const LoadResult recovered = recoverTmp(buf.get(), MAX_FILE_BYTES, root);
    if (recovered != LoadResult::Loaded) return recovered;
  } else {
    root = parseObject(buf.get());
    if (!root) {
      DBG_PRINTLN("[WIFI] wifi.json is not a JSON object");
      return LoadResult::Error;
    }
  }
  buf.reset();
  copyString(list.lastConnected, sizeof(list.lastConnected), stringField(root, "lastConnectedSsid"));
  const cJSON* entry = nullptr;
  cJSON_ArrayForEach(entry, cJSON_GetObjectItemCaseSensitive(root, "credentials")) {
    if (list.count >= MAX_NETWORKS) break;
    if (parseEntry(entry, list.entries[list.count])) list.count++;
  }
  cJSON_Delete(root);
  return LoadResult::Loaded;
}

bool save(const List& list) {
  cJSON* root = buildDocument(list);
  if (!root) {
    DBG_PRINTLN("[WIFI] out of memory building wifi.json");
    return false;
  }
  char* text = cJSON_PrintUnformatted(root);
  cJSON_Delete(root);
  if (!text) return false;
  const bool ok = writeReplacing(text);
  cJSON_free(text);
  if (!ok) {
    DBG_PRINTLN("[WIFI] wifi.json write failed");
  }
  return ok;
}

int find(const List& list, const char* ssid) {
  for (int i = 0; i < list.count; i++) {
    if (strcmp(list.entries[i].ssid, ssid) == 0) return i;
  }
  return -1;
}

bool upsert(List& list, const char* ssid, const char* password) {
  if (!ssid || !ssid[0] || strlen(ssid) > MAX_SSID_BYTES || !password || strlen(password) > MAX_PASSWORD_BYTES) {
    return false;
  }
  int idx = find(list, ssid);
  if (idx < 0) {
    if (list.count >= MAX_NETWORKS) return false;
    idx = list.count++;
    copyString(list.entries[idx].ssid, sizeof(list.entries[idx].ssid), ssid);
  }
  copyString(list.entries[idx].password, sizeof(list.entries[idx].password), password);
  return true;
}

bool remove(List& list, const char* ssid) {
  const int idx = find(list, ssid);
  if (idx < 0) return false;
  for (int i = idx; i + 1 < list.count; i++) list.entries[i] = list.entries[i + 1];
  list.count--;
  if (strcmp(list.lastConnected, ssid) == 0) list.lastConnected[0] = '\0';
  return true;
}

void setLastConnected(List& list, const char* ssid) {
  copyString(list.lastConnected, sizeof(list.lastConnected), ssid);
}

}  // namespace wifi_store
