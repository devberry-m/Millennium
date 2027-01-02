#include "ui/presence.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "game/outdoors.h"
#include "game/places.h"
#include "patches/game_state.h"
#include "remaster/ui.h"
#include "ui/sandbox.h"

void MilPresence_Read(MilPresence *out) {
  enum { kHeroLevel = 0x100A };
  MilGameState state;
  MilGameState_Read(&state);
  *out = (MilPresence){{0}, {0}};
  if (MilSandbox_IsOn() || !state.in_game) {
    snprintf(out->place, sizeof(out->place), "%s", MilSandbox_IsOn() ? "Demo Sandbox" : "Title screen");
    return;
  }
  const char *place = state.outdoors ? MilOutdoors_World(state.out_x, state.out_y)
                                     : MilPlaces_Name(MilPlaces_Area(state.x, state.y));
  snprintf(out->place, sizeof(out->place), "%s", place && *place ? place : "TOKYO Millennium");
  char moon[24];
  MilUi_MoonText(state.moon, moon, sizeof(moon));
  moon[0] = (char)tolower((unsigned char)moon[0]);
  snprintf(out->more, sizeof(out->more), "Level %d, %s", g_ram[kHeroLevel], moon);
}
