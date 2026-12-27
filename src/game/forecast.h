#pragma once
#include <stdbool.h>

#include "game/demons.h"

/* What an attack will do to the enemies of a fight, found by letting the game's own code carry it out many times on a
 * copy of its memory. The dice are our own: this tells the odds, not what is going to happen. */

typedef enum MilOrder {
  kMilOrder_None = -1, kMilOrder_Sword = 1, kMilOrder_Plain = 2 /* a demon's own */, kMilOrder_Gun = 3,
  kMilOrder_Extra = 4 /* what a demon can do besides magic */, kMilOrder_Magic = 6, kMilOrder_Item = 7,
} MilOrder;

typedef struct MilForecast {
  int hit_percent;         /* of the attacks do anything at all */
  int least, most;         /* HP that one blow takes, leaving out critical ones; 0 if it takes none */
  int blows_least, blows_most; /* that land, of the attacks that do anything */
  int heals_percent;       /* of the attacks give the enemies HP */
  int hurts_us_percent;    /* of the attacks come back */
  int condition, condition_percent; /* what it causes most, in the bits of a record, and how often */
  MilAffinity takes;       /* how the enemies take it, by their affinity alone */
  int fells_tenths;        /* enemies that fall on average, times 10 */
} MilForecast;

typedef enum MilForecastState { kMilForecast_None, kMilForecast_Working, kMilForecast_Ready } MilForecastState;

/* `actor` is the place of a record behind $1000, `id` a skill or an item, `group` 0 or 1. Call it on every frame while
 * the answer is wanted: it takes half a second. */
MilForecastState MilForecast_Attack(int actor, MilOrder order, int id, int group, MilForecast *out);
