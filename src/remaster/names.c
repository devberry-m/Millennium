#include <ctype.h>
#include <string.h>

#include "config/runtime_config.h"
#include "remaster/ui.h"

/* The game has no word for it among its races: people have none. */
const char *MilUi_HumanName(void) {
  return g_mil_config.english ? "Human" : "\xEE\x81\xB1\xEE\x82\x89\xEE\x85\xA4\xEE\x82\x89"; /* ni n ge n */
}

/* As the game's own people say them. */
const char *MilUi_SideName(MilAlignment side) {
  static const char *const kEnglish[] = {"Law", "Neutral", "Chaos"};
  static const char *const kOriginal[] = {
    "\xEE\x82\x86\xEE\x81\x9E",                                                 /* ro u */
    "\xEE\x81\xB1\xEE\x82\x91\xEE\x82\x93\xEE\x81\xAF\xEE\x82\x82\xEE\x82\x84", /* ni yu - to ra ru */
    "\xEE\x81\xA1\xEE\x81\xA0\xEE\x81\xA8",                                     /* ka o su */
  };
  return (g_mil_config.english ? kEnglish : kOriginal)[side];
}

const char *MilUi_WithSides(const char *text) {
  enum { kSides = 3, kLongest = 480, kAtOnce = 4 };
  static const char *const kWords[kSides] = {"Law", "Neutral", "Chaos"};
  static char out[kAtOnce][kLongest];
  static int turn;
  if (g_mil_config.english || !text || (!strstr(text, "Law") && !strstr(text, "Neutral") && !strstr(text, "Chaos")))
    return text;
  char *to = out[turn = (turn + 1) % kAtOnce];
  size_t used = 0;
  for (const char *from = text; *from;) {
    const char *add = from;
    size_t taken = 1, length = 1;
    for (int i = 0; i < kSides && (from == text || !isalpha((unsigned char)from[-1])); i++) {
      const size_t word = strlen(kWords[i]);
      if (strncmp(from, kWords[i], word) || isalpha((unsigned char)from[word])) continue;
      add = MilUi_SideName((MilAlignment)i), length = strlen(add), taken = word;
    }
    if (used + length >= kLongest) break;
    memcpy(to + used, add, length);
    used += length, from += taken;
  }
  to[used] = 0;
  return to;
}
