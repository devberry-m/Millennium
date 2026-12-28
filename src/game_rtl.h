#ifndef GAME_RTL_H
#define GAME_RTL_H

#include "common_cpu_infra.h"

/* One frame of Mil. See game_rtl.c — this is the port. */
void GameRunOneFrame(void);
void GameDrawPpuFrame(void);
void GameSessionReset(void);
/* Goes on until a save at a Terminal that the player has confirmed is complete. */
void GameFinishSaving(void);

extern const RtlGameInfo kGameInfo;

#endif /* GAME_RTL_H */
