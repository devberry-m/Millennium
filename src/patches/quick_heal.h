#pragma once
#include <stdbool.h>

/* Heals the party with its own spells, for their usual MP. The game's computer can do that, "Auto-recover"; here its
 * routines are asked what they would do, without the messages, and without anything from the bag. The dead stay dead:
 * the game's own spells for them can fail, and lose a demon for good. */
typedef struct MilHealing {
  int healed; /* points of HP */
  int cured;  /* members who lost a condition */
  int cost;   /* in MP */
  bool hurt;  /* somebody still is not well */
  bool dead;  /* or needs more than this */
} MilHealing;

/* False if it changes nothing. */
bool MilQuickHeal(MilHealing *out);
