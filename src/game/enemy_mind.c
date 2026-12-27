#include "game/enemy_mind.h"

#include <string.h>

#include "game/battle.h"
#include "game/trial.h"
#include "snes/interp816.h"

enum {
  kParty = 0x0400, kRecords = 0x1000, kRecordSize = 0x60, kEnemies = 0x540, kEnemiesEnd = 0x840, kTargets = 0x0890,
  kWards = 0x08E8 /* the party's, then theirs */, kMembers = 6, kFoes = 8, kSides = kMembers + kFoes,
  kTargetsSorted = 0x3BABAC, kTargetsDrawn = 0x3BAC01, /* where the game has its list of whom to strike */
};
/* Fields of a record. */
enum { kState = 0x00, kCondition = 0x02, kHp = 0x10, kMaxHp = 0x12, kMp = 0x14, kMaxMp = 0x16, kSkills = 0x4F, kSteps = 0x56 };
enum { kDead = 0x8000, kThere = 0x8000, kHeld = 0x33E0, kSkillCount = 6, kNoSkill = 0xFF, kFirstExtra = 0x40 };

static MilMachine *s_machine;
static int s_first; /* whom it is to strike first, or -1 */

static int Word(const uint8_t *ram, int at) { return ram[at] | ram[at + 1] << 8; }
static int Field(const uint8_t *ram, int record, int field) { return Word(ram, kRecords + record + field); }
static bool IsUp(const uint8_t *ram, int record) {
  return Field(ram, record, kState) & kThere && !(Field(ram, record, kCondition) & kDead) && Field(ram, record, kHp);
}

/* Everybody in the fight, the party first; -1 for a free place. */
static void Everybody(const uint8_t *ram, int *records) {
  for (int i = 0; i < kMembers; i++) {
    const int record = Word(ram, kParty + 2 * i);
    records[i] = record < kEnemies && record % kRecordSize == 0 ? record : -1;
  }
  for (int i = 0; i < kFoes; i++) records[kMembers + i] = kEnemies + i * kRecordSize;
}

/* Puts whom it is to strike to the front of the list that the game has just made. */
static bool Watch(MilMachine *m, uint32_t at) {
  if (s_first < 0 || (at != kTargetsSorted && at != kTargetsDrawn)) return false;
  uint8_t *ram = MilMachine_Ram(m);
  int place = 0;
  while (place < kMembers && Word(ram, kTargets + 2 * place) != s_first) place++;
  if (place == kMembers) return false;
  for (; place > 0; place--) memcpy(&ram[kTargets + 2 * place], &ram[kTargets + 2 * place - 2], 2);
  ram[kTargets] = (uint8_t)s_first, ram[kTargets + 1] = (uint8_t)(s_first >> 8);
  return false;
}

/* ---- What came of it ---- */

/* How much of somebody's usefulness a condition takes away, from the lowest bit on: cursed, closed, poisoned, happy,
 * panicked, bound, asleep, shocked, frozen, charmed, bat, fly, paralyzed, stone, undead. Death counts as the HP it takes. */
static double ConditionWorth(int bits) {
  static const double kWorth[16] = {.1, .3, .1, .25, .2, .5, .4, .2, .4, .7, .5, .5, .7, .9, .3, 0};
  double worst = 0;
  for (int i = 0; i < 16; i++)
    if (bits >> i & 1 && kWorth[i] > worst) worst = kWorth[i];
  return worst;
}

/* A step from here on: each further one is worth less. */
static double StepWorth(int from) { return from >= 3 ? 0 : from < 0 ? .45 : .45 - .15 * from; }

static int Step(int steps, int which) { const int s = steps >> 4 * which & 15; return s & 8 ? s - 16 : s; }

/* What the change of somebody's steps is worth to those they are good for. */
static double StepsWorth(int before, int after) {
  double worth = 0;
  for (int i = 0; i < 4; i++) {
    const int was = Step(before, i), is = Step(after, i);
    for (int s = was; s < is; s++) worth += StepWorth(s);
    for (int s = was; s > is; s--) worth -= StepWorth(-s);
  }
  return worth;
}

double MilMind_Worth(const uint8_t *before, const uint8_t *after, int who) {
  const bool foe = who >= kEnemies;
  int records[kSides], up[2] = {0, 0};
  double worth = 0, steps[2] = {0, 0};
  Everybody(before, records);
  for (int i = 0; i < kSides; i++) up[(i >= kMembers) == foe] += records[i] >= 0 && IsUp(before, records[i]);
  for (int i = 0; i < kSides; i++) {
    const int r = records[i], own = (i >= kMembers) == foe;
    if (r < 0) continue;
    if (!IsUp(before, r)) {
      if (own && IsUp(after, r)) worth += .25; /* somebody has come to help, or is up again */
      continue;
    }
    const int hp = Field(before, r, kHp), most = Field(before, r, kMaxHp), left = IsUp(after, r) ? Field(after, r, kHp) : 0;
    const int brought = Field(after, r, kCondition) & ~Field(before, r, kCondition),
        cured = Field(before, r, kCondition) & ~Field(after, r, kCondition);
    const double lost = most ? .5 * (hp - left) / hp + .5 * (hp - left) / most + (left ? 0 : .5) : 0;
    if (own) {
      if (left > hp) worth += 1.5 * (left - hp) / most + (hp * 3 < most ? .2 : 0);
      else worth -= lost;
      if (left && cured) worth += cured & kHeld ? .5 : .15;
      worth -= ConditionWorth(brought);
      if (left) steps[1] += StepsWorth(Field(before, r, kSteps), Field(after, r, kSteps));
    } else {
      if (left < hp) worth += lost;
      if (left) worth += ConditionWorth(brought), steps[0] -= StepsWorth(Field(before, r, kSteps), Field(after, r, kSteps));
      const int mp = Field(before, r, kMp), gone = mp - Field(after, r, kMp);
      if (left && gone > 0 && Field(before, r, kMaxMp)) worth += .15 * gone / Field(before, r, kMaxMp);
    }
  }
  const bool weak = Field(before, who, kHp) * 3 < Field(before, who, kMaxHp); /* it may not live to use it */
  for (int side = 0; side < 2; side++)
    if (up[side]) worth += steps[side] / up[side] * (weak ? .5 : 1);
  const int wards = Word(after, kWards + 2 * foe) & ~Word(before, kWards + 2 * foe);
  if (wards & 0x00B8) worth += .3; /* sends spells, blows or curses back, or stops spells */
  else if (wards) worth += .15;
  return worth;
}

/* ---- The choice ---- */

static double Try(const uint8_t *ram, int enemy, const MilDecision *d, int first, int throws, uint32_t *dice) {
  const MilTrial trial = {enemy, d->order, d->skill, 0};
  double sum = 0;
  if (!s_machine && !(s_machine = MilTrial_New())) return 0;
  s_first = first;
  for (int i = 0; i < throws; i++) {
    if (!MilTrial_Run(s_machine, ram, &trial, Watch, dice)) return 0;
    sum += MilMind_Worth(ram, MilMachine_Ram(s_machine), enemy);
  }
  return sum / throws;
}

/* Something half as good is chosen an eighth as often. */
static double Weight(double worth) { return worth <= 0 ? 0 : worth * worth * worth; }

static uint32_t Dice(int enemy, int luck) { return ((uint32_t)luck << 12 ^ (uint32_t)enemy ^ 0x9E3779B9u) | 1; }

static bool IsEnemy(int record) { return record >= kEnemies && record < kEnemiesEnd && record % kRecordSize == 0; }

bool MilMind_Decide(const uint8_t *ram, int enemy, int extra, int last, int luck, MilDecision *out) {
  enum { kChoices = kSkillCount + 2, kThrows = 12 };
  const double kAgain = .6;
  MilDecision choices[kChoices];
  double weights[kChoices], sum = 0;
  int count = 0;
  if (!IsEnemy(enemy) || !IsUp(ram, enemy)) return false;
  uint32_t dice = Dice(enemy, luck);
  for (int i = -1; i <= kSkillCount; i++) {
    const int skill = i < 0 ? -1 : i < kSkillCount ? ram[kRecords + enemy + kSkills + i] : extra;
    if (i >= 0 && (skill < 0 || skill == kNoSkill)) continue;
    bool twice = false;
    for (int k = 0; k < count; k++) twice |= choices[k].skill == skill;
    if (twice) continue;
    choices[count] = (MilDecision){i < 0 ? kMilDeed_Attack : skill < kFirstExtra ? kMilDeed_Magic : kMilDeed_Extra, skill};
    const double worth = Try(ram, enemy, &choices[count], -1, kThrows, &dice);
    weights[count] = Weight(skill == last ? worth * kAgain : worth);
    sum += weights[count++];
  }
  *out = choices[0];
  double left = sum * luck / 65536.0;
  for (int i = 0; sum > 0 && i < count; i++) {
    if (weights[i] <= 0) continue;
    *out = choices[i];
    if ((left -= weights[i]) < 0) break;
  }
  return true;
}

void MilMind_Aim(const uint8_t *ram, int enemy, int order, int skill, int luck, int *targets, int count) {
  enum { kThrows = 6 };
  const MilDecision d = {order, skill};
  double weights[kMembers], sum = 0;
  if (count > kMembers) count = kMembers;
  uint32_t dice = Dice(enemy, luck);
  for (int i = 0; i < count; i++) {
    /* Nobody is quite safe. */
    const double worth = Try(ram, enemy, &d, targets[i], kThrows, &dice);
    weights[i] = worth <= 0 ? 1e-6 : .001 + worth * worth;
    sum += weights[i];
  }
  for (int n = 0; n < count - 1; n++) {
    double left = sum * luck / 65536.0;
    int pick = n;
    for (int i = n; i < count; i++) {
      pick = i;
      if ((left -= weights[i]) < 0) break;
    }
    const int target = targets[pick];
    const double weight = weights[pick];
    /* The others keep their order. */
    for (int i = pick; i > n; i--) targets[i] = targets[i - 1], weights[i] = weights[i - 1];
    targets[n] = target, weights[n] = weight;
    sum -= weight;
    luck = (int)(((uint32_t)luck * 40503u + 12345u) & 0xFFFF);
  }
}
