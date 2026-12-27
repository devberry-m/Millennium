#pragma once
#include <stdbool.h>

/* The game stands still while the book or the map is open, and its music plays on. */

bool MilMusic_Plays(void);
/* Once for every picture while the game is paused. */
void MilMusic_Update(bool paused);
