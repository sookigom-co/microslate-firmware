// Host tests for the shared Wi-Fi list (/.config/wifi.json). Run with: sh test/run-host-tests.sh
#include <cstdio>
#include <cstring>
#include <string>

#include "wifi_store.h"

using shared_json_file::ReadResult;
using wifi_store::Copy;
using wifi_store::List;
using wifi_store::Source;
using wifi_store::Upsert;

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static const uint8_t MAC[wifi_store::MAC_BYTES] = {0x24, 0x0a, 0xc4, 0x12, 0x34, 0x56};
static const uint8_t OTHER_MAC[wifi_store::MAC_BYTES] = {0x24, 0x0a, 0xc4, 0x12, 0x34, 0x57};

// "hunter2" XORed with MAC, base64, length and CRC-32 (computed with Python's base64 and zlib).
#define HUNTER2 R"("password_obf":"TH+qZlEkFg==","password_len":7,"password_crc32":659029078)"
// 64 and 65 times 'a'.
#define OBF64 "RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulcw=="
#define OBF65 "RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U3RWulc1U="

static List parse(const std::string& json, bool* ok = nullptr, const uint8_t (&mac)[6] = MAC) {
  List list;
  const bool parsed = wifi_store::fromJson(json.c_str(), mac, list);
  if (ok) *ok = parsed;
  return list;
}

static std::string serialize(const List& list) {
  char out[wifi_store::MAX_FILE_BYTES];
  const size_t n = wifi_store::toJson(list, MAC, out, sizeof(out));
  return n ? std::string(out, n) : std::string();
}

// One credentials entry with `fields` after the SSID.
static List one(const std::string& fields, bool* ok = nullptr) {
  return parse(R"({"credentials":[{"ssid":"Net",)" + fields + "}]}", ok);
}

static void testCrossPointFile() {
  // As CrossPoint's serializeJson() writes it: raw 0x01 and 0xFF bytes, escaped quote, an open network.
  bool ok = false;
  const List list = parse("{\"lastConnectedSsid\":\"Home\",\"credentials\":[{\"ssid\":\"Home\"," HUNTER2 "},"
                          "{\"ssid\":\"Cafe\\\"\x01\xff\",\"password_obf\":\"\",\"password_len\":0,\"password_crc32\":0}]}",
                          &ok);
  CHECK(ok);
  CHECK(list.count == 2);
  CHECK(strcmp(list.lastConnected, "Home") == 0);
  CHECK(strcmp(list.entries[0].ssid, "Home") == 0 && strcmp(list.entries[0].password, "hunter2") == 0);
  CHECK(strcmp(list.entries[1].ssid, "Cafe\"\x01\xff") == 0 && list.entries[1].password[0] == '\0');
  // A missing or non-array "credentials" is an empty list, as in CrossPoint.
  CHECK(parse(R"({"lastConnectedSsid":"x"})", &ok).count == 0 && ok);
  CHECK(parse(R"({"credentials":{}})", &ok).count == 0 && ok);
}

static void testRoundTrip() {
  List list;
  CHECK(wifi_store::upsert(list, "Home", "hunter2") == Upsert::Saved);
  CHECK(wifi_store::upsert(list, "Open", "") == Upsert::Saved);
  CHECK(wifi_store::setLastConnected(list, "Home"));
  const std::string text = serialize(list);
  // CrossPoint's key order (WifiCredentialStore::toJson) and integer length and checksum.
  CHECK(text == "{\"lastConnectedSsid\":\"Home\",\"credentials\":[{\"ssid\":\"Home\"," HUNTER2 "},"
                "{\"ssid\":\"Open\",\"password_obf\":\"\",\"password_len\":0,\"password_crc32\":0}]}");
  const List back = parse(text);
  CHECK(back.count == 2 && strcmp(back.entries[0].password, "hunter2") == 0 && strcmp(back.lastConnected, "Home") == 0);
  CHECK(serialize(List{}) == R"({"lastConnectedSsid":"","credentials":[]})");

  List full;
  CHECK(wifi_store::upsert(full, "Max", std::string(64, 'a').c_str()) == Upsert::Saved);
  CHECK(serialize(full).find("\"password_obf\":\"" OBF64 "\",\"password_len\":64,\"password_crc32\":2310301013") !=
        std::string::npos);
}

static void testControlAndNonUtf8Ssids() {
  List list;
  const char ssid[] = "a\x01\x1f\t\"\\\x80\xfe";
  CHECK(wifi_store::upsert(list, ssid, "pw") == Upsert::Saved);
  const std::string text = serialize(list);
  CHECK(text.find(R"("ssid":"a\u0001\u001f\t\"\\)" "\x80\xfe\"") != std::string::npos);
  const List back = parse(text);
  CHECK(back.count == 1 && strcmp(back.entries[0].ssid, ssid) == 0 && strcmp(back.entries[0].password, "pw") == 0);
}

static void testDroppedEntries() {
  // Length or checksum that does not match the decoded password.
  CHECK(one(R"("password_obf":"TH+qZlEkFg==","password_len":6,"password_crc32":659029078)").count == 0);
  CHECK(one(R"("password_obf":"TH+qZlEkFg==","password_len":7,"password_crc32":659029079)").count == 0);
  // A different device's MAC decodes to other bytes.
  CHECK(parse(R"({"credentials":[{"ssid":"Net",)" HUNTER2 "}]}", nullptr, OTHER_MAC).count == 0);
  // Over 64 bytes, by the stored length, the decoded value or the plaintext.
  CHECK(one(R"("password_obf":"TH+qZlEkFg==","password_len":65)").count == 0);
  CHECK(one(R"("password_obf":")" OBF65 R"(")").count == 0);
  CHECK(one(R"("password":")" + std::string(65, 'p') + "\"").count == 0);
  CHECK(one(R"("password_obf":")" OBF64 R"(","password_len":64,"password_crc32":2310301013)").count == 1);
  // is<size_t>() / is<uint32_t>() refuse anything but an unsigned integer.
  const char* badNumbers[] = {"7.0", "7e0", "-7", "\"7\"", "true", "4294967296"};
  for (const char* v : badNumbers) {
    CHECK(one(std::string(R"("password_obf":"TH+qZlEkFg==","password_len":)") + v).count == 0);
    CHECK(one(std::string(R"("password_obf":"TH+qZlEkFg==","password_crc32":)") + v).count == 0);
  }
  // Null is the same as absent.
  CHECK(one(R"("password_obf":"TH+qZlEkFg==","password_len":null,"password_crc32":null)").count == 1);
  // A NUL byte in the password cannot be passed on as a C string.
  CHECK(one(R"("password_obf":"VAq1","password_len":3,"password_crc32":2360537320)").count == 0);
  // No SSID, an empty one, or one over 32 bytes.
  CHECK(parse(R"({"credentials":[{"password":"x"},{"ssid":""},{"ssid":")" + std::string(33, 's') + "\"}]}").count == 0);
  CHECK(parse(R"({"credentials":[{"ssid":")" + std::string(32, 's') + "\"}]}").count == 1);
  // Nested members a later CrossPoint may add are skipped.
  CHECK(one(R"("password":"p","meta":{"a":[{"b":1}]})").count == 1);
  // Not an object.
  CHECK(parse(R"({"credentials":[1,"x",null,{"ssid":"Net"}]})").count == 1);
}

static void testPlaintextFallback() {
  List list = one(R"("password":"plain")");
  CHECK(list.count == 1 && strcmp(list.entries[0].password, "plain") == 0);
  // An undecodable password_obf falls back too; length and checksum then apply to the plaintext.
  list = one(R"("password_obf":"!!!!","password":"plain","password_len":5)");
  CHECK(list.count == 1 && strcmp(list.entries[0].password, "plain") == 0);
  CHECK(one(R"("password_obf":"!!!!","password":"plain","password_len":4)").count == 0);
  CHECK(one(R"("password_obf":7,"password":"plain")").count == 1);
  // A decoded empty value is kept and the plaintext ignored (mbedtls takes blank input as empty).
  list = one(R"("password_obf":"  ","password":"plain")");
  CHECK(list.count == 1 && list.entries[0].password[0] == '\0');
}

static void testBase64Rules() {
  // mbedtls skips line ends and spaces before them; spaces inside a line and bad padding are invalid.
  CHECK(one(R"("password_obf":"TH+q\r\nZlEk\nFg==  ","password_len":7)").count == 1);
  CHECK(one(R"("password_obf":"TH+q ZlEkFg==","password_len":7)").count == 0);
  CHECK(one(R"("password_obf":"TH+qZlEkFg=","password_len":7)").count == 0);
  CHECK(one(R"("password_obf":"TH+qZlEkFg=A","password_len":7)").count == 0);
  CHECK(one(R"("password_obf":"TH+qZlEkFg","password_len":7)").count == 0);
}

static void testLimits() {
  std::string json = R"({"credentials":[)";
  for (int i = 0; i < 9; i++) json += std::string(i ? "," : "") + R"({"ssid":"N)" + std::to_string(i) + R"(","password":"p"})";
  json += "]}";
  List list = parse(json);
  CHECK(list.count == wifi_store::MAX_NETWORKS && strcmp(list.entries[7].ssid, "N7") == 0);
  CHECK(wifi_store::upsert(list, "N8", "p") == Upsert::Full);
  CHECK(wifi_store::upsert(list, "N3", "new") == Upsert::Saved && strcmp(list.entries[3].password, "new") == 0);
  CHECK(wifi_store::upsert(list, std::string(33, 's').c_str(), "p") == Upsert::Invalid);
  CHECK(wifi_store::upsert(list, "", "p") == Upsert::Invalid);
  CHECK(wifi_store::upsert(list, "N3", std::string(65, 'p').c_str()) == Upsert::Invalid);
  // Dropped entries do not count towards the eight.
  json = R"({"credentials":[{"ssid":""},)" + json.substr(16);
  CHECK(parse(json).count == wifi_store::MAX_NETWORKS);
  // A repeated SSID keeps the first; a repeated "credentials" key keeps the last, as ArduinoJson does.
  list = parse(R"({"credentials":[{"ssid":"A","password":"1"},{"ssid":"A","password":"2"}]})");
  CHECK(list.count == 1 && strcmp(list.entries[0].password, "1") == 0);
  list = parse(R"({"credentials":[{"ssid":"A"}],"credentials":[{"ssid":"B"}]})");
  CHECK(list.count == 1 && strcmp(list.entries[0].ssid, "B") == 0);
  list = parse(R"({"lastConnectedSsid":")" + std::string(33, 's') + "\"}");
  CHECK(list.lastConnected[0] == '\0');
}

static void testLargestFileFits() {
  // Every SSID byte escapes to \u00XX, and the password CRC-32 has ten digits.
  std::string password(64, '\x7f');
  for (char c = 'a'; wifi_store::crc32(password.c_str(), password.size()) < 1000000000U; c++) password[63] = c;
  List list;
  for (int i = 0; i < wifi_store::MAX_NETWORKS; i++) {
    std::string ssid(32, '\x01');
    ssid[31] = static_cast<char>(0x0e + i);
    CHECK(wifi_store::upsert(list, ssid.c_str(), password.c_str()) == Upsert::Saved);
  }
  CHECK(wifi_store::setLastConnected(list, list.entries[7].ssid));
  const std::string text = serialize(list);
  CHECK(text.size() == 3080 && text.size() < wifi_store::MAX_FILE_BYTES);
  printf("largest wifi.json: %zu bytes (buffer %zu)\n", text.size(), wifi_store::MAX_FILE_BYTES);
  const List back = parse(text);
  CHECK(back.count == wifi_store::MAX_NETWORKS && strcmp(back.entries[7].ssid, list.entries[7].ssid) == 0);
}

static void testEdits() {
  List list;
  wifi_store::upsert(list, "A", "1");
  wifi_store::upsert(list, "B", "2");
  wifi_store::upsert(list, "C", "3");
  CHECK(wifi_store::setLastConnected(list, "B"));
  CHECK(!wifi_store::setLastConnected(list, "B"));
  CHECK(wifi_store::remove(list, "B"));
  CHECK(!wifi_store::remove(list, "B"));
  CHECK(list.count == 2 && strcmp(list.entries[1].ssid, "C") == 0 && list.lastConnected[0] == '\0');
  CHECK(wifi_store::find(list, "C") == 1 && wifi_store::find(list, "Z") < 0);
}

static void testRejectedFiles() {
  bool ok = true;
  const char* bad[] = {"", "[]", "7", R"({"credentials":[)", R"({"credentials":[{"ssid":"A",}]})",
                       R"({"credentials":[]} x)"};
  for (const char* text : bad) {
    const List list = parse(text, &ok);
    CHECK(!ok && list.count == 0);
  }
}

static void testTmpRecovery() {
  CHECK(wifi_store::classify(ReadResult::Missing, "", false) == Copy::Missing);
  CHECK(wifi_store::classify(ReadResult::Error, "", false) == Copy::Error);
  CHECK(wifi_store::classify(ReadResult::Loaded, "", false) == Copy::Empty);
  CHECK(wifi_store::classify(ReadResult::Loaded, "{}", true) == Copy::Parsed);
  CHECK(wifi_store::classify(ReadResult::Loaded, "{", false) == Copy::Broken);

  const Copy all[] = {Copy::Missing, Copy::Empty, Copy::Parsed, Copy::Broken, Copy::Error};
  for (const Copy tmp : all) {
    CHECK(wifi_store::chooseSource(Copy::Parsed, tmp) == Source::Main);
    CHECK(wifi_store::chooseSource(Copy::Broken, tmp) == Source::Unreadable);
    CHECK(wifi_store::chooseSource(Copy::Error, tmp) == Source::Unreadable);
  }
  // Cut between removing wifi.json and renaming the .tmp, or CrossPoint left it empty.
  for (const Copy main : {Copy::Missing, Copy::Empty}) {
    CHECK(wifi_store::chooseSource(main, Copy::Parsed) == Source::Tmp);
    CHECK(wifi_store::chooseSource(main, Copy::Error) == Source::Unreadable);
    CHECK(wifi_store::chooseSource(main, Copy::Missing) == Source::None);
    CHECK(wifi_store::chooseSource(main, Copy::Empty) == Source::None);
    CHECK(wifi_store::chooseSource(main, Copy::Broken) == Source::None);
  }
}

int main() {
  testCrossPointFile();
  testRoundTrip();
  testControlAndNonUtf8Ssids();
  testDroppedEntries();
  testPlaintextFallback();
  testBase64Rules();
  testLimits();
  testLargestFileFits();
  testEdits();
  testRejectedFiles();
  testTmpRecovery();
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
