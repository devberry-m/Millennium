#pragma once
#include <stdbool.h>
#include <stdint.h>

/* What an enemy that thinks does with its turn. It tries each of its attacks a few times on a copy of the fight, with
 * the game's own code and other dice, and sees what comes of it: so it knows no more than somebody who knows the rules.
 * Nothing here writes to the game's memory. */

typedef struct MilDecision {
  int order; /* kMilDeed_* in game/battle.h */
  int skill; /* -1 for the plain blow */
} MilDecision;

/* `ram` is the game's memory or a copy of it. `extra` is an attack it has besides those of its kind, or -1. `last` is what it did in its last turn (-1 for the plain
 * blow, -2 for nothing), which it likes to change. `luck`, 0 to 65535, decides between good choices: the better one,
 * the more often. False if it can do nothing. */
bool MilMind_Decide(const uint8_t *ram, int enemy, int extra, int last, int luck, MilDecision *out);
/* Puts the members of the party that somebody could strike in the order in which it is best to strike them. */
void MilMind_Aim(const uint8_t *ram, int enemy, int order, int skill, int luck, int *targets, int count);
/* How good a turn of somebody was for their side, from the memory before and after it: about 1 for a member of the other
 * side that falls. */
double MilMind_Worth(const uint8_t *before, const uint8_t *after, int who);
