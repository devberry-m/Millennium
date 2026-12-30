#pragma once
#include <stdbool.h>

#include "remaster/ui.h"

/* The player's own pages: map, goals, what was said, demons and fusions. The game stands still
 * while they are open. ui/controls.h says what opens them. */
union SDL_Event;

bool MilBook_IsOpen(void);
void MilBook_Close(void);
/* Opens the page that was open last. False where there is none, as on the title screen. */
bool MilBook_Show(void);
/* The same with the map. */
bool MilBook_ShowMap(void);
bool MilBook_HandleEvent(const union SDL_Event *event);
/* Looks at the controllers; to be called once for every turn of the host's loop. */
void MilBook_Poll(void);
/* Whether it can be opened now. */
bool MilBook_CanShow(void);
/* What to press for the page before, or the next one: on the gamepad if there is one. */
const char *MilBook_TurnName(bool next);
/* Whether any key is held, or a button that has a use here. */
bool MilBook_KeysHeld(void);
void MilBook_Draw(MilFrame *f);
