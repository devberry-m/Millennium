#pragma once
#include "patches/bugfixes.h"

/* Hard and Merciless, and how much fights pay: arms the hooks that the settings need. The rules are in
 * game/difficulty.h, and how enemies choose in game/enemy_mind.h. */
void MilDifficulty_Apply(void);
/* What changes the damage of a blow, for whoever runs the game's code on a copy; `count` is 0 if nothing does. */
const MilFix *MilDifficulty_InForce(int *count);
/* All of them, for the tests that play whole rounds on a copy. */
const MilFix *MilDifficulty_All(int *count);
