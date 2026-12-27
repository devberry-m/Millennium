#pragma once
#include <stdbool.h>
#include <stdint.h>

/* How much easier or harder the chosen difficulty makes a fight. Only numbers and rules are here, so that forecasts and
 * the game agree. src/patches/difficulty.c puts them into effect. What counts is the level of the enemy, for the
 * original does not stay equally hard. */

enum { kMilDifficulty_Easy, kMilDifficulty_Normal, kMilDifficulty_Hard, kMilDifficulty_Merciless, kMilDifficultyCount };

/* Of the original damage, for an enemy of this level: what the party takes and what it deals. */
int MilDifficulty_TakenPercent(int level, bool boss);
int MilDifficulty_DealtPercent(int level, bool boss);

/* The damage of one blow as it reaches the target, with the difficulty and the two settings for damage. Fighters are
 * named by their records, as offsets from the first, in `ram`. A blow that comes back to its own side keeps its
 * strength. */
int MilDifficulty_Damage(const uint8_t *ram, int attacker, int target, int damage);

/* How many of its turns a boss cannot be kept from after it has lost one. 0 is the original: it can be held forever. */
int MilDifficulty_BossGuard(void);
/* Whether a boss with this much of its health left acts a second time at the end of the round. */
bool MilDifficulty_BossActsTwice(int level, int hp, int max_hp);
/* The attack a boss has on Merciless besides its own, or -1. */
int MilDifficulty_BossMove(int demon);

/* With the level limit on, who has reached this level learns nothing more for now. It rises with the story, always a
 * little above the bosses that come next. */
int MilDifficulty_LevelCap(void);

/* How often an enemy thinks about what it does, in percent. Otherwise it leaves that to luck, as in the original. */
int MilDifficulty_Cunning(int level, bool boss);
