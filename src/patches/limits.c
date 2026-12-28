#include "patches/limits.h"

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/battle.h"
#include "mod_hook.h"
#include "patches/arm.h"
#include "patches/run.h"
#include "rom/release.h"

enum {
  kParty = 0x0400, kPlaces = 6, /* six records or FFFF, the front row first */
  kCommanded = 0x07BF,          /* the place of who is being told what to do, times two */
  kUsable = 0x0638,             /* the list of items that are of use now, up to FF */
  kRecords = 0x1000, kFirstDemon = 0x0C0, kDeed = 0x08,
};

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }
static uint32 To(uint32 pc24, uint32 first) { return MilRelease_To(pc24, first); }

int MilLimits_Items(void) {
  static const int kMost[] = {kMilNoLimit, 5, 3, 1, 0};
  return kMost[g_mil_config.battle_items];
}

int MilLimits_Demons(void) {
  static const int kMost[] = {kMilNoLimit, 2, 1, 0};
  return kMost[g_mil_config.party_demons];
}

/* ---- Items in fights ---- */

/* Those the others have been told to use in this round. */
static int ItemsPlanned(void) {
  int count = 0;
  for (int i = 0; i < kPlaces && 2 * i < Word(kCommanded); i++) {
    const int member = Word(kParty + 2 * i);
    count += member < kFirstDemon && (g_ram[kRecords + member + kDeed] & 15) == kMilDeed_Item;
  }
  return count;
}

/* $03:E1B1, with the list of the items to choose from in a fight. Without any, the game says so. */
static uint32 ItemsListed(CpuState *cpu, uint32 pc24) {
  (void)cpu, (void)pc24;
  if (MilRun_ItemsUsed() + ItemsPlanned() >= MilLimits_Items()) g_ram[kUsable] = 0xFF;
  return 0;
}

/* $3B:AA74, somebody uses an item in a fight and still has it. A is free. */
static uint32 ItemUsed(CpuState *cpu, uint32 pc24) {
  enum { kDone = 0x5AA5 };
  (void)pc24;
  if (cpu->A == kDone) return 0;
  cpu->A = kDone;
  MilRun_SetItemsUsed(MilRun_ItemsUsed() + 1);
  return 0;
}

/* ---- Demons with the party ---- */

static bool IsFull(void) {
  int count = 0;
  for (int i = 0; i < kPlaces; i++) {
    const int member = Word(kParty + 2 * i);
    count += member >= kFirstDemon && !(member & 0x8000);
  }
  return count >= MilLimits_Demons();
}

/* $03:E97D, looking for room for whoever is called to the place in X. Without any, all who ask here let them take turns
 * with the demon in that place, and nothing happens if there is none. */
static uint32 RoomInParty(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  return IsFull() ? To(pc24, 0xE9C7) : 0;
}

/* $00:B1D6, outside of fights, with the number of members in X: with six the player is asked who is to go. */
static uint32 MembersCounted(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  if (IsFull()) cpu->X = kPlaces;
  return 0;
}

/* $00:B1F2, with who is in the place that the player has chosen in A. Nobody can go from an empty one. */
static uint32 WhoGoes(CpuState *cpu, uint32 pc24) { return cpu->A & 0x8000 ? To(pc24, 0xB1D2) : 0; }

/* $00:B1BE outside of fights and $3B:8C13 in one, about to call somebody. */
static uint32 CallsOutside(CpuState *cpu, uint32 pc24) {
  enum { kNoComputer = 0x602E };
  if (MilLimits_Demons()) return 0;
  cpu->A = kNoComputer;
  return To(pc24, 0xB1B7);
}
static uint32 CallsInFight(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  return MilLimits_Demons() ? 0 : To(pc24, 0x8C3A);
}

/* $03:D667, the story sends a demon from the computer to the party, with its record in X. It stays there. */
static uint32 StorySends(CpuState *cpu, uint32 pc24) {
  enum { kWaits = 0x8000 };
  if (cpu->X < kFirstDemon || !IsFull()) return 0;
  g_ram[kRecords + cpu->X] = 0, g_ram[kRecords + cpu->X + 1] = kWaits >> 8;
  return To(pc24, 0xD69A);
}

uint32 MilHook_Limit(CpuState *cpu, uint32 pc24) {
  switch (MilRelease_First(pc24 & 0x7FFFFF)) {
    case 0x03E1B1: return ItemsListed(cpu, pc24);
    case 0x3BAA74: return ItemUsed(cpu, pc24);
    case 0x03E97D: return RoomInParty(cpu, pc24);
    case 0x00B1D6: return MembersCounted(cpu, pc24);
    case 0x00B1F2: return WhoGoes(cpu, pc24);
    case 0x00B1BE: return CallsOutside(cpu, pc24);
    case 0x3B8C13: return CallsInFight(cpu, pc24);
    case 0x03D667: return StorySends(cpu, pc24);
    default: return 0;
  }
}

void MilLimits_Apply(void) {
  ARM(MilLimits_Items() != kMilNoLimit, 0x03E1B1);
  ARM(true, 0x3BAA74); /* a limit that is set during a fight counts what was used before */
  ARM(MilLimits_Demons() != kMilNoLimit, 0x03E97D, 0x00B1D6, 0x00B1F2, 0x00B1BE, 0x3B8C13, 0x03D667);
}

void MilLimits_Update(void) {
  if (MilRun_ItemsUsed() && !MilBattle_On()) MilRun_SetItemsUsed(0);
}
