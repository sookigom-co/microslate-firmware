#pragma once

#include <cstddef>

struct cJSON;

// Whole-file access for the JSON files under /.config that CrossPoint reads and writes too.
namespace shared_json_file {

enum class ReadResult { Loaded, Missing, Error };

// Reads the whole file into `buf` (NUL-terminated, "" for 0 bytes); Error when too large or unreadable.
ReadResult read(const char* path, char* buf, size_t cap);
// The parsed document, or nullptr unless `text` is a JSON object nested at most `maxDepth` deep.
cJSON* parseObject(const char* text, int maxDepth);
// Same order as CrossPoint: write `tmpPath`, delete the old file, rename. Creates /.config when needed.
bool writeReplacing(const char* path, const char* tmpPath, const char* text);

}  // namespace shared_json_file
