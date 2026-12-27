#pragma once

/* Randomizer. Boxes, what demons drop, and if wanted what shops sell, hold something else in every
 * playthrough, but the same as long as it lasts. Demons can trade places too, each with one of about its level. It
 * rearranges the game's tables in the memory that holds the ROM, so that maps and lists show what is really there, and
 * puts them back when it is off: it can be switched at any time. */

enum { kMilRandomizer_Off, kMilRandomizer_Finds, kMilRandomizer_FindsAndShops };

/* Once a frame. */
void MilRandomizer_Update(void);
