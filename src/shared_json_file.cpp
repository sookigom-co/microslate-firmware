#include "shared_json_file.h"

#include <SDCardManager.h>
#include <cJSON.h>

#include <cstdint>
#include <cstring>

namespace shared_json_file {

namespace {

constexpr char CONFIG_DIR[] = "/.config";

// False when arrays or objects nest deeper than `maxDepth` outside string literals.
bool nestingWithinLimit(const char* text, const int maxDepth) {
  int depth = 0;
  bool inString = false;
  for (const char* p = text; *p; p++) {
    if (inString) {
      if (*p == '\\' && p[1]) p++;
      else if (*p == '"') inString = false;
    } else if (*p == '"') {
      inString = true;
    } else if (*p == '[' || *p == '{') {
      if (++depth > maxDepth) return false;
    } else if (*p == ']' || *p == '}') {
      if (--depth < 0) return false;
    }
  }
  return true;
}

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

cJSON* parseObject(const char* text, const int maxDepth) {
  if (!nestingWithinLimit(text, maxDepth)) return nullptr;
  cJSON* root = cJSON_Parse(text);
  if (cJSON_IsObject(root)) return root;
  cJSON_Delete(root);
  return nullptr;
}

bool writeReplacing(const char* path, const char* tmpPath, const char* text) {
  if (!SdMan.exists(CONFIG_DIR) && !SdMan.mkdir(CONFIG_DIR)) return false;
  // remove() needs the same write access; check it before the .tmp is truncated.
  if (SdMan.exists(path)) {
    auto existing = SdMan.open(path, O_WRONLY);
    if (!existing.isOpen()) return false;
    existing.close();
  }
  auto file = SdMan.open(tmpPath, O_WRONLY | O_CREAT | O_TRUNC);
  if (!file.isOpen()) return false;
  const size_t len = strlen(text);
  const bool written = file.write(text, len) == len;
  if (!file.close() || !written) {
    SdMan.remove(tmpPath);
    return false;
  }
  if (SdMan.exists(path) && !SdMan.remove(path)) return false;
  return SdMan.rename(tmpPath, path);
}

}  // namespace shared_json_file
