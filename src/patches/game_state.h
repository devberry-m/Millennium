#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Read-only view of the game's own WRAM. Nothing here writes guest memory. */

typedef enum MilAlignment {
  kMilAlignment_Law,
  kMilAlignment_Neutral,
  kMilAlignment_Chaos,
} MilAlignment;

/* Where the main task sleeps. The game keeps no variable for what is on screen, but this tells. */
typedef enum MilWait {
  kMilWait_Other,
  kMilWait_Walking,
  kMilWait_Menu,     /* a list of choices */
  kMilWait_Message,  /* a button is awaited */
  kMilWait_Typing,   /* a message is being written */
  kMilWait_YesNo,
  kMilWait_Files,    /* new game, load or save, and which file */
} MilWait;

typedef struct MilGameState {
  bool in_game;      /* the protagonist has a name */
  bool exploring;    /* walking, no menu or battle open */
  int x, y;          /* y grows to the south; outdoors the last square inside */
  int facing;        /* 0 north, 1 east, 2 south, 3 west */
  bool outdoors;     /* on the map of Millennium, of the world below or of the demons' */
  int out_x, out_y;  /* where on it */
  int moon;          /* 0 new .. 8 full .. 15 */
  uint32_t money;
  uint32_t magnetite;
  int alignment;     /* of the hero, in 1/256: 0 the far end of Law, 65535 that of Chaos */
} MilGameState;

/* Before each frame. */
void MilGameState_Update(void);
/* No game is on and none is about to begin: the logos, the title, and a new game before the hero has a name. What is
 * remembered about a playthrough ends here. While in_game is false this can be false as well, because a save file has
 * been read some frames before its game goes on. */
bool MilGameState_IsNone(void);
/* The game has read a save file. */
void MilGameState_FileRead(void);
/* Another moment of the game is on now, by a state or by a reset. */
void MilGameState_Forget(bool session_reset);
/* For patches/state_tail.c. */
const void *MilGameState_State(size_t *size);
void MilGameState_Loaded(const void *data, size_t size);
void MilGameState_Read(MilGameState *state);
MilWait MilGameState_Wait(void);
/* The same as the place in the game's code where it goes on. */
uint32_t MilGameState_WaitsAt(void);
/* The side that a value of alignment is on, by the game's own thresholds. */
MilAlignment MilGameState_AlignmentOf(int value);
/* The player is standing still outside any menu, message or battle. */
bool MilGameState_Idle(void);
