#include "ui/settings_menu.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "desktop/host_main.h"
#include "desktop/presentation_history.h"
#include "game_rtl.h"
#include "patches/run.h"
#include "remaster/book.h"
#include "remaster/options.h"
#include "sdl_compat.h"
#include "ui/menu_pad.h"
#include "ui/music.h"
#include "ui/sandbox.h"
#include "ui/script_choice.h"
#include "ui/sign_in.h"
#include "ui/sounds.h"
#include "ui/speech.h"

typedef enum Button { kButton_Presets, kButton_Begin, kButton_Restart, kButton_Book, kButton_Use, kButton_Adjust,
                      kButton_Settings, kButton_Back, kButton_Sandbox, kButton_StartOver, kButton_Leave,
                      kButton_Row /* the option in the current row */ } Button;

typedef struct Menu {
  bool open, leaving; /* leaving: closed, but a key is still held that the game would take for its own */
  bool presets;
  bool greeting;      /* a new player has not begun yet */
  bool chosen;        /* and has not chosen a preset either */
  MilMenuPlace place;
  MilGroup group;
  int row, button;
  MilDevice device; /* the column, in a row with a key and a button */
  MilPreset card;
  bool asked;         /* the second press of this button is awaited, until this time */
  uint32_t asked_until;
  Button asked_for;
  bool restart;       /* carried out between two frames, in PollPause, as `restart_by` says */
  Button restart_by;
  bool newcomer;      /* was still being greeted when the sandbox began */
  bool refused;       /* the sandbox could not begin */
  bool unsaved;       /* the sandbox could not be left with its save, and the player has been told */
  int frames;         /* since it was opened */
} Menu;

static Menu s_menu;

bool MilMenu_IsOpen(void) { return s_menu.open; }
bool MilMenu_HoldsGame(void) { return s_menu.open || s_menu.leaving; }

static bool Asked(void) { return s_menu.asked && (int32_t)(s_menu.asked_until - SDL_GetTicks()) > 0; }

/* ---- Buttons ---- */

static int Buttons(Button out[kMilMenuButtons]) {
  int n = 0;
  if (s_menu.presets) {
    out[n++] = s_menu.card == kMilPreset_Custom ? kButton_Settings : s_menu.greeting ? kButton_Begin : kButton_Use;
    if (!s_menu.greeting) out[n++] = kButton_Back;
    else if (s_menu.card != kMilPreset_Custom) out[n++] = kButton_Adjust;
    if (s_menu.greeting && MilSandbox_Exists()) out[n++] = kButton_Sandbox;
    return n;
  }
  out[n++] = kButton_Presets;
  out[n++] = s_menu.greeting ? kButton_Begin : MilSandbox_IsOn() ? kButton_StartOver : kButton_Restart;
  if (!s_menu.greeting && MilSandbox_Exists()) out[n++] = MilSandbox_IsOn() ? kButton_Leave : kButton_Sandbox;
  if (!s_menu.greeting && MilBook_CanShow()) out[n++] = kButton_Book;
  return n;
}

static const char *ButtonName(Button button) {
  if (Asked() && button == s_menu.asked_for) return "Confirm?";
  switch (button) {
    case kButton_Presets: return "Presets";
    case kButton_Begin: return s_menu.presets ? "Start" : "Start game";
    case kButton_Restart: return "Restart game";
    case kButton_Book: return "Open database";
    case kButton_Use: return "Use this preset";
    case kButton_Adjust: return "Adjust settings";
    case kButton_Settings: return "Open settings";
    case kButton_Sandbox: return "Demo sandbox";
    case kButton_StartOver: return "Start over";
    case kButton_Leave: return "Leave sandbox";
    default: return "Back";
  }
}

static const char *ButtonAbout(Button button) {
  switch (button) {
    case kButton_Sandbox:
      if (s_menu.refused) return "Could not save your game or read the sandbox file. The sandbox stayed closed.";
      return "Try Millennium with a ready-made save: the new champion of Valhalla at the Terminal, with a companion, six "
             "demons and an invitation to see Madam. It has its own saves, so yours stay as they are. This closes your "
             "current game, so save first.";
    case kButton_StartOver: return "Restores the ready-made save in file 1 and starts there.";
    case kButton_Leave:
      if (s_menu.unsaved)
        return "Could not write your sandbox save to its file. Leave again to try once more. If that fails too, the "
               "sandbox closes without it. Your own save is safe.";
      return "Returns to the title screen with your own saves and settings. Your sandbox saves will be here next time.";
    default: return NULL;
  }
}

int MilMenu_Rows(MilGroup group) {
  return MilOptions_Count(group) + (group == kMilGroup_Controls ? kMilAction_Shown
                                       : group == kMilGroup_Achievements ? MilAchievements_Count() : 0);
}

const MilAchievement *MilMenu_AchievementAt(MilGroup group, int row) {
  return group == kMilGroup_Achievements ? MilAchievements_At(row - MilOptions_Count(group)) : NULL;
}

MilAction MilMenu_ActionAt(MilGroup group, int row) {
  const int action = row - MilOptions_Count(group);
  return group == kMilGroup_Controls && action >= 0 && action < kMilAction_Shown ? (MilAction)action
      : kMilAction_None;
}

static MilAction ActionHere(void) {
  return !s_menu.presets && s_menu.place == kMilMenuPlace_Rows ? MilMenu_ActionAt(s_menu.group, s_menu.row)
      : kMilAction_None;
}

static int Limit(int value, int least, int most) { return value < least ? least : value > most ? most : value; }

/* The list of achievements gets shorter when RetroAchievements has to sign the player out. */
static void StayInList(void) { s_menu.row = Limit(s_menu.row, 0, MilMenu_Rows(s_menu.group) - 1); }

void MilMenu_View(MilMenuView *out) {
  StayInList();
  Button buttons[kMilMenuButtons];
  *out = (MilMenuView){.presets = s_menu.presets, .begun = !s_menu.greeting,
                          .chosen = !s_menu.greeting || s_menu.chosen, .place = s_menu.place,
                          .group = s_menu.group, .row = s_menu.row, .action = ActionHere(),
                       .device = s_menu.device, .card = s_menu.card, .button = s_menu.button,
                          .buttons = Buttons(buttons), .sandbox = MilSandbox_IsOn()};
  for (int i = 0; i < out->buttons; i++) out->names[i] = ButtonName(buttons[i]);
  const MilOption *option = MilOptions_At(s_menu.group, s_menu.row);
  if (!s_menu.presets && s_menu.place == kMilMenuPlace_Rows && option && Asked() && s_menu.asked_for == kButton_Row)
    out->question = MilOption_Question(option);
  if (s_menu.place == kMilMenuPlace_Buttons && s_menu.button < out->buttons)
    out->about = ButtonAbout(buttons[s_menu.button]);
}

/* ---- Pages ---- */

static void ShowSettings(void) {
  s_menu.presets = false;
  s_menu.place = kMilMenuPlace_Rows;
  s_menu.button = 0;
}

static void ShowPresets(void) {
  s_menu.presets = true;
  s_menu.place = kMilMenuPlace_Cards;
  s_menu.button = 0;
  s_menu.card = MilPreset_Now();
}

static void Begin(void) {
  s_menu.open = true;
  s_menu.asked = false, s_menu.frames = 0;
}

bool MilMenu_Open(void) {
  if (s_menu.open) return true;
  MilBook_Close(); /* one of them at a time */
  MilSounds_Play(kMilSound_Confirm);
  Begin();
  ShowSettings();
  s_menu.row = 0;
  MilControls_Read();
  s_menu.unsaved = false;
  MilAchievements_Read();
  return true;
}

/* A new player is asked once. The lettering of these pages is English, so the text starts out as English too. */
static void Greet(void) {
  s_menu.greeting = true;
  s_menu.chosen = false;
  MilScriptChoice_Set(1); /* the first after Japanese: Mil's own is always there */
  MilConfig_UseEarly();
  Begin();
  ShowPresets();
}

static void Leave(void) {
  MilControls_StopAsking();
  MilSignIn_Stop();
  s_menu.open = s_menu.greeting = false;
  s_menu.leaving = true;
  MilConfig_Save();
}

void MilMenu_Close(void) {
  if (!s_menu.open || s_menu.greeting) return; /* a new player has a question to answer */
  MilSounds_Play(kMilSound_Cancel);
  Leave();
}

/* What a new player does counts once they have begun. */
static void Keep(void) {
  if (!s_menu.greeting) MilConfig_Save();
}

/* A key that only might begin a combination is no answer yet, and makes no sound. */
static void Took(bool taken) {
  if (taken) Keep();
  if (taken) MilSounds_Play(kMilSound_Confirm);
  else if (!MilControls_Asks() || MilControls_Note()) MilSounds_Play(kMilSound_Cancel);
}

void MilMenu_TakeKey(int key) {
  if (MilControls_Asks()) Took(MilControls_TakeKey(key));
}

void MilMenu_TakeButton(int button) {
  if (MilControls_Asks()) Took(MilControls_TakeButton(button));
}

enum { kAsk = 3000 };

/* The first press only asks, if there is something to ask. */
static bool IsSure(const MilOption *option) {
  if (!MilOption_Question(option) || (Asked() && s_menu.asked_for == kButton_Row)) {
    s_menu.asked = false;
    return true;
  }
  s_menu.asked = true, s_menu.asked_until = SDL_GetTicks() + 2 * kAsk, s_menu.asked_for = kButton_Row;
  return false;
}

static void Step(const MilOption *option, int by, bool around) {
  if (!option || (!around && !MilOption_CanStep(option, by)) || !IsSure(option)) return;
  if (MilOption_Step(option, by, around)) Keep();
}

static void Choose(MilPreset preset) {
  /* The player's own rules begin as the preset that is in force, for a new player as Enhanced. */
  if (preset == kMilPreset_Custom && s_menu.greeting && !s_menu.chosen) MilPreset_Use(kMilPreset_Enhanced);
  if (preset != MilPreset_Now()) MilPreset_Use(preset);
  if (s_menu.greeting) MilConfig_UseEarly();
  s_menu.chosen = true;
  Keep();
}

static void Run(Button button) {
  if (button != s_menu.asked_for) s_menu.asked = false;
  switch (button) {
    case kButton_Presets: ShowPresets(); return;
    case kButton_Begin:
      if (s_menu.presets) Choose(s_menu.card);
      Leave();
      return;
    case kButton_Restart: case kButton_Sandbox: case kButton_StartOver: case kButton_Leave:
      s_menu.restart = Asked() || s_menu.greeting; /* a new player has nothing to lose */
      s_menu.asked = !s_menu.restart, s_menu.asked_until = SDL_GetTicks() + kAsk;
      s_menu.asked_for = s_menu.restart_by = button;
      if (!s_menu.restart || s_menu.greeting) return;
      MilMenu_Close();
      return;
    case kButton_Book:
      MilMenu_Close();
      MilBook_Show();
      return;
    case kButton_Use: case kButton_Adjust: case kButton_Settings:
      Choose(s_menu.card);
      break;
    default: break;
  }
  ShowSettings();
}

/* ---- Input ---- */

static void Turn(int by) {
  do s_menu.group = (MilGroup)((s_menu.group + by + kMilGroupCount) % kMilGroupCount);
  while (!MilOptions_Count(s_menu.group));
  s_menu.row = 0;
  if (s_menu.place == kMilMenuPlace_Buttons) s_menu.place = kMilMenuPlace_Rows;
}

/* In a row with a key and a button. */
static void PressInAction(MilAction action, MilPress press, int across) {
  if (across) s_menu.device = across > 0 ? kMilDevice_Controller : kMilDevice_Keyboard;
  if (press == kMilPress_Accept) MilControls_Ask(action, s_menu.device);
  if (press == kMilPress_Remove && MilControls_Remove(action, s_menu.device)) Keep();
}

static void PressInSettings(MilPress press, int across, int down) {
  StayInList();
  const int last = MilMenu_Rows(s_menu.group) - 1;
  const MilAction action = ActionHere();
  const MilOption *option = MilOptions_At(s_menu.group, s_menu.row);
  Button buttons[kMilMenuButtons];
  if (press == kMilPress_Previous || press == kMilPress_Next) {
    Turn(press == kMilPress_Next ? 1 : -1);
    return;
  }
  switch (s_menu.place) {
    case kMilMenuPlace_Groups:
      if (across) Turn(across);
      if (down > 0 || press == kMilPress_Accept) s_menu.place = kMilMenuPlace_Rows, s_menu.row = 0;
      return;
    case kMilMenuPlace_Rows:
      if (action != kMilAction_None) PressInAction(action, press, across);
      else if (across) Step(option, across, false);
      else if (press == kMilPress_Accept) Step(option, 1, true);
      if (s_menu.row + down < 0) s_menu.place = kMilMenuPlace_Groups;
      else if (s_menu.row + down > last) s_menu.place = kMilMenuPlace_Buttons, s_menu.button = 0;
      else s_menu.row += down;
      return;
    default:
      if (down < 0) s_menu.place = kMilMenuPlace_Rows, s_menu.row = last;
      if (across) s_menu.button = Limit(s_menu.button + across, 0, Buttons(buttons) - 1);
      if (press == kMilPress_Accept) Buttons(buttons), Run(buttons[s_menu.button]);
      return;
  }
}

static void PressInPresets(MilPress press, int across, int down) {
  const MilOption *language = MilOptions_At(kMilGroup_Language, 0);
  Button buttons[kMilMenuButtons];
  const bool accept = press == kMilPress_Accept;
  if (accept && s_menu.place == kMilMenuPlace_CardButtons) {
    Buttons(buttons), Run(buttons[s_menu.button]);
    return;
  }
  /* Accept goes on to the next line, so that a preset takes two presses. */
  s_menu.place = (MilMenuPlace)Limit(s_menu.place + (accept ? 1 : down), kMilMenuPlace_Language,
                                        kMilMenuPlace_CardButtons);
  if (accept || down) s_menu.button = 0;
  if (!across) return;
  if (s_menu.place == kMilMenuPlace_Language) Step(language, across, false);
  else if (s_menu.place == kMilMenuPlace_Cards)
    s_menu.card = (MilPreset)Limit(s_menu.card + across, 0, kMilPreset_Custom);
  else s_menu.button = Limit(s_menu.button + across, 0, Buttons(buttons) - 1);
}

/* ---- Sounds ---- */

/* All that a press can change. */
typedef struct Moment {
  Menu menu;
  MilRuntimeConfig config;
  int value;
  bool asks;
  MilSignInField field;
} Moment;

static void Look(Moment *out) {
  const MilAction action = ActionHere();
  memset(out, 0, sizeof(*out)); /* the gaps too, for they are compared */
  memcpy(&out->menu, &s_menu, sizeof(s_menu));
  memcpy(&out->config, &g_mil_config, sizeof(g_mil_config));
  out->value = action != kMilAction_None ? MilControls_Get(action, s_menu.device) : 0;
  out->asks = MilControls_Asks();
  out->field = MilSignIn_Field();
}

/* As in the game's menus, where a choice that is not possible sounds like going back. */
static void Sound(const Moment *before, MilSound done, MilSound refused) {
  Moment now;
  Look(&now);
  MilSounds_Play(memcmp(before, &now, sizeof(now)) ? done : refused);
}

static void DoPress(MilPress press) {
  if (MilSignIn_Field()) { /* only controllers get here, see MilSignIn_HandleEvent */
    if (press == kMilPress_Accept) MilSignIn_Enter();
    else if (press == kMilPress_Back) MilSignIn_Stop();
    return;
  }
  const int across = press == kMilPress_Left ? -1 : press == kMilPress_Right;
  const int down = press == kMilPress_Up ? -1 : press == kMilPress_Down;
  if (press != kMilPress_Accept) s_menu.asked = false;
  MilControls_StopAsking();
  MilControls_ForgetNote();
  if (press == kMilPress_Back) {
    if (s_menu.presets) {
      if (!s_menu.greeting) ShowSettings();
    } else if (s_menu.greeting) ShowPresets();
    else MilMenu_Close();
    return;
  }
  if (s_menu.presets) PressInPresets(press, across, down);
  else PressInSettings(press, across, down);
}

void MilMenu_Press(MilPress press) {
  Moment before;
  if (!s_menu.open) return;
  Look(&before);
  const bool removes = press == kMilPress_Remove && ActionHere() != kMilAction_None;
  DoPress(press);
  if (press == kMilPress_Accept || removes) Sound(&before, kMilSound_Confirm, kMilSound_Cancel);
  else Sound(&before, press == kMilPress_Back ? kMilSound_Cancel : kMilSound_Move, kMilSound_None);
}

/* A click on a part of the page. On a row its name only chooses it. */
static void DoClick(const MilMenuTarget *t) {
  const bool again = Asked() && t->place == s_menu.place &&
                     t->index == (t->place == kMilMenuPlace_Rows ? s_menu.row : s_menu.button);
  Button buttons[kMilMenuButtons];
  if (!again) s_menu.asked = false;
  MilSignIn_Stop();
  MilControls_StopAsking();
  MilControls_ForgetNote();
  s_menu.place = t->place;
  switch (t->place) {
    case kMilMenuPlace_Groups: s_menu.group = (MilGroup)t->index, s_menu.row = 0; break;
    case kMilMenuPlace_Rows: s_menu.row = t->index; break;
    case kMilMenuPlace_Cards: s_menu.card = (MilPreset)t->index, s_menu.button = 0; break;
    case kMilMenuPlace_Language: break;
    default:
      s_menu.button = t->index;
      if (s_menu.button < Buttons(buttons)) Run(buttons[s_menu.button]);
      return;
  }
  if (!t->by) return;
  if (ActionHere() != kMilAction_None) {
    s_menu.device = t->by - 1 ? kMilDevice_Controller : kMilDevice_Keyboard;
    MilControls_Ask(ActionHere(), s_menu.device);
    return;
  }
  Step(t->place == kMilMenuPlace_Language ? MilOptions_At(kMilGroup_Language, 0)
       : MilOptions_At(s_menu.group, s_menu.row), t->by, t->around);
}

static void Click(const MilMenuTarget *t) {
  Moment before;
  const bool button = t->place == kMilMenuPlace_Buttons || t->place == kMilMenuPlace_CardButtons;
  Look(&before);
  DoClick(t);
  if (t->by || button) Sound(&before, kMilSound_Confirm, kMilSound_Cancel);
  else Sound(&before, kMilSound_Move, kMilSound_None);
}

static void HandleMouse(const union SDL_Event *event) {
  MilMenuTarget target;
  int w = 0, h = 0;
  SDL_Window *window = SDL_GetWindowFromID(event->button.windowID);
  if (event->button.button != SDL_BUTTON_LEFT || !window) return;
  SDL_GetWindowSize(window, &w, &h);
  if (w > 0 && h > 0 && MilUi_OptionsAt((float)event->button.x / (float)w, (float)event->button.y / (float)h,
                                           &target)) Click(&target);
}

/* A turn of the wheel goes through the rows, but not past them. */
static void Turned(float by) {
  enum { kAtOnce = 3 };
  Moment before;
  if (s_menu.presets || by == 0) return;
  Look(&before);
  MilSignIn_Stop();
  MilControls_StopAsking();
  MilControls_ForgetNote();
  s_menu.asked = false;
  if (s_menu.place != kMilMenuPlace_Rows) s_menu.place = kMilMenuPlace_Rows;
  s_menu.row = Limit(s_menu.row + (by > 0 ? -kAtOnce : kAtOnce), 0, MilMenu_Rows(s_menu.group) - 1);
  Sound(&before, kMilSound_Move, kMilSound_None);
}

bool MilMenu_HandleEvent(const union SDL_Event *event) {
  if (s_menu.open && event->type == SDL_MOUSEBUTTONDOWN) {
    HandleMouse(event);
    return true;
  }
  if (s_menu.open && event->type == SDL_MOUSEWHEEL && !(SDL_GetModState() & KMOD_CTRL)) {
    Turned((float)event->wheel.y);
    return true;
  }
  /* The game still has to hear about keys let go of while the menu is up. */
  if (!s_menu.open || event->type != SDL_KEYDOWN) return false;
  const bool again = event->key.repeat;
  const int key = MilControls_KeyOf(event);
  if (key == SDL_SCANCODE_DELETE || key == SDL_SCANCODE_BACKSPACE) {
    if (!again) MilMenu_Press(kMilPress_Remove);
    return true;
  }
  switch (MilControls_ForKey(key, true)) {
    case kMilAction_Up: MilMenu_Press(kMilPress_Up); break;
    case kMilAction_Down: MilMenu_Press(kMilPress_Down); break;
    case kMilAction_Left: MilMenu_Press(kMilPress_Left); break;
    case kMilAction_Right: MilMenu_Press(kMilPress_Right); break;
    case kMilAction_Previous: MilMenu_Press(kMilPress_Previous); break;
    case kMilAction_Next: MilMenu_Press(kMilPress_Next); break;
    case kMilAction_Confirm: if (!again) MilMenu_Press(kMilPress_Accept); break;
    case kMilAction_Cancel: if (!again) MilMenu_Press(kMilPress_Back); break;
    case kMilAction_Settings: if (!again) MilMenu_Close(); break;
    default: break;
  }
  return true;
}

/* ---- With the host ---- */

extern void snes_rewind_clear(void);

/* What the host's Reset key does; the cartridge's save memory is kept. */
static void Restart(void) {
  s_menu.restart = false;
  if (s_menu.restart_by == kButton_Sandbox) {
    s_menu.newcomer = s_menu.greeting;
    s_menu.refused = !MilSandbox_Enter();
    if (s_menu.refused && !s_menu.greeting) {
      MilMenu_Open();
      s_menu.place = kMilMenuPlace_Buttons, s_menu.button = 2;
    }
    if (s_menu.refused || !s_menu.greeting) return;
    Leave();
    return;
  }
  if (s_menu.restart_by == kButton_StartOver) {
    MilSandbox_StartOver();
    return;
  }
  if (s_menu.restart_by == kButton_Leave) {
    if (!MilSandbox_Leave(s_menu.unsaved)) {
      MilMenu_Open();
      s_menu.unsaved = true;
      s_menu.place = kMilMenuPlace_Buttons, s_menu.button = 2;
      return;
    }
    if (s_menu.newcomer) Greet();
    return;
  }
  if (!GameBeforeReset()) return;
  RtlReset(1);
  snes_rewind_clear();
  SnesPresentationHistoryClear();
  snesrecomp_desktop_request_clock_reset();
}

static int PollPause(int paused) {
  /* The pictures for the other layout are gathered while the game runs, so it stops a little later. */
  enum { kFramesFirst = 3 };
  static bool asked, spoken, stopped;
  if (!asked) {
    asked = true;
    if (MilConfig_IsNew()) Greet();
  }
  MilBook_Poll(); /* before a button opens the book, for it is still held */
  MilMenuPad_Poll();
  MilMusic_Update(paused);
  if (paused) MilAchievements_Idle();
  MilSignIn_Poll();
  spoken |= s_menu.open;
  if (s_menu.restart) Restart();
  if (s_menu.leaving && !MilBook_KeysHeld()) s_menu.leaving = false;
  if (s_menu.open && s_menu.frames < kFramesFirst) {
    s_menu.frames++;
    return 0;
  }
  const bool open = MilMenu_HoldsGame() || MilBook_IsOpen();
  if (open && !paused && !stopped) return stopped = true;
  if (open || !stopped) return 0;
  stopped = false;
  if (spoken) MilSpeech_Say("Settings closed");
  spoken = false;
  return paused;
}

int MilMenu_PollPause(int paused) {
  const int change = PollPause(paused);
  MilSounds_Update();
  const bool stands = !paused != !change;
  MilMusic_Hold(stands && MilMenu_HoldsGame() && !MilBook_IsOpen());
  return change;
}

static void DescribeCard(MilPreset card, bool chosen, char *out, size_t size) {
  int used = snprintf(out, size, "%s. %s", MilPreset_Name(card), MilPreset_About(card));
  for (int i = 0; MilPreset_Point(card, i, chosen) && used < (int)size; i++)
    used += snprintf(out + used, size - (size_t)used, " %s.", MilPreset_Point(card, i, chosen));
}

static void DescribeAction(const MilMenuView *v, char *out, size_t size) {
  const char *device = v->device == kMilDevice_Controller ? "controller" : "keyboard";
  const int value = MilControls_Get(v->action, v->device);
  if (MilControls_Asks())
    snprintf(out, size, "%s%sPress a %s for %s.", MilControls_Note() ? MilControls_Note() : "",
             MilControls_Note() ? " " : "", v->device == kMilDevice_Controller ? "button" : "key",
             MilControls_Label(v->action));
  else snprintf(out, size, "%s, %s, %s. %s", MilControls_Label(v->action), device, value
                ? MilControls_NameOf(v->device, value) : "not set", MilControls_Note() ? MilControls_Note()
                : MilControls_Help(v->action));
}

/* Not the letters of the password. */
static void DescribeSignIn(char *out, size_t size) {
  if (MilSignIn_Field() == kMilSignIn_Name) snprintf(out, size, "User name. %s", MilSignIn_Name());
  else snprintf(out, size, "Password. %d letters", MilSignIn_PasswordLength());
}

void MilMenu_Speak(void) {
  char text[768];
  MilMenuView v;
  MilMenu_View(&v);
  switch (v.place) {
    case kMilMenuPlace_Groups: snprintf(text, sizeof(text), "%s", MilOptions_GroupName(v.group)); break;
    case kMilMenuPlace_Cards: DescribeCard(v.card, v.chosen, text, sizeof(text)); break;
    case kMilMenuPlace_Buttons: case kMilMenuPlace_CardButtons:
      snprintf(text, sizeof(text), "%s%s%s", v.names[v.button], v.about ? ". " : "", v.about ? v.about : "");
      break;
    default: {
      if (v.action != kMilAction_None) {
        DescribeAction(&v, text, sizeof(text));
        break;
      }
      const MilAchievement *a = v.place == kMilMenuPlace_Rows ? MilMenu_AchievementAt(v.group, v.row) : NULL;
      if (MilSignIn_Field()) {
        DescribeSignIn(text, sizeof(text));
        break;
      }
      if (a) {
        snprintf(text, sizeof(text), "%s, %s, %d points. %s %s", a->title, a->unlocked ? "unlocked" : "locked",
                 a->points, a->about, a->progress);
        break;
      }
      const MilOption *o = v.place == kMilMenuPlace_Language ? MilOptions_At(kMilGroup_Language, 0)
          : MilOptions_At(v.group, v.row);
      const char *blocked = MilOption_Blocked(o);
      if (v.question) snprintf(text, sizeof(text), "%s Select again to confirm.", v.question);
      else snprintf(text, sizeof(text), "%s, %s. %s %s", MilOption_Label(o),
                    blocked ? blocked : MilOption_Value(o), MilOption_Help(o),
                    v.group == kMilGroup_Achievements && !v.row ? MilAchievements_Status() : "");
      break;
    }
  }
  MilSpeech_Say(text);
}
