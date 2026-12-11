#pragma once

#include <cstddef>

// Whole-file access for the JSON files under /.config that CrossPoint reads and writes too.
namespace shared_json_file {

enum class ReadResult { Loaded, Missing, Error };

// Reads the whole file into `buf` (NUL-terminated); Error when it is too large, unreadable, or the card is silent.
ReadResult read(const char* path, char* buf, size_t cap);
// Replaces the file through path.tmp (sdWriteSafely), creating /.config when needed.
bool write(const char* path, const char* text, size_t len);

}  // namespace shared_json_file
