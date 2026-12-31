#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "game/battle.h"
#include "remaster/ui.h"
#include "ui/script.h"

/* WRAM offsets; the fields are relative to a record. */
enum {
  kOrder = 0x0400, kRecords = 0x1000, kRecordSize = 0x60, kRecordsEnd = 0x0A80, kNames = 0x0310, kPeople = 6,
  kFlags = 0x00, kCondition = 0x02, kKind = 0x04, kLevel = 0x0A, kHp = 0x10, kMostHp = 0x12, kMp = 0x14, kMostMp = 0x16,
  kAlignment = 0x4E, kPlaces = kMilMembers, kNoFigure = -2, kInParty = 0x40, /* of the flags' second byte */
};

typedef struct Card {
  char name[48];
  const MilWords *piece; /* the name in the game's characters, without the English text */
  const char *race, *condition;
  char deed[32]; /* what they are going to do in this round */
  int level, hp, most_hp, mp, most_mp;
  MilAlignment alignment;
  bool marked, commanded; /* the cursor is on them; they are being told what to do */
} Card;

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

/* The worst of what is wrong, by the game's order from bit 15 down. */
const char *MilUi_Condition(int bits) {
  static const char *const kWords[16] = {"Dead", "Undead", "Stone", "Paralyzed", "Fly", "Bat", "Charmed", "Frozen",
                                         "Shocked", "Asleep", "Bound", "Panicked", "Happy", "Poisoned", "Closed",
                                         "Cursed"};
  for (int i = 0; i < 16; i++)
    if (bits & 0x8000 >> i) return kWords[i];
  return NULL;
}

/* The figures on the game's own list, and those it showed when the party healed itself. The game does not know of that,
 * and leaves the old ones there until it writes the list again. */
static struct { int hp, mp, old_hp, old_mp; } s_list[kPlaces];

void MilUi_PartyHealed(void) {
  for (int i = 0; i < kPlaces; i++) s_list[i].old_hp = s_list[i].hp, s_list[i].old_mp = s_list[i].mp;
}

void MilUi_ForgetParty(void) {
  for (int i = 0; i < kPlaces; i++) s_list[i].old_hp = s_list[i].old_mp = kNoFigure;
}

/* Somebody by their record. False if there is nobody. */
static bool ReadRecord(int offset, Card *c) {
  enum { kPerson = 0x8000, kUsed = 0x80 };
  const int at = kRecords + offset;
  memset(c, 0, sizeof(*c));
  if (offset < 0 || offset % kRecordSize || offset >= kRecordsEnd || !(g_ram[at + kFlags + 1] & kUsed)) return false;
  c->level = g_ram[at + kLevel];
  c->hp = Word(at + kHp), c->most_hp = Word(at + kMostHp);
  c->mp = Word(at + kMp), c->most_mp = Word(at + kMostMp);
  c->condition = MilUi_Condition(Word(at + kCondition));
  const int kind = Word(at + kKind), person = kind & 0xFF;
  if (kind & kPerson) {
    if (person < kPeople) MilScript_ShownName(&g_ram[kNames + 8 * person], c->name, sizeof(c->name));
    c->race = MilUi_HumanName();
  } else {
    const char *name = MilScript_Shown(kMilThing_Demon, kind);
    snprintf(c->name, sizeof(c->name), "%s", name ? name : "");
    c->race = MilScript_Shown(kMilThing_Race, MilScript_RaceOf((uint32_t)kind));
  }
  c->alignment = MilGameState_AlignmentOf(g_ram[at + kAlignment]);
  return true;
}

static void Deed(int record, char *out, size_t size) {
  static const char *const kDeeds[kMilDeeds] = {"", "Sword", "Attack", "Gun", "Extra", "COMP", "Magic", "Item", "Return", "Defend"};
  int skill;
  const int deed = MilBattle_Deed(record, &skill);
  const char *name = skill >= 0 ? MilScript_Shown(kMilThing_Skill, skill) : NULL;
  snprintf(out, size, "%s", name ? name : kDeeds[deed]);
}

/* Who stands in a place of the party. */
static bool ReadCard(const MilPage *page, int place, Card *c) {
  static int last_record[kPlaces] = {-1, -1, -1, -1, -1, -1};
  const MilMember *m = &page->member[place];
  const int record = Word(kOrder + 2 * place);
  if (!ReadRecord(record, c) || (page->party && !m->shown)) return false;
  const bool swapped = record != last_record[place];
  if (swapped) s_list[place].old_hp = s_list[place].old_mp = kNoFigure, last_record[place] = record;
  const bool another = (swapped && !MilBattle_On()) ||
      (m->name.thing == kMilThing_Demon && m->name.number != Word(kRecords + record + kKind));
  if (page->party && !another) { /* what the game shows, which follows what it tells */
    if (m->hp != s_list[place].old_hp || m->mp != s_list[place].old_mp) {
      if (m->hp >= 0) c->hp = m->hp;
      if (m->mp >= 0) c->mp = m->mp;
      s_list[place].old_hp = s_list[place].old_mp = kNoFigure;
    }
    s_list[place].hp = m->hp, s_list[place].mp = m->mp;
    if (!m->name.text) c->piece = &m->name;
  }
  c->marked = page->cursor_member == place || page->next == place;
  c->commanded = page->cursor_member < 0 && MilBattle_Commanded() == Word(kOrder + 2 * place);
  Deed(Word(kOrder + 2 * place), c->deed, sizeof(c->deed));
  if (*c->name && (!c->piece || c->piece->last <= c->piece->first)) c->piece = NULL;
  return true;
}

static uint32_t HealthColor(int hp, int most) {
  return hp * 4 <= most ? MilTheme_Bad() : hp * 2 <= most ? 0xFFFFD166 : MilTheme_Good();
}

static void Figure(MilPaint *p, float x, float y, float w, const char *label, int value, int most, uint32_t color) {
  char text[16], limit[16];
  MilPaint_Text(p, kMilFace_Strong, 20, x, y + 9, kMilAlign_Left, MilTheme_Dim(), label);
  snprintf(limit, sizeof(limit), "/%d", most);
  const float small = MilPaint_Text(p, kMilFace_Text, 21, x + w, y + 8, kMilAlign_Right, MilTheme_Dim(), limit);
  snprintf(text, sizeof(text), "%d", value);
  MilPaint_Text(p, kMilFace_Strong, 31, x + w - small - 2, y, kMilAlign_Right,
                value * 4 <= most && most ? color : MilTheme_Text(), text);
}

static void DrawCard(MilFrame *f, const Card *c, int place, float x, float y, float w, float h) {
  MilPaint *p = &f->paint;
  enum { kFigureFrom = 176 /* so high has a card to be for it */ };
  const float pad = 16, inner = w - 2 * pad;
  MilUi_Box(p, kMilBox_Card, x, y, w, h, c->marked || c->commanded ? MilTheme_Gold() : MilTheme_Edge());
  if (!c->marked && !c->commanded && c->alignment != kMilAlignment_Neutral)
    MilPaint_Fill(p, x, y, MilPaint_Dot(p, 2), h, MilTheme_Alignment(c->alignment));
  char text[64];
  snprintf(text, sizeof(text), "%d", place + 1);
  MilPaint_Text(p, kMilFace_Strong, 20, x + w - 12, y + 6, kMilAlign_Right, MilTheme_Dim(), text);
  const uint32_t ink = c->hp <= 0 ? MilTheme_Bad() : c->commanded ? MilTheme_Gold() : MilTheme_Text();
  if (c->piece) MilUi_Piece(p, c->piece, kMilFace_Strong, 32, x + pad, y + 8, inner - 26, kMilAlign_Left, ink);
  else MilPaint_TextFit(p, kMilFace_Strong, 32, x + pad, y + 8, inner - 26, kMilAlign_Left, ink, c->name);
  const bool low = h < 150; /* no line left at the foot */
  float wide = inner;
  if (c->condition && low)
    wide -= 16 + MilPaint_Text(p, kMilFace_Strong, 22, x + w - pad, y + 43, kMilAlign_Right, MilTheme_Gold(), c->condition);
  if (*c->deed && low)
    wide -= 16 + MilPaint_TextFit(p, kMilFace_Strong, 22, x + pad + wide, y + 43, wide * 0.5f, kMilAlign_Right, MilTheme_Law(), c->deed);
  snprintf(text, sizeof(text), "Lv %d   %s", c->level, c->race ? c->race : "");
  MilPaint_TextFit(p, kMilFace_Text, 21, x + pad, y + 44, wide, kMilAlign_Left, MilTheme_Dim(), text);
  /* Below each other, or side by side in a card that is low and wide. */
  const bool beside = (h - 78) / 3 < 46 && inner > 300;
  const float step = beside ? 0 : (h - 78) / 3, half = beside ? (inner - 24) / 2 : inner, mp = x + pad + inner - half;
  Figure(p, x + pad, y + 70, half, "HP", c->hp, c->most_hp, MilTheme_Bad());
  MilUi_Gauge(p, x + pad, y + 104, half, 8, c->most_hp ? (float)c->hp / (float)c->most_hp : 0, 0xFF2E9E62,
              HealthColor(c->hp, c->most_hp));
  if (c->most_mp) {
    Figure(p, mp, y + 70 + step, half, "MP", c->mp, c->most_mp, MilTheme_Law());
    MilUi_Gauge(p, mp, y + 104 + step, half, 8, (float)c->mp / (float)c->most_mp, 0xFF3A62C8, 0xFF8FB4FF);
  }
  if (low) return;
  const float foot = y + h - 34;
  float ill = 0;
  if (h >= kFigureFrom) { /* the figure of the original's cards, whose place the order takes in a fight */
    if (c->condition)
      MilPaint_TextFit(p, kMilFace_Strong, 22, x + w - pad, foot - 1, inner * 0.6f, kMilAlign_Right, MilTheme_Gold(), c->condition);
    if (!*c->deed) {
      MilUi_Imp(p, x + pad, y + h - 41, 2.3f);
      return;
    }
    const float wide = fminf(MilPaint_TextWidth(p, kMilFace_Strong, 24, c->deed) + 22, inner);
    MilUi_Box(p, kMilBox_Tag, x + pad, foot - 8, wide, 33, MilTheme_Edge());
    MilPaint_TextFit(p, kMilFace_Strong, 24, x + pad + wide / 2 + 1, foot - 5, wide - 16, kMilAlign_Center, MilTheme_Text(),
                     c->deed);
    return;
  }
  if (c->condition)
    ill = 12 + MilPaint_TextFit(p, kMilFace_Strong, 22, x + w - pad, foot, inner * 0.5f, kMilAlign_Right, MilTheme_Gold(), c->condition);
  if (*c->deed) MilPaint_TextFit(p, kMilFace_Strong, 24, x + pad, foot, inner - ill, kMilAlign_Left, MilTheme_Law(), c->deed);
}

void MilUi_PartyColumn(MilFrame *f, float x, float y, float w, float h) {
  enum { kGap = 8, kMost = 150 };
  const float row = fminf((h - (kPlaces - 1) * kGap) / kPlaces, kMost);
  for (int i = 0; i < kPlaces; i++, y += row + kGap) {
    Card c;
    if (ReadCard(f->page, i, &c)) DrawCard(f, &c, i, x, y, w, row);
  }
}

void MilUi_Party(MilFrame *f) {
  enum { kGap = 12, kLeastWidth = 236 };
  MilPaint *p = &f->paint;
  const float room = p->width - 2 * f->margin;
  const int columns = (room - (kPlaces - 1) * kGap) / kPlaces < kLeastWidth ? 3 : kPlaces, rows = kPlaces / columns;
  const float w = (room - (float)(columns - 1) * kGap) / (float)columns;
  const float top = f->cards_y, h = (f->strip_y - top - 8 - (float)(rows - 1) * kGap) / (float)rows;
  for (int i = 0; i < kPlaces; i++) {
    Card c;
    const float x = f->margin + (float)(i % columns) * (w + kGap), y = top + (float)(i / columns) * (h + kGap);
    if (ReadCard(f->page, i, &c)) DrawCard(f, &c, i, x, y, w, h);
    else {
      MilUi_Box(p, kMilBox_Card, x, y, w, h, MilTheme_Edge());
      MilPaint_Text(p, kMilFace_Strong, 30, x + w / 2, y + h / 2 - 20, kMilAlign_Center, 0xFF0C1212, "EMPTY");
    }
  }
}

bool MilUi_UpperText(const MilPage *page, char *out, size_t size) {
  const int i = page->cursor_upper;
  Card c;
  if (i < 0 || i >= page->uppers) return false;
  const MilUpper *u = &page->upper[i];
  const bool there = ReadRecord(u->record, &c);
  if (page->ordering) {
    size_t n = (size_t)snprintf(out, size, "Place %d. %s", i + 1, there ? c.name : "Empty");
    if (page->next >= 0 && ReadCard(page, page->next, &c) && n < size) snprintf(out + n, size - n, ". Next: %s", c.name);
    return true;
  }
  if (!there) snprintf(out, size, "Empty");
  else if (g_ram[kRecords + u->record + kFlags + 1] & kInParty) snprintf(out, size, "%s. In party", c.name);
  else if (u->cost) snprintf(out, size, "%s. Level %d. HP %d of %d. %d Macca", c.name, c.level, c.hp, c.most_hp, u->cost);
  else snprintf(out, size, "%s. Level %d. HP %d of %d", c.name, c.level, c.hp, c.most_hp);
  return true;
}

/* The cards above the party's: whom to summon, to dismiss or to send back, and the places of a new order. */
void MilUi_Uppers(MilFrame *f) {
  enum { kAcross = 3, kGap = 12, kHead = 62, kMostWidth = 560, kMostHeight = 230 };
  MilPaint *p = &f->paint;
  const MilPage *page = f->page;
  const int rows = (page->uppers + kAcross - 1) / kAcross;
  const float w = fminf((p->width - 2 * f->margin - (kAcross - 1) * kGap) / kAcross, kMostWidth);
  const float wide = kAcross * w + (kAcross - 1) * kGap;
  const float left = (p->width - wide) / 2, room = f->view_h - f->margin - kHead - kGap - 14;
  const float h = fminf((room - (float)(rows - 1) * kGap) / (float)rows, kMostHeight);
  const float head = f->margin + (room - (float)rows * h - (float)(rows - 1) * kGap) / 2, top = head + kHead + kGap;
  char text[96];
  Card c;
  snprintf(text, sizeof(text), "%.95s", page->message);
  if (page->ordering && page->next >= 0 && ReadCard(page, page->next, &c))
    snprintf(text, sizeof(text), "A place for %s", c.name);
  if (*text && !page->asks && !page->waiting) {
    MilUi_Box(p, kMilBox_Window, left, head, wide, kHead, MilTheme_Edge());
    MilPaint_TextFit(p, kMilFace_Text, 34, left + 24, head + 10, wide - 48, kMilAlign_Left, MilTheme_Text(), text);
  }
  for (int i = 0; i < page->uppers; i++) {
    const MilUpper *u = &page->upper[i];
    const float x = left + (float)(i % kAcross) * (w + kGap), y = top + (float)(i / kAcross) * (h + kGap);
    const bool here = !page->ordering && u->record >= 0 && g_ram[kRecords + u->record + kFlags + 1] & kInParty;
    if (ReadRecord(u->record, &c)) {
      c.marked = i == page->cursor_upper;
      if (here || u->cost) c.condition = NULL;
      DrawCard(f, &c, i, x, y, w, h);
      if (here) MilPaint_Fill(p, x + 6, y + 6, w - 12, h - 12, 0x90000000);
      if (u->cost) snprintf(text, sizeof(text), "%d Macca", u->cost);
      if (here || u->cost)
        MilPaint_Text(p, kMilFace_Strong, 24, x + w - 16, y + 42, kMilAlign_Right, MilTheme_Gold(), here ? "In party" : text);
      continue;
    }
    MilUi_Box(p, kMilBox_Card, x, y, w, h, i == page->cursor_upper ? MilTheme_Gold() : MilTheme_Edge());
    snprintf(text, sizeof(text), "%d", i + 1);
    MilPaint_Text(p, kMilFace_Strong, page->ordering ? 60 : 28, x + w / 2, y + h / 2 - (page->ordering ? 36 : 18),
                  kMilAlign_Center, MilTheme_Dim(), page->ordering ? text : "Empty");
  }
  if (page->box && (page->asks || page->waiting)) MilUi_Message(f, f->view_y + f->view_h - 18);
}
