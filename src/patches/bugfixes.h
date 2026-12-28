#pragma once
#include "common_rtl.h"
#include "mod_hook.h"

/* The original's faults in fights, put right. README and docs/ describe them for players. The makers mended some of them
 * in the later releases of the ROM, which are left alone there. */

typedef struct MilFix {
  uint32 pc; /* in the first release */
  uint32 (*run)(CpuState *cpu, uint32 pc24); /* works on cpu->ram alone, so that game/ask.c can use it on a copy. Gets the
                                                address in the first release, and tells where to go on in this one */
  int since; /* the release that does not need it any more, or 0 */
} MilFix;

/* Those whose mending shows in what we tell about the game. */
typedef enum MilFault {
  kMilFault_Dekaja = 0x3BCC45, kMilFault_Rikaja = 0x3BCBD9, kMilFault_Breath = 0x3BCB5E, kMilFault_Walls = 0x3BD37D,
  kMilFault_Judgment = 0x3BD5C8, kMilFault_Accuracy = 0x3BB439, kMilFault_Armor = 0x3BB1B8, kMilFault_Magnetite = 0x3BB606,
} MilFault;

void MilBugfixes_Arm(bool on);
/* Whether it does not happen: the player has it mended, or the ROM never had it. */
bool MilBugfixes_IsMended(MilFault fault);
/* Those in force now; `count` is 0 if the player keeps the faults. */
const MilFix *MilBugfixes_InForce(int *count);
