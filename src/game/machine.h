#pragma once
#include <stdbool.h>
#include <stdint.h>

/* A processor of our own with a copy of the game's memory, to run the game's code without touching the game. There is
 * no picture, no sound and no other task: what is written to the console goes nowhere, but for its multipliers. */

enum { kMilMemory = 0x20000 };

typedef struct MilMachine MilMachine;
struct Interp816;

/* Called before every instruction, with its address in the first release of the ROM. It may change registers and where to go on; true stops. */
typedef bool (*MilMeet)(MilMachine *m, uint32_t at);

/* Make it on the main thread; one thread at a time may use it after that. NULL if there is no memory for it. It lives
 * as long as the program. Background machines use their own interpreter copy so they can run alongside main-thread ones.
 * They leave out the difficulty, which only changes blows. */
MilMachine *MilMachine_New(MilMeet meet);
MilMachine *MilMachine_NewBackground(MilMeet meet);
/* Hooks to run in place of those for the damage of blows; for tests that play whole rounds. */
struct MilFix;
void MilMachine_AlsoFix(MilMachine *m, const struct MilFix *more, int count);
uint8_t *MilMachine_Ram(MilMachine *m);
struct Interp816 *MilMachine_Cpu(MilMachine *m);
/* Ready to go on in the middle of the game's code, at an address of the first release: no flags are set, and `sp` is
 * where its stack is. */
void MilMachine_Reset(MilMachine *m, uint32_t at, uint16_t sp);
/* Where it is, as an address of the ROM that runs. */
uint32_t MilMachine_Here(MilMachine *m);
/* False if it is still running after `most` instructions. It can go on from there. */
bool MilMachine_Run(MilMachine *m, int most);
/* Lets a routine called with JSL return without having run. */
void MilMachine_Return(MilMachine *m);
