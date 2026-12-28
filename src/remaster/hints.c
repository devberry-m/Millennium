#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/demons.h"
#include "game/foresight.h"
#include "patches/nuzlocke.h"
#include "remaster/ui.h"
#include "rom/release.h"

/* What the player may be told of things to come: where answers lead, toward Law or Chaos and in talks with demons. */

enum { kPoint = 256, kChipHeight = 34 };
/* TalkHints */
enum { kTalk_Off, kTalk_CanJoin, kTalk_Known, kTalk_All };

/* ---- Alignment ---- */

static uint32_t ChangeColor(int change) { return change < 0 ? MilTheme_Law() : change > 0 ? MilTheme_Chaos() : MilTheme_Dim(); }

/* Says "Law +16", or only the direction if that is all the player wants to know. */
static void ChangeText(int change, bool exact, char *out, size_t size) {
  const int points = (change < 0 ? -change : change) / kPoint;
  const char *side = MilUi_SideName(change < 0 ? kMilAlignment_Law : kMilAlignment_Chaos);
  if (exact && points) snprintf(out, size, "%s +%d", side, points);
  else snprintf(out, size, "Toward %s", side);
}

void MilUi_AlignmentGauge(MilPaint *p, float x, float y, float w, float h, int value) {
  enum { kFirstNeutral = 0x70, kFirstChaos = 0x90, kFull = 256 };
  const float unit = w / kFull;
  MilUi_AlignmentScale(p, x, y, w, h, kFirstNeutral * unit, kFirstChaos * unit);
  MilIcon_Draw(p, kMilIcon_Needle, x + ((float)value + 0.5f) * unit, y + h / 2, fmaxf(h * 2.75f, 24), 0xFFFFFFFF);
}

static int s_known = -1; /* the alignment that the player was last told about */

void MilUi_ForgetAlignment(void) { s_known = -1; }

void MilUi_WatchAlignment(const MilFrame *f) {
  enum { kSettle = 20, kJump = 4 };
  static int seen, settled, frame;
  static bool at_files;
  const int now = f->state.alignment, passed = snes_frame_counter - frame;
  frame = snes_frame_counter;
  at_files = MilGameState_Wait() == kMilWait_Files || (at_files && !f->state.exploring);
  if (!f->state.in_game || at_files || passed < 0 || passed > kJump) s_known = -1; /* it may be another game now */
  if (s_known < 0) s_known = seen = now;
  settled = now == seen ? settled + 1 : 0;
  seen = now;
  if (settled < kSettle || now == s_known) return;
  const int change = now - s_known;
  const MilAlignment before = MilGameState_AlignmentOf(s_known / kPoint), after = MilGameState_AlignmentOf(now / kPoint);
  s_known = now;
  if (!g_mil_config.alignment_hints || (before == after && change > -kPoint && change < kPoint)) return;
  char text[96], amount[32];
  ChangeText(change, true, amount, sizeof(amount));
  if (before == after) snprintf(text, sizeof(text), "%s", amount);
  else snprintf(text, sizeof(text), "%s  \xC2\xB7  your alignment is now %s", amount, MilUi_SideName(after));
  MilUi_Notify(text, ChangeColor(change));
}

static bool AlignmentText(const MilProspect *p, char *text, size_t size, uint32_t *color) {
  if (g_mil_config.alignment_hints < 2) return false;
  if (p->now) {
    ChangeText(p->now, g_mil_config.alignment_hints > 2 && p->certain, text, size);
    *color = ChangeColor(p->now);
  } else if (p->least < 0 || p->most > 0) { /* by way of later answers */
    const bool either = p->least < 0 && p->most > 0;
    snprintf(text, size, "Later: %s", MilUi_WithSides(either ? "Law or Chaos" : p->least < 0 ? "Law" : "Chaos"));
    *color = either ? MilTheme_Dim() : ChangeColor(p->least < 0 ? p->least : p->most);
  } else if (p->locks) {
    snprintf(text, size, "Your side");
    *color = MilTheme_Gold();
  } else {
    return false;
  }
  if (p->locks) strncat(text, ", for good", size - strlen(text) - 1);
  return true;
}

/* ---- Talks ---- */

enum {
  kMoon = 0x030F, kTalker = 0x0573, kLeader = 0x079F, kBattleFlags = 0x07AA, kStoryFlags = 0x0E00,
  kPeople = 0x1000, kHeroState = 0x1002, kLevel = 0x0A,
};

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

/* From this level of the hero on, talks go well much more often: many of their steps ask for it ($2A:BBF1). */
static int LevelNeeded(int number) {
  MilDemon d;
  MilDemon_Read(number, &d);
  return d.level;
}

/* Whether its kind ever joins: the temperaments from 4 up have no way to ($19:D571). */
static bool EverJoins(int number) {
  enum { kTemper = 0x19D571, kDemonSize = 32, kFirstUnwilling = 4 };
  return number >= 0 && number < 0x100 && *MilRom(kTemper + kDemonSize * (uint32_t)number) >> 4 < kFirstUnwilling;
}

static bool MayTellTalk(int number) {
  return g_mil_config.talk_hints == kTalk_All || (g_mil_config.talk_hints == kTalk_Known && MilDemon_Known(number));
}

bool MilUi_JoinText(int number, char *text, size_t size, uint32_t *color) {
  const int level = Word(kPeople + kLevel);
  MilProspect p;
  if (!g_mil_config.talk_hints) return false;
  *color = MilTheme_Dim();
  if (!EverJoins(number) || (Word(kLeader) & 0x7F00)) {
    snprintf(text, size, "Never joins");
  } else if (g_ram[kStoryFlags] & 0x02) {
    snprintf(text, size, "Cannot talk in virtual space");
  } else if (!(g_ram[kStoryFlags] & 0x08)) {
    snprintf(text, size, "Needs summoning program");
  } else if (Word(kBattleFlags) & 0x0040) {
    snprintf(text, size, "Caught off guard");
  } else if (Word(kHeroState) & 0xA000) {
    snprintf(text, size, "Hero cannot talk");
  } else if (MilDemon_Owned(number)) {
    snprintf(text, size, "You already have one");
  } else if (MilNuzlocke_NobodyJoins()) {
    snprintf(text, size, "Area used");
  } else if ((g_ram[kMoon] & 0xF0) == 0x80) {
    snprintf(text, size, "Full moon: cannot reason with it");
  } else if (MayTellTalk(number) && MilForesight_TalkDemon(number, &p)) {
    if (p.joins) *color = MilTheme_Good(), snprintf(text, size, "Joins: up to %d%%", p.joins);
    else snprintf(text, size, "Unlikely to join now");
  } else if (level < LevelNeeded(number)) {
    snprintf(text, size, "Rarely joins below Lv %d", LevelNeeded(number));
  } else {
    *color = MilTheme_Good(), snprintf(text, size, "Can join");
  }
  return true;
}

static bool TalkText(MilProspect *p, char *text, size_t size, uint32_t *color) {
  static const char *const kWhat[kMilTalk_Kinds] = {
    "Nothing", "It leaves", "Some flee", "It leaves", "It flees", "It calls another", "It joins", "It joins", "It wants to fight",
    "It attacks", "You surprise it", "Talks on"};
  const int who = (g_ram[0x0523] & 1) ? Word(kTalker) : Word(kLeader);
  if (!MayTellTalk(who)) return false;
  if (MilNuzlocke_NobodyJoins()) { /* the prospect ends before this rule comes in */
    p->next[kMilTalk_Leaves] += p->next[kMilTalk_Joins] + p->next[kMilTalk_Obeys];
    p->next[kMilTalk_Joins] = p->next[kMilTalk_Obeys] = p->joins = 0;
  }
  int likely = 0;
  for (int i = 1; i < kMilTalk_Kinds; i++)
    if (p->next[i] > p->next[likely]) likely = i;
  if (p->joins) {
    *color = MilTheme_Good(), snprintf(text, size, "Joins: up to %d%%", p->joins);
    return true;
  }
  const bool bad = likely == kMilTalk_CallsAnother || likely == kMilTalk_WantsToFight || likely == kMilTalk_Attacks;
  *color = bad ? MilTheme_Bad() : MilTheme_Dim();
  if (p->next[likely] > 99) snprintf(text, size, "%s", kWhat[likely]);
  else snprintf(text, size, "%s: %d%%", kWhat[likely], p->next[likely]);
  return true;
}

/* ---- Where they stand ---- */

bool MilUi_AnswerText(int answer, char *text, size_t size, uint32_t *color) {
  MilProspect prospect;
  if (!MilForesight_Answer(answer, &prospect)) return false;
  return prospect.talk ? TalkText(&prospect, text, size, color) : AlignmentText(&prospect, text, size, color);
}

float MilUi_AnswerChip(MilPaint *p, int answer, float right, float y) {
  char text[64];
  uint32_t color;
  if (!MilUi_AnswerText(answer, text, sizeof(text), &color)) return 0;
  const float w = MilPaint_TextWidth(p, kMilFace_Strong, 23, text) + 44;
  MilUi_Box(p, kMilBox_Tag, right - w, y, w, kChipHeight, color);
  MilIcon_Draw(p, kMilIcon_Bead, right - w + 17, y + kChipHeight / 2.0f, 22, color);
  MilPaint_Text(p, kMilFace_Strong, 23, right - 12, y + 3, kMilAlign_Right, MilTheme_Text(), text);
  return w;
}
