#include "ui/speed.h"

#include <stddef.h>

#include "remaster/book.h"
#include "remaster/remaster.h"
#include "snes_rewind.h"
#include "snes_savestate_menu.h"
#include "ui/menu_pad.h"
#include "ui/settings_menu.h"

enum { kSpeeds = 3 };
static const int kHalves[kSpeeds] = {3, 4, 6}; /* in the order of the actions */
static int s_on; /* the one that is switched on, or 0 */

/* Pages lie over the game otherwise, and the keys are theirs. */
static bool IsPlaying(void) {
  return !MilMenu_IsOpen() && !MilBook_IsOpen() && !snes_savestate_menu_is_open() && !snes_rewind_is_open();
}

/* The fastest one that is held, or 0. */
static int Held(void) {
  for (int i = kSpeeds - 1; i >= 0; i--) {
    const MilAction action = (MilAction)(kMilAction_Hold15 + i);
    if (MilControls_KeyIsDown(action) || MilMenuPad_IsHeld(action)) return kHalves[i];
  }
  return 0;
}

int MilSpeed_Now(void) {
  if (!IsPlaying()) return kMilSpeed_Usual;
  const int held = Held();
  return held ? held : s_on ? s_on : kMilSpeed_Usual;
}

int MilSpeed_Frames(void) {
  static bool odd; /* one and a half frames are one and two by turns */
  const int now = MilSpeed_Now();
  odd = now % kMilSpeed_Usual && !odd;
  return now / kMilSpeed_Usual + odd;
}

const char *MilSpeed_Sign(void) {
  switch (MilSpeed_Now()) {
    case 3: return "1.5x";
    case 4: return "2x";
    case 6: return "3x";
    default: return NULL;
  }
}

int MilSpeed_ForHost(void) {
  const int now = MilSpeed_Now();
  return now > kMilSpeed_Usual && !MilRemaster_FillsWindow() ? now : 0;
}

bool MilSpeed_Toggle(MilAction action) {
  const int speed = kHalves[action - kMilAction_Toggle15];
  if (!IsPlaying()) return false;
  s_on = s_on == speed ? 0 : speed;
  return true;
}
