#pragma once
#include "remaster/paint.h"

/* Small pictures made of dots: the marks on the maps and in lists, and the moon. */
typedef enum MilIcon {
  kMilIcon_None,
  kMilIcon_Exit,
  kMilIcon_StairsUp,
  kMilIcon_StairsDown,
  kMilIcon_Lift,
  kMilIcon_Warp,
  kMilIcon_Hole,
  kMilIcon_Turner,
  kMilIcon_Poison,
  kMilIcon_Hurts,
  kMilIcon_Terminal,
  kMilIcon_Heart,
  kMilIcon_Cross,
  kMilIcon_Torii,
  kMilIcon_Star,
  kMilIcon_Sword,
  kMilIcon_Shield,
  kMilIcon_Bottle,
  kMilIcon_Gem,
  kMilIcon_Mug,
  kMilIcon_Cup,
  kMilIcon_Person,
  kMilIcon_Event,
  kMilIcon_Chest,
  kMilIcon_Quest,
  kMilIcon_SideQuest,
  kMilIcon_Done,
  kMilIcon_Entrance,
  kMilIcon_Here,
  kMilIcon_Arrow,
  kMilIcon_Up,
  kMilIcon_Down,
  kMilIcon_Bead,
  kMilIcon_Needle,
} MilIcon;

/* Around x, y and about `size` across, in whole pixels. */
void MilIcon_Draw(MilPaint *p, MilIcon icon, float x, float y, float size, uint32_t color);
/* The same after so many quarter turns to the right. */
void MilIcon_DrawTurned(MilPaint *p, MilIcon icon, float x, float y, float size, uint32_t color, int turns);
/* `phase` as the game counts: 0 new, 8 full, 15 the last. */
void MilIcon_Moon(MilPaint *p, float x, float y, float size, int phase);
