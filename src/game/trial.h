#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "game/machine.h"

/* Lets somebody in a fight carry out an order on a copy of the game's memory, with the game's own code and dice of our
 * own. Nothing of the game itself changes. An eighth of a millisecond each time. */

typedef struct MilTrial {
  int record;       /* whose turn it is, as an offset from the first record */
  int order, id;    /* see game/battle.h; `id` is a skill or an item, for those orders that need one */
  int group;        /* the enemies it is aimed at, 0 or 1 */
} MilTrial;

/* A machine for them, or NULL. For the main thread. */
MilMachine *MilTrial_New(void);
/* `ram` is the memory that is copied: the game's, or that of another copy. `watch` sees each instruction before it is carried out, as in game/machine.h, and may be NULL. False if the game did not
 * come to an end with the order. The copy is then of no use; otherwise it is as the turn left it. */
bool MilTrial_Run(MilMachine *m, const uint8_t *ram, const MilTrial *t, MilMeet watch, uint32_t *dice);
