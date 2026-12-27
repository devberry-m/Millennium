#pragma once
#include <stdbool.h>
#include <string.h>

#include "ui/script.h"

/* The game's own characters inside a text, which script.h calls signs: the font's tile, and which mark for the voice
 * stands above it. Here is what the ones who draw letters ask about them. */

static inline bool MilCell_Is(int codepoint) { return codepoint >= kMilSigns && codepoint < kMilSignsEnd; }
static inline int MilCell_Tile(int codepoint) { return codepoint & 0xFF; }
/* The tile of the mark, or 0. */
static inline int MilCell_Mark(int codepoint) {
  return codepoint & 0x100 ? kMilVoiced : codepoint & 0x200 ? kMilHalfVoiced : 0;
}

/* The characters of the message box are others: twelve lines high, each as wide as it needs, with kanji among them.
 * A mark for the voice is one of its own, set over the one before it. */
enum { kMilLetterMarks = 0xE300, kMilLetters = 0xE400, kMilLettersEnd = 0xE800, kMilLetterHeight = 12 };
static inline bool MilLetter_Is(int codepoint) { return codepoint >= kMilLetterMarks && codepoint < kMilLettersEnd; }
static inline bool MilLetter_IsMark(int codepoint) { return codepoint < kMilLetters; }
static inline int MilLetter_Code(int codepoint) {
  return codepoint - (MilLetter_IsMark(codepoint) ? kMilLetterMarks : kMilLetters);
}

/* The code point that begins here, if it is one of all these, or 0. Each takes three bytes. */
enum { kMilCell_Bytes = 3 };
static inline int MilCell_At(const char *text) {
  const unsigned char *s = (const unsigned char *)text;
  if (s[0] != 0xEE || (s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80) return 0;
  const int codepoint = 0xE000 | (s[1] & 0x3F) << 6 | (s[2] & 0x3F);
  return MilCell_Is(codepoint) || MilLetter_Is(codepoint) ? codepoint : 0;
}

static inline bool MilCell_In(const char *text) {
  for (; (text = strchr(text, '\xEE')); text++)
    if (MilCell_At(text)) return true;
  return false;
}
