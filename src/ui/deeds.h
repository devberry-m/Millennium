#pragma once
#include <stdbool.h>

/* What players have done that no rule about the game's memory can tell, because only Millennium itself remembers it.
 * RecompLauncher's list for Millennium has these by name. All others in the list are such rules, see achievements.h. */

/* `earlier`: the save that was loaded had it already. */
typedef void (*MilDeedFn)(const char *name, bool earlier);
/* Once a frame that has really happened. */
void MilDeeds_Look(MilDeedFn tell);
/* What the player is in now comes from a save file or a state. */
void MilDeeds_Loaded(void);
