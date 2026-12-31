#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/battle.h"
#include "game/demons.h"
#include "game/describe.h"
#include "patches/bugfixes.h"
#include "remaster/lower.h"
#include "remaster/ui.h"
#include "ui/script.h"

/* In a battle: who is there, how they are, and what hurts them. */

/* The enemies' records follow those of the party's demons. */
enum { kFirst = 0x1540, kSize = 0x60, kCount = 8, kUsed = 0x80, kDead = 0x8000, kPad = 18 };

typedef struct Group { int number, level, there, left, hp[kCount], most[kCount], condition[kCount]; } Group;

static int Word(const uint8_t *at) { return at[0] | at[1] << 8; }

/* At most two kinds come at once. */
static int Read(Group *group) {
  int groups = 0;
  memset(group, 0, 2 * sizeof(*group));
  for (int i = 0; i < kCount; i++) {
    const uint8_t *r = &g_ram[kFirst + i * kSize];
    const int number = Word(r + 4);
    if (!(r[1] & kUsed) || !MilDemon_Exists(number)) continue;
    int g = 0;
    while (g < groups && group[g].number != number) g++;
    if (g == 2) continue;
    if (g == groups) groups++, group[g].number = number, group[g].level = Word(r + 0x0A);
    Group *of = &group[g];
    of->hp[of->there] = Word(r + 0x10), of->most[of->there] = Word(r + 0x12);
    of->condition[of->there] = Word(r + 2);
    if (!(of->condition[of->there] & kDead) && of->hp[of->there]) of->left++;
    of->there++;
  }
  return groups;
}

/* Returns its height; draws nothing if `paint` is false. */
static float DrawKnown(MilPaint *p, const Group *g, bool brief, bool least, float x, float y, float w, bool paint) {
  const bool tell = MilUi_MayTell(g_mil_config.enemy_info, g->number);
  const float inner = w - 2 * kPad, top = y;
  char text[96];
  const char *name = MilScript_Shown(kMilThing_Demon, g->number);
  y += 9;
  if (paint) {
    snprintf(text, sizeof(text), "%s  \xC3\x97%d", name ? name : "?", g->left);
    MilPaint_TextFit(p, kMilFace_Strong, 28, x + kPad, y, inner - 70, kMilAlign_Left, MilTheme_Text(), text);
    snprintf(text, sizeof(text), "Lv %d", g->level);
    MilPaint_Text(p, kMilFace_Text, 23, x + w - kPad, y + 5, kMilAlign_Right, MilTheme_Dim(), tell ? text : "Lv ?");
  }
  y += 39;
  if (!tell) {
    uint32_t ink;
    if (!MilUi_JoinText(g->number, text, sizeof(text), &ink)) return y + 6 - top;
    if (paint) MilPaint_Text(p, kMilFace_Text, 22, x + kPad, y - 3, kMilAlign_Left, ink, text);
    return y + 34 - top;
  }
  MilDemon d;
  MilDemon_Read(g->number, &d);
  const MilAlignment side = MilGameState_AlignmentOf(d.alignment);
  const char *race = MilScript_Shown(kMilThing_Race, d.race);
  if (paint) {
    MilPaint_Text(p, kMilFace_Text, 22, x + kPad, y - 3, kMilAlign_Left, MilTheme_Dim(), race ? race : "");
    MilPaint_Text(p, kMilFace_Text, 22, x + w - kPad, y - 3, kMilAlign_Right,
                  MilTheme_Alignment(side), MilUi_SideName(side));
  }
  y += 28;
  const float bar = g->left ? (inner - (float)(g->left - 1) * 6) / (float)g->left : 0;
  for (int i = 0, k = 0; i < g->there && paint; i++) {
    if (g->condition[i] & kDead || !g->hp[i]) continue;
    MilUi_Gauge(p, x + kPad + (float)k++ * (bar + 6), y, bar, 9, g->most[i] ? (float)g->hp[i] / (float)g->most[i] : 0,
                0xFFA8323C, MilTheme_Bad());
  }
  y += 17;
  bool ailing = false;
  for (int i = 0, k = 0; i < g->there; i++) {
    if (g->condition[i] & kDead || !g->hp[i]) continue;
    const char *condition = MilUi_Condition(g->condition[i]);
    const float middle = x + kPad + (float)k++ * (bar + 6) + bar / 2;
    ailing |= condition != NULL;
    if (condition && paint) MilPaint_TextFit(p, kMilFace_Strong, 19, middle, y - 5, bar + 4, kMilAlign_Center, MilTheme_Gold(), condition);
  }
  if (ailing) y += 22;
  if (least) return y - top;
  uint32_t color;
  if (MilUi_JoinText(g->number, text, sizeof(text), &color)) {
    if (paint) MilPaint_Text(p, kMilFace_Text, 22, x + kPad, y - 3, kMilAlign_Left, color, text);
    y += 28;
  }
  return y + MilUi_Takes(p, g->number, brief, 22, 0, x + kPad, y, inner, paint) + 10 - top;
}

static float DrawGroup(MilPaint *p, const Group *g, int index, bool brief, bool listed, bool odds, float x, float y, float w,
                       bool paint) {
  char text[160];
  uint32_t color;
  const bool told = odds && MilUi_AttackText(index, g->number, text, sizeof(text), &color);
  const float h = DrawKnown(p, g, brief, told && brief && listed, x, y, w, paint);
  if (!told) return h;
  if (paint) MilPaint_Fill(p, x + kPad, y + h, w - 2 * kPad, 1, MilTheme_Edge());
  return h + 6 + MilPaint_Paragraph(p, kMilFace_Strong, 24, x + kPad, y + h + 6, w - 2 * kPad, color, text, -1, paint) + 8;
}

/* What raises or lowers the figures of a side, and what protects it. */
static float DrawForce(MilPaint *p, bool enemies, float x, float y, float w, bool paint) {
  enum { kLabel = 78, kLeast = 27 };
  static const char *const kForces[kMilForces] = {"Attack", "Accuracy", "Defense", "Magic"};
  static const struct { MilWard ward; const char *text; } kWards[] = {
    {kMilWard_ReflectsMagic, "reflects magic"}, {kMilWard_ReflectsBlows, "reflects physical"}, {kMilWard_StopsMagic, "blocks magic"},
    {kMilWard_ReflectsDark, "reflects blows of the Dark"}, {kMilWard_Fog, "hard to hit in the fog"},
    {kMilWard_StopsFire, "blocks the next fire"}, {kMilWard_StopsIce, "blocks the next ice"},
    {kMilWard_StopsOne, "blocks the next attack"}, {kMilWard_StopsDrain, "blocks one level drain"}};
  MilBattleSide side;
  char text[320] = "";
  size_t n = 0;
  MilBattle_Side(enemies, &side);
#define ADD(...) (n += n < sizeof(text) ? (size_t)snprintf(text + n, sizeof(text) - n, __VA_ARGS__) : 0)
  for (int i = 0; i < kMilForces; i++) {
    /* Accuracy did the opposite of what it is for before it was mended. */
    if (!side.steps[i] || (i == kMilForce_Accuracy && !MilBugfixes_IsMended(kMilFault_Accuracy))) continue;
    ADD("%s%s %s%d%%", n ? ", " : "", kForces[i], side.some[i] ? side.steps[i] > 0 ? "up to " : "down to " : "", side.percent[i]);
  }
  for (size_t i = 0; i < sizeof(kWards) / sizeof(*kWards); i++)
    if (side.wards & kWards[i].ward) ADD("%s%s", n ? ", " : "", kWards[i].text);
#undef ADD
  if (!n) return 0;
  if (paint) MilPaint_Text(p, kMilFace_Strong, 22, x, y, kMilAlign_Left, enemies ? MilTheme_Bad() : MilTheme_Good(),
                           enemies ? "Enemy" : "Party");
  return fmaxf(MilPaint_Paragraph(p, kMilFace_Text, 22, x + kLabel, y, w - kLabel, MilTheme_Text(), text, -1, paint), kLeast);
}

static float DrawForces(MilPaint *p, float x, float y, float w, bool paint) {
  const float ours = DrawForce(p, false, x + kPad, y + 10, w - 2 * kPad, paint);
  const float theirs = DrawForce(p, true, x + kPad, y + 10 + ours, w - 2 * kPad, paint);
  return ours + theirs > 0 ? ours + theirs + 20 : 0;
}

static bool TellsOfFoes(void) {
  const MilRuntimeConfig *c = &g_mil_config;
  return (c->enemy_info || c->talk_hints || c->damage_forecast) && MilBattle_On();
}

float MilUi_FoesPage(MilFrame *f, float x, float y, float w, bool brief, bool paint) {
  enum { kGap = 10, kLeastBeside = 340 };
  Group group[2];
  if (!TellsOfFoes()) return 0;
  MilPaint *p = &f->paint;
  const int groups = Read(group);
  const bool odds = !MilUi_AttackHasCard(f->page), beside = groups > 1 && group[0].left && group[1].left && w >= 2 * kLeastBeside + kGap;
  const float each = beside ? (w - kGap) / 2 : w;
  float used = 0, tallest = 0;
  for (int g = 0; g < groups; g++)
    if (group[g].left) tallest = fmaxf(tallest, DrawGroup(p, &group[g], g, brief, false, odds, 0, 0, each, false));
  for (int g = 0, k = 0; g < groups; g++) {
    if (!group[g].left) continue;
    const float at = x + (beside ? (float)k++ * (each + kGap) : 0);
    const float h = beside ? tallest : DrawGroup(p, &group[g], g, brief, false, odds, at, 0, each, false);
    if (paint) {
      MilUi_Box(p, kMilBox_Inset, at, y + used, each, h, MilTheme_Edge());
      DrawGroup(p, &group[g], g, brief, false, odds, at, y + used, each, true);
    }
    if (!beside) used += h + kGap;
  }
  if (beside) used = tallest + kGap;
  if (used <= 0) return 0;
  const float forces = g_mil_config.enemy_info ? DrawForces(p, x, y + used, w, false) : 0;
  if (paint && forces > 0) {
    MilUi_Box(p, kMilBox_Inset, x, y + used, w, forces, MilTheme_Edge());
    DrawForces(p, x, y + used, w, true);
  }
  return used + (forces > 0 ? forces : -kGap);
}

void MilUi_FoesInfo(MilFrame *f, float y) {
  enum { kWide = kMilUi_CardWidth };
  Group group[2];
  const MilPage *page = f->page;
  const MilRuntimeConfig *c = &g_mil_config;
  if (!TellsOfFoes()) return;
  MilUi_WatchAttack(page);
  if (MilLower_IsOn()) return;
  const int groups = Read(group);
  const bool listed = page->window && page->lines; /* an open list comes up close to it */
  const bool odds = !MilUi_AttackHasCard(page);
  MilPaint *p = &f->paint;
  for (int g = 0; g < groups; g++) {
    if (!group[g].left) continue;
    const bool several = groups > 1, brief = several || listed;
    const float h = DrawGroup(p, &group[g], g, brief, several && listed, odds, f->margin, y, kWide, false);
    MilUi_Box(p, kMilBox_Plate, f->margin, y, kWide, h, MilTheme_Edge());
    y += DrawGroup(p, &group[g], g, brief, several && listed, odds, f->margin, y, kWide, true) + 10;
  }
  const float forces = c->enemy_info && !listed ? DrawForces(p, f->margin, y, kWide, false) : 0;
  if (forces <= 0 || y + forces > f->view_y + f->view_h) return;
  MilUi_Box(p, kMilBox_Plate, f->margin, y, kWide, forces, MilTheme_Edge());
  DrawForces(p, f->margin, y, kWide, true);
}

/* ---- The attack that is being chosen ---- */

float MilUi_Forecast(MilPaint *p, float x, float y, float w, bool paint) {
  Group group[2];
  const float top = y;
  if (!g_mil_config.damage_forecast || !MilBattle_On()) return 0;
  const int groups = Read(group), aimed = MilBattle_Aimed();
  const bool several = groups > 1 && group[0].left && group[1].left;
  for (int g = 0; g < groups; g++) {
    char text[224];
    uint32_t color;
    const char *name = MilScript_Shown(kMilThing_Demon, group[g].number);
    if (!group[g].left || (several && aimed >= 0 && aimed != g)) continue;
    const size_t n = several ? (size_t)snprintf(text, sizeof(text), "%s: ", name ? name : "?") : 0;
    if (MilUi_AttackText(g, group[g].number, text + n, sizeof(text) - n, &color))
      y += MilPaint_Paragraph(p, kMilFace_Strong, 25, x, y, w, color, text, -1, paint);
  }
  return y - top;
}

/* What is in the hands of the one who is asked, and what it does. */
static float DrawWeapon(MilPaint *p, int record, bool gun, float x, float y, float w, bool paint) {
  enum { kRecords = 0x1000, kPeopleEnd = 0xC0, kSword = 0x31, kGun = 0x32, kNothing = 0xFF };
  const uint8_t *worn = &g_ram[kRecords + record + (gun ? kGun : kSword)];
  const float top = y;
  char text[256];
  if (record < 0 || record >= kPeopleEnd || !g_mil_config.descriptions) return 0;
  for (int i = 0; i < (gun ? 2 : 1); i++) { /* a gun, and what it is loaded with */
    const char *name = worn[i] == kNothing ? NULL : MilScript_Shown(kMilThing_Item, worn[i]);
    if (!name) name = i ? "No bullets" : gun ? "No gun" : "No sword";
    if (paint) MilPaint_TextFit(p, kMilFace_Strong, 28, x, y, w, kMilAlign_Left, worn[i] == kNothing ? MilTheme_Bad()
                                : MilTheme_Gold(), name);
    y += 36;
    if (worn[i] == kNothing) continue;
    MilDescribe_ItemFacts(worn[i], text, sizeof(text));
    y += MilPaint_Paragraph(p, kMilFace_Text, 22, x, y, w, MilTheme_Dim(), MilUi_WithSides(text), -1, paint) + 4;
  }
  return y - top;
}

/* What is known of whether they would join, for each kind that is there. */
static float DrawTalk(MilPaint *p, float x, float y, float w, bool paint) {
  Group group[2];
  const float top = y;
  const int groups = Read(group);
  for (int g = 0; g < groups; g++) {
    char text[96];
    uint32_t color;
    const char *name = MilScript_Shown(kMilThing_Demon, group[g].number);
    if (!group[g].left || !MilUi_JoinText(group[g].number, text, sizeof(text), &color)) continue;
    if (paint) MilPaint_TextFit(p, kMilFace_Strong, 28, x, y, w, kMilAlign_Left, MilTheme_Gold(), name ? name : "?");
    y += 36;
    y += MilPaint_Paragraph(p, kMilFace_Text, 25, x, y, w, color, text, -1, paint) + 4;
  }
  return y - top;
}

static float DrawCommand(MilPaint *p, const char *button, float x, float y, float w, bool paint) {
  if (!strcmp(button, "TALK")) return DrawTalk(p, x, y, w, paint);
  const bool gun = !strcmp(button, "GUN");
  if (!gun && strcmp(button, "SWORD") && strcmp(button, "ATTACK")) return 0;
  const float weapon = DrawWeapon(p, MilBattle_Commanded(), gun, x, y, w, paint);
  const float odds = MilUi_Forecast(p, x, y + weapon + (weapon > 0 ? 8 : 0), w, paint);
  return weapon + odds + (weapon > 0 && odds > 0 ? 8 : 0);
}

float MilUi_CommandBox(MilFrame *f, float x, float y, float w, bool paint) {
  const MilPage *page = f->page;
  if (!MilBattle_On() || page->window || page->chosen < 0) return 0;
  const float h = DrawCommand(&f->paint, page->button[page->chosen], 0, 0, w - 2 * kPad, false);
  if (h <= 0) return 0;
  if (paint) {
    MilUi_Box(&f->paint, kMilBox_Inset, x, y, w, h + 22, MilTheme_Edge());
    DrawCommand(&f->paint, page->button[page->chosen], x + kPad, y + 10, w - 2 * kPad, true);
  }
  return h + 22;
}

void MilUi_Command(MilFrame *f, float y) {
  enum { kWide = 460, kMessage = 180, kFigures = 84 };
  const MilPage *page = f->page;
  if (!MilBattle_On() || page->window || page->chosen < 0) return;
  const char *button = page->button[page->chosen];
  MilPaint *p = &f->paint;
  const float inner = kWide - 2 * kPad, h = DrawCommand(p, button, 0, 0, inner, false);
  float x = f->view_x + f->view_w - f->margin - kWide;
  if (h <= 0) return;
  /* Beside the buttons if there is no room between them and the message. */
  if (y + h + 26 > f->view_y + f->view_h - kMessage) y = f->margin + kFigures, x = MilUi_ButtonsLeft(f, y) - kWide;
  MilUi_Box(p, kMilBox_Window, x, y + 4, kWide, h + 22, MilTheme_Edge());
  DrawCommand(p, button, x + kPad, y + 14, inner, true);
}
