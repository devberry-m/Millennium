#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/demons.h"
#include "game/describe.h"
#include "game/screen_art.h"
#include "patches/roster.h"
#include "remaster/book.h"
#include "remaster/ui.h"
#include "rom/release.h"
#include "ui/script.h"
#include "ui/text_layer.h"

/* Somebody's page: the figures, the equipment or the skills that the game spreads over several, on one. The same for
 * changing equipment, and for looking through what one carries. */

/* WRAM offsets; the fields are relative to a record. */
enum {
  kRecords = 0x1000, kRecordSize = 0x60, kRecordsEnd = 0x0A80, kPeople = 2, kNames = 0x0310, kShown = 0x0638,
  kPointRow = 0x0613, kPointsLeft = 0x067A, kMoreRoom = 0x0350,
  kFlags = 0x00, kCondition = 0x02, kKind = 0x04, kLevel = 0x0A, kExperience = 0x0C, kHp = 0x10, kMostHp = 0x12, kMp = 0x14,
  kMostMp = 0x16, kStats = 0x19, kBonuses = 0x1F, kWorn = 0x31, kFigures = 0x39, kAlignment = 0x4E, kSkills = 0x4F,
  kNothing = 0xFF, kUsed = 0x80, kFigureCount = 10, kGun = 2, kDefense = 6,
};
enum { kExperienceTable = 0x3B9209, kLastLevel = 99, kStatCount = 6 };
static const char *const kSlot[] = {"Sword", "Gun", "Bullets", "Head", "Body", "Arms", "Legs"};
enum { kSlots = sizeof(kSlot) / sizeof(*kSlot) };
enum { kPad = 26, kGap = 18 };

typedef struct Sheet {
  const uint8_t *record;
  int offset;
  bool changing, carrying;  /* equipment, or the bag's tabs */
  int then[kFigureCount];   /* the figures with other equipment, as the game shows them, or -1 */
  bool person, equipment;   /* a person's page has two sides */
  bool sharing, asking, no; /* points of a new level, and whether they are right like this */
} Sheet;

static int Word(const uint8_t *at) { return at[0] | at[1] << 8; }

/* ---- What the game shows ---- */

enum { kTile = 0x3FF, kZero = 1 };

/* The figure at the right end of some cells, -1 if there is none. */
static int Shown(const MilTextLayer *t, int row, int first, int last) {
  int value = -1;
  for (int i = first; i <= last; i++) {
    const int digit = (MilTextLayer_Cell(t, row, i) & kTile) - kZero;
    if (digit >= 0 && digit < 10) value = (value < 0 ? 0 : value) * 10 + digit;
  }
  return value;
}

static int At(const MilTextLayer *t, int row, int column) { return MilTextLayer_Cell(t, row, column) & kTile; }

/* The rows of a person's figures on the game's page, by their place in the record. */
static const struct { int row, at; } kPersonRows[] = {{4, 0}, {6, 1}, {8, 4}, {10, 5}, {12, 6}, {14, 7}, {16, 8}, {18, 9}};

/* The page is known by its words, and has to hold the figures of the record: the game has pages like it for demons that are
 * in nobody's party yet. */
static bool Find(Sheet *s) {
  enum { kFont = 0x5000, kAttack = 0x2E, kStrength = 0x35, kStrengthRow = 24, kLetterL = 0x16, kLetterO = 0x19, kLetterR = 0x1C,
         kAskRow = 17, kNo = 12, kChosen = 1, kLeftSide = 0xAF, kRightSide = 0xB0 };
  static MilTextLayer text, box;
  memset(s, 0, sizeof(*s));
  if (!MilScript_Load()) return false;
  MilTextLayer_Read(&text, 1, kMilFieldHeight);
  if (!text.shown || text.tiles != kFont || MilTextLayer_RowTop(&text, kStrengthRow, kMilFieldHeight) < 0) return false;
  s->offset = Word(&g_ram[kShown]);
  if (s->offset % kRecordSize || s->offset >= kRecordsEnd) return false;
  s->record = &g_ram[kRecords + s->offset];
  s->person = s->offset < kPeople * kRecordSize;
  if (!(s->record[kFlags + 1] & kUsed)) return false;
  const uint8_t *figures = s->record + kFigures;
  if (At(&text, kStrengthRow, 2) != kStrength) { /* the name alone, and a tab beside it */
    MilTextLayer_Read(&box, 2, kMilFieldHeight);
    return s->carrying = s->person && box.shown && box.tiles == kFont && At(&box, 3, 21) == kLeftSide &&
                         At(&box, 3, 28) == kRightSide && At(&box, 33, 3) == kLeftSide &&
                         MilTextLayer_RowTop(&box, 33, kMilFieldHeight) >= 0;
  }
  if (s->person && At(&text, 4, 16) == kAttack) {
    for (size_t i = 0; i < sizeof(kPersonRows) / sizeof(*kPersonRows); i++)
      s->then[kPersonRows[i].at] = Shown(&text, kPersonRows[i].row, 27, 29);
    return s->changing = true;
  }
  if (!s->person)
    return (MilTextLayer_Cell(&text, 12, 20) & kTile) == kAttack && Shown(&text, 4, 6, 10) == s->record[kLevel] &&
           Shown(&text, 12, 26, 29) == Word(figures + 2 * kGun) && Shown(&text, 16, 26, 29) == Word(figures + 2 * kDefense);
  if ((MilTextLayer_Cell(&text, 4, 19) & kTile) != kAttack || Shown(&text, 4, 25, 28) != Word(figures) ||
      Shown(&text, 12, 25, 28) != Word(figures + 2 * kDefense)) return false;
  s->equipment = (MilTextLayer_Cell(&text, 4, 3) & kTile) != kLetterL;
  MilTextLayer_Read(&box, 3, kMilFieldHeight);
  s->asking = (MilTextLayer_Cell(&box, kAskRow, 4) & kTile) == kLetterO;
  s->sharing = s->asking || (MilTextLayer_Cell(&box, kAskRow, 3) & kTile) == kLetterR;
  s->no = (MilTextLayer_Cell(&box, kAskRow, kNo) >> 10 & 7) == kChosen;
  return true;
}

/* ---- Drawing ---- */

/* All the experience it takes to leave a level. */
static int Leaves(int level) {
  const uint8_t *entry = MilRom(kExperienceTable + 3 * (uint32_t)level);
  return level < 1 ? 0 : entry[0] | entry[1] << 8 | entry[2] << 16;
}

static void Heading(MilPaint *p, float x, float y, float w, const char *text) {
  MilPaint_Text(p, kMilFace_Strong, 22, x, y, kMilAlign_Left, MilTheme_Gold(), text);
  const float used = MilPaint_TextWidth(p, kMilFace_Strong, 22, text) + 14;
  MilPaint_Fill(p, x + used, y + 15, w - used, 1.5f, MilTheme_Edge());
}

static void Panel(MilPaint *p, float x, float y, float w, float h, bool marked) {
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, marked ? MilTheme_Gold() : MilTheme_Edge());
}

static void Points(MilPaint *p, float x, float y, float w, const char *label, int value, int most, uint32_t from, uint32_t to) {
  char text[24];
  MilPaint_Text(p, kMilFace_Strong, 26, x, y + 12, kMilAlign_Left, MilTheme_Dim(), label);
  snprintf(text, sizeof(text), " / %d", most);
  const float used = MilPaint_Text(p, kMilFace_Text, 28, x + w, y + 10, kMilAlign_Right, MilTheme_Dim(), text);
  snprintf(text, sizeof(text), "%d", value);
  MilPaint_Text(p, kMilFace_Strong, 42, x + w - used, y, kMilAlign_Right, MilTheme_Text(), text);
  MilUi_Gauge(p, x, y + 50, w, 11, most ? (float)value / (float)most : 0, from, to);
}

/* From the start of this level to the next. */
static void Experience(MilPaint *p, float x, float y, float w, int have, int level) {
  enum { kEnds = 46 };
  const int first = Leaves(level - 1), next = Leaves(level), from = have < first ? 0 : first;
  char text[64];
  snprintf(text, sizeof(text), "%d / %d", have, next);
  const float used = MilPaint_Text(p, kMilFace_Text, 25, x, y, kMilAlign_Left, MilTheme_Text(), text) + 12;
  snprintf(text, sizeof(text), "(%d more to level %d)", next - have, level + 1);
  if (MilPaint_TextWidth(p, kMilFace_Text, 25, text) > w - used) snprintf(text, sizeof(text), "(%d more)", next - have);
  if (next > have) MilPaint_TextFit(p, kMilFace_Text, 25, x + used, y, w - used, kMilAlign_Left, MilTheme_Dim(), text);
  snprintf(text, sizeof(text), "%d", level);
  MilPaint_Text(p, kMilFace_Strong, 24, x, y + 34, kMilAlign_Left, MilTheme_Text(), text);
  snprintf(text, sizeof(text), "%d", level + 1);
  MilPaint_Text(p, kMilFace_Strong, 24, x + w, y + 34, kMilAlign_Right, MilTheme_Dim(), text);
  MilUi_Gauge(p, x + kEnds, y + 45, w - 2 * kEnds, 11, next > from ? (float)(have - from) / (float)(next - from) : 0,
              0xFFB07A1E, MilTheme_Gold());
}

static const char *const kStatNames[kStatCount] = {"Strength", "Wisdom", "Magic", "Vitality", "Speed", "Luck"};

static int Extra(const Sheet *s, int stat) { return s->person ? (int8_t)s->record[kBonuses + stat] : 0; }

/* The six figures, with what equipment adds to them in gold. */
static void Stats(MilPaint *p, const Sheet *s, float x, float y, float w) {
  enum { kMost = 40, kRow = 45 };
  char text[24];
  const float name = 150, bar = w - name - 66;
  for (int i = 0; i < kStatCount; i++, y += kRow) {
    const int own = s->record[kStats + i], extra = Extra(s, i), value = own + extra;
    if (s->sharing && !s->asking && g_ram[kPointRow] == i) MilUi_Cursor(p, x - 14, y - 1, w + 28, kRow - 5);
    MilPaint_Text(p, kMilFace_Text, 28, x, y + 2, kMilAlign_Left, MilTheme_Text(), kStatNames[i]);
    if (extra > 0) MilUi_Gauge(p, x + name, y + 14, bar, 12, (float)value / kMost, 0xFFB88A2C, MilTheme_Gold());
    MilUi_AbilityGauge(p, x + name, y + 14, extra > 0 ? bar * (float)own / kMost : bar, 12, extra > 0 ? 1 : (float)value / kMost);
    snprintf(text, sizeof(text), "%d", value);
    MilPaint_Text(p, kMilFace_Strong, 31, x + w, y, kMilAlign_Right, extra > 0 ? MilTheme_Gold() : MilTheme_Text(), text);
  }
}

/* What fighting comes down to. */
static void Fighting(MilPaint *p, const Sheet *s, float x, float y, float w, float h) {
  static const struct { const char *person, *demon; int at; } kRows[] = {
    {"Sword attack", NULL, 0}, {"Sword accuracy", NULL, 2}, {"Gun attack", NULL, 8}, {"Gun accuracy", NULL, 10},
    {NULL, "Attack", 4}, {NULL, "Accuracy", 6}, {"Defense", "Defense", 12}, {"Evasion", "Evasion", 14},
    {"Magic power", "Magic power", 16}, {"Magic effect", "Magic effect", 18}};
  const float row = fminf(h / (s->person ? 8 : 6), 44);
  for (int i = 0; i < (int)(sizeof(kRows) / sizeof(*kRows)); i++) {
    const char *name = s->person ? kRows[i].person : kRows[i].demon;
    char text[16];
    if (!name) continue;
    const int now = Word(s->record + kFigures + kRows[i].at), then = s->changing ? s->then[kRows[i].at / 2] : -1;
    snprintf(text, sizeof(text), "%d", now);
    const float to = w * (s->changing ? 0.68f : 1);
    const float used = MilPaint_Text(p, kMilFace_Strong, 30, x + to, y - 1, kMilAlign_Right, MilTheme_Text(), text);
    MilPaint_TextFit(p, kMilFace_Text, 28, x, y, to - used - 10, kMilAlign_Left, MilTheme_Text(), name);
    if (then >= 0 && then != now) {
      const uint32_t ink = then > now ? MilTheme_Good() : MilTheme_Bad();
      MilIcon_Draw(p, then > now ? kMilIcon_Up : kMilIcon_Down, x + w * 0.77f, y + 18, 22, ink);
      snprintf(text, sizeof(text), "%d", then);
      MilPaint_Text(p, kMilFace_Strong, 30, x + w, y - 1, kMilAlign_Right, ink, text);
    }
    y += row;
  }
}

static void Worn(MilPaint *p, const Sheet *s, int chosen, float x, float y, float w, float h) {
  enum { kMiddle = 29 /* of the two lines */, kDot = 4 };
  const float row = h / kSlots;
  for (int i = 0; i < kSlots; i++, y += row) {
    const int item = s->record[kWorn + i];
    if (i == chosen) MilUi_Cursor(p, x - 12, y - 3, w + 24, 42);
    MilUi_GearIcon(p, i, x, y + kMiddle, fminf(kDot, (row - 4) / kMilGearHeight));
    if (item == kNothing) {
      MilPaint_Fill(p, x + 104, y + 20, 22, 2, MilTheme_Dim());
      continue;
    }
    char facts[256];
    const char *name = MilScript_Shown(kMilThing_Item, item);
    MilDescribe_ItemFacts(item, facts, sizeof(facts));
    const char *rest = strstr(facts, "\xC2\xB7 "); /* the slot itself comes first */
    rest = MilUi_WithSides(rest ? rest + 3 : facts);
    MilPaint_TextFit(p, kMilFace_Strong, 30, x + 104, y, w - 104, kMilAlign_Left, MilTheme_Text(), name ? name : "?");
    const float wide = w - 104, high = MilPaint_Paragraph(p, kMilFace_Text, 22, x + 104, y + 36, wide, 0, rest, -1, false);
    if (high < row - 40) MilPaint_Paragraph(p, kMilFace_Text, 22, x + 104, y + 36, wide, MilTheme_Dim(), rest, -1, true);
    else MilPaint_TextFit(p, kMilFace_Text, 22, x + 104, y + 36, w - 104, kMilAlign_Left, MilTheme_Dim(), rest);
  }
}

/* What a skill takes, at the right end of its line. */
static float Cost(MilPaint *p, const Sheet *s, int skill, float right, float y) {
  char text[16];
  bool in_hp;
  const int cost = MilDescribe_Cost(skill, Word(s->record + kMostHp), &in_hp);
  if (!cost) return 0;
  snprintf(text, sizeof(text), "%d %s", cost, in_hp ? "HP" : "MP");
  return MilPaint_Text(p, kMilFace_Strong, 26, right, y + 3, kMilAlign_Right,
                       MilTheme_Skill(in_hp), text) + 12;
}

/* A demon's skills, with their descriptions if those fit in `h`. Returns the height. */
static float Skills(MilPaint *p, const Sheet *s, float x, float y, float w, float h) {
  const float top = y;
  float full = 0;
  int count = 0;
  for (int i = 0; i < kMilDemonSkills; i++) {
    const int skill = s->record[kSkills + i];
    if (skill >= kMilSkills) continue;
    full += MilUi_Details(p, kMilThing_Skill, skill, x, y, w, false) + 14;
    count++;
  }
  for (int i = 0; i < kMilDemonSkills; i++) {
    const int skill = s->record[kSkills + i];
    if (skill >= kMilSkills) continue;
    const float cost = Cost(p, s, skill, x + w, y);
    if (full <= h) {
      y += MilUi_Details(p, kMilThing_Skill, skill, x, y, w, true) + 14;
      continue;
    }
    char facts[256];
    const char *name = MilScript_Shown(kMilThing_Skill, skill);
    MilDescribe_SkillFacts(skill, facts, sizeof(facts));
    MilPaint_TextFit(p, kMilFace_Strong, 30, x, y, w - cost, kMilAlign_Left, MilUi_SkillInk(skill), name ? name : "?");
    MilPaint_TextFit(p, kMilFace_Text, 23, x, y + 35, w, kMilAlign_Left, MilTheme_Dim(), facts);
    y += 74;
  }
  if (!count) MilPaint_Text(p, kMilFace_Text, 28, x, y, kMilAlign_Left, MilTheme_Dim(), "Normal attacks only"), y += 50;
  return y - top;
}

/* ---- The bag ---- */

enum { kMostEntries = 32, kSecondColumn = 16 };
typedef struct Bag {
  const char *tab;
  struct { const MilWords *name, *count; int line, column; } entry[kMostEntries];
  int count, lines, chosen; /* chosen is -1 if the cursor is elsewhere */
  bool more;
} Bag;

/* The list as the game shows it: two columns, and the tab above. */
static void ReadBag(const MilLayers *l, bool english, Bag *b) {
  enum { kTabRow = 3, kFirstRow = 32, kMoreBelow = 0xD0 };
  static MilTextLayer list;
  const MilLine *line;
  const int count = MilPage_Lines(2, english, &line), *c = l->cursor, middle = (c[1] + c[3]) / 2;
  const bool cursor = c[2] > c[0], right = (c[0] + c[2]) / 2 >= kSecondColumn * 8;
  memset(b, 0, sizeof(*b));
  b->chosen = -1;
  for (int i = 0; i < count; i++) {
    if (line[i].row == kTabRow) b->tab = line[i].piece[line[i].count - 1].text;
    if (line[i].row < kFirstRow) continue;
    for (int k = 0; k < line[i].count && b->count < kMostEntries; k++) {
      const MilWords *piece = &line[i].piece[k];
      if (piece->figures) {
        if (b->count && b->entry[b->count - 1].line == b->lines) b->entry[b->count - 1].count = piece;
        continue;
      }
      if (piece->thing != kMilThing_Item) continue;
      const int column = piece->first >= kSecondColumn;
      if (cursor && middle >= line[i].y - 4 && middle < line[i].y + 12 && right == column) b->chosen = b->count;
      b->entry[b->count].line = b->lines, b->entry[b->count].column = column;
      b->entry[b->count++].name = piece;
    }
    b->lines++;
  }
  MilTextLayer_Read(&list, 2, kMilFieldHeight);
  for (int row = kFirstRow; row < MilTextLayer_Rows(&list); row++)
    for (int x = kSecondColumn; x < kMilColumns; x++)
      b->more |= At(&list, row, x) == kMoreBelow && MilTextLayer_RowTop(&list, row, kMilFieldHeight) >= 0;
}

/* What cannot be worn is dark on the game's page. */
static bool IsDark(uint32_t color) { return (color >> 16 & 255) + (color >> 8 & 255) + (color & 255) < 3 * 160; }

static float List(MilPaint *p, const Bag *b, float x, float y, float w) {
  enum { kRow = 46, kBetween = 26 };
  const float column = (w - kBetween) / 2;
  for (int i = 0; i < b->count; i++) {
    const MilWords *name = b->entry[i].name, *count = b->entry[i].count;
    const float left = x + (float)b->entry[i].column * (column + kBetween), at = y + (float)b->entry[i].line * kRow;
    const uint32_t ink = i != b->chosen && IsDark(name->color) ? MilTheme_Dim() : MilTheme_Text();
    if (i == b->chosen) MilUi_Cursor(p, left - 12, at - 3, column + 24, kRow - 4);
    MilUi_Piece(p, name, kMilFace_Text, 29, left, at, column - (count ? 42 : 0), kMilAlign_Left, ink);
    if (count) MilUi_Piece(p, count, kMilFace_Strong, 28, left + column, at, 40, kMilAlign_Right, ink);
  }
  if (b->more) MilIcon_Draw(p, kMilIcon_Down, x + w / 2, y + (float)b->lines * kRow + 6, 20, MilTheme_Gold());
  if (!b->count) MilPaint_Text(p, kMilFace_Text, 28, x, y, kMilAlign_Left, MilTheme_Dim(), "Nothing");
  return (float)(b->lines ? b->lines : 1) * kRow + 14;
}

/* Where on the body the cursor is while taking something off, or -1. */
static int ChosenSlot(const MilLayers *l) {
  enum { kFirstTop = 25, kHigh = 14, kRight = 128 };
  const int *c = l->cursor, middle = (c[1] + c[3]) / 2;
  return c[2] > c[0] && c[2] <= kRight && middle >= kFirstTop && middle < kFirstTop + kSlots * kHigh
      ? (middle - kFirstTop) / kHigh : -1;
}

/* The points of a new level, or the question that ends it. */
static void Asked(MilPaint *p, const Sheet *s, float x, float y, float w) {
  char text[48];
  snprintf(text, sizeof(text), s->asking ? "Keep it like this?" : "Points left: %d", Word(&g_ram[kPointsLeft]));
  MilPaint_TextFit(p, kMilFace_Strong, 36, x, y, w, kMilAlign_Left, MilTheme_Gold(), text);
  for (int i = 0; i < 2 && s->asking; i++) {
    const float left = x + (float)i * 150;
    if (s->no == (i == 1)) MilUi_Cursor(p, left - 14, y + 60, 120, 46);
    MilPaint_Text(p, kMilFace_Strong, 32, left + 46, y + 63, kMilAlign_Center, MilTheme_Text(), i ? "No" : "Yes");
  }
}

/* "LIGHT" and the like, which the game only writes on a demon's page. */
static void Nature(char *out, size_t size) {
  const MilLine *lines;
  const int count = MilPage_Lines(1, true, &lines);
  *out = 0;
  for (int i = 0; i < count; i++) {
    if (lines[i].row != 6) continue;
    const char *text = lines[i].piece[lines[i].count - 1].text;
    if (!text || *text < 'A' || *text > 'Z') return;
    snprintf(out, size, "%s", text);
  }
  for (char *c = out; *c; c++) {
    if (*c == '/' || *c == ' ') {
      *c = 0;
      break;
    }
    if (c > out && *c >= 'A' && *c <= 'Z') *c = (char)(*c - 'A' + 'a');
  }
}

/* The hero's demons, and how many the computer can hold. Those in the party come first and stand out. */
static void Allies(MilPaint *p, float x, float y, float w) {
  enum { kFirstRoom = 6, kEachMore = 3, kInParty = 0x40, kAcross = 3, kRow = 27, kBetween = 12 };
  const float column = (w - (kAcross - 1) * kBetween) / kAcross;
  int count = 0;
  for (int here = 1; here >= 0; here--)
    for (int i = 0; i < kMilStock; i++) {
      const uint8_t *r = &g_ram[kRecords + (kPeople + i) * kRecordSize];
      if (!(r[kFlags + 1] & kUsed) || !(r[kFlags + 1] & kInParty) == here) continue;
      const char *name = MilScript_Shown(kMilThing_Demon, Word(r + kKind));
      MilPaint_TextFit(p, kMilFace_Text, 24, x + (float)(count % kAcross) * (column + kBetween),
                       y + 38 + (float)(count / kAcross) * kRow, column, kMilAlign_Left,
                       here ? MilTheme_Text() : MilTheme_Dim(), name ? name : "?");
      count++;
    }
  char text[48];
  snprintf(text, sizeof(text), "Demons  %d of %d", count, kFirstRoom + kEachMore * Word(&g_ram[kMoreRoom]));
  Heading(p, x, y, w, text);
}

bool MilUi_StatusText(const MilLayers *l, char *page, size_t page_size, char *choice, size_t size) {
  static const char *const kNamesOf[kFigureCount] = {"Sword attack", "Sword accuracy", "", "", "Gun attack", "Gun accuracy",
                                                     "Defense", "Evasion", "Magic power", "Magic effect"};
  enum { kChoosing = 0x00CD9A };
  static Bag bag;
  Sheet s;
  if (!Find(&s) || !(s.sharing || s.changing || s.carrying)) return false;
  if (s.sharing) {
    const int row = g_ram[kPointRow] % kStatCount;
    if (s.asking) snprintf(choice, size, "%s Keep it like this?", s.no ? "No." : "Yes.");
    else snprintf(choice, size, "%s %d. Points left: %d", kStatNames[row], s.record[kStats + row] + Extra(&s, row),
                  Word(&g_ram[kPointsLeft]));
    return true;
  }
  ReadBag(l, true, &bag);
  const int slot = s.changing ? ChosenSlot(l) : -1;
  const int item = slot >= 0 ? s.record[kWorn + slot] : bag.chosen >= 0 ? bag.entry[bag.chosen].name->number : -1;
  const char *name = item >= 0 && item != kNothing ? MilScript_NameOf(kMilThing_Item, item) : NULL;
  snprintf(page, page_size, "%s", s.carrying ? bag.tab ? bag.tab : "Items" : "Equipment");
  if (!name && slot < 0 && (bag.count || MilGameState_WaitsAt() != kChoosing)) return true; /* the pages are turning */
  size_t n = (size_t)snprintf(choice, size, "%s%s%s", slot >= 0 ? kSlot[slot] : "", slot >= 0 ? ": " : "",
                              name ? name : "Nothing");
  if (slot < 0 && bag.chosen >= 0 && bag.entry[bag.chosen].count && n < size)
    n += (size_t)snprintf(choice + n, size - n, " %s", bag.entry[bag.chosen].count->latin);
  for (int i = 0; s.changing && i < kFigureCount; i++) {
    const int now = Word(s.record + kFigures + 2 * i);
    if (*kNamesOf[i] && s.then[i] >= 0 && s.then[i] != now && n < size)
      n += (size_t)snprintf(choice + n, size - n, ". %s %d to %d", kNamesOf[i], now, s.then[i]);
  }
  return true;
}

/* Of a record; people are named by the player. */
static const char *RecordName(int offset, char *name, size_t size) {
  const uint8_t *r = &g_ram[kRecords + offset];
  const int id = Word(r + kKind);
  if (offset >= kPeople * kRecordSize) return MilScript_Shown(kMilThing_Demon, id);
  *name = 0;
  MilScript_ShownName(&g_ram[kNames + 8 * (id & 15)], name, size);
  return name;
}

static void Key(MilPaint *p, bool next, float x, float y) {
  const char *key = MilBook_TurnName(next);
  const float w = MilPaint_TextWidth(p, kMilFace_Strong, 24, key) + 26;
  MilUi_Box(p, kMilBox_Tag, x, y, w, 38, MilTheme_Gold());
  MilPaint_Text(p, kMilFace_Strong, 24, x + w / 2, y + 4, kMilAlign_Center, MilTheme_Gold(), key);
}

/* In the heading, between `from` and `right`: who comes before and after, and where one is. */
static void Turning(MilPaint *p, const MilViewing *v, float from, float right) {
  enum { kNameSize = 27, kMiddle = 130, kSpace = 14 };
  char text[32], name[48];
  const float key = MilPaint_TextWidth(p, kMilFace_Strong, 24, MilBook_TurnName(true)) + 26;
  const float most = fminf(230, (right - from - kMiddle - 2 * key - 6 * kSpace) / 2);
  const bool names = most > 90;
  float x = right - key;
  Key(p, true, x, 34);
  x -= kSpace;
  if (names) MilPaint_TextFit(p, kMilFace_Text, kNameSize, x, 38, most, kMilAlign_Right, MilTheme_Dim(),
                              RecordName(v->next, name, sizeof(name)));
  x -= (names ? most + kSpace : 0) + kMiddle / 2;
  const bool two = v->party || v->reserve;
  snprintf(text, sizeof(text), "%d / %d", v->place + 1, v->count);
  MilPaint_Text(p, kMilFace_Strong, 30, x, two ? 16 : 34, kMilAlign_Center, MilTheme_Text(), text);
  if (two) MilPaint_Text(p, kMilFace_Strong, 24, x, 56, kMilAlign_Center, MilTheme_Gold(), v->reserve ? "Reserve" : "Party");
  x -= kMiddle / 2 + kSpace;
  if (names) MilPaint_TextFit(p, kMilFace_Text, kNameSize, x - most, 38, most, kMilAlign_Left, MilTheme_Dim(),
                              RecordName(v->previous, name, sizeof(name)));
  x -= names ? most + kSpace : 0;
  Key(p, false, x - MilPaint_TextWidth(p, kMilFace_Strong, 24, MilBook_TurnName(false)) - 26, 34);
}

bool MilUi_Status(MilFrame *f) {
  static const MilAlign kEnd[] = {kMilAlign_Left, kMilAlign_Center, kMilAlign_Right};
  Sheet s;
  if (!Find(&s)) return false;
  MilPaint *p = &f->paint;
  const uint8_t *r = s.record;
  const int id = Word(r + kKind), level = r[kLevel], alignment = r[kAlignment];
  const MilAlignment side = MilGameState_AlignmentOf(alignment);
  /* Whoever is asked about is nobody's yet and comes with a question. */
  const bool asked = f->page->box || s.offset >= (kPeople + kMilStock) * kRecordSize;
  const float m = 40, top = 128, bottom = p->height - (asked ? 214 : 36), all = p->width - 2 * m - 2 * kGap;
  const float wa = all * 0.31f, wb = all * 0.33f, wc = all - wa - wb, xa = m, xb = xa + wa + kGap, xc = xb + wb + kGap;
  char text[128], name[48] = "", nature[24] = "";

  MilUi_SetTone(kMilTone_Person);
  MilUi_Page(p);
  MilUi_Header(p, 104);
  MilPaint_Fill(p, 0, 0, 10, 104 - MilPaint_Dot(p, 2), MilTheme_Alignment(side));
  const char *known = name;
  if (s.person) MilScript_ShownName(&g_ram[kNames + 8 * (id & 15)], name, sizeof(name));
  else known = MilScript_Shown(kMilThing_Demon, id);
  const float used = MilPaint_Text(p, kMilFace_Strong, 60, m, 18, kMilAlign_Left, MilTheme_Text(), known ? known : "?");
  const char *race = s.person ? MilUi_HumanName() : MilScript_Shown(kMilThing_Race, MilScript_RaceOf((uint32_t)id));
  snprintf(text, sizeof(text), "%s   Lv %d", race ? race : "", level);
  float ends = m + used + 28;
  ends += MilPaint_Text(p, kMilFace_Text, 34, ends, 41, kMilAlign_Left, MilTheme_Dim(), text) + 28;
  const char *condition = MilUi_Condition(Word(r + kCondition));
  MilViewing viewing;
  const bool turns = !asked && !s.carrying && !s.changing && !s.sharing && MilRoster_Viewing(&viewing) &&
      viewing.count > 1;
  const float health = MilPaint_Text(p, kMilFace_Strong, 34, turns ? ends : p->width - m, 38, turns ? kMilAlign_Left
                                     : kMilAlign_Right, condition ? MilTheme_Bad() : MilTheme_Good(),
                                     condition ? condition : "Healthy");
  if (turns) Turning(p, &viewing, ends + health + 28, p->width - m);

  static Bag bag;
  if (s.changing || s.carrying) ReadBag(f->layers, g_mil_config.english, &bag);
  if (s.changing) {
    const int slot = ChosenSlot(f->layers);
    const int item = slot >= 0 ? r[kWorn + slot] : bag.chosen >= 0 ? bag.entry[bag.chosen].name->number : -1;
    Panel(p, xa, top, wa, bottom - top, slot >= 0);
    Heading(p, xa + kPad, top + 18, wa - 2 * kPad, "Equipment");
    Worn(p, &s, slot, xa + kPad, top + 62, wa - 2 * kPad, bottom - top - 80);
    Panel(p, xb, top, wb, 428, false);
    Heading(p, xb + kPad, top + 18, wb - 2 * kPad, "In battle");
    Fighting(p, &s, xb + kPad, top + 62, wb - 2 * kPad, 352);
    const float next = top + 428 + kGap;
    Panel(p, xb, next, wb, bottom - next, false);
    Heading(p, xb + kPad, next + 18, wb - 2 * kPad, "Abilities");
    Stats(p, &s, xb + kPad, next + 60, wb - 2 * kPad);
    Panel(p, xc, top, wc, bottom - top, slot < 0);
    Heading(p, xc + kPad, top + 18, wc - 2 * kPad, "Items");
    const float under = top + 62 + List(p, &bag, xc + kPad, top + 62, wc - 2 * kPad);
    if (item >= 0 && item != kNothing) {
      MilPaint_Fill(p, xc + kPad, under + 6, wc - 2 * kPad, 1.5f, MilTheme_Edge());
      MilUi_Details(p, kMilThing_Item, item, xc + kPad, under + 22, wc - 2 * kPad, true);
    }
    if (f->page->box) MilUi_Message(f, p->height - 24);
    return true;
  }

  /* How they are. */
  const float tall = asked ? 300 : 380;
  float y = top;
  if (s.person ? MilUi_PersonPortrait(p, id & 15, xa, y, wa, tall) : MilUi_DemonPortrait(p, id, xa, y, wa, tall))
    y += tall + kGap;
  const bool learns = s.person && level < kLastLevel, magic = Word(r + kMostMp) != 0;
  const float h = 152 + (learns ? 86 : 0) + (magic ? 74 : 0);
  Panel(p, xa, y, wa, h, s.person && !s.equipment && !s.sharing && !s.carrying);
  float line = y + 20;
  const float inner = wa - 2 * kPad;
  Points(p, xa + kPad, line, inner, "HP", Word(r + kHp), Word(r + kMostHp), 0xFF2E9E62, MilTheme_Good());
  line += 74;
  if (magic) {
    Points(p, xa + kPad, line, inner, "MP", Word(r + kMp), Word(r + kMostMp), 0xFF3A62C8, 0xFF8FB4FF);
    line += 74;
  }
  if (learns) {
    Experience(p, xa + kPad, line + 4, inner, Word(r + kExperience) | r[kExperience + 2] << 16, level);
    line += 86;
  }
  MilUi_AlignmentGauge(p, xa + kPad, line + 14, inner, 9, alignment);
  for (int i = 0; i < 3; i++) /* its own side stands out */
    MilPaint_Text(p, i == (int)side ? kMilFace_Strong : kMilFace_Text, i == (int)side ? 24 : 20,
                  xa + kPad + inner * 0.5f * (float)i, line + (i == (int)side ? 26 : 28), kEnd[i],
                  i == (int)side ? MilTheme_Alignment(side) : MilTheme_Dim(), MilUi_SideName((MilAlignment)i));
  y += h + kGap;
  if (s.sharing) {
    const float high = s.asking ? 142 : 84;
    Panel(p, xa, y, wa, high, true);
    Asked(p, &s, xa + kPad, y + 20, inner);
  } else if (s.person) {
    Panel(p, xa, y, wa, bottom - y, false);
    Heading(p, xa + kPad, y + 16, inner, "Resistances");
    MilUi_PersonTakes(p, s.offset / kRecordSize, 22, 96, xa + kPad, y + 54, inner, true);
  } else {
    MilDemon demon;
    Nature(nature, sizeof(nature));
    if (MilDemon_Read(id, &demon) && y + 70 <= bottom) {
      const bool both = *nature && y + 120 <= bottom;
      Panel(p, xa, y, wa, both ? 114 : 70, false);
      MilPaint_Text(p, kMilFace_Text, 28, xa + kPad, y + 16, kMilAlign_Left, MilTheme_Text(), "MAG per step");
      snprintf(text, sizeof(text), "%d.%d", demon.upkeep / 10, demon.upkeep % 10);
      MilPaint_Text(p, kMilFace_Strong, 30, xa + kPad + inner, y + 15, kMilAlign_Right, MilTheme_Text(), text);
      if (both) MilPaint_Text(p, kMilFace_Text, 28, xa + kPad, y + 60, kMilAlign_Left, MilTheme_Text(), "Nature");
      if (both) MilPaint_Text(p, kMilFace_Strong, 30, xa + kPad + inner, y + 59, kMilAlign_Right, MilTheme_Text(), nature);
    }
  }

  if (s.carrying) {
    Panel(p, xb, top, wb, bottom - top, true);
    Heading(p, xb + kPad, top + 18, wb - 2 * kPad, bag.tab ? bag.tab : "Items");
    List(p, &bag, xb + kPad, top + 66, wb - 2 * kPad);
    const int item = bag.chosen >= 0 ? bag.entry[bag.chosen].name->number : -1;
    const float needs = item >= 0 ? MilUi_Details(p, kMilThing_Item, item, 0, 0, wc - 2 * kPad, false) : 0;
    if (needs > 0) Panel(p, xc, top, wc, needs + 40, false);
    if (needs > 0) MilUi_Details(p, kMilThing_Item, item, xc + kPad, top + 22, wc - 2 * kPad, true);
    if (f->page->box) MilUi_Message(f, p->height - 24);
    return true;
  }

  /* What they can do. */
  Panel(p, xb, top, wb, 352, s.sharing && !s.asking);
  Heading(p, xb + kPad, top + 18, wb - 2 * kPad, "Abilities");
  Stats(p, &s, xb + kPad, top + 60, wb - 2 * kPad);
  const float second = top + 352 + kGap;
  Panel(p, xb, second, wb, bottom - second, false);
  Heading(p, xb + kPad, second + 18, wb - 2 * kPad, "In battle");
  const float allies = s.offset ? 0 : 156;
  Fighting(p, &s, xb + kPad, second + 62, wb - 2 * kPad, bottom - second - 76 - allies);
  if (allies > 0) Allies(p, xb + kPad, bottom - allies, wb - 2 * kPad);

  Panel(p, xc, top, wc, bottom - top, s.equipment);
  const float right = xc + kPad, column = wc - 2 * kPad;
  if (s.person) {
    Heading(p, right, top + 18, column, "Equipment");
    Worn(p, &s, -1, right, top + 62, column, bottom - top - 80);
    return true;
  }
  const bool tell = MilUi_MayTell(g_mil_config.enemy_info, id);
  const float takes = tell ? MilUi_Takes(p, id, false, 24, 108, right, 0, column, false) + 56 : 0;
  Heading(p, right, top + 18, column, "Skills");
  y = top + 62;
  y += Skills(p, &s, right, y, column, bottom - y - takes - 14);
  if (tell) {
    Heading(p, right, y + 4, column, "Resistances");
    MilUi_Takes(p, id, false, 24, 108, right, y + 46, column, true);
  }
  if (f->page->box) MilUi_Message(f, p->height - 24);
  return true;
}
