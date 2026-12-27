#include "game/trial.h"

#include <string.h>

#include "game/battle.h"
#include "snes/interp816.h"

enum {
  kRecords = 0x1000, kDeed = 0x08, kSkill = 0x55, kDice = 0x03F7, kDiceBytes = 5, kOrder = 0xD6, kActor = 0x0578,
  kStack = 0x1F7F, kBack = 0x5000 /* there is nothing: the order is carried out */, kCarryOut = 0x3BA668,
  kMostSteps = 400000,
};
/* They wait or draw, and all of them are called from other banks. */
static const uint32_t kSilent[] = {0x04B2E7, 0x04B308, 0x0082E9, 0x0082DE, 0x04A4BF, 0x088000, 0x009D5F, 0x3BE8A6, 0x00B592,
                                   0x02B7B6};

static MilMeet s_watch;

static void SetWord(uint8_t *ram, int at, int value) { ram[at] = (uint8_t)value, ram[at + 1] = (uint8_t)(value >> 8); }

static bool Meet(MilMachine *m, uint32_t at) {
  if ((at & 0xFFFF) == kBack) return true;
  for (size_t i = 0; i < sizeof(kSilent) / sizeof(*kSilent); i++)
    if (kSilent[i] == at) {
      MilMachine_Return(m);
      return false;
    }
  return s_watch && s_watch(m, at);
}

MilMachine *MilTrial_New(void) { return MilMachine_New(Meet); }

static uint32_t Roll(uint32_t *dice) {
  *dice ^= *dice << 13, *dice ^= *dice >> 17;
  return *dice ^= *dice << 5;
}

bool MilTrial_Run(MilMachine *m, const uint8_t *from, const MilTrial *t, MilMeet watch, uint32_t *dice) {
  uint8_t *ram = MilMachine_Ram(m);
  memcpy(ram, from, kMilMemory);
  const int record = kRecords + t->record;
  SetWord(ram, kActor, t->record);
  SetWord(ram, kOrder, t->order | t->group << 8);
  SetWord(ram, record + kDeed, t->order << 4 | t->group << 8);
  ram[record + kSkill] = t->order >= kMilDeed_Extra ? (uint8_t)t->id : 0xFF;
  for (int i = 0; i < kDiceBytes; i++) ram[kDice + i] = (uint8_t)(Roll(dice) >> 11);
  /* It ends in RTS, unlike what other banks call. */
  ram[kStack] = (kBack - 1) >> 8, ram[kStack - 1] = (kBack - 1) & 0xFF;
  MilMachine_Reset(m, kCarryOut, kStack - 2);
  s_watch = watch;
  return MilMachine_Run(m, kMostSteps);
}
