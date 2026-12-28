#include "game/ask.h"

#include <string.h>

#include "common_rtl.h"
#include "snes/interp816.h"
#include "rom/release.h"

static const uint32_t *s_silent;
static int s_silent_count;
enum { kStack = 0x1F7F, kBack = 0x5000 /* there is nothing: the call has returned */ };

static bool Meet(MilMachine *m, uint32_t at) {
  if ((at & 0xFFFF) == kBack) return true;
  for (int i = 0; i < s_silent_count; i++)
    if (s_silent[i] == at) { /* they are all called with JSL */
      MilMachine_Return(m);
      return Meet(m, MilRelease_First(MilMachine_Here(m)));
    }
  return false;
}

static MilMachine *Machine(void) {
  static MilMachine *machine;
  if (!machine) machine = MilMachine_New(Meet);
  return machine;
}

uint8_t *MilAsk_Memory(void) {
  static uint8_t nothing[kMilMemory];
  return Machine() ? MilMachine_Ram(Machine()) : nothing;
}

uint8_t *MilAsk_Begin(void) {
  if (Machine()) memcpy(MilAsk_Memory(), g_ram, kMilMemory);
  return MilAsk_Memory();
}

void MilAsk_Silence(const uint32_t *routines, int count) { s_silent = routines, s_silent_count = count; }

bool MilAsk_Call(uint32_t routine, uint16_t a, uint16_t x, bool *carry) {
  enum { kMost = 2000000 };
  if (!Machine()) return false;
  struct Interp816 *cpu = MilMachine_Cpu(Machine());
  uint8_t *ram = MilAsk_Memory();
  ram[kStack] = 0, ram[kStack - 1] = (kBack - 1) >> 8, ram[kStack - 2] = (kBack - 1) & 0xFF;
  MilMachine_Reset(Machine(), routine, kStack - 3);
  cpu->a = a, cpu->x = x;
  if (!MilMachine_Run(Machine(), kMost)) return false;
  if (carry) *carry = cpu->c;
  return true;
}
