#include "patches/nuzlocke.h"

#include <stdio.h>

#include "common_rtl.h"
#include "game/battle.h"
#include "game/foresight.h"
#include "mod_hook.h"
#include "patches/arm.h"
#include "patches/game_state.h"
#include "patches/run.h"
#include "remaster/ui.h"
#include "ui/script.h"

enum { kParty = 0x0400, kPartySize = 6, kRecords = 0x1000, kRecordSize = 0x60, kDemons = 0x0C0, kDemonsEnd = 0x540 };
enum { kState = 0x00, kCondition = 0x02, kNumber = 0x04 }; /* fields of a record */
enum { kPresent = 0x8000, kWithParty = 0x4000, kDead = 0x8000 };

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }
static void SetWord(int at, int value) { g_ram[at] = (uint8_t)value, g_ram[at + 1] = (uint8_t)(value >> 8); }
static int Field(int record, int field) { return Word(kRecords + record + field); }
static uint32 To(uint32 pc24, uint32 pc16) { return (pc24 & 0xFF0000) | pc16; }

/* ---- One demon for each area ---- */

/* The story's own demons are given outside of fights. */
bool MilNuzlocke_NobodyJoins(void) {
  return MilRun_IsNuzlocke() && MilBattle_On() && MilRun_AreaUsed(MilRun_Area());
}

static bool AreaIsUsed(void) {
  if (!MilNuzlocke_NobodyJoins()) return false;
  MilUi_Notify("Nuzlocke: a demon of this area has already joined you", MilTheme_Dim());
  return true;
}

uint32 MilHook_Nuzlocke(CpuState *cpu, uint32 pc24) {
  switch (pc24 & 0x7FFFFF) {
    case 0x03CB4D: /* a script gives a demon: goes on as if the player had no room and wanted none */
      return AreaIsUsed() ? To(pc24, 0xCB5B) : 0;
    case 0x3B8DF2: /* what came of a talk is in A */
      if ((cpu->A == kMilTalk_Joins || cpu->A == kMilTalk_Obeys) && AreaIsUsed()) cpu->A = kMilTalk_Leaves;
      return 0;
    case 0x2A8A2D: /* a demon is about to get the free record in X */
      if (MilBattle_On()) MilRun_UseArea(MilRun_Area());
      MilRun_FreeRecord(cpu->X);
      return 0;
    default:
      return 0;
  }
}

/* ---- A demon that falls is gone ---- */

static bool IsInParty(int record) {
  for (int i = 0; i < kPartySize; i++) if (Word(kParty + 2 * i) == record) return true;
  return false;
}

static void Bury(int record) {
  const char *name = MilScript_NameOf(kMilThing_Demon, Field(record, kNumber));
  char text[64];
  SetWord(kRecords + record + kState, 0);
  snprintf(text, sizeof(text), "%s is gone for good", name ? name : "Your demon");
  MilUi_Notify(text, MilTheme_Bad());
}

/* The game sends those who die back to the computer, except when they die while it is not looking, as by a story's
 * script. The loss is in the save files at once, or whoever closes the program at that moment gets the demon back. */
static void SeeToTheFallen(bool idle) {
  for (int record = kDemons; record < kDemonsEnd; record += kRecordSize) {
    if (!(Field(record, kState) & kPresent) || !(Field(record, kCondition) & kDead)) continue;
    MilRun_Lose(record);
    if (idle)
      for (int i = 0; i < kPartySize; i++) if (Word(kParty + 2 * i) == record) SetWord(kParty + 2 * i, 0xFFFF);
    if (idle || (!(Field(record, kState) & kWithParty) && !IsInParty(record))) Bury(record);
  }
}

void MilNuzlocke_Update(void) {
  const bool on = MilRun_IsOn() && MilRun_IsNuzlocke();
  ARM(on, 0x03CB4D, 0x3B8DF2, 0x2A8A2D);
  if (on) SeeToTheFallen(MilGameState_Idle());
}
