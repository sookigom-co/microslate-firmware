// Host tests for the shared Bluetooth list and its JSON reader. Run with: sh test/run-host-tests.sh
#include <cstdio>
#include <cstring>
#include <string>

#include "bluetooth_device_list.h"
#include "small_json.h"

using bluetooth_device_list::BootAction;
using bluetooth_device_list::Device;
using bluetooth_device_list::FileState;
using bluetooth_device_list::List;

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                      \
  do {                                                                                \
    g_checks++;                                                                       \
    if (!(c)) { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); }       \
  } while (0)

static List parse(const char* json, bool* ok = nullptr) {
  List list;
  const bool parsed = bluetooth_device_list::fromJson(json, list);
  if (ok) *ok = parsed;
  return list;
}

static Device device(const char* addr, const char* name, const uint8_t addrType) {
  Device d;
  CHECK(bluetooth_device_list::setDevice(d, addr, name, addrType));
  return d;
}

static std::string serialize(const List& list) {
  char out[bluetooth_device_list::MAX_FILE_BYTES];
  const size_t n = bluetooth_device_list::toJson(list, out, sizeof(out));
  return n ? std::string(out, n) : std::string();
}

static void testRoundTrip() {
  List list;
  list.devices[0] = device("aa:bb:cc:dd:ee:01", "Remote", 1);
  list.devices[1] = device("aa:bb:cc:dd:ee:02", "", 0);
  list.count = 2;
  const std::string text = serialize(list);
  // ArduinoJson's serializeJson() output in CrossPoint's key order.
  CHECK(text == R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"Remote","addrType":1},)"
                R"({"addr":"aa:bb:cc:dd:ee:02","name":"","addrType":0}]})");
  const List back = parse(text.c_str());
  CHECK(back.count == 2);
  CHECK(bluetooth_device_list::sameAddresses(list, back));
  CHECK(strcmp(back.devices[0].name, "Remote") == 0);
  CHECK(serialize(List{}) == R"({"devices":[]})");
}

static void testEscapedNames() {
  List list;
  list.devices[0] = device("aa:bb:cc:dd:ee:01", "a\"b\\c\n\x01키", 0);
  list.count = 1;
  const std::string text = serialize(list);
  CHECK(text.find(R"("name":"a\"b\\c\n\u0001키")") != std::string::npos);
  const List back = parse(text.c_str());
  CHECK(back.count == 1 && strcmp(back.devices[0].name, "a\"b\\c\n\x01키") == 0);

  const List u = parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"\u0041\u00e9\uac00\ud83d\ude00","addrType":0}]})");
  CHECK(u.count == 1 && strcmp(u.devices[0].name, "A\xc3\xa9\xea\xb0\x80\xf0\x9f\x98\x80") == 0);
}

static void testFullListFits() {
  List list;
  char addr[18];
  for (int i = 0; i < 4; i++) {
    snprintf(addr, sizeof(addr), "aa:bb:cc:dd:ee:%02x", i);
    // 31 control bytes: each is written as \u00XX, the longest a name can get.
    list.devices[i] = device(addr, "\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01"
                                   "\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01", 3);
  }
  list.count = 4;
  const std::string text = serialize(list);
  CHECK(!text.empty());
  CHECK(text.size() < bluetooth_device_list::MAX_FILE_BYTES);
  CHECK(parse(text.c_str()).count == 4);

  char tiny[32];
  CHECK(bluetooth_device_list::toJson(list, tiny, sizeof(tiny)) == 0);
}

// CrossPoint's file read as CrossPoint reads it: whitespace, unknown fields and their nesting are fine.
static void testCrossPointLayouts() {
  const List list = parse(R"(  {
    "version": 2, "extra": {"a": [1, 2]},
    "devices": [
      { "name": "BBQ10 BLE", "addrType": 1, "addr": "C4:82:30:A6:95:16", "note": null }
    ]
  }  )");
  CHECK(list.count == 1);
  CHECK(strcmp(list.devices[0].addr, "C4:82:30:A6:95:16") == 0);
  CHECK(list.devices[0].addrType == 1);
  CHECK(strcmp(list.devices[0].name, "BBQ10 BLE") == 0);

  const List noName = parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","addrType":0,"name":7}]})");
  CHECK(noName.count == 1 && noName.devices[0].name[0] == '\0');
}

static void testRejectedFiles() {
  bool ok = true;
  parse(R"({"other":1})", &ok);
  CHECK(!ok);
  parse(R"({"devices":{}})", &ok);
  CHECK(!ok);
  parse(R"([{"devices":[]}])", &ok);
  CHECK(!ok);
  parse("", &ok);
  CHECK(!ok);
  parse(R"({"devices":[]} x)", &ok);
  CHECK(!ok);
  parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"cut","addrType":0})", &ok);
  CHECK(!ok);
  parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"x","addrType":0},]})", &ok);
  CHECK(!ok);
  parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"x","addrType":0,"deep":[[1]]}]})", &ok);
  CHECK(!ok);
  parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"\ud800","addrType":0}]})", &ok);
  CHECK(!ok);
  const List broken = parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"x","addrType":0}], bad})", &ok);
  CHECK(!ok && broken.count == 0);
}

static void testSkippedEntries() {
  const List list = parse(R"({"devices":[
    "not an object", 5, null,
    {"addr":"aa:bb:cc:dd:ee:0","name":"short","addrType":0},
    {"addr":"aa-bb-cc-dd-ee-01","name":"dashes","addrType":0},
    {"addr":"aa:bb:cc:dd:ee:0g","name":"not hex","addrType":0},
    {"addr":"aa:bb:cc:dd:ee:011","name":"long","addrType":0},
    {"addr":"aa:bb:cc:dd:ee:01","name":"no type"},
    {"addr":"aa:bb:cc:dd:ee:02","name":"bad type","addrType":4},
    {"addr":"aa:bb:cc:dd:ee:02","name":"negative","addrType":-1},
    {"addr":"aa:bb:cc:dd:ee:02","name":"fraction","addrType":1.5},
    {"addr":"aa:bb:cc:dd:ee:02","name":"string type","addrType":"1"},
    {"addr":11,"name":"number address","addrType":1},
    {"addr":"aa:bb:cc:dd:ee:03","name":"ok","addrType":1},
    {"addr":"AA:BB:CC:DD:EE:03","name":"duplicate","addrType":0}
  ]})");
  CHECK(list.count == 1);
  CHECK(strcmp(list.devices[0].name, "ok") == 0);
  CHECK(list.devices[0].addrType == 1);
}

static void testLimits() {
  const List list = parse(R"({"devices":[
    {"addr":"aa:bb:cc:dd:ee:01","name":"1","addrType":0},
    {"addr":"aa:bb:cc:dd:ee:02","name":"2","addrType":0},
    {"addr":"aa:bb:cc:dd:ee:03","name":"3","addrType":0},
    {"addr":"aa:bb:cc:dd:ee:04","name":"4","addrType":0},
    {"addr":"aa:bb:cc:dd:ee:05","name":"5","addrType":0}
  ]})");
  CHECK(list.count == 4);
  CHECK(strcmp(list.devices[3].name, "4") == 0);

  // 10 three-byte syllables fit in 31 bytes, the 11th does not.
  const List names = parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"가나다라마바사아자차카","addrType":0}]})");
  CHECK(names.count == 1);
  CHECK(strcmp(names.devices[0].name, "가나다라마바사아자차") == 0);

  Device d;
  CHECK(!bluetooth_device_list::setDevice(d, "aa:bb:cc:dd:ee", "x", 0));
  CHECK(!bluetooth_device_list::setDevice(d, "aa:bb:cc:dd:ee:01", "x", 4));
  CHECK(!bluetooth_device_list::setDevice(d, nullptr, "x", 0));
  CHECK(bluetooth_device_list::setDevice(d, "aa:bb:cc:dd:ee:01", nullptr, 0));
  CHECK(d.name[0] == '\0');
}

static void testSameAddresses() {
  List a;
  a.devices[0] = device("aa:bb:cc:dd:ee:01", "a", 0);
  a.devices[1] = device("aa:bb:cc:dd:ee:02", "b", 1);
  a.count = 2;
  CHECK(bluetooth_device_list::find(a, "AA:BB:CC:DD:EE:02") == 1);
  CHECK(bluetooth_device_list::find(a, "aa:bb:cc:dd:ee:03") == -1);
  List b = a;
  strcpy(b.devices[0].name, "renamed");
  strcpy(b.devices[1].addr, "AA:BB:CC:DD:EE:02");
  CHECK(bluetooth_device_list::sameAddresses(a, b));
  b.devices[1].addrType = 0;
  CHECK(!bluetooth_device_list::sameAddresses(a, b));
  b = a;
  b.devices[0] = a.devices[1];
  b.devices[1] = a.devices[0];
  CHECK(!bluetooth_device_list::sameAddresses(a, b));
  b = a;
  b.count = 1;
  CHECK(!bluetooth_device_list::sameAddresses(a, b));
}

// Rule 1: an unreadable file or no card changes nothing.
static void testBootRuleUnreadable() {
  List stored;
  stored.devices[0] = device("aa:bb:cc:dd:ee:01", "kb", 1);
  stored.count = 1;
  CHECK(bluetooth_device_list::bootAction(FileState::Unreadable, List{}, true, stored) == BootAction::Keep);
  CHECK(bluetooth_device_list::bootAction(FileState::Unreadable, List{}, false, List{}) == BootAction::Keep);
}

// Rule 2: a missing file is written from the stored keyboards, unless they could not be read.
static void testBootRuleMissing() {
  List stored;
  stored.devices[0] = device("aa:bb:cc:dd:ee:01", "kb", 1);
  stored.count = 1;
  CHECK(bluetooth_device_list::bootAction(FileState::Missing, List{}, true, stored) == BootAction::WriteFile);
  CHECK(bluetooth_device_list::bootAction(FileState::Missing, List{}, true, List{}) == BootAction::WriteFile);
  CHECK(bluetooth_device_list::bootAction(FileState::Missing, List{}, false, List{}) == BootAction::Keep);
}

// Rule 3: the file wins when its addresses differ; names alone do not count.
static void testBootRuleDiffers() {
  List stored;
  stored.devices[0] = device("aa:bb:cc:dd:ee:01", "kb", 1);
  stored.devices[1] = device("aa:bb:cc:dd:ee:02", "remote", 0);
  stored.count = 2;
  List file = stored;
  strcpy(file.devices[0].name, "other name");
  strcpy(file.devices[1].addr, "AA:BB:CC:DD:EE:02");
  CHECK(bluetooth_device_list::bootAction(FileState::Loaded, file, true, stored) == BootAction::Keep);
  file.count = 1;
  CHECK(bluetooth_device_list::bootAction(FileState::Loaded, file, true, stored) == BootAction::TakeFile);
  CHECK(bluetooth_device_list::bootAction(FileState::Loaded, List{}, true, stored) == BootAction::TakeFile);
  file = stored;
  file.devices[0].addrType = 0;
  CHECK(bluetooth_device_list::bootAction(FileState::Loaded, file, true, stored) == BootAction::TakeFile);
  file = stored;
  file.devices[0] = stored.devices[1];
  file.devices[1] = stored.devices[0];
  CHECK(bluetooth_device_list::bootAction(FileState::Loaded, file, true, stored) == BootAction::TakeFile);
  CHECK(bluetooth_device_list::bootAction(FileState::Loaded, List{}, true, List{}) == BootAction::Keep);
}

static void testReader() {
  {
    small_json::Reader in(R"({"s":"x","n":-12.5e1,"i":3,"t":true,"f":false,"z":null,"a":[],"o":{}})", 2);
    char key[8], s[4];
    double n = 0;
    bool integral = true;
    CHECK(in.beginObject());
    CHECK(in.nextMember(key, sizeof(key)) && strcmp(key, "s") == 0 && in.readString(s, sizeof(s)));
    CHECK(in.nextMember(key, sizeof(key)) && in.readNumber(n, &integral) && n == -125 && !integral);
    CHECK(in.nextMember(key, sizeof(key)) && in.readNumber(n, &integral) && n == 3 && integral);
    int skipped = 0;
    while (in.nextMember(key, sizeof(key))) skipped += in.skipValue();
    CHECK(skipped == 5);
    CHECK(in.finish());
  }
  {
    small_json::Reader in(R"("abcdef")", 1);
    char s[4];
    bool cut = false;
    CHECK(in.readString(s, sizeof(s), &cut) && cut && strcmp(s, "abc") == 0);
    CHECK(in.finish());
  }
  const char* bad[] = {"01", "1.", "-", "1e", "tru", "\"ab", "\"\\x\"", "\"\\u12\"", "{\"a\" 1}", "[1 2]", "{,}"};
  for (const char* text : bad) {
    small_json::Reader in(text, 2);
    CHECK(!(in.skipValue() && in.finish()));
  }
  {
    // CrossPoint's ArduinoJson leaves control bytes other than \b \f \n \r \t unescaped.
    small_json::Reader in("\"a\x01\x1f\tb\"", 1);
    char s[8];
    CHECK(in.readString(s, sizeof(s)) && strcmp(s, "a\x01\x1f\tb") == 0 && in.finish());
  }
  const List raw = parse("{\"devices\":[{\"addr\":\"aa:bb:cc:dd:ee:01\",\"name\":\"k\x01\x7f\",\"addrType\":0}]}");
  CHECK(raw.count == 1 && strcmp(raw.devices[0].name, "k\x01\x7f") == 0);
  small_json::Reader deep("[[[]]]", 2);
  CHECK(!deep.skipValue());
}

int main() {
  testRoundTrip();
  testEscapedNames();
  testFullListFits();
  testCrossPointLayouts();
  testRejectedFiles();
  testSkippedEntries();
  testLimits();
  testSameAddresses();
  testBootRuleUnreadable();
  testBootRuleMissing();
  testBootRuleDiffers();
  testReader();
  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
