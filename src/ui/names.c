#include "ui/names.h"

#include <string.h>

#include "ui/status_words.h"

enum { kVoiced = 0x9B, kLastMark = 0x9E };

/* Letters, digits, kana and a few signs; the marks belong to the row below. */
static bool IsLetter(int tile) { return (tile > 0 && tile < kVoiced) || (tile >= 0xA0 && tile <= 0xAE); }

void MilNames_Read(MilNames *n, const MilTextLayer *l, int height) {
  static MilTextRow rows[kMilNameRows];
  int count = 0;
  memset(rows, 0, sizeof(rows));
  for (int row = 0; l->shown && row < MilTextLayer_Rows(l) && count < kMilNameRows; row++) {
    MilTextRow *out = &rows[count];
    bool any = false;
    for (int x = 0; x < kMilColumns; x++) {
      const int tile = MilTextLayer_Cell(l, row, x) & 0x3FF, mark = row ? MilTextLayer_Cell(l, row - 1, x) & 0x3FF : 0;
      const bool letter = IsLetter(tile);
      out->cells[x] = (uint16_t)(!letter ? kMilBlank : mark == kVoiced || mark == kVoiced + 2 ? tile | kVoiced << 8
                                 : mark == kVoiced + 1 || mark == kLastMark ? tile | (kVoiced + 1) << 8 : tile);
      any |= letter;
    }
    out->map_row = row;
    if (any && MilTextLayer_RowTop(l, row, height) >= 0) count++;
    else memset(out, 0, sizeof(*out));
  }
  if (count == n->count && n->version == MilScript_Version() && !memcmp(rows, n->rows, sizeof(rows))) return;
  memcpy(n->rows, rows, sizeof(rows));
  n->count = count;
  n->version = MilScript_Version();
  n->labels = MilScript_Translate(n->rows, n->count, n->label, kMilNameLabels);
  n->labels += MilStatusWords(l->layer, n->rows, n->count, n->label + n->labels, kMilNameLabels - n->labels);
}
