#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

union SDL_Event;

/* Everything that a key or a button can do, and which ones do it now. The player changes that in the settings under
 * Controls. The game's own buttons stay where the host keeps them, keybinds.ini and config.ini, and so do the keys of
 * what the host does. The rest is in millennium.ini, as far as it is not as it was at first. */

typedef enum MilAction {
  kMilAction_None = -1,
  kMilAction_Up, kMilAction_Down, kMilAction_Left, kMilAction_Right, kMilAction_Confirm,
  kMilAction_Cancel, kMilAction_X, kMilAction_Y, kMilAction_L, kMilAction_R, kMilAction_Start,
  kMilAction_Select,
  kMilAction_Hold15, kMilAction_Hold2, kMilAction_Hold3, kMilAction_Toggle15, kMilAction_Toggle2,
  kMilAction_Toggle3, kMilAction_FastForward,
  kMilAction_Settings, kMilAction_Database, kMilAction_Map, kMilAction_Minimap, kMilAction_Heal,
  kMilAction_Walk, kMilAction_Language, kMilAction_StatusBar, kMilAction_Screenshot, kMilAction_Video,
  kMilAction_Previous, kMilAction_Next,
  kMilAction_SaveStates, kMilAction_Rewind, kMilAction_Pause, kMilAction_Fullscreen,
  kMilAction_VolumeUp, kMilAction_VolumeDown, kMilAction_Fps, kMilAction_Restart, kMilAction_Bigger,
  kMilAction_Smaller,
  kMilAction_Load, kMilAction_LoadLast = kMilAction_Load + 9,
  kMilAction_Save, kMilAction_SaveLast = kMilAction_Save + 9,
  kMilAction_Shown, /* how many there are in the settings; the rest gives way to them */
  kMilAction_HostScreenshot = kMilAction_Shown, kMilAction_HostPause, kMilAction_HostRenderer,
  kMilAction_HostWide,
  kMilActionCount,
} MilAction;

typedef enum MilDevice { kMilDevice_Keyboard, kMilDevice_Controller, kMilDeviceCount } MilDevice;

/* A key is kept as SDL's scancode, with what has to be held besides. A button is kept as SDL's number and 1, or one of
 * the triggers, and more if Select has to be held with it. The number is that of the button's place, whatever the
 * setting "Controller layout". 0 is none. */
enum { kMilKey_Shift = 1024, kMilKey_Ctrl = 2048, kMilKey_Alt = 4096, kMilKey_Plain = 1023 };
enum { kMilButton_LeftTrigger = 101, kMilButton_RightTrigger = 102, kMilButton_WithSelect = 128 };

int MilControls_Get(MilAction action, MilDevice device);
/* Whether it is a button of the game, which the host hands on by itself. */
bool MilControls_IsGame(MilAction action);
/* Whether it lasts as long as it is held. */
bool MilControls_IsHold(MilAction action);
/* What the host calls it, or 0 if it is not the host who does it. */
int MilControls_HostCommand(MilAction action);

/* What the key of an event does, held keys included; 0 for none. */
int MilControls_KeyOf(const union SDL_Event *event);
bool MilControls_IsModifier(int key);
/* What a key or button does while the game runs, or while the settings or the player's pages are open. There the arrow
 * keys, Enter, Space and Esc always work, and so do the directions, A and B of a controller if they have no other use. */
MilAction MilControls_ForKey(int key, bool pages);
MilAction MilControls_ForButton(int button, bool pages);
/* The same with the buttons as they were at first, for those on a touch screen: they have names. */
MilAction MilControls_ForTouch(int button, bool pages);
/* Whether its key is down. */
bool MilControls_KeyIsDown(MilAction action);

/* ---- For the player to read ---- */

/* The name of a key or button. Up to four such names can be in use at a time. */
const char *MilControls_NameOf(MilDevice device, int value);
/* What to press on the controller, or on the keyboard if there is none; NULL if nothing is set. */
const char *MilControls_Name(MilAction action);
/* The same, but rather that of the other device than none, and rather "the Map key" than nothing. */
const char *MilControls_Say(MilAction action);
/* What to press for this in the settings and on the pages, where some keys always work. */
const char *MilControls_OnPage(MilAction action);
/* The two that turn to the previous and next tab, such as "Q, E", or "" if there are none. */
const char *MilControls_Turning(void);
/* The text with what to press in place of names such as {Map}, which are those in millennium.ini. */
const char *MilControls_Fill(const char *text);

/* ---- In the settings ---- */

const char *MilControls_Label(MilAction action);
const char *MilControls_Help(MilAction action);
/* The heading that an action stands below, if it is the first one there, or NULL. */
const char *MilControls_Heading(MilAction action);
/* What it was at first. */
int MilControls_First(MilAction action, MilDevice device);
bool MilControls_IsChanged(MilAction action, MilDevice device);
int MilControls_Changes(void);

/* From here on the next key, or the next button, is for this action. */
void MilControls_Ask(MilAction action, MilDevice device);
void MilControls_StopAsking(void);
bool MilControls_Asks(void);
/* The answer. Whoever else used it gets what this action had, or nothing. True if something changed. */
bool MilControls_TakeKey(int key);
bool MilControls_TakeButton(int button);
bool MilControls_Remove(MilAction action, MilDevice device);
/* What came of the last change, or why there was none, or NULL. Forgotten as soon as something else is asked. */
const char *MilControls_Note(void);
void MilControls_ForgetNote(void);
/* All as it was at first. */
void MilControls_Reset(void);
/* The setting "Controller layout" has changed: whatever is on A is on B now, and the other way round. */
void MilControls_LayoutChanged(void);

/* ---- Files ---- */

/* Looks again at what the host has. */
void MilControls_Read(void);
/* For config/runtime_config.c. False if there is no such name. */
bool MilControls_Restore(const char *name, int value);
bool MilControls_Write(FILE *f);
/* Host hook: names of keys that config.ini cannot have as they are. */
int MilControls_KeyNamed(const char *name);
