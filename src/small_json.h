#pragma once

#include <cstddef>

// JSON for the small files shared with CrossPoint: read in place and written into a fixed buffer, no heap.
namespace small_json {

enum class Type { String, Number, Object, Array, Literal, Invalid };

// Pull reader over a NUL-terminated text. After the first syntax error every call fails and ok() is false.
class Reader {
 public:
  static constexpr int MAX_DEPTH = 8;

  Reader(const char* text, int maxDepth);

  Type peek();
  bool beginObject();
  // Next member name into `key` (cut at keyCap - 1); false at the closing brace or on an error.
  bool nextMember(char* key, size_t keyCap);
  bool beginArray();
  // True when another element follows; false at the closing bracket or on an error.
  bool nextElement();
  // The string value, cut at outCap - 1 bytes; `cut` tells whether it was.
  bool readString(char* out, size_t outCap, bool* cut = nullptr);
  // A number; `integral` is false when it has a fraction or an exponent.
  bool readNumber(double& out, bool* integral = nullptr);
  bool skipValue();
  // Consumes a null and returns true; any other value stays unread.
  bool readNull();
  // True when only whitespace follows the value read last.
  bool finish();
  bool ok() const { return !failed_; }

 private:
  bool fail();
  void skipSpace();
  bool expectLiteral(const char* word);
  bool readHex4(unsigned& out);
  bool nextItem(char close);

  const char* p_;
  int maxDepth_;
  int depth_ = 0;
  bool first_[MAX_DEPTH] = {};
  bool failed_ = false;
};

// Appends `value` as a quoted JSON string at out[pos]; returns the new length, or 0 when it does not fit.
size_t appendString(char* out, size_t cap, size_t pos, const char* value);
// Appends printf-formatted text at out[pos]; returns the new length, or 0 when it does not fit.
size_t appendf(char* out, size_t cap, size_t pos, const char* fmt, ...) __attribute__((format(printf, 4, 5)));

}  // namespace small_json
