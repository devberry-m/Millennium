#pragma once
#include <stdbool.h>

#include "host_main.h"

/* The wide screen: the game's view as wide as the window, with the party, menus and messages drawn anew around it.
 * Off unless the player turns it on. */

/* Fills in the surface to show. False when the ordinary picture has to do. */
bool MilRemaster_Present(const uint32_t *field, int drawable_width, int drawable_height,
                         SnesDesktopPresentSurface *out);
/* Before each picture: it is not this mode's until MilRemaster_Present has filled it in. */
void MilRemaster_Reset(void);
/* Another moment of the game is on now, by a state or a reset: nothing of the last pictures holds. */
void MilRemaster_Forget(bool session_reset);
/* Whether the last picture shown was this mode's, which fills the window by itself. */
bool MilRemaster_FillsWindow(void);
/* Whether the player's book can be opened: a game is on, and the screen is not a page of its own. */
bool MilRemaster_Ready(void);
/* Heals the party with its own spells and tells how that went. False if the key is not for that now. */
bool MilRemaster_Heal(void);
