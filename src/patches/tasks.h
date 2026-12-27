#pragma once

/* Keeps the game's cooperative tasks in compiled code across task switches.
 * Safe to skip: without it a resumed routine is interpreted to its end. */
void MilTasks_Init(void);
/* Forget suspended routines, after a reset or a loaded state. */
void MilTasks_Reset(void);
void MilTasks_SaveRollback(void);
void MilTasks_LoadRollback(void);
