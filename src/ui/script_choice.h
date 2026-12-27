#pragma once
#include <stdbool.h>

/* The player's choice between the Japanese and the English scripts there are. */

enum { kMilMaxChoices = 4 };

/* Puts the settings into effect; to be called every frame. */
void MilScriptChoice_Apply(void);
/* The names of those to choose from, Japanese first. Returns how many. */
int MilScriptChoice_List(const char *name[kMilMaxChoices]);
/* The place in that list. */
int MilScriptChoice_Get(void);
void MilScriptChoice_Set(int choice);
