#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Achievements of two kinds. Both are rules about the game's memory, which the Recomp Achievements library (libs/)
 * checks once a frame.
 *
 * Those of RecompLauncher: it sends their list when it starts the program, and shows and keeps what is unlocked.
 *
 * Those of RetroAchievements for the original game, in casual mode, for players who sign in with their account there.
 * The launcher learns nothing of them. They only count while the rules of the game are the original ones, see
 * MilOptions_OtherRules. */

/* Once a frame, before the game runs it. */
void MilAchievements_Frame(void);
/* In every turn of the host's loop while the game stands still, for what is on its way to or from the server. */
void MilAchievements_Idle(void);
/* A save file was read. */
void MilAchievements_SaveLoaded(void);
/* A save state was loaded or a moment rewound to. `resumed`: only to go on where the program was closed. */
void MilAchievements_StateLoaded(bool resumed);
/* The console was reset. */
void MilAchievements_Restarted(void);
void MilAchievements_Quit(void);

/* ---- The account at RetroAchievements ---- */

/* The answer comes later, as a change of these. Only a token is kept, never the password. */
void MilAchievements_SignIn(const char *name, const char *password);
void MilAchievements_SignOut(void);
bool MilAchievements_IsSignedIn(void);
/* The name, or what is still going on, in a few words. */
const char *MilAchievements_Account(void);
/* A sentence on how things stand, or "". Valid until the next call. */
const char *MilAchievements_Status(void);

/* ---- Their list, once it is there ---- */

typedef struct MilAchievement {
  char group[32], title[96], about[256], progress[32]; /* such as "12/30", or "" */
  int points;
  bool unlocked;
} MilAchievement;

/* The list is read anew when something was unlocked, and by this for the progress. */
void MilAchievements_Read(void);
int MilAchievements_Count(void);
const MilAchievement *MilAchievements_At(int index);

/* ---- News for the player ---- */

typedef struct MilToast { char title[128], text[256]; int points, unlocks; } MilToast;

/* What is to be shown now, or NULL, and how much of its time is over, from 0 to 1. Its time begins with the first
 * call. */
const MilToast *MilAchievements_Toast(float *over);
