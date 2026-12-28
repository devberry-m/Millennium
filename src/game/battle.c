#include "game/battle.h"

#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "patches/game_state.h"
#include "rom/release.h"

/* WRAM offsets; the fields are relative to a record. */
enum {
  kState = 0x07A5, kFighting = 1, kTalks = 0x0523, kStackAt = 0x1914, kStackEnd = 0x1F7D,
  kPlace = 0x07BF, /* twice the place of the one being asked */
  kPlacesEnd = 12, kParty = 0x0400, kAsked = 0x0578, kGroup = 0x07D6,
  kRecords = 0x1000, kRecordSize = 0x60, kFirstEnemy = 0x540, kEnemies = 8, kMembers = 6,
  kFlags = 0x00, kUsed = 0x8000, kCondition = 0x02, kDead = 0x8000, kDeed = 0x08, kSkill = 0x55, kSteps = 0x56,
  kWards = 0x08E8, /* until the round ends, then those that work once, and the same for the enemies */
};

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

bool MilBattle_On(void) { return g_ram[kState] & kFighting; }

/* The places in bank 3B where the game asks each member in turn, and carries out what the buttons stand for. */
static bool Asks(uint32_t at) {
  return (at >= 0x3B89A0 && at < 0x3B8AB7) || (at >= 0x3B8B2B && at <= 0x3B8D20);
}

int MilBattle_Commanded(void) {
  const int place = Word(kPlace);
  if (!MilBattle_On() || g_ram[kTalks] & 1 || place >= kPlacesEnd || place & 1) return -1;
  const int record = Word(kParty + place);
  if (record != Word(kAsked) || record >= kFirstEnemy) return -1;
  bool asks = Asks(MilGameState_WaitsAt());
  for (int s = Word(kStackAt) + 1; s < kStackEnd && !asks; s++) asks = Asks(MilRelease_First((uint32_t)(Word(s) | g_ram[s + 2] << 16)));
  return asks ? record : -1;
}

int MilBattle_Deed(int record, int *skill) {
  const uint8_t *r = &g_ram[kRecords + record];
  const int deed = MilBattle_On() ? r[kDeed] & 15 : kMilDeed_None;
  *skill = deed == kMilDeed_Extra || deed == kMilDeed_Magic ? r[kSkill] : -1;
  return deed < kMilDeeds ? deed : kMilDeed_None;
}

int MilBattle_Aimed(void) {
  enum { kAiming = 0x3B8D59 };
  return MilBattle_On() && MilGameState_WaitsAt() == kAiming ? g_ram[kGroup] & 1 : -1;
}

void MilBattle_Side(bool enemies, MilBattleSide *out) {
  enum { kStepTable = 0x3BBE95, kLeast = -4, kMost = 7, kWhole = 8 };
  static const struct { int mask; MilWard ward; } kNames[] = {
    {0x0080, kMilWard_StopsMagic}, {0x0040, kMilWard_Fog}, {0x0020, kMilWard_ReflectsMagic}, {0x0010, kMilWard_ReflectsBlows},
    {0x0008, kMilWard_ReflectsDark}, {0x8000, kMilWard_StopsOne}, {0x4000, kMilWard_StopsDrain},
    {0x2000, kMilWard_StopsFire}, {0x1000, kMilWard_StopsIce}};
  memset(out, 0, sizeof(*out));
  int standing = 0;
  for (int i = 0; i < (enemies ? kEnemies : kMembers); i++) {
    const int record = enemies ? kFirstEnemy + i * kRecordSize : Word(kParty + 2 * i);
    if (record % kRecordSize || record >= kFirstEnemy + kEnemies * kRecordSize) continue;
    const int at = kRecords + record;
    if (!(Word(at + kFlags) & kUsed) || Word(at + kCondition) & kDead) continue;
    for (int k = 0; k < kMilForces; k++) {
      const int bits = Word(at + kSteps) >> (12 - 4 * k) & 15, step = bits - (bits & 8 ? 16 : 0);
      out->some[k] |= standing && step != out->steps[k];
      if (abs(step) > abs(out->steps[k])) out->steps[k] = step;
    }
    standing++;
  }
  for (int k = 0; k < kMilForces; k++) {
    const int step = out->steps[k] < kLeast ? kLeast : out->steps[k] > kMost ? kMost : out->steps[k];
    out->percent[k] = *MilRom(kStepTable + (uint32_t)(step - kLeast)) * 100 / kWhole;
  }
  const int wards = Word(kWards + (enemies ? 2 : 0));
  for (size_t i = 0; i < sizeof(kNames) / sizeof(*kNames); i++) if (wards & kNames[i].mask) out->wards |= kNames[i].ward;
}
