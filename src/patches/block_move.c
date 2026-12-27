#include "common_rtl.h"
#include "mod_hook.h"

/* $04:83A3 and $04:83C2, the calls of the block move that the unpacker wrote to $0548: MVN and RTL. A, X and Y are as
 * the instruction leaves them after every byte, so an interrupt may come in between, and so may the interpreter. */
uint32 MilHook_BlockMove(CpuState *cpu, uint32 pc24) {
  enum { kProgram = 0x0548, kMvn = 0x54, kRtl = 0x6B, kAtOnce = 8, kCallSize = 4, kDone = 0xFFFF };
  /* In CPU cycles, and in those of the console's clock: ROM and RAM are equally slow. */
  enum { kByteCycles = 7, kByteClocks = 5 * 8 + 2 * 6, kCallCycles = 8 + 6, kCallClocks = 62 + 44 };
  const uint8_t *program = &g_ram[kProgram];
  if (program[0] != kMvn || program[3] != kRtl || cpu->m_flag || cpu->x_flag) return 0;
  const uint8 to = program[1], from = program[2];
  int count = 0;
  do {
    cpu_write8(cpu, to, cpu->Y++, cpu_read8(cpu, from, cpu->X++));
    count++;
  } while (cpu->A-- && count < kAtOnce);
  const bool done = cpu->A == kDone;
  cpu->DB = to;
  cpu->cycles += (uint64)(count * kByteCycles + (done ? kCallCycles : 0));
  cpu->master_cycles += (uint64)(count * kByteClocks + (done ? kCallClocks : 0));
  return done ? pc24 + kCallSize : pc24;
}
