#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/journal.h"
#include "game/outdoors.h"
#include "gfx/soften.h"
#include "remaster/lower.h"
#include "remaster/map.h"
#include "remaster/ui.h"

/* Outdoors: the game's own map without its frame, the names of the places on it, and the party beside it. */

/* The part of the picture that is always complete; at the rim the game draws new squares as it scrolls. */
enum { kLeft = 8, kTop = 8, kWidth = 240, kHeight = 208, kSquare = 16, kWrap = 256 };

typedef struct View { float x, y, w, h, square_x, square_y; int origin_x, origin_y; } View;

/* The background holds only what is on the screen and wraps around, but the party is always in the picture.
 * Under a bridge $0722 adds 128 to out_x while doors, quests and the 128-wide world map keep 0..127. */
static void FindOrigin(const MilFrame *f, View *v) {
  const MilScanline *line = &MilLayers_Scanlines()[kMilFieldHeight / 2];
  const int out_x = f->state.out_x & 127, down = (line->scroll_y[kMilView] - kMilFieldHeight / 2) & (kWrap - 1);
  v->origin_x = ((out_x * kSquare - line->scroll_x[kMilView]) & (kWrap - 1)) - out_x * kSquare;
  v->origin_y = ((f->state.out_y * kSquare - down) & (kWrap - 1)) - f->state.out_y * kSquare;
}

/* The middle of a square. False if it is outside the picture, of which `x` and `y` are then the nearest point. */
static bool Place(const View *v, int square_x, int square_y, float *x, float *y) {
  enum { kRim = 10 };
  const int px = square_x * kSquare + v->origin_x + kSquare / 2 - kLeft, py = square_y * kSquare + v->origin_y + kSquare / 2 - kTop;
  const int cx = px < kRim ? kRim : px > kWidth - kRim ? kWidth - kRim : px, cy = py < kRim ? kRim : py > kHeight - kRim ? kHeight - kRim : py;
  *x = v->x + (float)cx * v->square_x, *y = v->y + (float)cy * v->square_y;
  return cx == px && cy == py;
}

static void Tag(MilPaint *p, const View *v, float x, float y, uint32_t edge, const char *text) {
  const float w = MilPaint_TextWidth(p, kMilFace_Strong, 22, text) + 22, least = v->x + w / 2 + 6, most = v->x + v->w - w / 2 - 6;
  x = x < least ? least : x > most ? most : x;
  MilUi_Box(p, kMilBox_Tag, x - w / 2, y, w, 32, edge);
  MilPaint_Text(p, kMilFace_Strong, 22, x, y + 2, kMilAlign_Center, MilTheme_Text(), text);
}

static void Names(MilFrame *f, const View *v) {
  static MilEntrance entrance[kMilEntrancesMax];
  if (!g_mil_config.area_map) return;
  const int count = MilOutdoors_Entrances(entrance, kMilEntrancesMax);
  for (int i = 0; i < count; i++) {
    const MilEntrance *e = &entrance[i];
    float x, y;
    if (e->visited && e->name && !MilOutdoors_NamedNearby(entrance, i) && Place(v, e->x, e->y, &x, &y))
      Tag(&f->paint, v, x, y + 0.7f * kSquare * v->square_y, MilTheme_Edge(), e->shown);
  }
}

/* Where the quest leads: on its square, or at the edge of the picture in that direction. */
static void Quest(MilFrame *f, const View *v) {
  const MilJournalEntry *goal = g_mil_config.journal ? MilJournal_Current() : NULL;
  for (int i = 0; goal && i < goal->place_count; i++) {
    const MilJournalPlace *g = &goal->places[i];
    float x, y;
    if (!g->outdoors || !MilOutdoors_SameWorld(g->x, g->y, f->state.out_x, f->state.out_y)) continue;
    const bool here = Place(v, g->x, g->y, &x, &y);
    MilMap_QuestMark(&f->paint, x, y, here ? 44 : 34, true);
  }
}

void MilUi_Outdoors(MilFrame *f) {
  enum { kLeastSide = 380, kGap = 16 };
  static uint32_t picture[kMilFieldWidth * kMilFieldHeight];
  MilPaint *p = &f->paint;
  MilLayers_ComposeView(f->layers, f->field, picture);
  MilSoften_Apply(kMilSoften_View, picture + kTop * kMilFieldWidth + kLeft, kWidth, kHeight, kMilFieldWidth);
  /* The line below the map, four dots high, ends above the figures of the strip. */
  const float bottom = f->strip_y + 4 - MilPaint_Dot(p, 4);
  View v = {.h = bottom};
  v.w = v.h * f->pixel_aspect * kWidth / kHeight;
  if (v.w > p->width - kLeastSide) v.w = p->width - kLeastSide, v.h = v.w * kHeight / kWidth / f->pixel_aspect;
  v.y = (bottom - v.h) / 2;
  v.square_x = v.w / kWidth, v.square_y = v.h / kHeight;
  FindOrigin(f, &v);
  MilUi_Ground(p, 0, 0, p->width, p->height);
  const float fade = p->fade;
  p->fade = 1; /* the game has darkened its picture itself */
  MilPaint_Picture(p, picture, kMilFieldWidth, kLeft, kTop, kWidth, kHeight, v.x, v.y, v.w, v.h);
  p->fade = fade;
  f->view_x = v.x, f->view_y = v.y, f->view_w = v.w, f->view_h = v.h;
  Names(f, &v);
  Quest(f, &v);
  MilUi_Sill(p, v.w, 0, 2, bottom);
  MilUi_Sill(p, 0, bottom, p->width, 2);
  const float x = v.w + kGap, side = p->width - x - kGap;
  float used = MilLower_IsOn() ? 0 : MilUi_Place(f, x, kGap, side) + 12;
  used += MilUi_DangerBar(f, true, x, kGap + used, side) + 12;
  MilUi_PartyColumn(f, x, kGap + used, side, bottom - used - 2 * kGap);
  MilUi_Strip(f);
}
