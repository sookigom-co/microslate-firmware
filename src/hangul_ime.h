#pragma once
// Korean 2-set (dubeolsik) composer with no device code; each call says how to edit the text before the cursor.

#include <cstdint>

// Remove the old preedit if hadPreedit, then append commit, then the new preedit (each at most one UTF-8 code point).
struct HangulEdit {
  bool hadPreedit;  // a preedit char was in the field before this call
  char commit[4];
  char preedit[4];
};

// Compatibility jamo (U+3131..U+3163) for a HID letter key (Shift: tense consonants, ㅒ, ㅖ), or 0.
uint32_t hangulJamoForKey(uint8_t hidKey, bool shift);

// Feed one compatibility jamo.
HangulEdit hangulInput(uint32_t jamo);

// Undo the last jamo of the syllable in progress; false (and nothing done) when nothing is being composed.
bool hangulBackspace(HangulEdit* out);

// Finish composing: the preedit already in the field stays, and the next key starts a new syllable.
void hangulCommit();

bool hangulIsComposing();
