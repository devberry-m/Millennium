#pragma once
#include <stdbool.h>

#include "config/options.h"
#include "ui/achievements.h"
#include "ui/controls.h"

union SDL_Event;

/* The settings menu, opened and closed with Esc or a controller (menu_pad.h), and the page with the presets, which
 * also greets a new player. The game is paused while either is open. remaster/options.h draws them. */

typedef enum MilPress {
  kMilPress_Up, kMilPress_Down, kMilPress_Left, kMilPress_Right,
  kMilPress_Previous, kMilPress_Next, /* group */
  kMilPress_Accept, kMilPress_Back,
  kMilPress_Remove, /* what is set in this place */
} MilPress;

/* Where the cursor is. */
typedef enum MilMenuPlace {
  kMilMenuPlace_Groups, kMilMenuPlace_Rows, kMilMenuPlace_Buttons,        /* of the settings */
  kMilMenuPlace_Language, kMilMenuPlace_Cards, kMilMenuPlace_CardButtons, /* of the presets */
} MilMenuPlace;

/* What a click hits. `by` is a step of the value, or 0. */
typedef struct MilMenuTarget {
  MilMenuPlace place;
  int index; /* the group, row, card or button */
  int by;    /* or, on a row with a key and a button, which of the two and 1 */
  bool around;
} MilMenuTarget;

enum { kMilMenuButtons = 4 };

typedef struct MilMenuView {
  bool presets;              /* the page with the presets, not the settings */
  bool begun;                 /* the game is running; false for a new player */
  bool chosen;                /* there is a preset in force; false until a new player has chosen one */
  MilMenuPlace place;
  MilGroup group;
  int row;                    /* in the group */
  MilAction action;           /* the one in this row, or None if it is an option */
  MilDevice device;           /* and whether the cursor is on its key or its button */
  MilPreset card;         /* the one looked at */
  int button;                 /* the one under the cursor, if it is there */
  int buttons;
  const char *names[kMilMenuButtons];
  bool sandbox;               /* the Demo Sandbox is running */
  const char *about;          /* what the button under the cursor does, if that needs saying, or NULL */
  const char *question; /* what the option in this row asks before it changes, or NULL */
} MilMenuView;

bool MilMenu_IsOpen(void);
/* Also while the key that closed it is still held. */
bool MilMenu_HoldsGame(void);
bool MilMenu_Open(void);
void MilMenu_Close(void);
void MilMenu_View(MilMenuView *out);
/* One press while the menu is open. */
void MilMenu_Press(MilPress press);
/* The answer to MilControls_Ask. */
void MilMenu_TakeKey(int key);
void MilMenu_TakeButton(int button);
bool MilMenu_HandleEvent(const union SDL_Event *event);
/* The options of a group and, below those of the controls, a row for everything that has a key or a button, or below
 * those of the achievements the list. */
int MilMenu_Rows(MilGroup group);
MilAction MilMenu_ActionAt(MilGroup group, int row);
const MilAchievement *MilMenu_AchievementAt(MilGroup group, int row); /* or NULL */
/* Host hook: nonzero asks the host to switch between paused and running. */
int MilMenu_PollPause(int paused);
/* Reads out what the cursor is on. To be called for every picture that shows the menu. */
void MilMenu_Speak(void);
