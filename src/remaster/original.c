#include "remaster/original.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/gear.h"
#include "gfx/layers.h"
#include "remaster/map.h"
#include "remaster/ui.h"
#include "rom/release.h"

static bool s_map_open;

static bool HasMap(const MilGameState *s) {
  return s->in_game && s->exploring && !MilPage_IsBare();
}

/* Around the party, below the box that tells the direction. */
static void Corner(MilPaint *p, const MilGameState *s, const MilCorner *place) {
  enum { kSize = 260, kAcross = 11, kEdge = 9, kRight = 84, kTop = 178 };
  const bool given = place && place->side > 0;
  const float x = given ? (float)place->left / p->scale : p->width - kSize - kRight, y = given ? (float)place->top / p->scale : kTop;
  const float size = given ? (float)place->side / p->scale : kSize, inner = size - 2 * kEdge;
  if (inner < kAcross * 4) return;
  MilUi_Box(p, kMilBox_Plate, x, y, size, size, MilTheme_Edge());
  const MilMapView view = {.area = MilPlaces_Area(s->x, s->y), .x = x + kEdge, .y = y + kEdge, .w = inner, .h = inner,
                           .cell = inner / kAcross, .center_x = (float)s->x + 0.5f, .center_y = (float)s->y + 0.5f,
                           .here_x = s->x, .here_y = s->y, .facing = s->facing};
  MilMap_DrawFloor(p, &view);
}

/* The whole floor, as far as the party knows it. */
static void Floor(MilPaint *p, const MilGameState *s) {
  enum { kMargin = 56, kHead = 90, kSide = 300, kMostCell = 60, kAround = 2 };
  MilPaint_Fill(p, 0, 0, p->width, p->height, 0xF0080C18);
  if (s->outdoors || !MilPlaces_Visited(s->x, s->y)) {
    MilPaint_Text(p, kMilFace_Strong, 40, p->width / 2, p->height / 2 - 24, kMilAlign_Center, MilTheme_Text(),
                  s->outdoors ? "There is no map outdoors" : "Nothing is mapped here yet");
    return;
  }
  const int area = MilPlaces_Area(s->x, s->y);
  int left = s->x, right = s->x, top = s->y, bottom = s->y;
  for (int y = 0; y < kMilMapHeight; y++)
    for (int x = 0; x < kMilMapWidth; x++)
      if (MilPlaces_Visited(x, y) && MilPlaces_SameFloor(area, MilPlaces_Area(x, y))) {
        left = x < left ? x : left, right = x > right ? x : right;
        top = y < top ? y : top, bottom = y > bottom ? y : bottom;
      }
  char level[16];
  MilPlaces_FloorLabel(area, level, sizeof(level));
  const char *name = MilPlaces_Shown(area);
  const float wide = MilPaint_Text(p, kMilFace_Strong, 44, kMargin, kMargin, kMilAlign_Left, MilTheme_Gold(), name ? name : level);
  if (name) MilPaint_Text(p, kMilFace_Text, 34, kMargin + wide + 24, kMargin + 9, kMilAlign_Left, MilTheme_Dim(), level);
  const float x = kMargin + kSide, y = kMargin + kHead, w = p->width - x - kMargin, h = p->height - y - kMargin;
  MilMap_DrawLegend(p, area, kMargin, y, p->height - kMargin);
  const float cell = fminf(fminf(w / (float)(right - left + 1 + kAround), h / (float)(bottom - top + 1 + kAround)), kMostCell);
  const MilMapView view = {.area = area, .x = x, .y = y, .w = w, .h = h, .cell = cell,
                           .center_x = (float)(left + right + 1) / 2, .center_y = (float)(top + bottom + 1) / 2,
                           .here_x = s->x, .here_y = s->y, .facing = s->facing};
  MilMap_DrawFloor(p, &view);
}

static bool InShop(void) {
  enum { kStackAt = 0x1914, kStackEnd = 0x1F7D, kShopStart = 0x2A9650, kShopEnd = 0x2A9DB0 };
  const int sp = g_ram[kStackAt] | g_ram[kStackAt + 1] << 8;
  for (int s = sp + 1; s > 0 && s < kStackEnd; s++) {
    const uint32_t at = MilRelease_First((uint32_t)(g_ram[s] | g_ram[s + 1] << 8 | g_ram[s + 2] << 16));
    if (at >= kShopStart && at <= kShopEnd) return true;
  }
  return false;
}

/* In a shop. The game's own page of equipment compares by itself. */
static void Preview(MilPaint *p) {
  enum { kWidth = 560, kPad = 22, kLeft = 84, kTop = 100 };
  if (!InShop()) return;
  const MilLayers *layers = MilLayers_Get();
  const MilPage *page = layers ? MilPage_Read(layers, true) : NULL;
  const MilWords *words = page && page->window ? MilUi_Chosen(page) : NULL;
  if (!words || words->thing != kMilThing_Item) return;
  const float h = MilUi_Wear(p, words->number, 0, 0, kWidth - 2 * kPad, false);
  if (h <= 0) return;
  MilUi_Box(p, kMilBox_Window, kLeft, kTop, kWidth, h + 2 * kPad - 8, MilTheme_Edge());
  MilUi_Wear(p, words->number, kLeft + kPad, kTop + kPad - 10, kWidth - 2 * kPad, true);
}

bool MilOriginal_NeedsLayers(void) { return g_mil_config.stat_preview; }

void MilOriginal_Draw(uint32_t *pixels, int width, int height, const MilGameState *state, const MilCorner *corner) {
  MilPaint paint;
  MilPaint_On(&paint, pixels, width, height);
  MilPaint_UseReadable(g_mil_config.readable_font);
  if (!g_mil_config.area_map) s_map_open = false;
  if (!state->in_game) return;
  if (s_map_open && HasMap(state)) Floor(&paint, state);
  else if (g_mil_config.area_map == kMilAreaMap_Corner && HasMap(state) && !state->outdoors &&
           MilPlaces_Visited(state->x, state->y) && (!corner || corner->side > 0)) Corner(&paint, state, corner);
  if (!(s_map_open && HasMap(state)) && g_mil_config.stat_preview) Preview(&paint);
}

bool MilOriginal_ToggleMap(void) {
  if (!g_mil_config.area_map) return false;
  s_map_open = !s_map_open;
  return true;
}
