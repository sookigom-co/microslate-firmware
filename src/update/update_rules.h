#pragma once
// Pure rules for reader releases (no Arduino, host-tested in test/update): release tags as numbers, and which
// reader releases can drive the newer Sticky's SSD2677 screen.

#include <cstdint>

namespace updrules {

// "v3.0.6", "3.0.6" or "v2.0.0-ms3" as one comparable number (major, minor, patch, then the -msN build of a
// reader release); 0 when the text is not a version.
long long tagNumber(const char* tag);

// The newer Sticky's SSD2677 screen needs a reader built on a FreeInk with its driver: CrossPoint or CrossInk
// v2.0.0-ms1 or later. Any release fits the older screen (ssd2677 false). An unknown reader or tag does not fit.
bool readerFitsScreen(const char* id, const char* tag, bool ssd2677);

}  // namespace updrules
