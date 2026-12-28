#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/journal.h"
#include "game/outdoors.h"
#include "gfx/world_picture.h"
#include "patches/auto_walk.h"
#include "patches/world_memory.h"
#include "remaster/book.h"
#include "remaster/icons.h"
#include "remaster/map.h"
#include "remaster/pages.h"

/* The maps outdoors in the player's book: what the party has seen of them, with the names of the places it knows. */

enum { kSquare = kMilWorldSquare, kMostSide = 128, kPart = kMilWorldPart };

typedef struct Region { int left, top, right, bottom; } Region; /* squares, the last ones included */

typedef struct Places { MilEntrance entrance[kMilEntrancesMax]; int count; } Places;

/* The places of a world that the party has been in. */
static void Visited(int world, Places *places) {
  int kept = 0;
  const int count = MilOutdoors_Entrances(places->entrance, kMilEntrancesMax);
  for (int i = 0; i < count; i++) {
    const MilEntrance e = places->entrance[i];
    if (e.visited && MilOutdoors_WorldOf(e.x, e.y) == world) places->entrance[kept++] = e;
  }
  places->count = kept;
}

static bool Extent(int world, const MilWorldSeen *seen, Region *r) {
  int left, top, right, bottom;
  MilOutdoors_Bounds(world, &left, &top, &right, &bottom);
  *r = (Region){.left = right, .top = bottom, .right = -1, .bottom = -1};
  for (int y = top / kPart; y <= bottom / kPart; y++)
    for (int x = left / kPart; x <= right / kPart; x++) {
      if (!MilWorldMemory_Has(seen, x, y)) continue;
      if (x * kPart < r->left) r->left = x * kPart;
      if (y * kPart < r->top) r->top = y * kPart;
      if (x * kPart + kPart - 1 > r->right) r->right = x * kPart + kPart - 1;
      if (y * kPart + kPart - 1 > r->bottom) r->bottom = y * kPart + kPart - 1;
    }
  if (r->right < 0) return false;
  /* Some more around it, into which the picture fades. */
  enum { kRim = kPart / 2 };
  r->left = r->left - kRim < left ? left : r->left - kRim, r->top = r->top - kRim < top ? top : r->top - kRim;
  r->right = r->right + kRim > right ? right : r->right + kRim, r->bottom = r->bottom + kRim > bottom ? bottom : r->bottom + kRim;
  return true;
}

bool MilWorldPage_Known(int world) {
  MilWorldSeen seen;
  Region r;
  MilOutdoors_Seen(&seen);
  return Extent(world, &seen, &r);
}

/* How much of a point is known: all of a part that was seen, less and less in the parts next to it. */
static float Strength(const MilWorldSeen *seen, float x, float y) {
  const MilWorldPart part = MilWorldPicture_Part((int)x, (int)y);
  const float px = x / kPart - 0.5f, py = y / kPart - 0.5f;
  const int left = (int)floorf(px), top = (int)floorf(py);
  float sum = 0;
  for (int i = 0; i < 4; i++) {
    const int at_x = left + (i & 1), at_y = top + (i >> 1);
    /* At the edge of a part it stays as strong as it is inside. */
    const int in_x = at_x * kPart < part.left ? at_x + 1 : at_x * kPart > part.right ? at_x - 1 : at_x;
    const int in_y = at_y * kPart < part.top ? at_y + 1 : at_y * kPart > part.bottom ? at_y - 1 : at_y;
    if (!MilWorldMemory_Has(seen, in_x, in_y)) continue;
    sum += (i & 1 ? px - (float)left : 1 - px + (float)left) * (i >> 1 ? py - (float)top : 1 - py + (float)top);
  }
  const float rise = (sum - 0.2f) / 0.3f;
  return rise < 0 ? 0 : rise > 1 ? 1 : rise * rise * (3 - 2 * rise);
}

/* Drawing it takes a while, so the picture is kept until something about it changes. */
static const uint32_t *Picture(int world, const MilWorldSeen *seen, const Region *r, int width, int height) {
  /* The book and the second screen show it in different sizes. */
  enum { kSizes = 2 };
  typedef struct Kept { uint32_t *pixels; int world, width, height; uint32_t state; Region region; MilWorldSeen seen; } Kept;
  static Kept size[kSizes] = {{.world = -1}, {.world = -1}};
  static int last;
  const uint32_t state = MilWorldPicture_State();
  for (int i = 0; i < kSizes; i++) {
    const Kept *k = &size[i];
    if (k->pixels && k->world == world && k->state == state && k->width == width && k->height == height &&
        !memcmp(&k->region, r, sizeof(*r)) && !memcmp(&k->seen, seen, sizeof(*seen))) return last = i, k->pixels;
  }
  if (size[last].width != width || size[last].height != height) last = (last + 1) % kSizes;
  Kept *is = &size[last];
  const int across = r->right - r->left + 1, down = r->bottom - r->top + 1;
  uint32_t *full = malloc((size_t)across * kSquare * (size_t)down * kSquare * sizeof(*full));
  uint32_t *grown = realloc(is->pixels, (size_t)width * (size_t)height * sizeof(*grown));
  if (grown) is->pixels = grown;
  is->world = -1;
  if (full && grown) {
    MilWorldPicture_Draw(r->left, r->top, across, down, full);
    MilPaint_Resize(full, across * kSquare, across * kSquare, down * kSquare, grown, width, height);
    for (int y = 0; y < height; y++)
      for (int x = 0; x < width; x++) {
        const float alpha = Strength(seen, (float)r->left + ((float)x + 0.5f) * (float)across / (float)width,
                                     (float)r->top + ((float)y + 0.5f) * (float)down / (float)height);
        uint32_t *pixel = &grown[(size_t)y * (size_t)width + (size_t)x];
        *pixel = (*pixel & 0xFFFFFF) | (uint32_t)(alpha * 255 + 0.5f) << 24;
      }
    is->world = world, is->width = width, is->height = height, is->state = state, is->region = *r, is->seen = *seen;
  }
  free(full);
  return is->world == world ? is->pixels : NULL;
}

typedef struct Taken { float x, y, w, h; } Taken;

static bool Free(const Taken *taken, int count, const Taken *t) {
  for (int i = 0; i < count; i++)
    if (t->x < taken[i].x + taken[i].w && taken[i].x < t->x + t->w && t->y < taken[i].y + taken[i].h && taken[i].y < t->y + t->h)
      return false;
  return true;
}

/* A dot for each place and its name beside it, where there is room. The cursor tells the others. */
static void Names(MilPaint *p, const Places *places, const Region *r, const Taken *box, float cell, const MilPoint *here) {
  enum { kSize = 21, kHigh = 28, kDot = 7, kHere = 14 };
  static Taken taken[2 * kMilEntrancesMax + 1];
  float dot_x[kMilEntrancesMax], dot_y[kMilEntrancesMax];
  int count = 0;
  if (here) taken[count++] = (Taken){here->x - kHere, here->y - kHere, 2 * kHere, 2 * kHere};
  for (int i = 0; i < places->count; i++) {
    dot_x[i] = box->x + ((float)(places->entrance[i].x - r->left) + 0.5f) * cell;
    dot_y[i] = box->y + ((float)(places->entrance[i].y - r->top) + 0.5f) * cell;
    taken[count++] = (Taken){dot_x[i] - kDot, dot_y[i] - kDot, 2 * kDot, 2 * kDot};
  }
  for (int i = 0; i < places->count; i++) {
    const MilEntrance *e = &places->entrance[i];
    MilPaint_Spot(p, dot_x[i], dot_y[i], kDot + 2, 0xFF101418);
    MilPaint_Spot(p, dot_x[i], dot_y[i], kDot - 1, MilTheme_Text());
    if (!e->name || MilOutdoors_NamedNearby(places->entrance, i)) continue;
    const float w = MilPaint_TextWidth(p, kMilFace_Text, kSize, e->shown) + 14;
    const Taken spots[] = {
        {dot_x[i] - w / 2, dot_y[i] + kDot + 3, w, kHigh}, {dot_x[i] - w / 2, dot_y[i] - kDot - 3 - kHigh, w, kHigh},
        {dot_x[i] + kDot + 4, dot_y[i] - kHigh / 2, w, kHigh}, {dot_x[i] - kDot - 4 - w, dot_y[i] - kHigh / 2, w, kHigh}};
    for (int k = 0; k < 4; k++) {
      const Taken *t = &spots[k];
      if (t->x < box->x - 20 || t->x + t->w > box->x + box->w + 20 || t->y < box->y || t->y + t->h > box->y + box->h ||
          !Free(taken, count, t)) continue;
      MilPaint_Fill(p, t->x, t->y, t->w, t->h, 0xC0101418);
      MilPaint_Text(p, kMilFace_Text, kSize, t->x + t->w / 2, t->y + 1, kMilAlign_Center, MilTheme_Text(), e->shown);
      taken[count++] = *t;
      break;
    }
  }
}

/* The way to the cursor, worked out again only when one of its ends has moved. */
static void Way(MilPaint *p, const Region *r, const Taken *box, float cell, int from_x, int from_y, MilMapCursor *cursor) {
  enum { kLongest = 1024 };
  static uint8_t way[kLongest];
  static struct { int from_x, from_y, to_x, to_y, length; uint32_t state; } is = {.from_x = -1};
  const uint32_t state = MilWorldPicture_State();
  if (is.from_x != from_x || is.from_y != from_y || is.to_x != cursor->x || is.to_y != cursor->y || is.state != state) {
    is.from_x = from_x, is.from_y = from_y, is.to_x = cursor->x, is.to_y = cursor->y, is.state = state;
    is.length = MilOutdoors_Route(from_x, from_y, cursor->x, cursor->y, way, kLongest);
  }
  cursor->length = is.length;
  if (!MilWalk_Enabled()) return;
  for (int i = 0, x = from_x, y = from_y; i < is.length && i < kLongest; i++) {
    x += kMilOutdoorsStep[way[i]][0], y += kMilOutdoorsStep[way[i]][1];
    MilPaint_Spot(p, box->x + ((float)(x - r->left) + 0.5f) * cell, box->y + ((float)(y - r->top) + 0.5f) * cell,
                  fmaxf(cell * 0.16f, 2.5f), 0xFFFFFFFF);
  }
}

const char *MilWorldPage_Draw(MilFrame *f, int world, float x, float y, float w, float h, MilMapCursor *cursor) {
  enum { kMostCell = 28 };
  static Places places;
  MilPaint *p = &f->paint;
  MilWorldSeen seen;
  Region r;
  Visited(world, &places);
  MilOutdoors_Seen(&seen);
  cursor->marks = 0;
  cursor->length = -1;
  if (!Extent(world, &seen, &r)) return NULL;
  /* A place that a door led out of may lie where nothing has been seen. */
  int within = 0;
  for (int i = 0; i < places.count; i++) {
    const MilEntrance e = places.entrance[i];
    if (e.x >= r.left && e.x <= r.right && e.y >= r.top && e.y <= r.bottom) places.entrance[within++] = e;
  }
  places.count = within;
  const int across = r.right - r.left + 1, down = r.bottom - r.top + 1;
  /* The game shows its squares as wide as they are high on a television. */
  const float cell = fminf(fminf(w / (float)across, h / (float)down), kMostCell);
  const Taken box = {x + (w - cell * (float)across) / 2, y + (h - cell * (float)down) / 2, cell * (float)across, cell * (float)down};
  const int width = (int)(box.w * p->scale + 0.5f), height = (int)(box.h * p->scale + 0.5f);
  const uint32_t *picture = width > 0 && height > 0 ? Picture(world, &seen, &r, width, height) : NULL;
  if (picture) MilPaint_Sprite(p, picture, width, width, height, box.x, box.y, box.w, box.h, 1);
  const MilGameState *s = &f->state;
  const int here_x = s->out_x % kMostSide;
  cursor->here = s->outdoors && MilOutdoors_WorldOf(s->out_x, s->out_y) == world;
  if (cursor->pointing && cursor->here) Way(p, &r, &box, cell, here_x, s->out_y, cursor);
  const float px = box.x + ((float)(here_x - r.left) + 0.5f) * cell, py = box.y + ((float)(s->out_y - r.top) + 0.5f) * cell;
  Names(p, &places, &r, &box, cell, cursor->here ? &(MilPoint){px, py} : NULL);

  const char *what = NULL;
  for (int i = 0; i < places.count; i++) {
    const MilEntrance *e = &places.entrance[i];
    if (cursor->marks < kMilMapMarks)
      cursor->mark[cursor->marks].x = (uint8_t)e->x, cursor->mark[cursor->marks++].y = (uint8_t)e->y;
    if (e->x == cursor->x && e->y == cursor->y) what = e->name;
  }
  const MilJournalEntry *goal = g_mil_config.journal ? MilJournal_Current() : NULL;
  for (int i = 0; goal && i < goal->place_count; i++) {
    const MilJournalPlace *g = &goal->places[i];
    if (!g->outdoors || MilOutdoors_WorldOf(g->x, g->y) != world) continue;
    /* What is not on the page yet is at its edge, in that direction. */
    const int at_x = g->x < r.left ? r.left : g->x > r.right ? r.right : g->x, at_y = g->y < r.top ? r.top : g->y > r.bottom ? r.bottom : g->y;
    MilMap_QuestMark(p, box.x + ((float)(at_x - r.left) + 0.5f) * cell, box.y + ((float)(at_y - r.top) + 0.5f) * cell, 32, true);
    if (cursor->marks < kMilMapMarks)
      cursor->mark[cursor->marks].x = (uint8_t)at_x, cursor->mark[cursor->marks++].y = (uint8_t)at_y;
    if (at_x == cursor->x && at_y == cursor->y) what = goal->title;
  }
  cursor->left = r.left, cursor->top = r.top, cursor->right = r.right, cursor->bottom = r.bottom;
  if (cursor->here) {
    MilPaint_Disc(p, px, py, 13, 0xFF101418);
    MilPaint_Disc(p, px, py, 10, 0xFFFFFFFF);
    MilPaint_Disc(p, px, py, 6, 0xFF3C8CFF);
  }
  if (!cursor->pointing)
    cursor->x = cursor->here ? here_x : (r.left + r.right) / 2, cursor->y = cursor->here ? s->out_y : (r.top + r.bottom) / 2;
  cursor->draw_x = box.x + (float)(cursor->x - r.left) * cell, cursor->draw_y = box.y + (float)(cursor->y - r.top) * cell;
  cursor->draw_size = cell;
  return what;
}
