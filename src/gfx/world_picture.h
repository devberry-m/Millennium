#pragma once
#include <stdint.h>

/* The maps outdoors as the game draws them, but any part of them at once and from anywhere: all of it is in the ROM. */

enum { kMilWorldSquare = 16 /* pixels */, kMilWorldWidth = 128, kMilWorldHeight = 256 /* squares */ };

/* The parts that the game shows one at a time: the picture does not scroll beyond the edge of one. */
typedef struct MilWorldPart { int left, top, right, bottom; /* the last ones included */ } MilWorldPart;
MilWorldPart MilWorldPicture_Part(int x, int y);
/* Which of them it is, from 0 to 9, by the game's numbers. */
int MilWorldPicture_PartNumber(int x, int y);

/* What a square is. On the others something may happen. */
enum { kMilGround_Blocked = 0, kMilGround_Free = 1, kMilGround_Door = 4, kMilGround_OtherDoor = 5 };
int MilWorldPicture_Ground(int x, int y);

/* Changes whenever something in the story has changed the maps. */
uint32_t MilWorldPicture_State(void);

/* Draws squares into `out`, which has as many pixels in a row as `w` squares have. */
void MilWorldPicture_Draw(int x, int y, int w, int h, uint32_t *out);
