#include "patches/difficulty.h"

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/battle.h"
#include "game/difficulty.h"
#include "game/enemy_mind.h"
#include "patches/arm.h"
#include "rom/release.h"

/* As in gameplay.c, everything here is worked out from the game's own memory, so that a loaded state or a rewound fight
 * goes on as it did before. And a hook may be called twice in a row, so each gives the same result again or leaves a
 * mark in a register that the game is about to load. */
enum {
  kUser = 0xDA, kDamage = 0xEE, kMoney = 0xD4, kLearner = 0xD6, kDice = 0x03F7, kTargets = 0x0890, kMostTargets = 6,
  kTurn = 0x07A8,
  kOrder = 0x4000, kPlaces = 14, kPlaceSize = 4, /* the round's turns: how fast, and the record, or FFFF */
  kRecords = 0x1000, kRecordSize = 0x60, kEnemies = 0x540, kEnemiesEnd = 0x840,
};
/* Fields of a record. The game does not use the last two, and here they are for enemies: kGuard, turns for which a boss
 * cannot be held again, and kLast, what it did in its last turn (its skill and 2, 1 for the plain blow, 0 for nothing). */
enum { kState = 0x00, kCondition = 0x02, kId = 0x04, kDeed = 0x08, kLevel = 0x0A, kHp = 0x10, kMaxHp = 0x12, kSkill = 0x55,
       kGuard = 0x5A, kLast = 0x5C };
enum { kFirstBoss = 0x100, kDone = 0x5AA5, kNobody = 0xFFFF, kThere = 0xC000, kPlainOnly = 0xFF };
enum {
  kDead = 0x8000,
  kConfused = 0x0200 | 0x0010 | 0x0008 | 0x0002, /* charmed, panicked, happy or closed: it does what it can */
  kHolds = 0x0100 | 0x0080 | 0x0040 | 0x0020,    /* frozen, shocked, asleep, bound */
  kNoTurn = 0xB1E0,
};

static int Word(const CpuState *cpu, int at) { return cpu->ram[at] | cpu->ram[at + 1] << 8; }
static void SetWord(CpuState *cpu, int at, int value) { cpu->ram[at] = (uint8_t)value, cpu->ram[at + 1] = (uint8_t)(value >> 8); }
static int Field(const CpuState *cpu, int record, int field) { return Word(cpu, kRecords + record + field); }
static void SetField(CpuState *cpu, int record, int field, int value) { SetWord(cpu, kRecords + record + field, value); }
static bool IsEnemy(int record) { return record >= kEnemies && record < kEnemiesEnd && record % kRecordSize == 0; }
static bool IsBoss(const CpuState *cpu, int record) { return IsEnemy(record) && Field(cpu, record, kId) >= kFirstBoss; }

/* 0 to 65535, another number for every use. */
static int Luck(const CpuState *cpu, int use) {
  uint32_t h = 2166136261u ^ (uint32_t)use * 0x9E3779B1u;
  for (int i = 0; i < 5; i++) h = (h ^ cpu->ram[kDice + i]) * 16777619u;
  return (int)((h ^ h >> 15) * 0x85EBCA6Bu >> 16);
}
static bool Chance(const CpuState *cpu, int percent, int use) { return Luck(cpu, use) * 100 < percent * 65536; }

enum { kUse_Think = 1, kUse_Choose, kUse_AimThink, kUse_Aim }; /* times 0x1000, plus the record */

static bool Thinks(const CpuState *cpu, int enemy, int use) {
  return !(Field(cpu, enemy, kCondition) & (kConfused | kDead)) &&
         Chance(cpu, MilDifficulty_Cunning(cpu->ram[kRecords + enemy + kLevel], IsBoss(cpu, enemy)), use * 0x1000 + enemy);
}

/* ---- What an enemy does ---- */

static bool Decide(const CpuState *cpu, int enemy, MilDecision *out) {
  if (!Thinks(cpu, enemy, kUse_Think)) return false;
  const int extra = IsBoss(cpu, enemy) ? MilDifficulty_BossMove(Field(cpu, enemy, kId)) : -1;
  return MilMind_Decide(cpu->ram, enemy, extra, Field(cpu, enemy, kLast) - 2, Luck(cpu, kUse_Choose * 0x1000 + enemy), out);
}

/* $3B:A309, about to store what the enemy in Y does this round, which is in A. Its skill is in its record already. */
static uint32 EnemyDecides(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  MilDecision d;
  if (!IsEnemy(cpu->Y) || !Decide(cpu, cpu->Y, &d)) return 0;
  cpu->ram[kRecords + cpu->Y + kSkill] = d.skill < 0 ? kPlainOnly : (uint8_t)d.skill;
  cpu->A = (uint16)d.order;
  return 0;
}

/* $3B:ABAC and $3B:AC01, with the list of those that somebody could strike. An enemy that thinks strikes where it does
 * most. */
static uint32 EnemyAims(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  const int enemy = Word(cpu, kUser);
  if (!IsEnemy(enemy) || !Thinks(cpu, enemy, kUse_AimThink)) return 0;
  int targets[kMostTargets], count = 0;
  for (; count < kMostTargets && Word(cpu, kTargets + 2 * count) < kEnemies; count++) targets[count] = Word(cpu, kTargets + 2 * count);
  if (count < 2) return 0;
  /* From the same start each time, whatever order they are in now. */
  for (int i = 1; i < count; i++)
    for (int j = i; j > 0 && targets[j - 1] > targets[j]; j--) {
      const int t = targets[j];
      targets[j] = targets[j - 1], targets[j - 1] = t;
    }
  const int skill = cpu->ram[kRecords + enemy + kSkill], order = cpu->ram[kRecords + enemy + kDeed] >> 4;
  MilMind_Aim(cpu->ram, enemy, order, order == kMilDeed_Attack ? -1 : skill, Luck(cpu, kUse_Aim * 0x1000 + enemy), targets, count);
  for (int i = 0; i < count; i++) SetWord(cpu, kTargets + 2 * i, targets[i]);
  return 0;
}

/* ---- Bosses ---- */

/* $3B:869B, a new demon in the record in Y. */
static uint32 EnemyComes(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  if (IsEnemy(cpu->Y)) SetField(cpu, cpu->Y, kGuard, 0), SetField(cpu, cpu->Y, kLast, 0);
  return 0;
}

/* $3B:A3F0, when the order of the round is complete: a boss in trouble gets a second turn at its end. */
static uint32 RoundOrder(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  for (int enemy = kEnemies; enemy < kEnemiesEnd; enemy += kRecordSize) {
    if (!IsBoss(cpu, enemy) || (Field(cpu, enemy, kState) & kThere) != kThere || Field(cpu, enemy, kCondition) & kDead ||
        !MilDifficulty_BossActsTwice(cpu->ram[kRecords + enemy + kLevel], Field(cpu, enemy, kHp), Field(cpu, enemy, kMaxHp)))
      continue;
    int turns = 0, free = -1;
    for (int i = 0; i < kPlaces; i++) {
      const int who = Word(cpu, kOrder + kPlaceSize * i + 2);
      turns += who == enemy;
      if (who == kNobody && free < 0) free = i;
    }
    if (turns == 1 && free >= 0) SetWord(cpu, kOrder + kPlaceSize * free + 2, enemy);
  }
  return 0;
}

/* $3B:A427, at the start of a turn, about to load the condition of the fighter in Y. A boss can be held for one turn, but
 * then not for the next ones. The original's can be shocked, frozen or bound again and again without ever acting. */
static uint32 TurnStarts(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  const int who = cpu->Y;
  if (cpu->A == kDone || !IsEnemy(who)) return 0;
  cpu->A = kDone;
  if (IsBoss(cpu, who)) {
    const int guard = Field(cpu, who, kGuard), condition = Field(cpu, who, kCondition);
    if (guard > 0) SetField(cpu, who, kGuard, guard - 1), SetField(cpu, who, kCondition, condition & ~kHolds);
    else if (condition & kHolds) SetField(cpu, who, kGuard, MilDifficulty_BossGuard());
  }
  if (Field(cpu, who, kCondition) & kNoTurn) return 0;
  if (IsBoss(cpu, who) && !(cpu->ram[kRecords + who + kDeed] & 15)) { /* its second turn, for which nothing is planned */
    MilDecision d;
    if (!Decide(cpu, who, &d)) d = (MilDecision){kMilDeed_Attack, -1};
    cpu->ram[kRecords + who + kSkill] = d.skill < 0 ? kPlainOnly : (uint8_t)d.skill;
    SetField(cpu, who, kDeed, d.order);
  }
  SetField(cpu, who, kLast, (cpu->ram[kRecords + who + kDeed] & 15) == kMilDeed_Attack ? 1 : cpu->ram[kRecords + who + kSkill] + 2);
  return 0;
}

/* ---- Damage and pay ---- */

/* $3B:B28F, with the damage of a blow on whoever is in Y in A and in its place, when everything else about it is
 * settled. */
static uint32 Damage(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  if (cpu->A == kDone) return 0;
  cpu->A = kDone;
  SetWord(cpu, kDamage, MilDifficulty_Damage(cpu->ram, Word(cpu, kUser), cpu->Y, Word(cpu, kDamage)));
  return 0;
}

static int Scaled(int amount, int percent) {
  const int scaled = (amount * percent + 50) / 100;
  return scaled > 0xFFFF ? 0xFFFF : scaled;
}

/* $3B:B4CC and $3B:B4EC, with somebody's experience for one enemy in A; X is free. */
static uint32 Experience(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  if (cpu->X == kDone) return 0;
  cpu->X = kDone;
  const bool full = g_mil_config.level_cap && cpu->ram[kRecords + Word(cpu, kLearner) + kLevel] >= MilDifficulty_LevelCap();
  cpu->A = full ? 0 : (uint16)Scaled(cpu->A, g_mil_config.experience);
  return 0;
}

/* $3B:B50D, with the money for one enemy in A, which is twice what is in its place. */
static uint32 Pay(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  cpu->A = (uint16)Scaled(Word(cpu, kMoney) * 2 & 0xFFFF, g_mil_config.money);
  return 0;
}

static const MilFix kHooks[] = {
  {0x3BB28F, Damage}, /* first: it is the only one for trials */
  {0x3BA309, EnemyDecides}, {0x3BABAC, EnemyAims}, {0x3BAC01, EnemyAims}, {0x3B869B, EnemyComes}, {0x3BA3F0, RoundOrder},
  {0x3BA427, TurnStarts}, {0x3BB4CC, Experience}, {0x3BB4EC, Experience}, {0x3BB50D, Pay},
};
enum { kHookCount = sizeof(kHooks) / sizeof(*kHooks) };

/* The one hook for all of them in recomp/bank3b.cfg. */
uint32 MilHook_Difficulty(CpuState *cpu, uint32 pc24) {
  const uint32 at = MilRelease_First(pc24 & 0x7FFFFF);
  for (int i = 0; i < kHookCount; i++)
    if (kHooks[i].pc == at) return kHooks[i].run(cpu, pc24);
  return 0;
}

static bool ChangesDamage(void) {
  const MilRuntimeConfig *c = &g_mil_config;
  return c->difficulty != kMilDifficulty_Normal || c->damage_taken != 100 || c->damage_dealt != 100;
}

void MilDifficulty_Apply(void) {
  const MilRuntimeConfig *c = &g_mil_config;
  ARM(ChangesDamage(), 0x3BB28F);
  ARM(c->difficulty > kMilDifficulty_Normal, 0x3BA309, 0x3BABAC, 0x3BAC01, 0x3B869B, 0x3BA3F0, 0x3BA427);
  ARM(c->experience != 100 || c->level_cap, 0x3BB4CC, 0x3BB4EC);
  ARM(c->money != 100, 0x3BB50D);
}

const MilFix *MilDifficulty_InForce(int *count) {
  *count = ChangesDamage();
  return kHooks;
}

const MilFix *MilDifficulty_All(int *count) {
  *count = kHookCount;
  return kHooks;
}
