#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "patches/game_state.h"
#include "remaster/ui.h"
#include "rom/release.h"
#include "ui/script.h"

/* Giving somebody a name ($04:DD1B): all the letters at once, of which the original shows four rows at a time. */

enum {
  kColumns = 13, kRows = 16, kLongest = 8, kEnd = 0xFF, kEndFirst = 10, kEndRow = kRows - 1,
  kLetters = 0x04E0E5, /* row by row */
  kColumn = 0x0612, kRow = 0x0613, kMost = 0x061A, kLength = 0x061D, kTyped = 0x0638,
  kFlying = 0x2AA39A, kStackAt = 0x1914, kStackEnd = 0x1F7D,
};

/* Between the first letter and the last one: in the routine itself, or in what it calls to wait or to move the cursor. */
static bool Inside(uint32_t at) { return (at >= 0x04DD5F && at <= 0x04DD8A) || (at >= 0x04DE3A && at <= 0x04E0D0); }
static bool Asks(void) {
  if (Inside(MilGameState_WaitsAt())) return true;
  for (int s = (g_ram[kStackAt] | g_ram[kStackAt + 1] << 8) + 1; s < kStackEnd; s++)
    if (Inside(MilRelease_First((uint32_t)(g_ram[s] | g_ram[s + 1] << 8 | g_ram[s + 2] << 16)))) return true;
  return false;
}

typedef struct Naming { int column, row, most, length; uint8_t typed[kLongest + 1]; } Naming;

static bool Read(Naming *n) {
  if (!MilScript_Load() || !Asks()) return false;
  n->column = g_ram[kColumn], n->row = g_ram[kRow], n->most = g_ram[kMost], n->length = g_ram[kLength];
  if (n->column >= kColumns || n->row >= kRows || n->most > kLongest || n->length > n->most) return false;
  /* A letter counts only once it has flown to its place, which takes a while. */
  if (MilGameState_WaitsAt() == kFlying && n->length < n->most && g_ram[kTyped + n->length] != kEnd) n->length++;
  memcpy(n->typed, &g_ram[kTyped], (size_t)n->length);
  n->typed[n->length] = kEnd;
  return true;
}

static int Letter(int row, int column) { return *MilRom(kLetters + (uint32_t)(row * kColumns + column)); }

bool MilUi_Naming(MilFrame *f) {
  enum { kHead = 104, kBox = 72, kBoxGap = 10, kTop = 250, kFoot = 26, kGroups = 3, kPad = 22 };
  static const int kFirst[kGroups + 1] = {0, 5, 10, kColumns};
  Naming n;
  if (!Read(&n)) return false;
  MilPaint *p = &f->paint;
  const float side = fminf(90, p->width * 0.05f), gap = 24;
  char text[64];
  MilUi_Ground(p, 0, 0, p->width, p->height);
  MilUi_Header(p, kHead);
  if (f->page->known && *f->page->message)
    MilPaint_TextFit(p, kMilFace_Strong, 44, side, 26, p->width - 2 * side, kMilAlign_Left, MilTheme_Text(), f->page->message);

  /* The name so far, and how English spells it. */
  for (int i = 0; i < n.most; i++) {
    const float x = side + (float)i * (kBox + kBoxGap);
    MilUi_Box(p, kMilBox_Inset, x, kHead + 34, kBox, kBox + 12, i == n.length ? MilTheme_Gold() : MilTheme_Edge());
    if (i >= n.length) continue;
    MilScript_Signs(&n.typed[i], 1, text, sizeof(text));
    MilPaint_Text(p, kMilFace_Strong, 46, x + kBox / 2.0f, kHead + 52, kMilAlign_Center, MilTheme_Text(), text);
  }
  if (g_mil_config.english && n.length) {
    char name[48];
    MilScript_Name(n.typed, name, sizeof(name));
    const float x = side + (float)n.most * (kBox + kBoxGap) + 28;
    MilPaint_Text(p, kMilFace_Text, 26, x, kHead + 36, kMilAlign_Left, MilTheme_Dim(), "In English");
    MilPaint_TextFit(p, kMilFace_Strong, 44, x, kHead + 64, p->width - x - side, kMilAlign_Left, MilTheme_Gold(), name);
  }

  const float all = p->width - 2 * side - (kGroups - 1) * gap - 2 * kGroups * kPad, cell = all / kColumns;
  const float h = p->height - kTop - kFoot, row = (h - 2 * 12) / kRows;
  float x = side;
  for (int g = 0; g < kGroups; g++) {
    const float w = (float)(kFirst[g + 1] - kFirst[g]) * cell + 2 * kPad;
    MilUi_Box(p, kMilBox_Inset, x, kTop, w, h, MilTheme_Edge());
    for (int r = 0; r < kRows; r++)
      for (int c = kFirst[g]; c < kFirst[g + 1]; c++) {
        const bool end = r == kEndRow && c >= kEndFirst; /* one button over three columns */
        const float cx = x + kPad + (float)(c - kFirst[g]) * cell, cy = kTop + 12 + (float)r * row;
        if (end && c > kEndFirst) continue;
        if (r == n.row && (c == n.column || (end && n.column >= kEndFirst)))
          MilUi_Cursor(p, cx + 4, cy + 1, end ? 3 * cell - 8 : cell - 8, row - 2);
        const uint8_t letter = (uint8_t)Letter(r, c);
        if (end) snprintf(text, sizeof(text), "End");
        else MilScript_Signs(&letter, 1, text, sizeof(text));
        MilPaint_Text(p, kMilFace_Strong, 36, cx + (end ? 1.5f * cell : cell / 2), cy + (row - 40) / 2, kMilAlign_Center,
                      MilTheme_Text(), text);
      }
    x += w + gap;
  }
  return true;
}

bool MilUi_NamingText(char *page, size_t page_size, char *choice, size_t size) {
  Naming n;
  if (!Read(&n)) return false;
  const uint8_t letter[2] = {(uint8_t)Letter(n.row, n.column), kEnd};
  char name[48] = "", sound[48] = "";
  if (n.length) MilScript_Name(n.typed, name, sizeof(name));
  snprintf(page, page_size, "Name: %s", *name ? name : "empty");
  if (letter[0] == kEnd || (n.row == kEndRow && n.column >= kEndFirst)) snprintf(choice, size, "End");
  else if (!letter[0]) snprintf(choice, size, "Blank");
  else MilScript_Name(letter, sound, sizeof(sound)), snprintf(choice, size, "%s", sound);
  return true;
}
