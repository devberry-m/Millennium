#ifndef GAME_RTL_H
#define GAME_RTL_H

#include "common_cpu_infra.h"

/* One frame of Mil. See game_rtl.c — this is the port. */
void GameRunOneFrame(void);
void GameDrawPpuFrame(void);
void GameSessionReset(void);
/* Goes on until a save at a Terminal that the player has confirmed is complete, and says whether it is. */
bool GameFinishSaving(void);
/* The same before the console is reset, with everything on the disk. If it is false, the reset has to wait. */
bool GameBeforeReset(void);

extern const RtlGameInfo kGameInfo;

#endif /* GAME_RTL_H */
