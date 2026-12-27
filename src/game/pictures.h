#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Demons as they stand in battle, and the people of the party, put together from the ROM. Changes nothing and may be
 * called on any frame. */

typedef struct MilPicture {
  const uint32_t *dots; /* ARGB, row by row, with alpha for what is see-through */
  int stride, width, height;
} MilPicture;

/* Most are given 64 by 80 dots, whatever their own size, and stand at the lower edge; the giants among the bosses get
 * 128 across and what height they need. Many move while they wait: `time` is in pictures, 60 a second. What the game shows for less than four of
 * them is mixed as the eye would, since enlarged it would only flicker. False if there is no such demon. The next call
 * changes the picture. */
bool MilPicture_Demon(int demon, uint32_t time, MilPicture *out);

/* The same for one of the six people of the story, by the number in their record, which is that of their name: the hero,
 * Hiroko, Beth, Gimmel, Daleth, Zayin. The game shows the hero nowhere, so a fighter of Valhalla stands in for him. */
bool MilPicture_Person(int person, MilPicture *out);
