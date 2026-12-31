#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/demons.h"
#include "game/describe.h"
#include "remaster/ui.h"
#include "ui/script.h"

/* A demon as its kind is: figures, skills and what hurts it. */

bool MilUi_MayTell(int setting, int number) {
  return setting == kMilTell_All || (setting && MilDemon_Known(number));
}

static float Takes(MilPaint *p, const MilAffinity *all, bool brief, float size, float label, float x, float y, float w,
                   bool paint) {
  const struct { MilAffinityKind kind; const char *label; uint32_t color; bool percent; } kLines[] = {
    {kMilAffinity_Weak, "Weak", MilTheme_Bad(), true}, {kMilAffinity_Null, "Immune", MilTheme_Good(), false},
    {kMilAffinity_Reflect, "Reflects", MilTheme_Gold(), false},
    {kMilAffinity_Absorb, "Absorbs", MilTheme_Gold(), false}, {kMilAffinity_Resist, "Resists", MilTheme_Law(), true}};
  const float top = y;
  bool any = false;
  for (int i = 0; i < (int)(sizeof(kLines) / sizeof(kLines[0])); i++) {
    char text[320] = "";
    int n = 0;
    if (brief && kLines[i].kind == kMilAffinity_Resist) continue;
    for (int kind = 0; kind < kMilAttackKinds && n < (int)sizeof(text); kind++) {
      const MilAffinity a = all[kind];
      if (a.kind != kLines[i].kind) continue;
      n += snprintf(text + n, sizeof(text) - (size_t)n, "%s%s", n ? ", " : "", MilDescribe_KindName(kind));
      if (kLines[i].percent && n < (int)sizeof(text))
        n += snprintf(text + n, sizeof(text) - (size_t)n, " %d%%", a.percent);
    }
    if (!n) continue;
    any = true;
    const float before = label > 0 ? label : MilPaint_TextWidth(p, kMilFace_Strong, size, kLines[i].label) + 10;
    if (paint) MilPaint_Text(p, kMilFace_Strong, size, x, y, kMilAlign_Left, kLines[i].color, kLines[i].label);
    y += fmaxf(MilPaint_Paragraph(p, kMilFace_Text, size, x + before, y, w - before, MilTheme_Text(), text, -1, paint),
               size * 1.25f);
  }
  if (!any && !brief) {
    if (paint) MilPaint_Text(p, kMilFace_Text, size, x, y, kMilAlign_Left, MilTheme_Dim(), "Takes everything as usual");
    y += size * 1.25f;
  }
  return y - top;
}

float MilUi_Takes(MilPaint *p, int number, bool brief, float size, float label, float x, float y, float w, bool paint) {
  MilAffinity all[kMilAttackKinds];
  for (int kind = 0; kind < kMilAttackKinds; kind++) all[kind] = MilDemon_Takes(number, kind);
  return Takes(p, all, brief, size, label, x, y, w, paint);
}

float MilUi_PersonTakes(MilPaint *p, int person, float size, float label, float x, float y, float w, bool paint) {
  MilAffinity all[kMilAttackKinds];
  MilDemon_PersonTakes(person, all);
  return Takes(p, all, false, size, label, x, y, w, paint);
}

uint32_t MilUi_SkillInk(int skill) {
  bool in_hp = false;
  return MilTheme_Skill(MilDescribe_Cost(skill, 100, &in_hp) && in_hp);
}

/* The mark of a skill that a demon takes over from those it is made of: a plus sign that ends before `x`. */
static void Inherited(MilPaint *p, float x, float y) {
  MilPaint_Text(p, kMilFace_Strong, 26, x - 6, y, kMilAlign_Right, MilTheme_Text(), "+");
}

static bool Owns(const MilDemon *d, int skill) {
  for (int k = 0; k < kMilDemonSkills; k++)
    if (d->skills[k].skill == skill) return true;
  return false;
}

/* What the mark means, if one of the skills has it. */
static void Legend(MilPaint *p, const MilDemon *d, const int *skills, float right, float y) {
  bool any = false;
  for (int i = 0; skills && i < kMilDemonSkills; i++) any |= skills[i] >= 0 && !Owns(d, skills[i]);
  if (any) Inherited(p, right - MilPaint_Text(p, kMilFace_Text, 22, right, y, kMilAlign_Right, MilTheme_Text(), "Inherited"), y - 2);
}

float MilUi_DemonSheet(MilPaint *p, int number, const int *skills, bool takes, float x, float y, float w) {
  static const char *const kShort[] = {"Str", "Wis", "Mag", "Vit", "Spd", "Luk"};
  MilDemon d;
  if (!MilDemon_Read(number, &d)) return 0;
  const float top = y;
  char text[200];
  const char *name = MilScript_Shown(kMilThing_Demon, number), *race = MilScript_Shown(kMilThing_Race, d.race);
  const float used = MilPaint_TextFit(p, kMilFace_Strong, 44, x, y, w - 200, kMilAlign_Left, MilTheme_Text(),
                                      name ? name : "?");
  snprintf(text, sizeof(text), "%s   Lv %d", race ? race : "", d.level);
  MilPaint_TextFit(p, kMilFace_Text, 27, x + used + 18, y + 14, w - used - 20, kMilAlign_Left, MilTheme_Dim(), text);
  y += 60;
  snprintf(text, sizeof(text), "HP %d   MP %d   Attack %d   Defense %d   Magic %d", d.hp, d.mp, d.attack, d.defense,
           d.magic_power);
  if (MilPaint_TextWidth(p, kMilFace_Strong, 26, text) > w)
    snprintf(text, sizeof(text), "HP %d  MP %d  Atk %d  Def %d  Mag %d", d.hp, d.mp, d.attack, d.defense,
             d.magic_power);
  MilPaint_TextFit(p, kMilFace_Strong, 26, x, y, w, kMilAlign_Left, MilTheme_Text(), text);
  y += 42;
  const float column = w / 6;
  for (int i = 0; i < 6; i++) {
    snprintf(text, sizeof(text), "%d", d.stats[i]);
    const float at = x + (float)i * column;
    const float label = MilPaint_Text(p, kMilFace_Text, 21, at, y + 3, kMilAlign_Left, MilTheme_Dim(), kShort[i]);
    const float spare = fminf(22, column * 0.18f);
    MilPaint_TextFit(p, kMilFace_Strong, 25, at + column - spare, y, column - spare - label - 4, kMilAlign_Right,
                     MilTheme_Text(), text);
    MilUi_AbilityGauge(p, at, y + 33, column - 22, 6, (float)d.stats[i] / 40);
  }
  y += 56;
  MilUi_AlignmentGauge(p, x, y + 6, w - 22, 7, d.alignment);
  y += 26;
  Legend(p, &d, skills, x + w - fminf(22, column * 0.18f), y);
  if (number < kMilFirstBoss) {
    snprintf(text, sizeof(text), "Upkeep %d.%d MAG per step", d.upkeep / 10, d.upkeep % 10);
    MilPaint_Text(p, kMilFace_Text, 22, x, y, kMilAlign_Left, MilTheme_Dim(), text);
    y += 34;
  } else {
    y += 10;
  }
  for (int i = 0; i < kMilDemonSkills; i++) {
    const int skill = skills ? skills[i] : d.skills[i].skill;
    if (skill < 0) continue;
    const bool own = Owns(&d, skill);
    name = MilScript_Shown(kMilThing_Skill, skill);
    const float label = MilPaint_TextFit(p, kMilFace_Strong, 26, x, y, w * 0.32f, kMilAlign_Left, MilUi_SkillInk(skill),
                                         name ? name : "?");
    if (!own) Inherited(p, x, y);
    /* What does not fit on the line is left out, a whole fact at a time. */
    const float room = w - label - 16;
    char facts[200], words[kMilMaxEnglish];
    size_t most = sizeof(facts);
    do MilDescribe_SkillFacts(skill, facts, most);
    while (MilPaint_TextWidth(p, kMilFace_Text, 21, facts) > room && *facts && (most = strlen(facts)) > 1);
    MilPaint_Text(p, kMilFace_Text, 21, x + label + 16, y + 5, kMilAlign_Left, MilTheme_Dim(), facts);
    y += 31;
    if (MilDescribe_Skill(skill, words, sizeof(words)))
      y += MilPaint_Paragraph(p, kMilFace_Text, 22, x, y, w, MilTheme_Text(), MilUi_WithSides(words), -1, true) + 5;
  }
  y += 8;
  if (takes) return y + MilUi_Takes(p, number, false, 24, 108, x, y, w, true) - top;
  MilPaint_TextFit(p, kMilFace_Text, 24, x, y, w, kMilAlign_Left, MilTheme_Dim(),
                   "What it resists is told once you know this demon");
  return y + 30 - top;
}
