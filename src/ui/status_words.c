#include "ui/status_words.h"

typedef struct Word {
  uint8_t layer, row, column, length, tile; /* the tile tells whether the word is there */
  const char *english, *brief;
} Word;

static const Word kWords[] = {
  /* A demon's page. */
  {1, 12, 20, 4, 0x2E, "Attack", NULL}, {1, 14, 20, 5, 0x46, "Accuracy", NULL}, {1, 16, 20, 4, 0x42, "Defense", NULL},
  {1, 18, 20, 3, 0x2A, "Evasion", NULL}, {1, 20, 20, 7, 0x43, "Magic Power", NULL},
  {1, 22, 20, 6, 0x43, "Magic Effect", NULL},
  /* The tabs of what the party carries. */
  {2, 3, 22, 6, 0x2B, "Key Items", "Key"}, {2, 3, 23, 4, 0x42, "Gems", NULL},
  /* A person's page. */
  {1, 4, 19, 4, 0x2E, "Attack", NULL}, {1, 6, 19, 5, 0x46, "Accuracy", NULL},
  {1, 8, 19, 4, 0x2E, "Attack", NULL}, {1, 10, 19, 5, 0x46, "Accuracy", NULL},
  {1, 12, 18, 4, 0x42, "Defense", NULL}, {1, 14, 18, 3, 0x2A, "Evasion", NULL},
  {1, 16, 18, 7, 0x43, "Magic Power", NULL}, {1, 18, 18, 6, 0x43, "Magic Effect", NULL},
  {1, 16, 3, 3, 0x70, "Allies", NULL},
  {1, 24, 2, 4, 0x35, "Str", NULL}, {1, 25, 2, 4, 0x35, "Wis", NULL}, {1, 26, 2, 4, 0x43, "Mag", NULL},
  {1, 27, 2, 4, 0x34, "Vit", NULL}, {1, 28, 2, 4, 0x3E, "Spd", NULL}, {1, 29, 2, 4, 0x27, "Luck", NULL},
  /* What would change with other equipment. */
  {1, 4, 16, 4, 0x2E, "Attack", NULL}, {1, 6, 16, 5, 0x46, "Accuracy", NULL},
  {1, 8, 16, 4, 0x2E, "Attack", NULL}, {1, 10, 16, 5, 0x46, "Accuracy", NULL},
  {1, 12, 15, 4, 0x42, "Defense", NULL}, {1, 14, 15, 3, 0x2A, "Evasion", NULL},
  {1, 16, 15, 7, 0x43, "Magic Power", "Mag.Power"}, {1, 18, 15, 6, 0x43, "Magic Effect", "Mag.Effect"},
  /* The game's own settings. */
  {1, 4, 2, 12, 0x75, "Battle Messages", NULL},
  {1, 4, 17, 3, 0x40, "Normal", NULL}, {1, 4, 22, 3, 0x3E, "Fast", NULL}, {1, 4, 27, 2, 0x39, "None", NULL},
  {1, 7, 17, 3, 0x2E, "Fixed", NULL}, {1, 7, 22, 3, 0x77, "Free", NULL},
  {1, 10, 2, 7, 0x0B, "Auto Battle", NULL}, {1, 10, 17, 4, 0x74, "Normal", NULL}, {1, 10, 22, 4, 0x83, "Repeat", NULL},
  {1, 13, 2, 12, 0x5C, "Rearrange Items, Magic", "Item/Magic Order"},
  {1, 13, 17, 2, 0x60, "On", NULL}, {1, 13, 22, 2, 0x60, "Off", NULL},
  {1, 16, 2, 8, 0x75, "Party Panel", NULL}, {1, 16, 17, 3, 0x7A, "Icon", NULL}, {1, 16, 22, 3, 0x87, "Word", NULL},
  {1, 19, 2, 4, 0x66, "Sound", NULL}, {1, 19, 17, 4, 0x7E, "Mono", NULL}, {1, 19, 22, 4, 0x68, "Stereo", NULL},
  {1, 22, 2, 15, 0x65, "Controller Layout", NULL},
  {1, 24, 10, 4, 0x74, "Normal", NULL}, {1, 24, 17, 4, 0x5D, "Easy", NULL}, {1, 24, 24, 4, 0x61, "Custom", NULL},
};

/* Some signs over doors are Japanese in Latin letters. */
static int Signs(const MilTextRow *rows, int count, MilLabel *labels, int max) {
  static const struct { const char *sign, *english; } kSigns[] = {
    {"JAKYOU", "FUSION"}, {"KAIFUKU", "HEALER"}, {"MESIA", "MESSIAN"}, {"GAIA", "GAIAN"}, {"BACCARA", "BACCARAT"}};
  enum { kRow = 3, kFirst = 12, kEnd = 20, kLetterA = 0x0B };
  int found = 0;
  for (int r = 0; r < count; r++)
    for (size_t i = 0; rows[r].map_row == kRow && i < sizeof(kSigns) / sizeof(kSigns[0]) && found < max; i++) {
      int first = kFirst, length = 0;
      while (first < kEnd && rows[r].cells[first] == kMilBlank) first++;
      while (kSigns[i].sign[length] && rows[r].cells[first + length] == kSigns[i].sign[length] - 'A' + kLetterA) length++;
      if (kSigns[i].sign[length] || rows[r].cells[first + length] != kMilBlank) continue;
      labels[found++] = (MilLabel){.row = r, .first = first, .last = first + length - 1, .english = kSigns[i].english,
                                   .thing = kMilThing_Text};
    }
  return found;
}

int MilStatusWords(int layer, const MilTextRow *rows, int count, MilLabel *labels, int max) {
  int found = layer == 2 ? Signs(rows, count, labels, max) : 0;
  for (int r = 0; r < count; r++)
    for (size_t i = 0; i < sizeof(kWords) / sizeof(kWords[0]) && found < max; i++) {
      const Word *w = &kWords[i];
      if (w->layer != layer || rows[r].map_row != w->row || (rows[r].cells[w->column] & 0xFF) != w->tile ||
          rows[r].cells[w->column - 1] != kMilBlank) continue;
      labels[found++] = (MilLabel){.row = r, .first = w->column, .last = w->column + w->length - 1,
                                   .english = w->english, .brief = w->brief, .thing = kMilThing_Text};
    }
  return found;
}
