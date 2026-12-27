#include "remaster/book.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config.h"
#include "config/runtime_config.h"
#include "patches/roster.h"
#include "remaster/log.h"
#include "remaster/pages.h"
#include "remaster/remaster.h"
#include "sdl_compat.h"
#include "ui/cells.h"
#include "ui/menu_pad.h"
#include "ui/settings_menu.h"
#include "ui/speech.h"

static struct {
  bool open, leaving; /* leaving: closed, but a button is still held that the game would take for its own */
  MilTab tab;
  int row[kMilTabCount], first[kMilTabCount];
} s_book;

/* ---- Aloud ---- */

static const char *const kNames[kMilTabCount] = {"Map", "Quests", "Compendium", "Fusions", "Log"};
static char s_row[1024]; /* what the page has to say about its row, or about the map's cursor */
static bool s_opened;    /* just now, and that has not been said yet */

void MilPages_Tell(const char *format, ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(s_row, sizeof(s_row), format, args);
  va_end(args);
}

/* Once for every change, with the name of the page if that is new. */
static void Speak(void) {
  static char said[sizeof(s_row)];
  static MilTab tab;
  char text[sizeof(s_row) + 32];
  const bool turned = s_opened || tab != s_book.tab;
  if (!turned && !strcmp(said, s_row)) return;
  snprintf(text, sizeof(text), "%s%s%s%s", s_opened ? "Database. " : "", turned ? kNames[s_book.tab] : "",
           turned ? ". " : "", s_row);
  memcpy(said, s_row, sizeof(said));
  tab = s_book.tab, s_opened = false;
  MilSpeech_Say(""); /* two rows may well say the same */
  MilSpeech_Say(text);
}

bool MilBook_IsOpen(void) { return s_book.open || s_book.leaving; }

static bool Offered(MilTab tab) {
  switch (tab) {
    case kMilTab_Map: return g_mil_config.area_map;
    case kMilTab_Goals: return g_mil_config.journal;
    case kMilTab_Demons: return g_mil_config.compendium;
    case kMilTab_Fusions: return g_mil_config.compendium && g_mil_config.fusion_results;
    default: return true;
  }
}

static void Turn(int by) {
  for (int i = 0; i < kMilTabCount; i++) {
    s_book.tab = (MilTab)((s_book.tab + by + kMilTabCount) % kMilTabCount);
    if (Offered(s_book.tab)) return;
  }
}

static void Open(MilTab tab) {
  s_book.open = s_opened = true;
  s_book.tab = tab;
  if (!Offered(tab)) Turn(1);
  s_book.row[kMilTab_Map] = -1; /* the floor the party is on */
  s_book.row[kMilTab_Log] = 0;
  MilMapPage_Open();
}

void MilBook_Close(void) {
  if (s_book.open) s_book.open = false, s_book.leaving = true;
}

static void Press(MilKey key) {
  enum { kPage = 12 };
  int *row = &s_book.row[s_book.tab];
  if (s_book.tab == kMilTab_Map && MilMapPage_Press(key)) return;
  switch (key) {
    case kMilKey_Choose:
      if (s_book.tab == kMilTab_Map) MilMapPage_Point();
      else if (s_book.tab == kMilTab_Demons) MilDemonPage_NextOrder();
      break;
    case kMilKey_Up: --*row; break;
    case kMilKey_Down: ++*row; break;
    case kMilKey_Left: *row -= kPage; break;
    case kMilKey_Right: *row += kPage; break;
    case kMilKey_Previous: Turn(-1); break;
    case kMilKey_Next: Turn(1); break;
    case kMilKey_Map:
      if (s_book.tab != kMilTab_Map && Offered(kMilTab_Map)) s_book.tab = kMilTab_Map;
      else MilBook_Close();
      break;
    default: MilBook_Close(); break;
  }
}

/* ---- Input ---- */

static bool Allowed(void) {
  return MilConfig_IsWide() && !MilMenu_IsOpen() && MilRemaster_Ready();
}

bool MilBook_Show(void) {
  if (!s_book.open && Allowed()) Open(s_book.tab);
  return s_book.open;
}

bool MilBook_ShowMap(void) {
  if (!s_book.open && Allowed() && Offered(kMilTab_Map)) Open(kMilTab_Map);
  return s_book.open;
}

bool MilBook_CanShow(void) { return MilConfig_IsWide() && MilRemaster_Ready(); }

bool MilBook_HandleEvent(const union SDL_Event *event) {
  if (event->type != SDL_KEYDOWN) return false;
  const int key = SNESRECOMP_SDL_EVENT_KEY(*event), held = SNESRECOMP_SDL_EVENT_MOD(*event);
  if (!s_book.open) {
    if (event->key.repeat || MilMenu_IsOpen()) return false;
    if ((key == SDLK_q || key == SDLK_e) && !(held & (KMOD_CTRL | KMOD_ALT | KMOD_GUI)))
      return MilRoster_Turn(key == SDLK_e);
    if (!Allowed()) return false;
    if (key == SDLK_b) Open(s_book.tab);
    else if (key == SDLK_n && Offered(kMilTab_Map)) Open(kMilTab_Map);
    else return false;
    return true;
  }
  if (FindCmdForSdlKey(key, held) == kKeys_Fullscreen) return false;
  if (held & (KMOD_CTRL | KMOD_ALT | KMOD_GUI)) return true;
  switch (key) {
    case SDLK_UP: Press(kMilKey_Up); break;
    case SDLK_DOWN: Press(kMilKey_Down); break;
    case SDLK_LEFT: Press(kMilKey_Left); break;
    case SDLK_RIGHT: Press(kMilKey_Right); break;
    case SDLK_q: Press(kMilKey_Previous); break;
    case SDLK_e: Press(kMilKey_Next); break;
    case SDLK_n: Press(kMilKey_Map); break;
    case SDLK_RETURN: case SDLK_SPACE: if (!event->key.repeat) Press(kMilKey_Choose); break;
    case SDLK_b: case SDLK_ESCAPE: if (!event->key.repeat) Press(kMilKey_Close); break;
    default: break;
  }
  return true;
}

static bool s_pad, s_held;
bool MilBook_KeysHeld(void) { return s_held; }
bool MilBook_PadThere(void) { return s_pad; }

static bool Held(SDL_GameController *pad, int button) {
  return button >= 0 && SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)button) != 0;
}

/* What is written on the button that accepts, or goes back. */
static const char *s_accept = "A", *s_back = "B";
const char *MilBook_PadName(bool accept) { return accept ? s_accept : s_back; }
const char *MilBook_TurnName(bool next) {
  return s_pad ? next ? "R1" : "L1" : next ? "E" : "Q";
}
static const char *NameOf(SDL_GameController *pad, int button, const char *otherwise) {
#if SNESRECOMP_SDL3
  static const char *const kLabels[] = {NULL, "A", "B", "X", "Y", "Cross", "Circle", "Square", "Triangle"};
  const int label = button < 0 ? 0 : (int)SDL_GetGamepadButtonLabel(pad, (SDL_GamepadButton)button);
  if (label > 0 && label < (int)(sizeof(kLabels) / sizeof(kLabels[0]))) return kLabels[label];
#endif
  (void)pad;
  static const char *const kUsual[] = {"A", "B", "X", "Y"};
  return button >= 0 && button < 4 ? kUsual[button] : otherwise;
}

/* The pads the host has opened. Not all have a player number. */
static int Pads(SDL_GameController **pads, int max) {
  int count = 0, all = 0;
#if SNESRECOMP_SDL3
  SDL_JoystickID *ids = SDL_GetGamepads(&all);
  for (int i = 0; ids && i < all && count < max; i++)
    if ((pads[count] = SDL_GetGamepadFromID(ids[i]))) count++;
  SDL_free(ids);
#else
  all = SDL_NumJoysticks();
  for (int i = 0; i < all && count < max; i++)
    if ((pads[count] = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i)))) count++;
#endif
  return count;
}

/* The host keeps gamepad events to itself, so look at the pads. A held direction repeats. */
void MilBook_Poll(void) {
  enum { kFirst = 400, kNext = 70, kPulled = 16000, kMaxPads = 8 };
  static const struct { SDL_GameControllerButton button; MilKey key; } kButtons[] = {
    {SDL_CONTROLLER_BUTTON_DPAD_UP, kMilKey_Up}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, kMilKey_Down},
    {SDL_CONTROLLER_BUTTON_DPAD_LEFT, kMilKey_Left}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, kMilKey_Right},
    {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, kMilKey_Previous}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, kMilKey_Next}};
  static bool before[kMilKeyCount];
  static uint32_t next[kMilKeyCount];
  bool now[kMilKeyCount] = {false}, any = false;
  SDL_GameController *pads[kMaxPads];
  const int count = Pads(pads, kMaxPads);
  s_pad = count > 0;
  if (count) s_accept = NameOf(pads[0], MilMenuPad_Accept(), "A"),
      s_back = NameOf(pads[0], MilMenuPad_Back(), "B");
  for (int i = 0; i < count; i++) {
    SDL_GameController *pad = pads[i];
    for (int b = 0; b < (int)(sizeof(kButtons) / sizeof(kButtons[0])); b++)
      now[kButtons[b].key] |= SDL_GameControllerGetButton(pad, kButtons[b].button) != 0;
    now[kMilKey_Choose] |= Held(pad, MilMenuPad_Accept());
    now[kMilKey_Close] |= Held(pad, MilMenuPad_Back());
    now[kMilKey_Map] |= MilMenuPad_TriggerFree(false) && SDL_GameControllerGetAxis(pad,
            SDL_CONTROLLER_AXIS_TRIGGERLEFT) > kPulled;
    now[kMilKey_Book] |= MilMenuPad_TriggerFree(true) && SDL_GameControllerGetAxis(pad,
            SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > kPulled;
    /* With Back held the sticks are the host's. */
    now[kMilKey_Heal] |= MilMenuPad_LeftStickFree() && Held(pad, SDL_CONTROLLER_BUTTON_LEFTSTICK) &&
        !Held(pad, SDL_CONTROLLER_BUTTON_BACK);
  }
  const uint32_t time = SDL_GetTicks();
  for (int k = 0; k < kMilKeyCount; k++) {
    any |= now[k];
    const bool pressed = now[k] && !before[k], again = now[k] && before[k] && k <= kMilKey_Right &&
        (int32_t)(time - next[k]) >= 0;
    if (pressed) next[k] = time + kFirst;
    if (again) next[k] = time + kNext;
    before[k] = now[k];
    if (!pressed && !again) continue;
    if (k == kMilKey_Heal) {
      if (!s_book.open && Allowed()) MilRemaster_Heal();
    } else if (s_book.open) Press((MilKey)k);
    else if (Allowed() && !s_book.leaving && ((k == kMilKey_Map && Offered(kMilTab_Map)) || k == kMilKey_Book))
      Open(k == kMilKey_Map ? kMilTab_Map : s_book.tab);
  }
  /* A key that chose something here, such as Enter, must not reach the game as well. */
  int keys = 0;
  const uint8_t *held = (const uint8_t *)SDL_GetKeyboardState(&keys); /* bool in SDL 3 */
  for (int i = 0; i < keys; i++) any |= held[i] != 0;
  s_held = any;
  static bool shown;
  if (shown && !s_book.open && !MilMenu_IsOpen()) MilSpeech_Say("Database closed");
  shown = s_book.open;
  if (!any && !s_book.open) s_book.leaving = false;
}

/* ---- Pages ---- */

int *MilPages_Row(MilTab tab) { return &s_book.row[tab]; }

int MilPages_Scroll(MilTab tab, int count, int room) {
  int *row = &s_book.row[tab], *first = &s_book.first[tab];
  if (*row >= count) *row = count - 1;
  if (*row < 0) *row = 0;
  if (*first > *row) *first = *row;
  if (*first < *row - room + 1) *first = *row - room + 1;
  if (*first > count - room) *first = count - room;
  if (*first < 0) *first = 0;
  return *first;
}

void MilPages_Bar(MilPaint *p, float x, float y, float w, float h) { MilUi_Cursor(p, x - 14, y, w + 28, h); }

void MilPages_Empty(MilPaint *p, float x, float y, float w, const char *text) {
  MilPages_Tell("%s", text);
  MilPaint_Paragraph(p, kMilFace_Text, 32, x + kMilPagePad, y + 24, w - 2 * kMilPagePad, MilTheme_Dim(), text, -1, true);
}

static void LogPage(MilFrame *f, float x, float y, float w, float h) {
  MilPaint *p = &f->paint;
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  const int count = MilLog_Count();
  if (!count) {
    MilPages_Empty(p, x, y, w, "No messages since you started the game.");
    return;
  }
  int *row = &s_book.row[kMilTab_Log];
  /* The newest line is at the bottom; going up goes back in time. */
  if (*row > 0) *row = 0;
  if (*row < 1 - count) *row = 1 - count;
  MilPages_Tell("%s", MilCell_In(MilLog_Line(-*row)) ? "A line in Japanese" : MilLog_Line(-*row));
  float bottom = y + h - 24;
  const float inner = fminf(w - 2 * kMilPagePad, 1300);
  for (int i = -*row; i < count; i++) {
    const char *text = MilLog_Line(i);
    const float tall = MilPaint_Paragraph(p, kMilFace_Text, 30, 0, 0, inner, 0, text, -1, false) + 10;
    if (bottom - tall < y + 14) break;
    bottom -= tall;
    MilPaint_Paragraph(p, kMilFace_Text, 30, x + kMilPagePad, bottom, inner, text[strlen(text) - 1] == ':'
                          ? MilTheme_Gold()
                          : MilTheme_Text(),
                          text, -1, true);
  }
}

void MilBook_Draw(MilFrame *f) {
  if (!s_book.open) return;
  *s_row = 0;
  MilPaint *p = &f->paint;
  char help[64];
  snprintf(help, sizeof(help), "%s: page    %s: close", s_pad ? "Shoulders" : "Q, E", s_pad ? s_back : "Esc");
  p->fade = 1;
  MilUi_Ground(p, 0, 0, p->width, p->height);
  float x = 40;
  for (int i = 0; i < kMilTabCount; i++) {
    enum { kTab = 200 };
    if (!Offered((MilTab)i)) continue;
    MilUi_Box(p, i == (int)s_book.tab ? kMilBox_Chosen : kMilBox_Button, x, 28, kTab, 56, 0);
    MilPaint_TextFit(p, kMilFace_Strong, 34, x + kTab / 2.0f, 37, kTab - 24, kMilAlign_Center,
                        MilTheme_Text(), kNames[i]);
    x += kTab + 14;
  }
  MilPaint_Text(p, kMilFace_Text, 24, p->width - 40, 36, kMilAlign_Right, MilTheme_Dim(), help);
  const float top = 112, h = p->height - top - 28, w = p->width - 80;
  switch (s_book.tab) {
    case kMilTab_Map: MilMapPage_Draw(f, 40, top, w, h); break;
    case kMilTab_Goals: MilGoalPage_Draw(f, 40, top, w, h); break;
    case kMilTab_Demons: MilDemonPage_Draw(f, 40, top, w, h); break;
    case kMilTab_Fusions: MilFusionPage_Draw(f, 40, top, w, h); break;
    default: LogPage(f, 40, top, w, h); break;
  }
  Speak();
}
