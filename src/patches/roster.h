#pragma once
#include <stdbool.h>

#include "common_rtl.h"
#include "cpu_state.h"

/* The menu's "Status" with a wide screen: L and R go on from somebody's page to the one before or after, first through the party
 * in its order and then through the reserves. Only the record that the game is about to draw is changed for it. */

/* Somebody's page is open: whose place it is, from 0, and the records of the one before and the one after, as offsets
 * from the first. Where there are reserves, also which of the two they are of. */
typedef struct MilViewing { int place, count, previous, next; bool party, reserve; } MilViewing;
bool MilRoster_Viewing(MilViewing *v);
/* As L or R would. False if no page waits for a button. */
bool MilRoster_Turn(bool next);
void MilRoster_Forget(void);
void MilRoster_SaveRollback(void);
void MilRoster_LoadRollback(void);

uint32 MilHook_StatusWaits(CpuState *cpu, uint32 pc24);
uint32 MilHook_StatusTurns(CpuState *cpu, uint32 pc24);
