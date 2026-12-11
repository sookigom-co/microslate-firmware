#include "shared_json_file.h"

#include <SDCardManager.h>

#include <cstdint>

#include "sd_safe.h"

namespace shared_json_file {

namespace {

constexpr char CONFIG_DIR[] = "/.config";

}  // namespace

ReadResult read(const char* path, char* buf, const size_t cap) {
  // exists() is also false when the card fails to wake from sleep().
  if (!SdMan.exists(path)) return SdMan.ready() ? ReadResult::Missing : ReadResult::Error;
  auto file = SdMan.open(path, O_RDONLY);
  if (!file.isOpen()) return ReadResult::Error;
  const uint64_t size = file.fileSize();
  int n = 0;
  if (size >= cap) n = -1;
  else if (size > 0) n = file.read(buf, static_cast<size_t>(size));
  file.close();
  if (n < 0 || static_cast<uint64_t>(n) != size) return ReadResult::Error;
  buf[n] = '\0';
  return ReadResult::Loaded;
}

bool write(const char* path, const char* text, const size_t len) {
  if (!SdMan.exists(CONFIG_DIR) && !SdMan.mkdir(CONFIG_DIR)) return false;
  return sdWriteSafely(path, text, len);
}

}  // namespace shared_json_file
