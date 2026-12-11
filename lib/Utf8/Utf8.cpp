#include "Utf8.h"

int utf8CodepointLen(const unsigned char c) {
  if (c < 0x80) return 1;          // 0xxxxxxx
  if ((c >> 5) == 0x6) return 2;   // 110xxxxx
  if ((c >> 4) == 0xE) return 3;   // 1110xxxx
  if ((c >> 3) == 0x1E) return 4;  // 11110xxx
  return 1;                        // fallback for invalid
}

uint32_t utf8NextCodepoint(const unsigned char** string) {
  if (**string == 0) {
    return 0;
  }

  int bytes = utf8CodepointLen(**string);
  const uint8_t* chr = *string;
  // A character cut short by the terminating zero is read as its lead byte alone.
  for (int i = 1; i < bytes; i++) {
    if (chr[i] == 0) {
      bytes = 1;
      break;
    }
  }
  *string += bytes;

  if (bytes == 1) {
    return chr[0];
  }

  uint32_t cp = chr[0] & ((1 << (7 - bytes)) - 1);  // mask header bits

  for (int i = 1; i < bytes; i++) {
    cp = (cp << 6) | (chr[i] & 0x3F);
  }

  return cp ? cp : REPLACEMENT_GLYPH;  // an overlong zero must not end the string
}

size_t utf8CompleteLen(const char* s, const size_t len) {
  size_t k = len;
  while (k > 0 && len - k < 3 && (static_cast<unsigned char>(s[k - 1]) & 0xC0) == 0x80) --k;
  if (k == 0) return len;
  const unsigned char lead = static_cast<unsigned char>(s[k - 1]);
  if (lead < 0xC0) return len;
  return k - 1 + utf8CodepointLen(lead) > len ? k - 1 : len;
}

size_t utf8PrevCharStart(const char* s, size_t len) {
  while (len > 0) {
    --len;
    if ((static_cast<unsigned char>(s[len]) & 0xC0) != 0x80) break;
  }
  return len;
}

size_t utf8RemoveLastChar(std::string& str) {
  if (str.empty()) return 0;
  size_t pos = str.size() - 1;
  while (pos > 0 && (static_cast<unsigned char>(str[pos]) & 0xC0) == 0x80) {
    --pos;
  }
  str.resize(pos);
  return pos;
}

// Truncate string by removing N UTF-8 characters from the end
void utf8TruncateChars(std::string& str, const size_t numChars) {
  for (size_t i = 0; i < numChars && !str.empty(); ++i) {
    utf8RemoveLastChar(str);
  }
}
