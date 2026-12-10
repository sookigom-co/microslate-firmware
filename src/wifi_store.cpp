#include "wifi_store.h"

#include <cstring>

#include "small_json.h"

namespace wifi_store {

namespace {

// The file nests 3 deep; the rest is room for nested members a later CrossPoint may add.
constexpr int MAX_JSON_DEPTH = small_json::Reader::MAX_DEPTH;
// Base64 of MAX_PASSWORD_BYTES bytes is 88 characters; a longer value is taken as too long.
constexpr size_t MAX_OBF_CHARS = 127;
constexpr char BASE64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

enum class Decoded { Ok, Invalid, TooLong };

int base64Value(const unsigned char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

// Decodes as mbedtls_base64_decode (ESP-IDF 5.5) does, which is what CrossPoint uses.
Decoded decodeBase64(const char* in, uint8_t* out, const size_t cap, size_t& outLen) {
  const size_t slen = strlen(in);
  size_t n = 0;
  unsigned equals = 0;
  for (size_t i = 0; i < slen; i++) {
    bool spaces = false;
    while (i < slen && in[i] == ' ') {
      i++;
      spaces = true;
    }
    if (i == slen) break;
    if (slen - i >= 2 && in[i] == '\r' && in[i + 1] == '\n') continue;
    if (in[i] == '\n') continue;
    if (spaces) return Decoded::Invalid;
    const unsigned char c = static_cast<unsigned char>(in[i]);
    if (c == '=') {
      if (++equals > 2) return Decoded::Invalid;
    } else if (equals != 0 || base64Value(c) < 0) {
      return Decoded::Invalid;
    }
    n++;
  }
  if ((n - equals) % 4 == 1 || n % 4 != 0) return Decoded::Invalid;
  const size_t len = n / 4 * 3 - equals;
  if (len > cap) return Decoded::TooLong;

  uint32_t x = 0;
  unsigned digits = 0;
  size_t o = 0;
  for (size_t i = 0; i < slen; i++) {
    const unsigned char c = static_cast<unsigned char>(in[i]);
    if (c == '\r' || c == '\n' || c == ' ') continue;
    if (c == '=') break;
    x = (x << 6) | static_cast<uint32_t>(base64Value(c));
    if (++digits == 4) {
      digits = 0;
      out[o++] = static_cast<uint8_t>(x >> 16);
      out[o++] = static_cast<uint8_t>(x >> 8);
      out[o++] = static_cast<uint8_t>(x);
    }
  }
  if (digits == 3) {
    out[o++] = static_cast<uint8_t>(x >> 10);
    out[o++] = static_cast<uint8_t>(x >> 2);
  } else if (digits == 2) {
    out[o++] = static_cast<uint8_t>(x >> 4);
  }
  outLen = o;
  return Decoded::Ok;
}

void encodeBase64(const uint8_t* in, const size_t len, char* out) {
  size_t o = 0;
  for (size_t i = 0; i < len; i += 3) {
    const uint32_t b = (static_cast<uint32_t>(in[i]) << 16) | (i + 1 < len ? in[i + 1] << 8 : 0) |
                       (i + 2 < len ? in[i + 2] : 0);
    out[o++] = BASE64[(b >> 18) & 0x3F];
    out[o++] = BASE64[(b >> 12) & 0x3F];
    out[o++] = i + 1 < len ? BASE64[(b >> 6) & 0x3F] : '=';
    out[o++] = i + 2 < len ? BASE64[b & 0x3F] : '=';
  }
  out[o] = '\0';
}

void xorWithMac(uint8_t* data, const size_t len, const uint8_t (&mac)[MAC_BYTES]) {
  for (size_t i = 0; i < len; i++) data[i] ^= mac[i % MAC_BYTES];
}

// A JSON number that ArduinoJson's is<uint32_t>() accepts (an integer from 0 to 2^32 - 1).
bool readUint32(small_json::Reader& in, uint32_t& out) {
  if (in.peek() != small_json::Type::Number) {
    in.skipValue();
    return false;
  }
  double v = 0;
  bool integral = false;
  if (!in.readNumber(v, &integral) || !integral || v < 0 || v > 4294967295.0) return false;
  out = static_cast<uint32_t>(v);
  return true;
}

// A string member as ArduinoJson's `obj[key] | ""` gives it: "" for any other type. False when it was cut.
bool readText(small_json::Reader& in, char* out, const size_t cap) {
  out[0] = '\0';
  if (in.peek() != small_json::Type::String) return in.skipValue();
  bool cut = false;
  return in.readString(out, cap, &cut) && !cut;
}

// One "credentials" element; false when the JSON is broken. `valid` is false for an entry to skip.
bool readEntry(small_json::Reader& in, const uint8_t (&mac)[MAC_BYTES], Entry& out, bool& valid) {
  valid = false;
  if (in.peek() != small_json::Type::Object) return in.skipValue();
  char ssid[MAX_SSID_BYTES + 1] = "";
  char obf[MAX_OBF_CHARS + 1] = "";
  char plain[MAX_PASSWORD_BYTES + 1] = "";
  bool ssidFits = true, obfFits = true, plainFits = true;
  bool hasLen = false, lenOk = true, hasCrc = false, crcOk = true;
  uint32_t expectedLen = 0, expectedCrc = 0;
  char key[24];
  in.beginObject();
  while (in.nextMember(key, sizeof(key))) {
    if (strcmp(key, "ssid") == 0) {
      ssidFits = readText(in, ssid, sizeof(ssid));
    } else if (strcmp(key, "password_obf") == 0) {
      obfFits = readText(in, obf, sizeof(obf));
    } else if (strcmp(key, "password") == 0) {
      plainFits = readText(in, plain, sizeof(plain));
    } else if (strcmp(key, "password_len") == 0) {
      hasLen = !in.readNull();
      lenOk = !hasLen || readUint32(in, expectedLen);
    } else if (strcmp(key, "password_crc32") == 0) {
      hasCrc = !in.readNull();
      crcOk = !hasCrc || readUint32(in, expectedCrc);
    } else {
      in.skipValue();
    }
  }
  if (!in.ok()) return false;
  if (!ssid[0] || !ssidFits || !lenOk || !crcOk || (hasLen && expectedLen > MAX_PASSWORD_BYTES)) return true;

  uint8_t password[MAX_PASSWORD_BYTES];
  size_t len = 0;
  const Decoded decoded = !obfFits ? Decoded::TooLong
                          : obf[0] ? decodeBase64(obf, password, sizeof(password), len)
                                   : Decoded::Invalid;
  if (decoded == Decoded::TooLong) return true;
  if (decoded == Decoded::Ok) {
    xorWithMac(password, len, mac);
  } else {
    if (!plainFits) return true;
    len = strlen(plain);
    memcpy(password, plain, len);
  }
  if ((hasLen && len != expectedLen) || (hasCrc && crc32(reinterpret_cast<char*>(password), len) != expectedCrc)) {
    return true;
  }
  if (memchr(password, '\0', len)) return true;
  memcpy(out.ssid, ssid, sizeof(out.ssid));
  memcpy(out.password, password, len);
  out.password[len] = '\0';
  valid = true;
  return true;
}

}  // namespace

uint32_t crc32(const char* data, const size_t len) {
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

bool fromJson(const char* text, const uint8_t (&mac)[MAC_BYTES], List& list) {
  list = List{};
  small_json::Reader in(text, MAX_JSON_DEPTH);
  char key[24];
  if (!in.beginObject()) return false;
  while (in.nextMember(key, sizeof(key))) {
    if (strcmp(key, "lastConnectedSsid") == 0) {
      if (!readText(in, list.lastConnected, sizeof(list.lastConnected))) list.lastConnected[0] = '\0';
      continue;
    }
    if (strcmp(key, "credentials") != 0 || in.peek() != small_json::Type::Array) {
      if (strcmp(key, "credentials") == 0) list.count = 0;
      in.skipValue();
      continue;
    }
    // ArduinoJson keeps the last of repeated keys.
    list.count = 0;
    in.beginArray();
    while (in.nextElement()) {
      Entry e;
      bool valid = false;
      if (!readEntry(in, mac, e, valid)) break;
      if (valid && list.count < MAX_NETWORKS && find(list, e.ssid) < 0) list.entries[list.count++] = e;
    }
  }
  if (!in.finish()) {
    list = List{};
    return false;
  }
  return true;
}

size_t toJson(const List& list, const uint8_t (&mac)[MAC_BYTES], char* out, const size_t cap) {
  size_t n = small_json::appendf(out, cap, 0, "{\"lastConnectedSsid\":");
  if (n) n = small_json::appendString(out, cap, n, list.lastConnected);
  if (n) n = small_json::appendf(out, cap, n, ",\"credentials\":[");
  for (int i = 0; n && i < list.count && i < MAX_NETWORKS; i++) {
    const Entry& e = list.entries[i];
    const size_t len = strnlen(e.password, MAX_PASSWORD_BYTES);
    uint8_t bytes[MAX_PASSWORD_BYTES];
    memcpy(bytes, e.password, len);
    xorWithMac(bytes, len, mac);
    char obf[4 * ((MAX_PASSWORD_BYTES + 2) / 3) + 1];
    encodeBase64(bytes, len, obf);
    n = small_json::appendf(out, cap, n, "%s{\"ssid\":", i ? "," : "");
    if (n) n = small_json::appendString(out, cap, n, e.ssid);
    if (n) n = small_json::appendf(out, cap, n, ",\"password_obf\":\"%s\",\"password_len\":%u,\"password_crc32\":%lu}",
                                   obf, static_cast<unsigned>(len),
                                   static_cast<unsigned long>(crc32(e.password, len)));
  }
  if (n) n = small_json::appendf(out, cap, n, "]}");
  return n;
}

Copy classify(const shared_json_file::ReadResult read, const char* text, const bool parsed) {
  switch (read) {
    case shared_json_file::ReadResult::Missing:
      return Copy::Missing;
    case shared_json_file::ReadResult::Error:
      return Copy::Error;
    case shared_json_file::ReadResult::Loaded:
      break;
  }
  if (!text[0]) return Copy::Empty;
  return parsed ? Copy::Parsed : Copy::Broken;
}

Source chooseSource(const Copy main, const Copy tmp) {
  switch (main) {
    case Copy::Parsed:
      return Source::Main;
    case Copy::Broken:
    case Copy::Error:
      return Source::Unreadable;
    case Copy::Missing:
    case Copy::Empty:
      break;
  }
  switch (tmp) {
    case Copy::Parsed:
      return Source::Tmp;
    case Copy::Error:
      return Source::Unreadable;
    case Copy::Missing:
    case Copy::Empty:
    case Copy::Broken:
      break;
  }
  return Source::None;
}

int find(const List& list, const char* ssid) {
  for (int i = 0; i < list.count; i++) {
    if (strcmp(list.entries[i].ssid, ssid) == 0) return i;
  }
  return -1;
}

Upsert upsert(List& list, const char* ssid, const char* password) {
  if (!ssid || !ssid[0] || strlen(ssid) > MAX_SSID_BYTES || !password || strlen(password) > MAX_PASSWORD_BYTES) {
    return Upsert::Invalid;
  }
  int i = find(list, ssid);
  if (i < 0) {
    if (list.count >= MAX_NETWORKS) return Upsert::Full;
    i = list.count++;
    strcpy(list.entries[i].ssid, ssid);
  }
  strcpy(list.entries[i].password, password);
  return Upsert::Saved;
}

bool remove(List& list, const char* ssid) {
  const int i = find(list, ssid);
  if (i < 0) return false;
  for (int k = i; k + 1 < list.count; k++) list.entries[k] = list.entries[k + 1];
  list.count--;
  list.entries[list.count] = Entry{};
  if (strcmp(list.lastConnected, ssid) == 0) list.lastConnected[0] = '\0';
  return true;
}

bool setLastConnected(List& list, const char* ssid) {
  if (!ssid || strlen(ssid) > MAX_SSID_BYTES || strcmp(list.lastConnected, ssid) == 0) return false;
  strcpy(list.lastConnected, ssid);
  return true;
}

}  // namespace wifi_store
