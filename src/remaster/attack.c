#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/battle.h"
#include "game/describe.h"
#include "game/forecast.h"
#include "patches/game_state.h"
#include "remaster/ui.h"

/* What the attack that is being chosen would do to each group of enemies. */

enum { kChoosing = 0x0578, kAiming = 0x3B8D59, kButtonRow = 0x00AE6D, kList = 0x00CD9A, kFirstExtra = 0x40 };

static struct { int actor, id; MilOrder order; int age; /* pictures since it was seen on the screen */ } s_attack = {
  .order = kMilOrder_None};

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

void MilUi_WatchAttack(const MilPage *page) {
  static const struct { const char *button; MilOrder order; } kButtons[] = {
    {"SWORD", kMilOrder_Sword}, {"GUN", kMilOrder_Gun}, {"ATTACK", kMilOrder_Plain}};
  const uint32_t at = MilGameState_WaitsAt();
  if (at != kButtonRow && at != kList) { /* the attack is chosen, but not yet its target; or the menus are changing */
    enum { kChange = 20 };
    if (at == kAiming) s_attack.age = 0;
    if (++s_attack.age > kChange || s_attack.actor != Word(kChoosing)) s_attack.order = kMilOrder_None;
    return;
  }
  s_attack.order = kMilOrder_None, s_attack.actor = Word(kChoosing), s_attack.id = s_attack.age = 0;
  if (at == kButtonRow && page->chosen >= 0 && page->button[page->chosen]) {
    for (size_t i = 0; i < sizeof(kButtons) / sizeof(*kButtons); i++)
      if (!strcmp(page->button[page->chosen], kButtons[i].button)) s_attack.order = kButtons[i].order;
  } else if (at == kList && page->cursor_line >= 0) {
    const MilLine *line = &page->line[page->cursor_line];
    for (int i = 0; i < line->count; i++) {
      const MilWords *w = &line->piece[i];
      if (w->last < page->cursor_first || w->first > page->cursor_last) continue;
      if (w->thing == kMilThing_Skill && MilDescribe_IsAttack(w->number))
        s_attack.order = w->number < kFirstExtra ? kMilOrder_Magic : kMilOrder_Extra, s_attack.id = w->number;
      if (w->thing == kMilThing_Item) s_attack.order = kMilOrder_Item, s_attack.id = w->number;
      if (s_attack.order != kMilOrder_None) return;
    }
  }
}

bool MilUi_AttackHasCard(const MilPage *page) {
  if (page->window && page->lines) return g_mil_config.descriptions;
  return page->buttons && page->chosen >= 0;
}

/* To the nearest five, since it comes from a sample. */
static int Round(int percent) { return percent > 97 ? 100 : percent < 3 ? percent : (percent + 2) / 5 * 5; }

static bool Warded(int wards) {
  MilBattleSide enemies;
  MilBattle_Side(true, &enemies);
  return enemies.wards & wards;
}

bool MilUi_AttackText(int group, int number, char *text, size_t size, uint32_t *color) {
  MilForecast f;
  if (!g_mil_config.damage_forecast || !MilUi_MayTell(g_mil_config.damage_forecast, number)) return false;
  switch (MilForecast_Attack(s_attack.actor, s_attack.order, s_attack.id, group, &f)) {
    case kMilForecast_None: return false;
    case kMilForecast_Working: snprintf(text, size, "..."), *color = MilTheme_Dim(); return true;
    case kMilForecast_Ready: break;
  }
  enum { kStops = kMilWard_StopsMagic | kMilWard_StopsOne | kMilWard_StopsFire | kMilWard_StopsIce,
         kReflects = kMilWard_ReflectsMagic | kMilWard_ReflectsBlows | kMilWard_ReflectsDark };
  static const char kWhile[] = " while the barrier is up";
  static const char *const kTakes[kMilAffinityCount] = {
    [kMilAffinity_Weak] = "Weak!", [kMilAffinity_Resist] = "Resists", [kMilAffinity_Null] = "Immune",
    [kMilAffinity_Reflect] = "Reflects", [kMilAffinity_Absorb] = "Absorbs"};
  size_t n = 0;
#define ADD(...) (n += n < size ? (size_t)snprintf(text + n, size - n, __VA_ARGS__) : 0)
  *text = 0, *color = MilTheme_Text();
  if (!f.hit_percent && !f.heals_percent && !f.hurts_us_percent) {
    if (s_attack.order == kMilOrder_Item) return false; /* it is for something else */
    ADD("No effect%s", f.takes.kind != kMilAffinity_Null && Warded(kStops) ? kWhile : ""), *color = MilTheme_Bad();
    return true;
  }
  if (f.hurts_us_percent >= 50) {
    ADD("Reflected back at you%s", f.takes.kind != kMilAffinity_Reflect && Warded(kReflects) ? kWhile : ""), *color = MilTheme_Bad();
    return true;
  }
  if (f.heals_percent >= 50) {
    ADD("Heals the target"), *color = MilTheme_Bad();
    return true;
  }
  if (kTakes[f.takes.kind]) ADD("%s", kTakes[f.takes.kind]), *color = f.takes.kind == kMilAffinity_Weak ? MilTheme_Good() : MilTheme_Law();
  if (f.most) {
    if (n) ADD("  \xC2\xB7  ");
    if (f.least == f.most) ADD("%d damage", f.most);
    else ADD("%d-%d damage", f.least, f.most);
    if (f.blows_most > 1) {
      if (f.blows_least == f.blows_most) ADD(" \xC3\x97%d", f.blows_most);
      else ADD(" \xC3\x97%d-%d", f.blows_least, f.blows_most);
    }
  }
  if (f.condition_percent >= 3) {
    const char *condition = MilUi_Condition(f.condition);
    if (condition) ADD("%s%s %d%%", n ? "  \xC2\xB7  " : "", condition, Round(f.condition_percent));
  }
  if (f.hit_percent < 98 && f.most) ADD("%s%d%% to hit", n ? "  \xC2\xB7  " : "", Round(f.hit_percent));
  if (f.fells_tenths) ADD(f.fells_tenths % 10 ? "%sfells about %d.%d" : "%sfells %d", n ? "  \xC2\xB7  " : "",
                          f.fells_tenths / 10, f.fells_tenths % 10);
#undef ADD
  return n > 0;
}
