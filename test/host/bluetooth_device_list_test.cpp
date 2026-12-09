// Host test for the shared device list; build: cc -c $IDF/components/json/cJSON/cJSON.c && c++ -std=c++17 -I src -I $IDF/components/json/cJSON test/host/bluetooth_device_list_test.cpp src/bluetooth_device_list.cpp cJSON.o
#include <cJSON.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "bluetooth_device_list.h"

using bluetooth_device_list::Device;
using bluetooth_device_list::List;

static int failures = 0;

static void check(const bool ok, const char* what) {
  if (ok) return;
  std::printf("FAIL: %s\n", what);
  failures++;
}

static List parse(const char* json, bool* ok = nullptr) {
  cJSON* doc = cJSON_Parse(json);
  check(doc != nullptr, "test JSON parses");
  List list;
  const bool parsed = bluetooth_device_list::fromJson(doc, list);
  if (ok) *ok = parsed;
  cJSON_Delete(doc);
  return list;
}

static Device device(const char* addr, const char* name, const uint8_t addrType) {
  Device d;
  check(bluetooth_device_list::setDevice(d, addr, name, addrType), "test device is valid");
  return d;
}

static std::string serialize(const List& list) {
  cJSON* doc = bluetooth_device_list::toJson(list);
  check(doc != nullptr, "toJson builds a document");
  char* text = cJSON_PrintUnformatted(doc);
  std::string out = text ? text : "";
  cJSON_free(text);
  cJSON_Delete(doc);
  return out;
}

int main() {
  // Round trip, in CrossPoint's key order.
  {
    List list;
    list.devices[0] = device("aa:bb:cc:dd:ee:01", "Remote", 1);
    list.devices[1] = device("aa:bb:cc:dd:ee:02", "", 0);
    list.count = 2;
    const std::string text = serialize(list);
    check(text == R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"Remote","addrType":1},)"
                  R"({"addr":"aa:bb:cc:dd:ee:02","name":"","addrType":0}]})",
          "serialized text matches CrossPoint's layout");
    const List back = parse(text.c_str());
    check(bluetooth_device_list::sameAddresses(list, back), "round trip keeps addresses");
    check(strcmp(back.devices[0].name, "Remote") == 0, "round trip keeps names");
  }

  // An empty list is an empty array.
  check(serialize(List{}) == R"({"devices":[]})", "empty list serializes to an empty array");

  // No "devices" array: not a device list.
  {
    bool ok = true;
    parse(R"({"other":1})", &ok);
    check(!ok, "a document without devices is rejected");
  }

  // Invalid and repeated entries are skipped.
  {
    const List list = parse(R"({"devices":[
      {"addr":"aa:bb:cc:dd:ee:0","name":"short","addrType":0},
      {"addr":"aa-bb-cc-dd-ee-01","name":"dashes","addrType":0},
      {"addr":"aa:bb:cc:dd:ee:0g","name":"not hex","addrType":0},
      {"addr":"aa:bb:cc:dd:ee:01","name":"no type"},
      {"addr":"aa:bb:cc:dd:ee:02","name":"bad type","addrType":4},
      {"addr":"aa:bb:cc:dd:ee:02","name":"fraction","addrType":1.5},
      {"addr":"aa:bb:cc:dd:ee:03","name":"ok","addrType":1},
      {"addr":"AA:BB:CC:DD:EE:03","name":"duplicate","addrType":0}
    ]})");
    check(list.count == 1, "one valid entry survives");
    check(strcmp(list.devices[0].name, "ok") == 0, "the valid entry is kept");
    check(list.devices[0].addrType == 1, "the valid entry keeps its address type");
  }

  // At most four devices.
  {
    const List list = parse(R"({"devices":[
      {"addr":"aa:bb:cc:dd:ee:01","name":"1","addrType":0},
      {"addr":"aa:bb:cc:dd:ee:02","name":"2","addrType":0},
      {"addr":"aa:bb:cc:dd:ee:03","name":"3","addrType":0},
      {"addr":"aa:bb:cc:dd:ee:04","name":"4","addrType":0},
      {"addr":"aa:bb:cc:dd:ee:05","name":"5","addrType":0}
    ]})");
    check(list.count == 4, "the fifth device is dropped");
    check(strcmp(list.devices[3].name, "4") == 0, "the fourth device is kept");
  }

  // A long name is cut at a character boundary: 10 three-byte syllables fit, the 11th does not.
  {
    const List list = parse(R"({"devices":[{"addr":"aa:bb:cc:dd:ee:01","name":"가나다라마바사아자차카","addrType":0}]})");
    check(list.count == 1, "long name entry is kept");
    check(strcmp(list.devices[0].name, "가나다라마바사아자차") == 0, "long name is cut at a character boundary");
  }

  // setDevice rejects what fromJson rejects.
  {
    Device d;
    check(!bluetooth_device_list::setDevice(d, "aa:bb:cc:dd:ee", "x", 0), "short address is rejected");
    check(!bluetooth_device_list::setDevice(d, "aa:bb:cc:dd:ee:01", "x", 4), "address type 4 is rejected");
    check(bluetooth_device_list::setDevice(d, "aa:bb:cc:dd:ee:01", nullptr, 0), "a missing name is empty");
    check(d.name[0] == '\0', "missing name stored as empty");
  }

  // addMissing keeps order and the limit; find ignores case.
  {
    List into;
    into.devices[0] = device("aa:bb:cc:dd:ee:01", "a", 0);
    into.devices[1] = device("aa:bb:cc:dd:ee:02", "b", 0);
    into.devices[2] = device("aa:bb:cc:dd:ee:03", "c", 0);
    into.count = 3;
    List from;
    from.devices[0] = device("AA:BB:CC:DD:EE:02", "b again", 0);
    from.devices[1] = device("aa:bb:cc:dd:ee:04", "d", 1);
    from.devices[2] = device("aa:bb:cc:dd:ee:05", "e", 0);
    from.count = 3;
    check(bluetooth_device_list::addMissing(into, from), "a missing device is added");
    check(into.count == 4, "the list fills up to four");
    check(strcmp(into.devices[1].name, "b") == 0, "a known device keeps its entry");
    check(strcmp(into.devices[3].name, "d") == 0, "the first missing device is appended");
    check(!bluetooth_device_list::addMissing(into, from), "a full list takes nothing more");
    check(bluetooth_device_list::find(into, "AA:BB:CC:DD:EE:04") == 3, "find ignores case");
  }

  // sameAddresses ignores names, compares order, count and address type.
  {
    List a;
    a.devices[0] = device("aa:bb:cc:dd:ee:01", "a", 0);
    a.devices[1] = device("aa:bb:cc:dd:ee:02", "b", 1);
    a.count = 2;
    List b = a;
    strcpy(b.devices[0].name, "renamed");
    strcpy(b.devices[1].addr, "AA:BB:CC:DD:EE:02");
    check(bluetooth_device_list::sameAddresses(a, b), "names and case do not matter");
    b.devices[1].addrType = 0;
    check(!bluetooth_device_list::sameAddresses(a, b), "a different address type matters");
    b = a;
    b.devices[0] = a.devices[1];
    b.devices[1] = a.devices[0];
    check(!bluetooth_device_list::sameAddresses(a, b), "order matters");
    b = a;
    b.count = 1;
    check(!bluetooth_device_list::sameAddresses(a, b), "count matters");
  }

  if (failures == 0) std::printf("all passed\n");
  return failures == 0 ? 0 : 1;
}
