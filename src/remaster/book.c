#include "remaster/book.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "remaster/log.h"
#include "remaster/pages.h"
#include "remaster/remaster.h"
#include "sdl_compat.h"
#include "ui/cells.h"
#include "ui/controls.h"
#include "ui/menu_pad.h"
#include "ui/settings_menu.h"
#include "ui/sounds.h"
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
  MilSounds_Play(kMilSound_Confirm);
}

void MilBook_Close(void) {
  if (s_book.open) s_book.open = false, s_book.leaving = true;
}

static void DoPress(MilKey key) {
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

/* The sounds of the game's own menus. A choice that is not possible sounds like going back there. Where a list ends is
 * only known once it has been drawn, so a step through one is heard then. */
static struct { bool stepped; int row; } s_sound;

static void Press(MilKey key) {
  const MilTab tab = s_book.tab;
  const int row = s_book.row[tab], spot = MilMapPage_Spot();
  const bool pointing = spot >= 0;
  DoPress(key);
  const int now = MilMapPage_Spot();
  if (!s_book.open) MilSounds_Play(key == kMilKey_Choose ? kMilSound_Confirm : kMilSound_Cancel);
  else if (tab != s_book.tab) MilSounds_Play(kMilSound_Move);
  else if (pointing != (now >= 0)) MilSounds_Play(pointing ? kMilSound_Cancel : kMilSound_Confirm);
  else if (pointing && key == kMilKey_Choose) MilSounds_Play(kMilSound_Cancel);
  else if (pointing) MilSounds_Play(spot != now ? kMilSound_Move : kMilSound_None);
  else if (key == kMilKey_Choose && tab == kMilTab_Demons) MilSounds_Play(kMilSound_Confirm);
  else if (row != s_book.row[tab] && !s_sound.stepped) s_sound.stepped = true, s_sound.row = row;
}

static void SoundSteps(void) {
  if (s_sound.stepped && s_sound.row != s_book.row[s_book.tab]) MilSounds_Play(kMilSound_Move);
  s_sound.stepped = false;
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
  if (event->type != SDL_KEYDOWN || !s_book.open) return false;
  const bool again = event->key.repeat;
  switch (MilControls_ForKey(MilControls_KeyOf(event), true)) {
    case kMilAction_Up: Press(kMilKey_Up); break;
    case kMilAction_Down: Press(kMilKey_Down); break;
    case kMilAction_Left: Press(kMilKey_Left); break;
    case kMilAction_Right: Press(kMilKey_Right); break;
    case kMilAction_Previous: Press(kMilKey_Previous); break;
    case kMilAction_Next: Press(kMilKey_Next); break;
    case kMilAction_Map: Press(kMilKey_Map); break;
    case kMilAction_Confirm: if (!again) Press(kMilKey_Choose); break;
    case kMilAction_Database: case kMilAction_Cancel: if (!again) Press(kMilKey_Close); break;
    case kMilAction_Settings: if (!again) MilMenu_Open(); break;
    default: break;
  }
  return true;
}

static bool s_held;
bool MilBook_KeysHeld(void) { return s_held; }

/* The keys for the tabs do it as well, if they have no other use in the game (see MilOverlay_HandleEvent). */
const char *MilBook_TurnName(bool next) {
  const int key = MilControls_Get(next ? kMilAction_Next : kMilAction_Previous, kMilDevice_Keyboard);
  if (!MilMenuPad_IsThere() && key && MilControls_ForKey(key, false) == kMilAction_None)
    return MilControls_NameOf(kMilDevice_Keyboard, key);
  const char *name = MilControls_Name(next ? kMilAction_R : kMilAction_L);
  return name ? name : next ? "R" : "L";
}

/* Looks at the controllers, for a held direction repeats. */
void MilBook_Poll(void) {
  enum { kFirst = 400, kNext = 70 };
  static const MilAction kActions[kMilKeyCount] = {
    [kMilKey_Up] = kMilAction_Up, [kMilKey_Down] = kMilAction_Down, [kMilKey_Left] = kMilAction_Left,
    [kMilKey_Right] = kMilAction_Right, [kMilKey_Choose] = kMilAction_Confirm, [kMilKey_Close] = kMilAction_Cancel,
    [kMilKey_Previous] = kMilAction_Previous, [kMilKey_Next] = kMilAction_Next, [kMilKey_Map] = kMilAction_Map,
    [kMilKey_Book] = kMilAction_Database};
  static bool before[kMilKeyCount];
  static uint32_t next[kMilKeyCount];
  bool now[kMilKeyCount] = {false}, any = false;
  for (int k = 0; k < kMilKeyCount; k++) now[k] = MilMenuPad_HoldsOnPage(kActions[k]);
  const uint32_t time = SDL_GetTicks();
  for (int k = 0; k < kMilKeyCount; k++) {
    any |= now[k];
    const bool pressed = now[k] && !before[k], again = now[k] && before[k] && k <= kMilKey_Right &&
        (int32_t)(time - next[k]) >= 0;
    if (pressed) next[k] = time + kFirst;
    if (again) next[k] = time + kNext;
    before[k] = now[k];
    if (!pressed && !again) continue;
    if (s_book.open) Press((MilKey)k);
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
  s_book.row[s_book.tab] = 0;
  MilPages_Tell("%s", text);
  MilPaint_Paragraph(p, kMilFace_Text, 32, x + kMilPagePad, y + 24, w - 2 * kMilPagePad, MilTheme_Dim(), text, -1, true);
}

static bool EndsWithColon(const char *text) {
  enum { kCellColon = 0x95 };
  const size_t len = strlen(text);
  if (!len) return false;
  if (text[len - 1] == ':') return true;
  if (len >= kMilCell_Bytes) {
    const int cell = MilCell_At(text + len - kMilCell_Bytes);
    if (cell && MilCell_Tile(cell) == kCellColon) return true;
  }
  return false;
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
    if (!*text) continue;
    const float tall = MilPaint_Paragraph(p, kMilFace_Text, 30, 0, 0, inner, 0, text, -1, false) + 10;
    if (bottom - tall < y + 14) break;
    bottom -= tall;
    MilPaint_Paragraph(p, kMilFace_Text, 30, x + kMilPagePad, bottom, inner, EndsWithColon(text) ? MilTheme_Gold()
                          : MilTheme_Text(), text, -1, true);
  }
}

void MilBook_Draw(MilFrame *f) {
  enum { kGap = 14, kSmallGap = 8, kLeast = 96 };
  if (!s_book.open) return;
  *s_row = 0;
  MilPaint *p = &f->paint;
  char help[64];
  snprintf(help, sizeof(help), "%s: page    %s: close", MilControls_Turning(),
           MilControls_OnPage(kMilAction_Cancel));
  p->fade = 1;
  MilUi_Ground(p, 0, 0, p->width, p->height);
  /* The help beside the tabs is longer or shorter with the names of the keys. */
  int tabs = 0;
  for (int i = 0; i < kMilTabCount; i++) tabs += Offered((MilTab)i);
  const float room = p->width - 80 - MilPaint_TextWidth(p, kMilFace_Text, 24, help) - 24;
  float tab = 200, gap = kGap, x = 40;
  if (tabs && (float)tabs * tab + (float)(tabs - 1) * gap > room)
    gap = kSmallGap, tab = fmaxf(kLeast, (room - (float)(tabs - 1) * gap) / (float)tabs);
  for (int i = 0; i < kMilTabCount; i++) {
    if (!Offered((MilTab)i)) continue;
    MilUi_Box(p, i == (int)s_book.tab ? kMilBox_Chosen : kMilBox_Button, x, 28, tab, 56, 0);
    MilPaint_TextFit(p, kMilFace_Strong, 34, x + tab / 2, 37, tab - 24, kMilAlign_Center, MilTheme_Text(), kNames[i]);
    x += tab + gap;
  }
  MilPaint_TextFit(p, kMilFace_Text, 24, p->width - 40, 36, fmaxf(120, p->width - 48 - x), kMilAlign_Right,
                   MilTheme_Dim(), help);
  const float top = 112, h = p->height - top - 28, w = p->width - 80;
  switch (s_book.tab) {
    case kMilTab_Map: MilMapPage_Draw(f, 40, top, w, h); break;
    case kMilTab_Goals: MilGoalPage_Draw(f, 40, top, w, h); break;
    case kMilTab_Demons: MilDemonPage_Draw(f, 40, top, w, h); break;
    case kMilTab_Fusions: MilFusionPage_Draw(f, 40, top, w, h); break;
    default: LogPage(f, 40, top, w, h); break;
  }
  SoundSteps();
  Speak();
}
