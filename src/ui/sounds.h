#pragma once

/* The sounds of the game's own menus, for ours. They are made from the player's ROM by a sound chip of our own, which
 * the game knows nothing about, so that neither its memory nor its music is touched. */

/* Of several in one turn of the host's loop, only the last one of these is heard. */
typedef enum MilSound {
  kMilSound_None,
  kMilSound_Move,
  kMilSound_Cancel, /* also for what is not possible, as in the game */
  kMilSound_Confirm,
  kMilSoundCount
} MilSound;

void MilSounds_Play(MilSound sound);
/* Once for every turn of the host's loop, after the input. */
void MilSounds_Update(void);
