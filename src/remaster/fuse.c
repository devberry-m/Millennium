#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/demons.h"
#include "game/fusion.h"
#include "remaster/ui.h"
#include "ui/script.h"

/* The lists of the house of fusion on a page of their own: every row says what it would make. */

enum { kRow = 56, kPad = 26, kNobody = -1 };

/* What comes of some parts: a demon, or a sword if there is a sword among them. */
typedef struct Made {
  bool any;
  int sword;        /* or -1 */
  MilFusion fusion; /* for demons alone */
} Made;

static const char *NameOf(int number, bool sword) {
  const char *name = MilScript_Shown(sword ? kMilThing_Item : kMilThing_Demon, number);
  return name ? name : "?";
}

/* `part` in the order they are chosen. */
static Made Make(const MilHouse *h, const int part[3]) {
  Made m = {false, kNobody, {0}};
  if (!h->swords) {
    m.any = MilFusion_Make(part[0], part[1], h->demons > 2 ? part[2] : kNobody, &m.fusion);
    return m;
  }
  m.sword = MilFusion_Sword(part[0], h->swords > 1 ? part[1] : kNobody, h->demons ? part[h->swords] : kNobody);
  m.any = m.sword >= 0;
  return m;
}

static bool IsLast(const MilHouse *h) { return h->stage == h->demons + h->swords - 1; }

static Made WithRow(const MilHouse *h, int row) {
  int part[3] = {h->picked[0], h->picked[1], kNobody};
  part[h->stage] = h->rows[row];
  return Make(h, part);
}

/* In a few words, and how good that is. */
static uint32_t Judge(const Made *m, char *text, size_t size) {
  MilDemon d;
  if (!m->any) {
    snprintf(text, size, "\xE2\x80\x94");
    return MilTheme_Dim();
  }
  if (m->sword >= 0) {
    snprintf(text, size, "%s", NameOf(m->sword, true));
    return MilTheme_Text();
  }
  const MilFusion *r = &m->fusion;
  if (r->luck) {
    snprintf(text, size, "Random result");
    return MilTheme_Gold();
  }
  MilDemon_Read(r->demon, &d);
  snprintf(text, size, "%s  Lv %d%s", NameOf(r->demon, false), d.level, r->too_strong ? "  level too high" : r->twin
           ? "  already have one" : r->opposed ? "  opposed alignment" : "");
  return r->too_strong || r->twin ? MilTheme_Bad() : r->opposed ? MilTheme_Gold() : MilTheme_Text();
}

/* ---- The right side ---- */

/* What was asked last, for as long as the party stays in the house. Its levels and the moon decide as well. */
static struct {
  bool any;
  MilHouse shown;              /* the last list that was complete: the game takes it away and writes the next line by line */
  int rows[kMilHouseRows + 3]; /* the list that `made` is about */
  int outcomes[3];             /* the parts of a random result */
  MilHouse partners;
} s_asked;

void MilUi_ForgetFusion(void) { memset(&s_asked, 0, sizeof(s_asked)); }

static void Outcomes(MilPaint *p, const MilHouse *h, float x, float y, float w) {
  enum { kMost = 16 };
  static int count;
  static MilOutcome out[kMost];
  int part[3] = {h->picked[0], h->picked[1], kNobody};
  part[h->stage] = h->rows[h->cursor];
  int key[3];
  for (int i = 0; i < 3; i++) key[i] = part[i] + 2; /* nobody is no 0 */
  if (memcmp(s_asked.outcomes, key, sizeof(key)))
    memcpy(s_asked.outcomes, key, sizeof(key)), count = MilFusion_Outcomes(part[0], part[1], part[2], out, kMost);
  MilPaint_Text(p, kMilFace_Strong, 36, x, y, kMilAlign_Left, MilTheme_Gold(), "Random result");
  y += 58;
  for (int i = 0; i < count; i++, y += 38) {
    char text[32];
    MilPaint_TextFit(p, kMilFace_Text, 28, x, y, w * 0.6f, kMilAlign_Left, MilTheme_Text(), NameOf(out[i].demon, false));
    snprintf(text, sizeof(text), "about %d%%", out[i].percent);
    MilPaint_Text(p, kMilFace_Text, 28, x + w * 0.62f, y, kMilAlign_Left, MilTheme_Dim(), text);
  }
}

static void Result(MilPaint *p, const MilHouse *h, const Made *m, float x, float y, float w) {
  const MilFusion *r = &m->fusion;
  if (!m->any) {
    MilPaint_Text(p, kMilFace_Strong, 36, x, y, kMilAlign_Left, MilTheme_Dim(), "No fusion possible");
    return;
  }
  if (m->sword >= 0) {
    MilUi_Details(p, kMilThing_Item, m->sword, x, y, w, true);
    return;
  }
  if (r->luck) {
    Outcomes(p, h, x, y, w);
    return;
  }
  const bool all = g_mil_config.fusion_results == kMilTell_All || MilUi_MayTell(kMilTell_Known, r->demon);
  y += MilUi_DemonPage(p, r->demon, r->skills, all, x, y, w) + 16;
  const char *note = r->too_strong ? "Your level is too low." : r->twin ? "You already have one."
      : r->opposed ? "Its alignment opposes yours, so you cannot summon it." : NULL;
  if (note) MilPaint_Text(p, kMilFace_Strong, 28, x, y, kMilAlign_Left, r->too_strong || r->twin ? MilTheme_Bad()
                          : MilTheme_Gold(), note);
}

/* The first of two: what it makes with each of the others. */
static void Partners(MilPaint *p, const MilHouse *h, float x, float y, float w) {
  enum { kLine = 46 };
  static int with[kMilHouseRows], count;
  static Made made[kMilHouseRows];
  const bool swords = h->demons == 0;
  if (memcmp(&s_asked.partners, h, sizeof(*h))) {
    int stock[kMilStock], demons = h->swords == 1 ? MilDemon_Stock(stock) : 0;
    s_asked.partners = *h, count = 0;
    for (int i = 0; i < (h->swords == 1 ? demons : h->count); i++) {
      if (h->swords != 1 && i == h->cursor) continue;
      const int part[3] = {h->rows[h->cursor], with[count] = h->swords == 1 ? stock[i] : h->rows[i], kNobody};
      made[count++] = Make(h, part);
    }
  }
  char text[96];
  snprintf(text, sizeof(text), "%s with\xE2\x80\xA6", NameOf(h->rows[h->cursor], h->swords > 0));
  MilPaint_TextFit(p, kMilFace_Strong, 36, x, y, w, kMilAlign_Left, MilTheme_Gold(), text);
  y += 62;
  for (int i = 0; i < count; i++, y += kLine) {
    const uint32_t color = Judge(&made[i], text, sizeof(text));
    MilPaint_TextFit(p, kMilFace_Text, 28, x, y, w * 0.36f, kMilAlign_Left, MilTheme_Dim(), NameOf(with[i], swords));
    MilPaint_TextFit(p, kMilFace_Text, 28, x + w * 0.38f, y, w * 0.62f, kMilAlign_Left, color, text);
  }
}

/* ---- The page ---- */

static void Rows(MilPaint *p, const MilHouse *h, const Made *made, float x, float y, float w, float height) {
  const bool swords = h->stage < h->swords;
  const int room = (int)(height / kRow), first = h->cursor >= room ? h->cursor - room + 1 : 0;
  char text[128];
  for (int i = first; i < h->count && i < first + room; i++, y += kRow) {
    const bool chosen = i == h->cursor;
    if (chosen) MilUi_Cursor(p, x - 14, y - 2, w + 28, kRow - 7);
    MilPaint_TextFit(p, kMilFace_Strong, 32, x, y + 3, w * 0.33f, kMilAlign_Left, MilTheme_Text(), NameOf(h->rows[i], swords));
    MilDemon d;
    if (!swords && MilDemon_Read(h->rows[i], &d)) {
      const char *race = MilScript_Shown(kMilThing_Race, d.race);
      snprintf(text, sizeof(text), "%s %d", race ? race : "", d.level);
      MilPaint_TextFit(p, kMilFace_Text, 25, x + w * 0.35f, y + 9, w * 0.21f, kMilAlign_Left,
                       MilTheme_RowInk(chosen, MilTheme_Dim()), text);
    }
    if (!g_mil_config.fusion_results || !IsLast(h)) continue;
    const uint32_t color = MilTheme_RowInk(chosen, Judge(&made[i], text, sizeof(text)));
    MilPaint_TextFit(p, kMilFace_Text, 28, x + w * 0.58f, y + 7, w * 0.42f, kMilAlign_Left, color, text);
  }
}

bool MilUi_Fusion(MilFrame *f) {
  static Made made[kMilHouseRows];
  MilHouse now;
  if (!MilFusion_House(&now)) {
    if (s_asked.any) MilUi_ForgetFusion();
    return false;
  }
  if (now.listed) s_asked.shown = now, s_asked.any = true;
  MilPaint *p = &f->paint;
  MilUi_Ground(p, 0, 0, p->width, p->height);
  if (!s_asked.any) return true;
  const MilHouse *h = &s_asked.shown;
  int key[kMilHouseRows + 3] = {h->demons * 100 + h->swords * 10 + h->stage, h->stage ? h->picked[0] : 0,
                                h->stage > 1 ? h->picked[1] : 0};
  for (int i = 0; i < h->count; i++) key[3 + i] = h->rows[i] + 1;
  if (g_mil_config.fusion_results && IsLast(h) && memcmp(key, s_asked.rows, sizeof(key))) {
    memcpy(s_asked.rows, key, sizeof(key));
    for (int i = 0; i < h->count; i++) made[i] = WithRow(h, i);
  }
  p->fade = 1; /* the game goes dark between its lists */
  MilUi_Ground(p, 0, 0, p->width, p->height);
  MilUi_Header(p, 104);
  static const char *const kWhich[] = {"first", "second", "third"};
  const float m = 40, top = 128, bottom = p->height - 36, left = (p->width - 2 * m) * 0.52f;
  const int same = h->stage < h->swords ? h->swords : h->demons, place = h->stage < h->swords ? h->stage : h->stage - h->swords;
  const char *kind = h->stage < h->swords ? "sword" : "demon";
  char text[160];
  if (same > 1) snprintf(text, sizeof(text), "Choose the %s %s", kWhich[place], kind);
  else snprintf(text, sizeof(text), "Choose the %s", kind);
  const float title = MilPaint_Text(p, kMilFace_Strong, 44, m, 28, kMilAlign_Left, MilTheme_Text(), text);
  int used = 0;
  *text = 0;
  for (int i = 0; i < h->stage && i < 2 && used < (int)sizeof(text); i++)
    used += snprintf(text + used, sizeof(text) - (size_t)used, "%s + ", NameOf(h->picked[i], i < h->swords));
  MilPaint_TextFit(p, kMilFace_Strong, 34, p->width - m, 36, p->width - 2 * m - title - 40, kMilAlign_Right,
                   MilTheme_Gold(), text);

  MilUi_Box(p, kMilBox_Inset, m, top, left, bottom - top, now.shown ? MilTheme_Gold() : MilTheme_Edge());
  Rows(p, h, made, m + kPad, top + 20, left - 2 * kPad, bottom - top - 100);
  if (now.shown) {
    snprintf(text, sizeof(text), "Confirm once more to choose %s", NameOf(h->rows[h->cursor], h->stage < h->swords));
    MilPaint_TextFit(p, kMilFace_Strong, 30, m + kPad, bottom - 58, left - 2 * kPad, kMilAlign_Left, MilTheme_Gold(), text);
  }
  const float x = m + left + 18, w = p->width - m - x;
  MilUi_Box(p, kMilBox_Inset, x, top, w, bottom - top, MilTheme_Edge());
  if (g_mil_config.fusion_results && IsLast(h)) Result(p, h, &made[h->cursor], x + kPad, top + 20, w - 2 * kPad);
  else if (g_mil_config.fusion_results && h->demons + h->swords == 2)
    Partners(p, h, x + kPad, top + 20, w - 2 * kPad);
  else if (h->stage < h->swords) MilUi_Details(p, kMilThing_Item, h->rows[h->cursor], x + kPad, top + 20, w - 2 * kPad, true);
  else MilUi_DemonPage(p, h->rows[h->cursor], NULL, true, x + kPad, top + 20, w - 2 * kPad);
  return true;
}
