#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Walks the party to a square of the floor or the map outdoors it is on, by pressing the buttons for it. It keeps to squares the party
 * knows and off those that do something to it, and any button of the player ends it. */

bool MilWalk_Enabled(void);
/* False if no way is known. */
bool MilWalk_Start(int x, int y);
/* Goes on to the last goal, after a fight for example. */
bool MilWalk_Resume(void);
bool MilWalk_Active(void);
/* Another moment or another game: no walk, and no goal to go on to. */
void MilWalk_Forget(void);
void MilWalk_SaveRollback(void);
void MilWalk_LoadRollback(void);
/* The buttons the game is to see, from those of the player. To be called once a frame. */
uint16_t MilWalk_Buttons(uint16_t pressed);

typedef enum MilWalkEnd {
  kMilWalkEnd_None,
  kMilWalkEnd_Arrived,
  kMilWalkEnd_Player,      /* a button was pressed */
  kMilWalkEnd_Interrupted, /* a fight, somebody talking, or a square that led elsewhere */
  kMilWalkEnd_NoWay,
} MilWalkEnd;
/* How the last walk ended, once. */
MilWalkEnd MilWalk_TakeEnd(void);
