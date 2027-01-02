#include "game/fusion.h"

#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "game/ask.h"
#include "patches/game_state.h"
#include "rom/release.h"

enum { kTwo = 0x04E505, kThree = 0x04EFAA, kWriteRecord = 0x3B8617, kInherit = 0x04F8EA };
/* WRAM. */
enum {
  kFirst = 0x056F, kSecond = 0x0571, kThird = 0x0573, kResult = 0x06E0, kHow = 0x06E7, kLuck = 0x03F7, kLuckSize = 5,
  kHeroLevel = 0x100A, kFlags = 0x0E00,
  kFlagsSize = 0x20,
};
/* What the routine says about how it came to its answer. */
enum { kAnyLevel = 0x20, kNearLevel = 0x40, kNotRefused = 0x80, kNear = 10 };

static int LevelOf(int demon) { return *MilRom(0x19D552 + (uint32_t)(demon * 32)); }

/* On the copy that was taken last. Gives the demon, or -1; `luck` is whether a random number was drawn. */
static int Ask(int a, int b, int c, int *how, bool *luck) {
  uint8_t before[kLuckSize];
  bool refused = true;
  *how = 0, *luck = false;
  memcpy(before, MilAsk_Memory() + kLuck, kLuckSize);
  MilAsk_SetWord(kFirst, a), MilAsk_SetWord(kSecond, b), MilAsk_SetWord(kThird, c < 0 ? 0xFFFF : c);
  if (!MilAsk_Call(c < 0 ? kTwo : kThree, 0, 0, &refused)) return -1;
  const int made = MilAsk_Word(kResult);
  *how = MilAsk_Word(kHow);
  *luck = memcmp(before, MilAsk_Memory() + kLuck, kLuckSize) != 0;
  return refused || made >= kMilDemons ? -1 : made;
}

static void Judge(int made, int how, MilFusion *out) {
  int stock[kMilStock], same = 0;
  const int count = MilDemon_Stock(stock), hero = g_ram[kHeroLevel] | g_ram[kHeroLevel + 1] << 8;
  for (int i = 0; i < count; i++) same += stock[i] == made;
  out->demon = made;
  out->twin = same && !(how & kNotRefused && same == 1);
  /* As $29:CADC asks it. */
  out->too_strong = LevelOf(made) > hero && (how & kNearLevel ? LevelOf(made) - kNear >= hero : !(how & kAnyLevel));
  out->fixed_level = how & kAnyLevel;
}

/* Law is negative. */
static int Side(int alignment) { return alignment < 0x70 ? -1 : alignment >= 0x90; }

bool MilFusion_Make(int a, int b, int c, MilFusion *out) {
  int how;
  bool luck;
  memset(out, 0, sizeof(*out));
  memset(out->skills, -1, sizeof(out->skills));
  out->demon = -1;
  MilAsk_Begin();
  const int made = Ask(a, b, c, &how, &luck);
  if (luck) return out->luck = true;
  if (made < 0) return false;
  Judge(made, how, out);
  /* As $29:AD30 goes on to write the new demon into the record after the last. */
  enum { kNewRecord = 12, kNew = 0x1540, kNewSkills = 0x4F, kNumber = 0x06B8, kHero = 0x1000, kSide = 0x4E };
  MilAsk_SetWord(kNumber, made);
  if (!MilAsk_Call(kWriteRecord, (uint16_t)made, kNewRecord, NULL)) return true;
  const int side = Side(MilAsk_Memory()[kNew + kSide]);
  out->opposed = side && side == -Side(g_ram[kHero + kSide]); /* as $29:CB28 asks it */
  if (!MilAsk_Call(kInherit, 0, 0, NULL)) return true;
  for (int i = 0; i < 6; i++) {
    const int skill = MilAsk_Memory()[kNew + kNewSkills + i];
    out->skills[i] = skill == 0xFF ? -1 : skill;
  }
  return true;
}

int MilFusion_Outcomes(int a, int b, int c, MilOutcome *out, int max) {
  enum { kTries = 200 };
  int tally[kMilDemons] = {0}, how, count = 0;
  bool luck;
  MilAsk_Begin();
  for (int i = 0; i < kTries; i++) {
    /* Its own random numbers run on from one try to the next. */
    const int made = Ask(a, b, c, &how, &luck);
    if (made >= 0) tally[made]++;
  }
  for (int i = 0; i < kMilDemons; i++) {
    if (!tally[i]) continue;
    const int percent = (tally[i] * 100 + kTries / 2) / kTries;
    int at = count;
    while (at > 0 && out[at - 1].percent < percent) at--;
    if (at >= max) continue;
    if (count == max) count--;
    memmove(&out[at + 1], &out[at], (size_t)(count++ - at) * sizeof(*out));
    out[at] = (MilOutcome){i, percent ? percent : 1};
  }
  return count;
}

int MilFusion_Sword(int sword, int second, int demon) {
  enum { kForge = 0x04FC18, kForged = 0x0566 };
  bool refused = true;
  MilAsk_Begin();
  MilAsk_SetWord(kFirst, sword), MilAsk_SetWord(kSecond, second), MilAsk_SetWord(kThird, demon);
  if (!MilAsk_Call(kForge, 0, 0, &refused) || refused) return -1;
  const int made = MilAsk_Word(kForged);
  return made < 256 ? made : -1;
}

/* Whether the game's first task has been sent to one of the five ways to fuse and will return from it. */
static bool Choosing(void) {
  enum { kStackAt = 0x1914, kStackEnd = 0x1F7D, kBank = 0x29 };
  static const uint16_t kReturns[] = {0xACC0, 0xACD5, 0xACE4, 0xACF9, 0xAD0E};
  for (int at = (g_ram[kStackAt] | g_ram[kStackAt + 1] << 8) + 1; at < kStackEnd; at++)
    for (size_t i = 0; g_ram[at + 2] == kBank && i < sizeof(kReturns) / sizeof(*kReturns); i++)
      if ((uint16_t)MilRelease_First((uint32_t)(kBank << 16 | g_ram[at] | g_ram[at + 1] << 8)) == kReturns[i]) return true;
  return false;
}

bool MilFusion_House(MilHouse *out) {
  enum { kAtList = 0x29C7AC, kAtShown = 0x29C930, kMode = 0x4000, kStage = 0x0610, kRow = 0x0613, kLastRow = 0x0617, kRows = 0x0638 };
  static const struct { uint8_t demons, swords; } kModes[] = {{2, 0}, {3, 0}, {1, 1}, {0, 2}, {1, 2}};
  const int mode = g_ram[kMode];
  const uint32_t at = MilGameState_WaitsAt();
  memset(out, 0, sizeof(*out));
  if (mode >= (int)(sizeof(kModes) / sizeof(*kModes)) || !Choosing()) return false;
  out->demons = kModes[mode].demons, out->swords = kModes[mode].swords;
  out->stage = g_ram[kStage];
  out->picked[0] = g_ram[kFirst], out->picked[1] = g_ram[kSecond];
  out->shown = at == kAtShown;
  out->count = g_ram[kLastRow] + 1, out->cursor = g_ram[kRow];
  out->listed = at == kAtList && out->stage < out->demons + out->swords && out->count <= kMilHouseRows &&
                out->cursor < out->count && g_ram[kRows + out->count] == 0xFF;
  for (int i = 0; out->listed && i < out->count; i++) out->listed = (out->rows[i] = g_ram[kRows + i]) != 0xFF;
  return true;
}

/* ---- What the stock can make ---- */

/* What an answer depends on besides the demons. */
typedef struct Moment { uint8_t flags[kFlagsSize]; int hero, stock[kMilStock], count; } Moment;

static Moment Now(void) {
  Moment now;
  memset(&now, 0, sizeof(now));
  memcpy(now.flags, &g_ram[kFlags], kFlagsSize);
  now.hero = g_ram[kHeroLevel];
  now.count = MilDemon_Stock(now.stock);
  return now;
}

static MilPlan s_plans[kMilDemons];
static int s_plan_count;

static int Cost(const MilPlan *p) {
  return (p->demons[2] >= 0 ? 1000 + LevelOf(p->demons[2]) : 0) + LevelOf(p->demons[0]) + LevelOf(p->demons[1]);
}

static void AddPlan(int a, int b, int c) {
  int how;
  bool luck;
  const int made = Ask(a, b, c, &how, &luck);
  if (made < 0 || luck) return;
  MilPlan plan = {{a, b, c}, 1, {.demon = -1}};
  Judge(made, how, &plan.result);
  for (int i = 0; i < s_plan_count; i++) {
    if (s_plans[i].result.demon != made) continue;
    plan.ways = s_plans[i].ways + 1;
    if (Cost(&plan) < Cost(&s_plans[i])) s_plans[i] = plan;
    else s_plans[i].ways++;
    return;
  }
  if (s_plan_count < kMilDemons) s_plans[s_plan_count++] = plan;
}

static int ByLevel(const void *a, const void *b) {
  const MilPlan *p = a, *q = b;
  const int by = LevelOf(p->result.demon) - LevelOf(q->result.demon);
  return by ? by : p->result.demon - q->result.demon;
}

int MilFusion_Plan(const MilPlan **plans) {
  static Moment before;
  static bool known;
  const Moment now = Now();
  *plans = s_plans;
  if (known && !memcmp(&before, &now, sizeof(now))) return s_plan_count;
  before = now, known = true, s_plan_count = 0;
  MilAsk_Begin();
  for (int i = 0; i < now.count; i++)
    for (int k = i + 1; k < now.count; k++) {
      AddPlan(now.stock[i], now.stock[k], -1);
      for (int n = k + 1; n < now.count; n++) AddPlan(now.stock[i], now.stock[k], now.stock[n]);
    }
  qsort(s_plans, (size_t)s_plan_count, sizeof(*s_plans), ByLevel);
  return s_plan_count;
}

/* ---- Every pair ---- */

static uint8_t s_made[kMilDemons][kMilDemons]; /* for a < b; kMilDemons for nothing, or luck */
static int s_next_a, s_next_b;

/* Works on for some pairs. */
static void WorkOn(int pairs) {
  MilAsk_Begin();
  while (pairs-- > 0 && s_next_a < kMilDemons - 1) {
    int how;
    bool luck;
    const int made = Ask(s_next_a, s_next_b, -1, &how, &luck);
    s_made[s_next_a][s_next_b] = (uint8_t)(made < 0 || luck ? kMilDemons : made);
    if (++s_next_b < kMilDemons) continue;
    s_next_a++, s_next_b = s_next_a + 1;
  }
}

static int ByLevels(const void *a, const void *b) { return ((const MilPair *)a)->levels - ((const MilPair *)b)->levels; }

int MilFusion_Recipes(int demon, MilPair *out, int max, int *done) {
  enum { kAtOnce = 400, kAll = kMilDemons * (kMilDemons - 1) / 2 };
  static MilPair all[kAll];
  static uint8_t flags[kFlagsSize];
  static int hero = -1;
  if (hero != g_ram[kHeroLevel] || memcmp(flags, &g_ram[kFlags], kFlagsSize)) {
    hero = g_ram[kHeroLevel], s_next_a = 0, s_next_b = 1;
    memcpy(flags, &g_ram[kFlags], kFlagsSize);
  }
  WorkOn(kAtOnce);
  int count = 0, seen = 0;
  for (int a = 0; a <= s_next_a && a < kMilDemons - 1; a++)
    for (int b = a + 1; b < (a == s_next_a ? s_next_b : kMilDemons); b++, seen++)
      if (s_made[a][b] == demon && a != demon && b != demon) all[count++] = (MilPair){(uint8_t)a, (uint8_t)b, LevelOf(a) + LevelOf(b)};
  *done = seen * 100 / kAll;
  qsort(all, (size_t)count, sizeof(*all), ByLevels);
  if (count > max) count = max;
  memcpy(out, all, (size_t)count * sizeof(*all));
  return count;
}
