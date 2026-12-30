#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "script/message.h"

/* Follows the game's message printer, so that the English for what is in the box is known. The hooks are always armed;
 * they only look. */

typedef struct MilSaying {
  uint16_t number;     /* of the message */
  uint8_t piece;
  bool same_line;      /* goes on where the one before it ended */
  uint16_t shown;      /* codes typed so far */
  uint32_t value[kMilInsertCount]; /* what stands for each insert, as it was when the piece began */
} MilSaying;

/* A value that names one of the people instead of a demon, and a mark on those that fight against the party. */
enum { kMilPerson = 0x8000, kMilFoe = 0x10000 };

/* What the box holds, the oldest first. */
int MilMessages_Now(const MilSaying **sayings);
/* Whether the player has seen it all: a button was awaited since. */
bool MilMessages_Read(void);
/* The page of the English that is in the box, for texts with more than one; the first again with every new box. */
int MilMessages_Page(void);
void MilMessages_TurnPage(void);
void MilMessages_Forget(void);
/* Before every frame: finds the message again after a state without our part was loaded. */
void MilMessages_Update(void);

/* Whether the code that comes after the one being printed is a letter too. */
bool MilMessages_LetterFollows(void);

/* The game empties a box by moving its lines up and out, which takes most of a second. Gives what is still on its way,
 * the oldest first, and the pixels it has gone. */
int MilMessages_Leaving(const MilSaying **sayings, int *gone);
/* Whether nothing was said since the box was emptied. */
bool MilMessages_Emptied(void);
/* Step 1 to 8 of moving the box up by a line. */
void MilMessages_Scrolled(int step);

/* For save states: see state_tail.h. */
const void *MilMessages_State(size_t *size);
void MilMessages_Loaded(const void *data, size_t size);
