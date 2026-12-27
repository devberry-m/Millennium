#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "game/demons.h"

/* The house of fusion: what demons make together, by the game's own rules, which are asked on a copy of its memory
 * (game/ask.h). Nothing of the game itself is changed. The level of the hero, the story and for some races luck play a
 * part, so an answer holds for this moment. Demons are named by their number. */

typedef struct MilFusion {
  int demon;        /* -1 if they make nothing, or if luck decides */
  bool luck;        /* one of several: see MilFusion_Outcomes */
  bool fixed_level; /* it takes the hero's level, whatever that is */
  bool too_strong;  /* the hero's level is too low for it */
  bool twin;        /* there is one like it already, and the house refuses */
  bool opposed;     /* it is of Law and the hero of Chaos, or the other way round. Only from MilFusion_Make. */
  int skills[6];    /* with those it inherits; -1 for none. Only from MilFusion_Make. */
} MilFusion;

/* In the order they are chosen; c is -1 for two. Whether anything comes of it. */
bool MilFusion_Make(int a, int b, int c, MilFusion *out);

typedef struct MilOutcome { int demon, percent; } MilOutcome;
/* What can come of one that luck decides, the likeliest first; found by trying it many times. */
int MilFusion_Outcomes(int a, int b, int c, MilOutcome *out, int max);

/* The item that comes of a sword and a demon, two swords, or both; -1 for what is not there, and for nothing. */
int MilFusion_Sword(int sword, int second, int demon);

/* What the player is choosing in the house. */
enum { kMilHouseRows = 12 };
typedef struct MilHouse {
  int demons, swords; /* how many are to be fused; the swords are chosen first */
  int stage;          /* how many have been chosen */
  int picked[2];
  bool listed;        /* the list stands still, and these hold what is on it: */
  int count, cursor, rows[kMilHouseRows]; /* swords while stage < swords, and then demons */
  bool shown;         /* the one under the cursor is held up to be looked at, and is taken with one more press */
} MilHouse;
/* False if the house is not at its lists. They come and go line by line, but it is open for all of that time. */
bool MilFusion_House(MilHouse *out);

/* Everything the stock can make, by rising level. Of several ways to the same demon this is the one with two demons
 * before three, and then with the lowest levels. Those left to luck are not in here. */
typedef struct MilPlan {
  int demons[3]; /* -1 in the third place for a fusion of two */
  int ways;
  MilFusion result;
} MilPlan;
int MilFusion_Plan(const MilPlan **plans);

/* The pairs of any demons that make one, by rising sum of their levels. Working them all out takes a while: each call
 * does some of it. `done` gets the percent. */
typedef struct MilPair { uint8_t a, b; int levels; } MilPair;
int MilFusion_Recipes(int demon, MilPair *out, int max, int *done);
