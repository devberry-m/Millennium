#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What the challenge modes have to remember about a playthrough. It is stored in bytes that the game's save files leave
 * empty, behind the records of demons and of the maps outdoors, and in save states. So it belongs to a save file, a save
 * state or a rewound moment as the party does. The number of items only matters until the fight is over. */

/* Once a frame, first of all. A new game that begins while the setting for it is on becomes a Nuzlocke run here. Also
 * notes whether the playthrough was hard or random from its start. */
void MilRun_Update(void);
/* When the game writes or has read a save file. NULL if there is none. */
void MilRun_Save(uint8_t *file);
void MilRun_Load(const uint8_t *file);
/* For patches/state_tail.c. */
const void *MilRun_State(size_t *size);
void MilRun_Loaded(const void *data, size_t size);
/* When a save state is about to be loaded, before it changes anything, and when it was. A Nuzlocke run cannot go back, so one that is in there goes
 * on as a standard game. Only automatic resume and a launcher restart continue the run. */
void MilRun_Resuming(bool on);
bool MilRun_IsResuming(void);
void MilRun_StateComes(void);
void MilRun_StateLoaded(void);

/* There is a hero with a name. */
bool MilRun_IsOn(void);
/* The story has not begun yet: the moment to choose a Nuzlocke run. */
bool MilRun_AtStart(void);
/* The seed: shuffles the finds of a playthrough in a way of its own. 0 if this one has no number yet. */
int MilRun_Number(void);
/* Gives it one if need be: that of the settings, or else by chance. */
int MilRun_Take(void);

/* The whole playthrough so far was on Hard or Merciless, or with random items and demons. */
bool MilRun_WasHard(void);
bool MilRun_WasRandom(void);

bool MilRun_IsNuzlocke(void);
/* Only at the start, and not a second time. */
void MilRun_BeginNuzlocke(void);
/* It was one once, until the player left it. There is no way back. */
bool MilRun_WasNuzlocke(void);
/* What to say about a save file: a Nuzlocke run and what it has cost. False if there is nothing to say. */
bool MilRun_FileNote(int file, char *text, size_t size);
/* From now on, and in every save of the same run, it is a standard game. */
void MilRun_EndNuzlocke(void);
/* False while a Nuzlocke run is on, and tells the player so: its losses are for good, so no rewinding and no loading of
 * states. The framework asks, see cmake/patch_framework.cmake. */
bool MilRun_MayGoBack(void);

/* Where the party is, as the rule of one demon for each area counts: a place with all its floors, or one of the maps
 * outdoors. -1 if nowhere. */
int MilRun_Area(void);
bool MilRun_AreaUsed(int area);
void MilRun_UseArea(int area);

/* How many items the party has used in this fight. For patches/limits.c. */
int MilRun_ItemsUsed(void);
void MilRun_SetItemsUsed(int count);

/* The demon in this record has fallen: it is taken down in the run and in all its saves, where it goes too. A second
 * call for the same fall changes nothing, until the record is free for another one. */
void MilRun_Lose(int record);
void MilRun_FreeRecord(int record);
int MilRun_Lost(void);
/* The latest first. Returns how many of them were written; only the last ones are kept. */
int MilRun_LostDemons(int *demons, int max);

/* Between two frames: puts a loss, an area that is used now or the end of a run on the disk at once. Tries again later
 * if that fails. */
void MilRun_Store(void);
/* The same without waiting for the next try, before the program or this game ends. */
void MilRun_FlushStore(void);
