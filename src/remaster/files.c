#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "patches/run.h"
#include "remaster/ui.h"
#include "ui/script.h"
#include "ui/text_layer.h"

/* The page where the game asks for a file. It shows a place, names and levels; the rest is in the file as well. */

/* A file holds the records of WRAM $1000 and then the variables from $0300 on, as they were. */
enum {
  kFiles = 2, kFileSize = 0x1000, kRecords = 0x100, kRecordSize = 0x60, kPeople = 2, kMostRecords = 14,
  kVariables = 0x640 - 0x300, kMoney = kVariables + 0x305, kMagnetite = kVariables + 0x309, kMoon = kVariables + 0x30F,
  kNames = kVariables + 0x310, kFlags = 0x01, kKind = 0x04, kLevel = 0x0A, kHp = 0x10, kMostHp = 0x12, kMp = 0x14,
  kMostMp = 0x16, kAlignment = 0x4E, kIsThere = 0x80, kInParty = 0x40,
};
enum { kTabs = 3, kHalf = kMilColumns / 2 };

typedef struct Files {
  int tab, file; /* the chosen ones, or -1 */
  bool empty[kFiles];
  const MilWords *place[kFiles];
} Files;

static int Word(const uint8_t *file, int at) { return file[at] | file[at + 1] << 8; }
static uint32_t Money(const uint8_t *file, int at) {
  return (uint32_t)Word(file, at) | (uint32_t)Word(file, at + 2) << 16;
}

/* The page is known by the words on its buttons, and what is chosen by the colour of those. */
static bool Find(Files *s) {
  enum { kFont = 0x5000, kTile = 0x3FF, kTabRow = 7, kFileRow = 12, kPlaceRow = 16, kEmptyRow = 18,
         kChosen = 4, kF = 0x10, kI = 0x13,
         kL = 0x16, kN = 0x18 };
  static const uint8_t kTabColumn[kTabs] = {2, 14, 24}, kFileColumn[kFiles] = {5, 21}, kEmptyColumn[kFiles] = {4, 20};
  static MilTextLayer buttons, text;
  memset(s, 0, sizeof(*s));
  if (!MilScript_Load()) return false;
  MilTextLayer_Read(&buttons, 3, kMilFieldHeight);
  if (!buttons.shown || buttons.tiles != kFont || MilTextLayer_RowTop(&buttons, kFileRow, kMilFieldHeight) < 0 ||
      (MilTextLayer_Cell(&buttons, kTabRow, kTabColumn[0]) & kTile) != kN ||
      (MilTextLayer_Cell(&buttons, kTabRow, kTabColumn[1]) & kTile) != kL) return false;
  MilTextLayer_Read(&text, 1, kMilFieldHeight);
  if (!text.shown || text.tiles != kFont) return false;
  s->tab = s->file = -1;
  for (int i = 0; i < kTabs; i++)
    if ((MilTextLayer_Cell(&buttons, kTabRow, kTabColumn[i]) >> 10 & 7) == kChosen) s->tab = i;
  for (int i = 0; i < kFiles; i++) {
    if ((MilTextLayer_Cell(&buttons, kFileRow, kFileColumn[i]) & kTile) != kF ||
        (MilTextLayer_Cell(&buttons, kFileRow, kFileColumn[i] + 1) & kTile) != kI) return false;
    if ((MilTextLayer_Cell(&buttons, kFileRow, kFileColumn[i]) >> 10 & 7) == kChosen) s->file = i;
    s->empty[i] = (MilTextLayer_Cell(&text, kEmptyRow, kEmptyColumn[i]) & kTile) == kN;
  }
  const MilLine *lines;
  const int count = MilPage_Lines(1, g_mil_config.english, &lines);
  for (int i = 0; i < count; i++)
    for (int k = lines[i].row == kPlaceRow ? lines[i].count - 1 : -1; k >= 0; k--)
      s->place[lines[i].piece[k].first >= kHalf] = &lines[i].piece[k];
  return true;
}

static void Person(MilPaint *p, const uint8_t *saved, const uint8_t *r, float x, float y, float w) {
  const float wide = w * 0.27f, hx = x + w * 0.42f, mx = x + w - wide;
  char text[64];
  MilPaint_Fill(p, x, y, w, 1, MilTheme_Edge());
  MilScript_ShownName(&saved[kNames + 8 * (r[kKind] & 15)], text, sizeof(text));
  MilPaint_TextFit(p, kMilFace_Strong, 34, x, y + 10, w * 0.4f, kMilAlign_Left, MilTheme_Text(), text);
  snprintf(text, sizeof(text), "Lv %d", r[kLevel]);
  MilPaint_Text(p, kMilFace_Text, 26, x, y + 46, kMilAlign_Left, MilTheme_Dim(), text);
  snprintf(text, sizeof(text), "HP %d", Word(r, kHp));
  MilPaint_Text(p, kMilFace_Text, 26, hx, y + 16, kMilAlign_Left, MilTheme_Text(), text);
  MilUi_Gauge(p, hx, y + 56, wide, 8, Word(r, kMostHp) ? (float)Word(r, kHp) / (float)Word(r, kMostHp) : 0,
              0xFF2E9E62, MilTheme_Good());
  if (!Word(r, kMostMp)) return;
  snprintf(text, sizeof(text), "MP %d", Word(r, kMp));
  MilPaint_Text(p, kMilFace_Text, 26, mx, y + 16, kMilAlign_Left, MilTheme_Text(), text);
  MilUi_Gauge(p, mx, y + 56, wide, 8, (float)Word(r, kMp) / (float)Word(r, kMostMp), 0xFF3A62C8, 0xFF8FB4FF);
}

static void DrawFile(MilPaint *p, const Files *s, int index, const uint8_t *saved, float x, float y, float w, float h) {
  enum { kPad = 34, kPersonRow = 88, kDemonRow = 40 };
  const float inner = w - 2 * kPad, left = x + kPad, right = x + w - kPad;
  const bool chosen = index == s->file;
  char text[96];
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, chosen ? MilTheme_Gold() : MilTheme_Edge());
  if (chosen) MilUi_Cursor(p, x + 16, y + 20, w - 32, 50);
  snprintf(text, sizeof(text), "File %d", index + 1);
  MilPaint_Text(p, kMilFace_Strong, 34, left, y + 25, kMilAlign_Left, MilTheme_Text(), text);
  if (s->empty[index] || !saved || !(saved[kRecords + kFlags] & kIsThere)) {
    MilPaint_Text(p, kMilFace_Text, 34, x + w / 2, y + h / 2 - 20, kMilAlign_Center, MilTheme_Dim(), "No data");
    return;
  }
  if (MilRun_FileNote(index, text, sizeof(text)))
    MilPaint_Text(p, kMilFace_Text, 27, right - 10, y + 29, kMilAlign_Right, MilTheme_RowInk(chosen, MilTheme_Gold()), text);
  float at = y + 92;
  if (s->place[index]) {
    MilWords place = *s->place[index];
    place.faint = 0; /* the game has it in two colours */
    MilUi_Piece(p, &place, kMilFace_Strong, 42, left, at - 6, inner - 200, kMilAlign_Left, MilTheme_Gold());
  }
  const int moon = saved[kMoon] >> 4;
  MilUi_MoonText(moon, text, sizeof(text));
  MilUi_Moon(p, right - 20, at + 20, 38, moon, false);
  MilPaint_Text(p, kMilFace_Text, 27, right - 54, at + 4, kMilAlign_Right, MilTheme_Dim(), text);
  at += 62;
  snprintf(text, sizeof(text), "%u Macca", (unsigned)Money(saved, kMoney));
  MilPaint_Text(p, kMilFace_Text, 27, left, at, kMilAlign_Left, MilTheme_Text(), text);
  snprintf(text, sizeof(text), "%u Magnetite", (unsigned)Money(saved, kMagnetite));
  MilPaint_TextFit(p, kMilFace_Text, 27, right, at, inner / 2 - 10, kMilAlign_Right, MilTheme_Text(), text);
  at += 52;
  MilUi_AlignmentGauge(p, left, at, inner, 8, saved[kRecords + kAlignment]);
  at += 32;
  for (int i = 0; i < kPeople; i++) {
    const uint8_t *r = saved + kRecords + i * kRecordSize;
    if ((r[kFlags] & (kIsThere | kInParty)) != (kIsThere | kInParty)) continue;
    Person(p, saved, r, left, at, inner);
    at += kPersonRow;
  }
  MilPaint_Fill(p, left, at, inner, 1, MilTheme_Edge());
  at += 14;
  /* Then the demons, those in the party in white. */
  for (int i = kPeople, n = 0; i < kMostRecords; i++) {
    const uint8_t *r = saved + kRecords + i * kRecordSize;
    const char *name = r[kFlags] & kIsThere ? MilScript_Shown(kMilThing_Demon, Word(r, kKind)) : NULL;
    const float dx = left + (float)(n % 2) * (inner / 2 + 10), dy = at + (float)(n / 2) * kDemonRow;
    if (!name || dy + kDemonRow > y + h) continue;
    MilPaint_TextFit(p, kMilFace_Text, 28, dx, dy, inner / 2 - 70, kMilAlign_Left,
                     r[kFlags] & kInParty ? MilTheme_Text() : MilTheme_Dim(), name);
    snprintf(text, sizeof(text), "%d", r[kLevel]);
    MilPaint_Text(p, kMilFace_Text, 26, dx + inner / 2 - 14, dy + 2, kMilAlign_Right, MilTheme_Dim(), text);
    n++;
  }
}

bool MilUi_Files(MilFrame *f) {
  enum { kTop = 196, kGap = 36, kBottom = 40, kTabWidth = 230, kTabHigh = 58, kAskWidth = 420, kAskHigh = 212, kAskHead = 60 };
  static const char *const kWords[kTabs] = {"New game", "Load", "Save"};
  Files s;
  if (!Find(&s)) return false;
  MilPaint *p = &f->paint;
  const float side = fminf(90, p->width * 0.05f), w = (p->width - 2 * side - kGap) / 2, h = p->height - kTop - kBottom;
  MilUi_Terminal(p);
  MilUi_Header(p, 104);
  MilUi_SeeThrough(true);
  if (f->page->box)
    MilPaint_TextFit(p, kMilFace_Strong, 44, side, 26, p->width - 2 * side, kMilAlign_Left, MilTheme_Text(),
                     f->page->message);
  for (int i = 0; i < kTabs; i++) {
    const float x = side + (float)i * (kTabWidth + 14);
    MilUi_Box(p, i == s.tab ? kMilBox_Chosen : kMilBox_Button, x, 122, kTabWidth, kTabHigh, 0);
    MilPaint_Text(p, kMilFace_Strong, 32, x + kTabWidth / 2.0f, 132, kMilAlign_Center,
                  i == s.tab ? MilTheme_Text() : MilTheme_Dim(), kWords[i]);
  }
  for (int i = 0; i < kFiles; i++) {
    const uint8_t *saved = g_sram && g_sram_size >= (i + 1) * kFileSize ? g_sram + i * kFileSize : NULL;
    DrawFile(p, &s, i, saved, side + (float)i * (w + kGap), kTop, w, h);
  }
  MilUi_SeeThrough(false);
  if (f->page->box && !f->page->known) MilUi_Message(f, p->height - 24);
  if (!f->page->asks) return true;
  const float x = side + (float)(s.file > 0) * (w + kGap) + (w - kAskWidth) / 2, y = kTop + (h - kAskHigh) / 2;
  MilUi_Box(p, kMilBox_Window, x, y, kAskWidth, kAskHigh, MilTheme_Gold());
  MilPaint_Text(p, kMilFace_Strong, 30, x + kAskWidth / 2.0f, y + 18, kMilAlign_Center, MilTheme_Gold(), "Are you sure?");
  for (int i = 0; i < 2; i++) {
    const float at = y + 20 + kAskHead + (float)i * 56;
    if (i == f->page->answer) MilUi_Cursor(p, x + 30, at, kAskWidth - 60, 50);
    MilPaint_Text(p, kMilFace_Strong, 34, x + kAskWidth / 2.0f, at + 5, kMilAlign_Center, MilTheme_Text(), i ? "No" : "Yes");
  }
  return true;
}
