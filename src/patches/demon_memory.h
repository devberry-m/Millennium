#pragma once
#include <stdbool.h>
#include <stddef.h>

/* Which demons the player has had, and which were beaten. The game counts only those that are beaten once the Devil
 * Analyzer is in the computer. This record is stored in bytes that the game's save files leave empty, so it belongs to
 * the save, and in save states. */

/* Whether the demon was in the party at some time, or was beaten. Bosses count too. */
bool MilMemory_Known(int demon);

/* Once a frame: takes note of the demons that are with the party. */
void MilMemory_Update(void);

/* For patches/state_tail.c. */
const void *MilMemory_State(size_t *size);
void MilMemory_Loaded(const void *data, size_t size);
