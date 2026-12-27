#pragma once
#include <stdbool.h>

/* Gameplay options. Arms and disarms the hooks declared as mod_hook and
 * mod_operand in recomp/bank*.cfg to match the settings. Call before each
 * guest frame. */
void MilGameplay_BeforeFrame(void);
void MilGameplay_Forget(void);
void MilGameplay_SaveRollback(void);
void MilGameplay_LoadRollback(void);

/* On the way from the terminal back to the title. The picture is no good until then: it has to stay black. */
bool MilGameplay_IsLeaving(void);
