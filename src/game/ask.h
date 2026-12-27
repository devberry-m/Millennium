#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "game/machine.h"

/* Asks the game's own code: runs one of its routines on a copy of its memory, so that nothing of the game itself is
 * touched. Good for routines that only work something out. They must not wait for a frame or draw. */

/* Takes a fresh copy of the game's memory, to be filled in before the call and read after it. */
uint8_t *MilAsk_Begin(void);
/* The copy as it is. */
uint8_t *MilAsk_Memory(void);
/* Calls a routine, whether it ends in RTL or RTS, with wide registers, these in A and X, and
 * its own bank for data. False if it does not come back. `carry`, which
 * may be NULL, is how many of the game's routines answer yes or no. */
bool MilAsk_Call(uint32_t routine, uint16_t a, uint16_t x, bool *carry);

/* From here on, calls to these routines come back at once: whatever draws or waits. `routines` has to stay. */
void MilAsk_Silence(const uint32_t *routines, int count);

static inline int MilAsk_Word(int at) { return MilAsk_Memory()[at] | MilAsk_Memory()[at + 1] << 8; }
static inline void MilAsk_SetWord(int at, int value) {
  MilAsk_Memory()[at] = (uint8_t)value, MilAsk_Memory()[at + 1] = (uint8_t)(value >> 8);
}
