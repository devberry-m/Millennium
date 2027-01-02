#pragma once
#include <stdbool.h>
#include <stddef.h>

/* What the settings menu offers: every option with its texts, and what each preset sets it to. A preset only fills
 * in values. Afterwards every option is the player's own again. */

typedef enum MilGroup {
  kMilGroup_Display,
  kMilGroup_Comfort,
  kMilGroup_Intel,     /* what the original kept hidden */
  kMilGroup_Challenge,
  kMilGroup_Rules,
  kMilGroup_Achievements,
  kMilGroup_Controls,
  kMilGroup_Accessibility,
  kMilGroup_Language,
  kMilGroupCount,
} MilGroup;

typedef enum MilPreset {
  kMilPreset_Original,
  kMilPreset_Enhanced,
  kMilPreset_Experimental,
  kMilPreset_Custom,
  kMilPresetCount,
} MilPreset;

typedef struct MilOption MilOption;

const char *MilOptions_GroupName(MilGroup group);
/* The option in a row of a group, or NULL past the last one. */
const MilOption *MilOptions_At(MilGroup group, int row);
int MilOptions_Count(MilGroup group);
/* The options of Challenge and Rules that are not as in 1994, by name, and how many. For a game that has begun, a
 * Nuzlocke run is one of them, whatever the setting for the next one says. */
int MilOptions_OtherRules(char *names, size_t size);
/* Whether a setting makes the game easier than it was in 1994. */
bool MilOptions_Easier(void);
/* Whom a Nuzlocke run has cost so far, or NULL. */
const char *MilOptions_Losses(void);

const char *MilOption_Label(const MilOption *o);
/* The value as the menu shows it; good until the next call. */
const char *MilOption_Value(const MilOption *o);
/* What the option does, or does as it is set now. */
const char *MilOption_Help(const MilOption *o);
/* Why it has no effect with the others as they are, or NULL. */
const char *MilOption_Blocked(const MilOption *o);
/* Whether it can go one step down, or up. */
bool MilOption_CanStep(const MilOption *o, int by);
/* One step. With `around` the last is followed by the first. False if nothing changed. */
bool MilOption_Step(const MilOption *o, int by, bool around);
/* What to ask before the next step, because it cannot be taken back, or NULL. */
const char *MilOption_Question(const MilOption *o);
bool MilOption_IsOff(const MilOption *o);
/* Whether the player has changed it since choosing a preset. */
bool MilOption_Changed(const MilOption *o);

const char *MilPreset_Name(MilPreset preset);
/* A sentence about it, and what it brings, line by line; NULL past the last one. `chosen`: a preset is in
 * force already. Valid until the next call. */
const char *MilPreset_About(MilPreset preset);
const char *MilPreset_Point(MilPreset preset, int line, bool chosen);
/* Fills in the values. Custom changes none: it only marks them as the player's own. */
void MilPreset_Use(MilPreset preset);
/* The one in force: Custom as soon as an option differs. */
MilPreset MilPreset_Now(void);
/* The one the values came from, never Custom. */
MilPreset MilPreset_Base(void);
int MilPreset_Changes(void);
