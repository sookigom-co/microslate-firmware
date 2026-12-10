#include "small_json.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace small_json {

Reader::Reader(const char* text, const int maxDepth)
    : p_(text ? text : ""), maxDepth_(maxDepth < 1 ? 1 : maxDepth > MAX_DEPTH ? MAX_DEPTH : maxDepth) {}

bool Reader::fail() {
  failed_ = true;
  return false;
}

void Reader::skipSpace() {
  while (*p_ == ' ' || *p_ == '\t' || *p_ == '\n' || *p_ == '\r') p_++;
}

Type Reader::peek() {
  if (failed_) return Type::Invalid;
  skipSpace();
  const char c = *p_;
  if (c == '"') return Type::String;
  if (c == '{') return Type::Object;
  if (c == '[') return Type::Array;
  if (c == '-' || (c >= '0' && c <= '9')) return Type::Number;
  if (c == 't' || c == 'f' || c == 'n') return Type::Literal;
  return Type::Invalid;
}

bool Reader::beginObject() {
  if (peek() != Type::Object || depth_ >= maxDepth_) return fail();
  p_++;
  first_[depth_++] = true;
  return true;
}

bool Reader::beginArray() {
  if (peek() != Type::Array || depth_ >= maxDepth_) return fail();
  p_++;
  first_[depth_++] = true;
  return true;
}

bool Reader::nextItem(const char close) {
  if (failed_ || depth_ == 0) return fail();
  skipSpace();
  if (*p_ == close) {
    p_++;
    depth_--;
    return false;
  }
  if (first_[depth_ - 1]) {
    first_[depth_ - 1] = false;
    return true;
  }
  if (*p_ != ',') return fail();
  p_++;
  skipSpace();
  if (*p_ == close) return fail();
  return true;
}

bool Reader::nextMember(char* key, const size_t keyCap) {
  if (!nextItem('}')) return false;
  if (!readString(key, keyCap)) return false;
  skipSpace();
  if (*p_ != ':') return fail();
  p_++;
  return true;
}

bool Reader::nextElement() { return nextItem(']'); }

bool Reader::readHex4(unsigned& out) {
  out = 0;
  for (int i = 0; i < 4; i++) {
    const char c = *p_++;
    out <<= 4;
    if (c >= '0' && c <= '9') out |= c - '0';
    else if (c >= 'a' && c <= 'f') out |= c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') out |= c - 'A' + 10;
    else return fail();
  }
  return true;
}

bool Reader::readString(char* out, const size_t outCap, bool* cut) {
  if (peek() != Type::String) return fail();
  p_++;
  size_t n = 0;
  bool wasCut = false;
  auto put = [&](const unsigned char b) {
    if (out && n + 1 < outCap) out[n++] = static_cast<char>(b);
    else wasCut = true;
  };
  for (;;) {
    const unsigned char c = static_cast<unsigned char>(*p_);
    // Raw control bytes are taken as they are: ArduinoJson writes all but \b \f \n \r \t unescaped.
    if (c == '\0') return fail();
    p_++;
    if (c == '"') break;
    if (c != '\\') {
      put(c);
      continue;
    }
    const char e = *p_++;
    switch (e) {
      case '"': put('"'); break;
      case '\\': put('\\'); break;
      case '/': put('/'); break;
      case 'b': put('\b'); break;
      case 'f': put('\f'); break;
      case 'n': put('\n'); break;
      case 'r': put('\r'); break;
      case 't': put('\t'); break;
      case 'u': {
        unsigned cp = 0;
        if (!readHex4(cp)) return false;
        if (cp >= 0xDC00 && cp <= 0xDFFF) return fail();
        if (cp >= 0xD800 && cp <= 0xDBFF) {
          unsigned low = 0;
          if (p_[0] != '\\' || p_[1] != 'u') return fail();
          p_ += 2;
          if (!readHex4(low)) return false;
          if (low < 0xDC00 || low > 0xDFFF) return fail();
          cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
        }
        if (cp < 0x80) {
          put(cp);
        } else if (cp < 0x800) {
          put(0xC0 | (cp >> 6));
          put(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
          put(0xE0 | (cp >> 12));
          put(0x80 | ((cp >> 6) & 0x3F));
          put(0x80 | (cp & 0x3F));
        } else {
          put(0xF0 | (cp >> 18));
          put(0x80 | ((cp >> 12) & 0x3F));
          put(0x80 | ((cp >> 6) & 0x3F));
          put(0x80 | (cp & 0x3F));
        }
        break;
      }
      default:
        return fail();
    }
  }
  if (out && outCap > 0) out[n] = '\0';
  if (cut) *cut = wasCut && out != nullptr;
  return true;
}

bool Reader::readNumber(double& out, bool* integral) {
  if (peek() != Type::Number) return fail();
  const char* start = p_;
  bool whole = true;
  if (*p_ == '-') p_++;
  if (*p_ == '0') {
    p_++;
  } else if (*p_ >= '1' && *p_ <= '9') {
    while (*p_ >= '0' && *p_ <= '9') p_++;
  } else {
    return fail();
  }
  if (*p_ == '.') {
    whole = false;
    p_++;
    if (!(*p_ >= '0' && *p_ <= '9')) return fail();
    while (*p_ >= '0' && *p_ <= '9') p_++;
  }
  if (*p_ == 'e' || *p_ == 'E') {
    whole = false;
    p_++;
    if (*p_ == '+' || *p_ == '-') p_++;
    if (!(*p_ >= '0' && *p_ <= '9')) return fail();
    while (*p_ >= '0' && *p_ <= '9') p_++;
  }
  out = strtod(start, nullptr);
  if (integral) *integral = whole;
  return true;
}

bool Reader::expectLiteral(const char* word) {
  const size_t len = strlen(word);
  if (strncmp(p_, word, len) != 0) return fail();
  p_ += len;
  return true;
}

bool Reader::readNull() {
  if (peek() != Type::Literal || strncmp(p_, "null", 4) != 0) return false;
  p_ += 4;
  return true;
}

bool Reader::skipValue() {
  double number = 0;
  switch (peek()) {
    case Type::String:
      return readString(nullptr, 0);
    case Type::Number:
      return readNumber(number);
    case Type::Object:
      if (!beginObject()) return false;
      while (nextMember(nullptr, 0)) {
        if (!skipValue()) return false;
      }
      return ok();
    case Type::Array:
      if (!beginArray()) return false;
      while (nextElement()) {
        if (!skipValue()) return false;
      }
      return ok();
    case Type::Literal:
      return expectLiteral(*p_ == 't' ? "true" : *p_ == 'f' ? "false" : "null");
    case Type::Invalid:
      break;
  }
  return fail();
}

bool Reader::finish() {
  if (failed_ || depth_ != 0) return false;
  skipSpace();
  return *p_ == '\0';
}

size_t appendString(char* out, const size_t cap, size_t pos, const char* value) {
  auto put = [&](const char c) {
    if (pos + 1 >= cap) return false;
    out[pos++] = c;
    return true;
  };
  bool fits = put('"');
  for (const char* s = value ? value : ""; fits && *s; s++) {
    const unsigned char c = static_cast<unsigned char>(*s);
    const char* esc = c == '"' ? "\\\"" : c == '\\' ? "\\\\" : c == '\b' ? "\\b" : c == '\f' ? "\\f"
                    : c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : nullptr;
    if (esc) {
      fits = put(esc[0]) && put(esc[1]);
    } else if (c < 0x20) {
      char hex[7];
      snprintf(hex, sizeof(hex), "\\u%04x", c);
      for (int i = 0; fits && i < 6; i++) fits = put(hex[i]);
    } else {
      fits = put(static_cast<char>(c));
    }
  }
  fits = fits && put('"');
  if (!fits) return 0;
  out[pos] = '\0';
  return pos;
}

size_t appendf(char* out, const size_t cap, const size_t pos, const char* fmt, ...) {
  if (pos >= cap) return 0;
  va_list args;
  va_start(args, fmt);
  const int n = vsnprintf(out + pos, cap - pos, fmt, args);
  va_end(args);
  if (n < 0 || pos + static_cast<size_t>(n) >= cap) return 0;
  return pos + static_cast<size_t>(n);
}

}  // namespace small_json
