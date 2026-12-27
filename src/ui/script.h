#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "patches/messages.h"

/* The English for what the game has on screen. Its keys and English are in translations/en; the Japanese it looks for
 * is read from the player's own ROM. The English may also come from another translation the player has the files of. */

typedef enum MilScript {
  kMilScript_Own, kMilScript_AeonGenesis, kMilScript_Irin, kMilScriptCount,
} MilScript;

enum { kMilColumns = 32, kMilBlank = 0xBF, kMilMaxEnglish = 1024 };

/* What a name is the name of, in the order of the game's tables. */
typedef enum MilThing {
  kMilThing_None, kMilThing_Demon, kMilThing_Race, kMilThing_Item, kMilThing_Skill, kMilThing_Terminal,
  kMilThing_Choice, kMilThing_Text, kMilThing_Person,
} MilThing;

/* One row of characters: the font's tile in the low byte and the voicing mark above it, if any, in the high byte. */
typedef struct MilTextRow {
  uint16_t cells[kMilColumns];
  int map_row;
} MilTextRow;

typedef struct MilLabel {
  int row;             /* which of the given rows it is in */
  int first, last;     /* columns */
  const char *english, *brief; /* the brief one is for narrow columns, or NULL */
  char own[48];        /* room for a name that is spelled out */
  MilThing thing;
  int number;
} MilLabel;

/* False if there are no translations. */
bool MilScript_Load(void);
/* Whether the player has this script. Our own is always there. */
bool MilScript_Has(MilScript script);
/* Shows this one from now on, or our own if it is not there. What it lacks is taken from our own. */
void MilScript_Use(MilScript script);
MilScript MilScript_Now(void);
/* The one to show for the player's setting: 0 for the last one the player has files of, the scripts in the order
 * of the list, or kMilScriptCount for our own. */
MilScript MilScript_ForSetting(int setting);
/* Changes when English that was given is no longer up to date. */
unsigned MilScript_Version(void);

/* The English name of an entry of one of the game's tables, or NULL. */
const char *MilScript_NameOf(MilThing thing, int number);
/* The same as the wide screen writes it: without the setting for English in the game's own characters, for MilPaint_Text
 * alone. Each is a code point from kMilSigns on: the tile, and above it the mark for its voice. */
enum { kMilSigns = 0xE000, kMilSignsEnd = 0xE300, kMilVoiced = 0x9B, kMilHalfVoiced = 0x9C };
const char *MilScript_Shown(MilThing thing, int number);
/* `count` letters of a name in the game's own characters, whatever the setting. */
void MilScript_Signs(const uint8_t *name, int count, char *out, size_t size);
void MilScript_ShownName(const uint8_t *name, char *out, size_t size);
/* The race of a demon, as a number for the one above. */
int MilScript_RaceOf(uint32_t demon);
/* A name of up to eight characters as the game stores it: in English if it is one of its own, or else spelled out. */
void MilScript_Name(const uint8_t *name, char *out, size_t size);
/* One of the people by their number, or a demon, as in MilSaying's values. */
void MilScript_Who(uint32_t who, char *out, size_t size);

/* The English for one piece, with all that belongs in it. `whole` gets its length, and what is returned is cut to what
 * the game has typed so far. False if there is none. Lines are parted by \n, and pages by \f. */
bool MilScript_Say(const MilSaying *saying, char *out, size_t size, int *whole);

/* The same piece as the game writes it, in the characters of the box (see ui/cells.h). `pen` is how far the line is
 * written, in pixels, and is moved on. `typed` gets how much of it the game has typed. False if something in it is not
 * known here. */
bool MilScript_Original(const MilSaying *saying, int *pen, char *out, size_t size, int *typed);
/* One of the people or a demon, as MilScript_Who, in the same characters. */
void MilScript_WhoOriginal(uint32_t who, char *out, size_t size);
/* How wide one of those characters is, and its picture: a word for each line, the left pixel in the highest bit. */
int MilScript_LetterWidth(int code);
void MilScript_LetterPicture(int code, uint16_t *lines);

/* Looks for names in rows of tiles. */
int MilScript_Translate(const MilTextRow *rows, int count, MilLabel *labels, int max);
