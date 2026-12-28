#pragma once
#include <stdbool.h>
#include <stdint.h>

/* The demons as the game defines them, for the player's own pages. Everything is read from the ROM, changes nothing and
 * may be called on any frame. Demons are named by their number, as in translations/en/names.txt; from kMilFirstBoss on
 * they belong to the story. */

enum { kMilDemons = 0xFF, kMilFirstBoss = 0x100, kMilDemonsAndBosses = 0x135, kMilRaces = 43, kMilDemonSkills = 6 };

typedef struct MilDemon {
  int number, race, level, hp, mp;
  int stats[6];           /* strength, wisdom, magic, vitality, speed, luck */
  int alignment;          /* below 0x70 Law, above 0x8F Chaos */
  int attack, accuracy, defense, evasion, magic_power, magic_effect;
  int blows_least, blows_most; /* of a plain attack; 0 if it goes at everybody */
  int plain_chance;       /* percent of its turns as an enemy */
  struct { int skill, chance; } skills[kMilDemonSkills]; /* skill is -1 for none */
  int upkeep;             /* Magnetite for each step, in tenths */
  /* For each one beaten. */
  int macca, magnetite, drop, drop_permille, gem_permille;
} MilDemon;

/* False, with everything 0, if there is no such demon. */
bool MilDemon_Read(int number, MilDemon *out);
bool MilDemon_Exists(int number);

enum { kMilStock = 12 /* the most demons there can be with the hero and in the computer */ };
/* Their numbers, in the order of the computer. */
int MilDemon_Stock(int *out);
/* Whether it is in the party or waits in the computer. */
bool MilDemon_Owned(int number);
/* Whether one was beaten; for those below kMilDemons, as the game keeps no count of the others. */
bool MilDemon_Beaten(int number);
/* Whether the player has met it well enough: it was with them at some time or was beaten, or the game's own Devil
 * Analyzer has it on record. */
bool MilDemon_Known(int number);

/* ---- What hurts it ---- */

typedef enum MilAffinityKind {
  kMilAffinity_Weak, kMilAffinity_Normal, kMilAffinity_Resist, kMilAffinity_Null, kMilAffinity_Reflect,
  kMilAffinity_Absorb, kMilAffinityCount,
} MilAffinityKind;

typedef struct MilAffinity {
  MilAffinityKind kind;
  int percent; /* of the damage, or of what comes back or heals */
} MilAffinity;

/* The kinds of attack, as in a skill's record: see MilDescribe_KindName. */
enum { kMilAttackKinds = 15 };
MilAffinity MilDemon_Takes(int number, int kind);
/* The same from one of the 16 codes of the game. */
MilAffinity MilDemon_CodeTakes(int code);
/* The same for one of the two people, who are what they wear. The original goes wrong here: it takes the answer for one
 * more place to look in, and reads the first piece from nowhere, so armor rarely does what its description says. This is
 * what happens in a fight, with Bugfixes or without it. */
void MilDemon_PersonTakes(int person, MilAffinity out[kMilAttackKinds]);

/* ---- Where it is met ---- */

enum { kMilOutside = -2 };
typedef struct MilHome {
  int area;    /* of game/places.h, or kMilOutside for the way between places */
  int chance;  /* percent of the enemies there, at least 1 */
} MilHome;
/* The areas where it is met by chance, the likeliest first. Fights of the story are not in here. */
int MilDemon_Homes(int number, MilHome *out, int max);

typedef struct MilMeeting { int number, chance; } MilMeeting;
/* Includes both branches of every zone. */
void MilDemon_MarkEncounters(bool present[kMilDemons + 1]);
/* Seeded loot uses the encounters before any story event, regardless of when it is rolled. */
int MilDemon_MetAtStart(int x, int y, MilMeeting *out, int max);
