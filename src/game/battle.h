#pragma once
#include <stdbool.h>

/* A fight as the game keeps it: whose turn it is to be told what to do, what the others have been told, and what is in
 * force on either side. Only reads the game's memory. */

/* What somebody has been told to do, by the game's own numbers. */
enum { kMilDeed_None, kMilDeed_Sword, kMilDeed_Attack, kMilDeed_Gun, kMilDeed_Extra, kMilDeed_Computer, kMilDeed_Magic,
       kMilDeed_Item, kMilDeed_Return, kMilDeed_Defend, kMilDeeds };

typedef enum MilForce { kMilForce_Attack, kMilForce_Accuracy, kMilForce_Defense, kMilForce_Magic, kMilForces } MilForce;

/* Until the round ends, or until they have done their work once. */
typedef enum MilWard {
  kMilWard_StopsMagic = 1, kMilWard_ReflectsMagic = 2, kMilWard_ReflectsBlows = 4, kMilWard_ReflectsDark = 8,
  kMilWard_Fog = 16, kMilWard_StopsOne = 32, kMilWard_StopsDrain = 64, kMilWard_StopsFire = 128, kMilWard_StopsIce = 256,
} MilWard;

typedef struct MilBattleSide {
  int steps[kMilForces];   /* the farthest from 0 of anybody who stands, -4 to 7 */
  int percent[kMilForces]; /* what that makes of the figure */
  bool some[kMilForces];   /* it is not the same for everybody */
  int wards;               /* MilWard */
} MilBattleSide;

bool MilBattle_On(void);
/* The record of the one who is being told what to do, as an offset from the first; -1 if nobody is. */
int MilBattle_Commanded(void);
/* What somebody will do in this round, until they have done it. `skill` is what it is done with, or -1. */
int MilBattle_Deed(int record, int *skill);
/* The group of enemies, 0 or 1, that is being aimed at; -1 while there is nothing to choose. */
int MilBattle_Aimed(void);
void MilBattle_Side(bool enemies, MilBattleSide *out);
