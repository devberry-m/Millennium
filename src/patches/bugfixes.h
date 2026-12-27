#pragma once
#include "common_rtl.h"
#include "mod_hook.h"

/* The original's faults in fights, put right. README and docs/ describe them for players. */

typedef struct MilFix {
  uint32 pc;
  uint32 (*run)(CpuState *cpu, uint32 pc24); /* works on cpu->ram alone, so that game/ask.c can use it on a copy */
} MilFix;

void MilBugfixes_Arm(bool on);
/* Those in force now; `count` is 0 if the player keeps the faults. */
const MilFix *MilBugfixes_InForce(int *count);
