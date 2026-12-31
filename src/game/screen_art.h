#pragma once
#include "game/pictures.h"

/* Pieces of the original's own screens, put together from the ROM, so that they are there from the first picture on.
 * Changes nothing and may be called on any frame. The dots stay where they are. */

enum { kMilMoonFrames = 8, kMilGearSlots = 7, kMilGearHeight = 13 };

/* The golden ball that stands for the moon, as it turns. */
MilPicture MilArt_Moon(int frame);
/* The small demon on the cards of the party. */
MilPicture MilArt_Imp(void);
/* The signs of the seven places for equipment: sword, gun, bullets, head, body, arms, legs. */
MilPicture MilArt_Gear(int slot);
/* The face in the ring of signs that speaks to the party, 128 by 88. */
MilPicture MilArt_Face(void);
/* The room of the terminals, as wide as the view. */
MilPicture MilArt_Terminal(void);
