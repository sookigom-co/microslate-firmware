#pragma once

#include <cstdint>
#include <string>
#define REPLACEMENT_GLYPH 0xFFFD

uint32_t utf8NextCodepoint(const unsigned char** string);
// Length of s[0, len) without a last character that is cut short.
size_t utf8CompleteLen(const char* s, size_t len);
// Length of s[0, len) without its last character (stray continuation bytes go with the character before them).
size_t utf8PrevCharStart(const char* s, size_t len);
// Remove the last UTF-8 codepoint from a std::string and return the new size.
size_t utf8RemoveLastChar(std::string& str);
// Truncate string by removing N UTF-8 codepoints from the end.
void utf8TruncateChars(std::string& str, size_t numChars);
