#include "patches/bugfixes.h"

#include <stdatomic.h>

#include "common_cpu_infra.h"
#include "config/runtime_config.h"
#include "patches/arm.h"
#include "rom/release.h"

enum {
  kTargetOrMask = 0xD8, /* spells use it for whatever they need */
  kUser = 0xDA, kFirstEnemy = 0x0540, kSteps = 0x1056, /* of a record: attack, accuracy, defense, magic, 4 bits each with a sign */
  kMisses = 0xD6,       /* out of 256 */
  kWards = 0x08E8, kEnemyWards = 0x08EA, kAgainstDark = 8, kFireKind = 2, kIceKind = 3, kWaterWall = 0x20, kFireWall = 0x10,
  kStepTable = 0x3BBE95, kMagicStat = 0xE4,
  kCancelAll = 0x06DE, kState = 0x07A5, kFighting = 1,
  kAttack = 0xDE, kDamage = 0xD8, kPower = 0x08D6, kStruck = 0x0578, kPeopleEnd = 0x00C0, kGuard = 0x0881, kReward = 0xD2,
};

static int Word(const CpuState *cpu, int at) { return cpu->ram[at] | cpu->ram[at + 1] << 8; }
static void SetWord(CpuState *cpu, int at, int value) { cpu->ram[at] = (uint8_t)value, cpu->ram[at + 1] = (uint8_t)(value >> 8); }
static uint32 To(uint32 pc24, uint32 first) { return MilRelease_To(pc24, first); }

/* The steps in `all` without those that are raised, or without those that are lowered. */
static int Without(int all, bool raised) {
  for (int shift = 0; shift < 16; shift += 4) {
    const int step = all >> shift & 15;
    if (step && !(step & 8) == raised) all &= ~(15 << shift);
  }
  return all;
}

/* Dekaja is to take back what was raised. It took back what was lowered. The steps are in A. */
static uint32 Dekaja(CpuState *cpu, uint32 pc24) {
  const int left = Without(cpu->A, true);
  if (left == cpu->A) return To(pc24, 0xCC6A);
  cpu->A = (uint16)left;
  return To(pc24, 0xCC65);
}

/* Rikaja is to take back what was lowered, on the side of the one who casts it. It always chose the player's side... */
static uint32 RikajaSide(CpuState *cpu, uint32 pc24) {
  enum { kLastEnemy = 7 };
  (void)pc24;
  if (Word(cpu, kUser) >= kFirstEnemy) cpu->Y = kFirstEnemy, cpu->A = kLastEnemy;
  return 0;
}
/* ...and wrote a counter over the steps where it should have read them. */
static uint32 Rikaja(CpuState *cpu, uint32 pc24) {
  const int all = Word(cpu, kSteps + cpu->Y), left = Without(all, false);
  if (left == all) return To(pc24, 0xCC03);
  cpu->A = (uint16)left;
  return To(pc24, 0xCBFE);
}

/* Raising a step from -1 to 0 carried over into the next one. The mask of the step that is raised is in $D8. */
static uint32 Raise(CpuState *cpu, uint32 pc24) {
  const int mask = Word(cpu, kTargetOrMask);
  (void)pc24;
  cpu->A = (uint16)((cpu->A & mask) | (Word(cpu, kSteps + cpu->Y) & ~mask));
  return 0;
}

/* Power Breath and Dark Breath raise two things each, but did not say which. */
static uint32 Breath(CpuState *cpu, uint32 pc24) {
  const uint16 at = (uint16)pc24;
  SetWord(cpu, kTargetOrMask, at == 0xCB5E ? 0xF000 : at == 0xCB6A ? 0x0F00 : at == 0xCB82 ? 0x00F0 : 0x000F);
  return 0;
}

/* The demons' Water Wall and Fire Wall wrote over their Makarakarn and Tetrakarn, one byte before their own place: they
 * sent every spell or every blow back, where the player's stop one attack of fire or ice. */
static uint32 PutWall(CpuState *cpu, uint32 pc24) {
  cpu->ram[kEnemyWards + 1] |= (uint8_t)cpu->A;
  return To(pc24, 0xD393);
}
static uint32 MeetWall(CpuState *cpu, uint32 pc24) {
  const int wall = cpu->Y == kFireKind ? kWaterWall : cpu->Y == kIceKind ? kFireWall : 0;
  if (!(cpu->ram[kEnemyWards + 1] & wall)) return To(pc24, 0xB1AD);
  cpu->ram[kEnemyWards + 1] &= (uint8_t)~wall;
  return To(pc24, 0xB160);
}

/* Divine Judgment is for whoever has the least Magic. It asked for that in the wrong register, and always struck the hero. */
static uint32 Judgment(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  cpu->Y = kMagicStat;
  return 0;
}

static uint8_t s_step_factors[16];
static bool s_ready;

/* Accuracy multiplied the chance to miss, so that Sukukaja made the party miss more and Sukunda the demons less. */
static uint32 Accuracy(CpuState *cpu, uint32 pc24) {
  const int step = (cpu->A & 15) - (cpu->A & 8 ? 16 : 0), index = 4 + step;
  const int factor = index >= 0 && index < 16 ? s_step_factors[index] : 0;
  SetWord(cpu, kMisses, factor ? Word(cpu, kMisses) * 8 / factor : Word(cpu, kMisses));
  return To(pc24, 0xB43E);
}

/* Saint's Flute left its mark one byte after the place where it is looked for. */
static uint32 Flute(CpuState *cpu, uint32 pc24) {
  cpu->ram[kWards] |= kAgainstDark;
  return To(pc24, 0xDC77);
}

/* What armor resists: the first piece was looked up with the upper half of another number, which leads nowhere. */
static uint32 FirstPiece(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  cpu->A &= 0xFF;
  return 0;
}
/* The answer is what becomes of the damage. It was taken for a kind of demon, and looked up once more as such. */
static uint32 Guard(CpuState *cpu, uint32 pc24) {
  if (Word(cpu, kStruck) >= kPeopleEnd) return 0;
  cpu->A = cpu->ram[kGuard];
  return To(pc24, 0xB1DC);
}

/* Of the pieces worn the best guard counts, and one that sends attacks back or heals with them, from 12 on, is better than
 * any other. But a later piece without that took its place all the same. A is the later one's, below 12. */
static uint32 KeepGuard(CpuState *cpu, uint32 pc24) {
  enum { kSendsBack = 12 };
  return cpu->ram[kGuard] >= kSendsBack ? To(pc24, 0xBE2F) : 0;
}

/* The strength of a blow grows with the square of the attack. From an attack of 496 on, which raising it soon leads to,
 * it no longer fitted into the 16 bits that were kept of it, and the strongest blows did next to nothing. The later
 * releases mend that up to an attack of 1007: from there on the factor does not fit into its 8 bits either. */
static uint16 Most(int product) { return (uint16)(product > 0xFFFF ? 0xFFFF : product); }
static uint32 Blow(CpuState *cpu, uint32 pc24) {
  const int attack = Word(cpu, kAttack);
  cpu->A = Most(attack > 0x1000 ? 0xFFFF : attack * (attack / 4 + 4));
  return To(pc24, 0xAD9E);
}
/* The same for what a skill adds to it, which was lost in the same way. $D8 is checked with BPL and fed into the signed
 * 16-bit multiplier, so the sum of base damage and the skill's share cannot pass 0x7FFF. */
static uint32 SkillBlow(CpuState *cpu, uint32 pc24) {
  const int damage = Word(cpu, kDamage) > 0x7FFF ? 0x7FFF : Word(cpu, kDamage);
  const int room = (0x7FFF - damage) * 100, extra = damage * cpu->ram[kPower];
  SetWord(cpu, kDamage, damage);
  cpu->A = Most(extra > room ? room : extra);
  return To(pc24, 0xADFE);
}

/* A spell that brings a condition or death throws one of 64, but was certain from 32 on instead of 64. */
static uint32 Chance(CpuState *cpu, uint32 pc24) {
  enum { kCertain = 64 };
  return To(pc24, cpu->A >= kCertain && !(cpu->A & 0x8000) ? 0xB0CF : 0xB0C1);
}

/* The scale of a reward says by its highest bit whether it is times eight. For Magnetite the bit of the money was asked,
 * so that some demons left eight times too much or too little. The scale is in A. */
static uint32 Reward(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  cpu->ram[kReward] = (uint8_t)((cpu->ram[kReward] & 0x7F) | (cpu->A & 8) << 4);
  return 0;
}

/* Y in a list sets a mark that cancels every menu down to the walk. In a fight nothing took it away again: the first menu
 * cancelled itself forever, and the game no longer answered. A row of buttons that opens in a fight takes it away now.
 * The later releases do so everywhere, and there Y no longer leads from the lists of the menu straight back to the walk. */
static uint32 RowOpens(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  if (cpu->ram[kState] & kFighting) cpu->ram[kCancelAll] = cpu->ram[kCancelAll + 1] = 0;
  return 0;
}

enum { kRev1 = 1, kRev2 = 2 };
static const MilFix kFixes[] = {
  {0x3BCC45, Dekaja, kRev2}, {0x3BCBD7, RikajaSide, kRev2}, {0x3BCBD9, Rikaja}, {0x3BCBB9, Raise},
  {0x3BCB5E, Breath}, {0x3BCB6A, Breath}, {0x3BCB82, Breath}, {0x3BCB8E, Breath},
  {0x3BD37D, PutWall, kRev1}, {0x3BB14D, MeetWall, kRev1}, {0x3BD5C8, Judgment}, {0x3BB439, Accuracy}, {0x3BDC74, Flute, kRev2},
  {0x3BBE39, FirstPiece, kRev2}, {0x3BBE20, KeepGuard}, {0x3BB1B8, Guard, kRev2}, {0x3BAD9B, Blow}, {0x3BADFB, SkillBlow},
  {0x3BB0BC, Chance, kRev2}, {0x3BB606, Reward, kRev2}, {0x00AE64, RowOpens, kRev1},
};
enum { kFixCount = sizeof(kFixes) / sizeof(*kFixes) };
static MilFix s_fixes[kFixCount]; /* those that this ROM needs */
static int s_fix_count;
static atomic_bool s_on;

static bool IsNeeded(int since) { return !since || MilRelease_Number() < since; }

/* The one hook for all of them in recomp/bank3b.cfg and bank00.cfg. */
uint32 MilHook_Bugfix(CpuState *cpu, uint32 pc24) {
  const uint32 at = MilRelease_First(pc24 & 0x7FFFFF);
  for (int i = 0; i < kFixCount; i++)
    if (kFixes[i].pc == at) return kFixes[i].run(cpu, at);
  return 0;
}

void MilBugfixes_Arm(bool on) {
  /* Auto-recover looked for conditions that nothing it has can cure, and so never cured any. The dead are left out: one
   * of the spells for them may lose a demon for good. The later releases look for the right ones. */
  enum { kCheck = 0x299854, kCurable = 0x307E };
  if (!s_ready && g_snes) {
    for (int i = 0; i < 16; i++) s_step_factors[i] = *MilRom(kStepTable + (uint32)i);
    for (int i = 0; i < kFixCount; i++) if (IsNeeded(kFixes[i].since)) s_fixes[s_fix_count++] = kFixes[i];
    s_ready = true;
  }
  atomic_store_explicit(&s_on, on, memory_order_release);
  for (int i = 0; i < s_fix_count; i++) MilArm_Hooks(on, &s_fixes[i].pc, 1);
  if (IsNeeded(kRev1)) MilArm_Operand(on, kCheck, kCurable);
}

bool MilBugfixes_IsMended(MilFault fault) {
  if (g_mil_config.bugfixes) return true;
  for (int i = 0; i < kFixCount; i++) if (kFixes[i].pc == (uint32)fault) return !IsNeeded(kFixes[i].since);
  return false;
}

const MilFix *MilBugfixes_InForce(int *count) {
  *count = atomic_load_explicit(&s_on, memory_order_acquire) ? s_fix_count : 0;
  return s_fixes;
}
