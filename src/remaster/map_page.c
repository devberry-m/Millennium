#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/journal.h"
#include "game/outdoors.h"
#include "patches/auto_walk.h"
#include "remaster/book.h"
#include "remaster/map.h"
#include "remaster/pages.h"
#include "ui/controls.h"

/* The map of any floor the party has been on, with a cursor to ask what is where and to walk there. */

enum { kPad = kMilPagePad, kRow = kMilPageRow, kMostFloors = 256, kLongest = 1024 };
enum { kWorlds = 0x100000 /* a map outdoors in the list of the floors, and its number */ };
static const int kStep[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

static struct {
  MilMapCursor at;
  bool world;     /* it is a map outdoors */
  bool work_out;  /* the way, though neither the party nor the cursor has moved: the map may have */
  int floors, floor[kMostFloors];
} s_map;

void MilMapPage_Open(void) {
  s_map.at.pointing = false;
  s_map.at.right = -1, s_map.at.left = 0;
  s_map.floors = 0;
  for (int i = 0; i < kMilWorlds; i++)
    if (MilWorldPage_Known(i)) s_map.floor[s_map.floors++] = kWorlds + i;
  s_map.floors += MilPlaces_Known(s_map.floor + s_map.floors, kMostFloors - s_map.floors);
}

static bool Same(int floor, int other) {
  return floor == other || (floor < kWorlds && other < kWorlds && MilPlaces_SameFloor(floor, other));
}

/* The next mark in reading order, or the one before. */
static void Jump(int by) {
  int best = -1, wrap = -1;
  const int here = (s_map.at.y << 8 | s_map.at.x) * by;
  for (int i = 0; i < s_map.at.marks; i++) {
    const int at = (s_map.at.mark[i].y << 8 | s_map.at.mark[i].x) * by;
    if (at > here && (best < 0 || at < (s_map.at.mark[best].y << 8 | s_map.at.mark[best].x) * by)) best = i;
    if (wrap < 0 || at < (s_map.at.mark[wrap].y << 8 | s_map.at.mark[wrap].x) * by) wrap = i;
  }
  if (best < 0) best = wrap;
  if (best >= 0) s_map.at.x = s_map.at.mark[best].x, s_map.at.y = s_map.at.mark[best].y;
}

void MilMapPage_Point(void) { s_map.at.pointing = s_map.work_out = s_map.at.right >= s_map.at.left; }

int MilMapPage_Spot(void) { return s_map.at.pointing ? (s_map.at.y & 0xFFFF) << 8 | (s_map.at.x & 0xFF) : -1; }

bool MilMapPage_Press(MilKey key) {
  if (!s_map.at.pointing) return false;
  switch (key) {
    case kMilKey_Up: s_map.at.y--; break;
    case kMilKey_Down: s_map.at.y++; break;
    case kMilKey_Left: s_map.at.x--; break;
    case kMilKey_Right: s_map.at.x++; break;
    case kMilKey_Previous: Jump(-1); break;
    case kMilKey_Next: Jump(1); break;
    case kMilKey_Choose:
      if (MilWalk_Enabled() && s_map.at.here && MilWalk_Start(s_map.at.x, s_map.at.y)) s_map.at.pointing = false, MilBook_Close();
      break;
    default: s_map.at.pointing = false; break;
  }
  if (s_map.at.x < s_map.at.left) s_map.at.x = s_map.at.left;
  if (s_map.at.x > s_map.at.right) s_map.at.x = s_map.at.right;
  if (s_map.at.y < s_map.at.top) s_map.at.y = s_map.at.top;
  if (s_map.at.y > s_map.at.bottom) s_map.at.y = s_map.at.bottom;
  return true;
}

void MilMap_DrawLegend(MilPaint *p, int area, float x, float y, float bottom) {
  bool there[kMilPlace_Count] = {false};
  int left, top, right, low;
  if (!MilPlaces_Bounds(area, &left, &top, &right, &low)) return;
  for (int j = top; j <= low; j++)
    for (int i = left; i <= right; i++) {
      bool faded;
      int toward;
      if (MilPlaces_SameFloor(MilPlaces_Area(i, j), area)) there[MilPlaces_At(i, j, &faded, &toward)] = true;
    }
  const MilJournalEntry *goal = g_mil_config.journal ? MilJournal_Current() : NULL;
  for (int i = 0; goal && i < goal->place_count; i++) {
    if (goal->places[i].outdoors || !MilPlaces_SameFloor(MilPlaces_Area(goal->places[i].x, goal->places[i].y), area)) continue;
    MilMap_QuestMark(p, x + 14, y + 17, 28, true);
    MilPaint_Text(p, kMilFace_Text, 25, x + 40, y + 2, kMilAlign_Left, MilTheme_Text(), "Your quest");
    y += 36;
    break;
  }
  for (MilPlaceKind kind = kMilPlace_None + 1; kind < kMilPlace_Count && y < bottom; kind++) {
    if (!there[kind]) continue;
    MilMap_Mark(p, kind, x + 14, y + 17, 28, false, 1);
    MilPaint_Text(p, kMilFace_Text, 25, x + 40, y + 2, kMilAlign_Left, MilTheme_Text(), MilMap_Legend(kind));
    y += 36;
  }
  if (y >= bottom || !MilMap_MoreToSee(area)) return;
  MilMap_UnexploredMark(p, x + 14, y + 17, 28);
  MilPaint_Text(p, kMilFace_Text, 25, x + 40, y + 2, kMilAlign_Left, MilTheme_Text(), "Not explored yet");
}

static void Cursor(MilPaint *p, float x, float y, float size) {
  const float least = fmaxf(size, 18), thick = 3;
  x += (size - least) / 2, y += (size - least) / 2;
  MilPaint_Fill(p, x - thick, y - thick, least + 2 * thick, thick, 0xFFFFFFFF);
  MilPaint_Fill(p, x - thick, y + least, least + 2 * thick, thick, 0xFFFFFFFF);
  MilPaint_Fill(p, x - thick, y, thick, least, 0xFFFFFFFF);
  MilPaint_Fill(p, x + least, y, thick, least, 0xFFFFFFFF);
}

static void Line(MilPaint *p, float x, float bottom, float w, const char *what, const char *text, uint32_t ink) {
  enum { kHeight = 56 };
  const float y = bottom - kHeight;
  MilUi_Box(p, kMilBox_Window, x, y, w, kHeight, MilTheme_Edge());
  MilPages_Tell("%s%s%s", what ? what : "", what ? ", " : "", text);
  const float used = MilPaint_TextWidth(p, kMilFace_Text, 27, text);
  MilPaint_Text(p, kMilFace_Text, 27, x + w - 20, y + 11, kMilAlign_Right,
                ink, text);
  if (what) MilPaint_TextFit(p, kMilFace_Strong, 29, x + 20, y + 9, w - used - 70, kMilAlign_Left, MilTheme_Text(),
                             MilUi_WithSides(what));
}

/* What is under the cursor, and how far it is; `length` is that of the way, or -1. */
static void Info(MilPaint *p, float x, float bottom, float w, const char *what, int length) {
  char text[96];
  if (!s_map.at.here) snprintf(text, sizeof(text), "%s", s_map.world ? "You are not there" : "You are not on this floor");
  else if (length < 0) snprintf(text, sizeof(text), "%s", s_map.world || MilPlaces_Visited(s_map.at.x, s_map.at.y) ? "No known route" : "Not explored yet");
  else if (length == 0) snprintf(text, sizeof(text), "You are here");
  else if (!MilWalk_Enabled()) snprintf(text, sizeof(text), "%d step%s away", length, length == 1 ? "" : "s");
  else snprintf(text, sizeof(text), "%d step%s  \xC2\xB7  %s: go there", length, length == 1 ? "" : "s",
                MilControls_OnPage(kMilAction_Confirm));
  Line(p, x, bottom, w, what, text, s_map.at.here && length > 0 ? MilTheme_Good() : MilTheme_Dim());
}

/* All floors, place by place. Returns the chosen one and where the list ended. */
static int Floors(MilPaint *p, int here, float x, float *y, float w) {
  enum { kShown = 9 };
  int *row = MilPages_Row(kMilTab_Map);
  for (int i = 0; i < s_map.floors && *row < 0; i++)
    if (Same(s_map.floor[i], here)) *row = i;
  const int first = MilPages_Scroll(kMilTab_Map, s_map.floors, kShown);
  for (int i = first; i < s_map.floors && i < first + kShown; i++, *y += kRow) {
    char label[16];
    int left, top, right, bottom;
    const bool world = s_map.floor[i] >= kWorlds, there = Same(s_map.floor[i], here), chosen = i == *row;
    if (world) MilOutdoors_Bounds(s_map.floor[i] - kWorlds, &left, &top, &right, &bottom);
    const char *name = world ? MilOutdoors_World(left, top) : MilPlaces_Shown(s_map.floor[i]);
    const char *told = world ? name : MilPlaces_Name(s_map.floor[i]); /* the voice is English */
    const uint32_t ink = there ? MilTheme_Gold() : MilTheme_Text();
    if (world) snprintf(label, sizeof(label), "Map");
    else MilPlaces_FloorLabel(s_map.floor[i], label, sizeof(label));
    if (chosen) {
      MilPages_Bar(p, x + kPad, *y, w - 2 * kPad, kRow - 4);
      MilPages_Tell("%s, %s%s", told ? told : "", label, there ? ", you are here" : "");
    }
    MilPaint_Text(p, kMilFace_Text, 26, x + w - kPad, *y + 5, kMilAlign_Right, MilTheme_RowInk(chosen, MilTheme_Dim()), label);
    MilPaint_TextFit(p, kMilFace_Text, 28, x + kPad, *y + 3, w - 2 * kPad - 64, kMilAlign_Left, ink, name ? name : "?");
  }
  return s_map.floor[*row];
}

void MilMapPage_Draw(MilFrame *f, float x, float y, float w, float h) {
  enum { kSide = 400 };
  MilPaint *p = &f->paint;
  const MilGameState *s = &f->state;
  const int here = s->outdoors ? kWorlds + MilOutdoors_WorldOf(s->out_x, s->out_y) : MilPlaces_Area(s->x, s->y);
  MilUi_Box(p, kMilBox_Inset, x, y, kSide, h, MilTheme_Edge());
  MilUi_Box(p, kMilBox_Inset, x + kSide + 16, y, w - kSide - 16, h, MilTheme_Edge());
  if (!s_map.floors) {
    MilPages_Empty(p, x, y, kSide, "No place to show yet.");
    return;
  }
  float line = y + 20;
  const int area = Floors(p, here, x, &line, kSide);
  char keys[80];
  if (s_map.at.pointing) snprintf(keys, sizeof(keys), "%s: next marker   %s: back", MilControls_Turning(),
                                  MilControls_OnPage(kMilAction_Cancel));
  else snprintf(keys, sizeof(keys), "%s: choose a spot", MilControls_OnPage(kMilAction_Confirm));
  MilPaint_Text(p, kMilFace_Text, 22, x + kPad, y + h - 40, kMilAlign_Left, MilTheme_Dim(), keys);
  if (area < kWorlds) MilMap_DrawLegend(p, area, x + kPad, line + 24, y + h - 80);

  /* What is known of it, with the squares around that. The line below tells about the cursor. */
  const float mx = x + kSide + 16 + 12, my = y + 12, mw = w - kSide - 16 - 24, mh = h - 24 - 64;
  s_map.world = area >= kWorlds;
  if (s_map.world) {
    const char *what = MilWorldPage_Draw(f, area - kWorlds, mx, my, mw, mh, &s_map.at);
    if (!s_map.at.pointing) return;
    Cursor(p, s_map.at.draw_x, s_map.at.draw_y, s_map.at.draw_size);
    Info(p, mx, y + h - 8, mw, what, s_map.at.length);
    return;
  }
  int left, top, right, bottom, l = 999, t = 999, r = -1, b = -1;
  if (!MilPlaces_Bounds(area, &left, &top, &right, &bottom)) return;
  s_map.at.marks = 0;
  for (int j = top; j <= bottom; j++)
    for (int i = left; i <= right; i++) {
      if (!MilPlaces_SameFloor(MilPlaces_Area(i, j), area)) continue;
      bool faded;
      int toward;
      const MilPlaceKind kind = MilPlaces_At(i, j, &faded, &toward);
      if (kind != kMilPlace_None && kind != kMilPlace_Belt && kind != kMilPlace_Hurts && s_map.at.marks < kMilMapMarks)
        s_map.at.mark[s_map.at.marks].x = (uint8_t)i, s_map.at.mark[s_map.at.marks++].y = (uint8_t)j;
      if (MilPlaces_Visited(i, j)) l = i < l ? i : l, r = i > r ? i : r, t = j < t ? j : t, b = j > b ? j : b;
    }
  if (r < 0) return;
  const float cell = fminf(fminf(mw / (float)(r - l + 3), mh / (float)(b - t + 3)), 60);
  const bool on = MilPlaces_SameFloor(here, area) && MilPlaces_Visited(s->x, s->y);
  MilMapView view = {.area = area, .x = mx, .y = my, .w = mw, .h = mh, .cell = cell,
                     .center_x = (float)(l + r + 1) / 2, .center_y = (float)(t + b + 1) / 2,
                     .here_x = on ? s->x : -1, .here_y = s->y, .facing = s->facing};
  s_map.at.left = l > 0 ? l - 1 : 0, s_map.at.right = r + 1 < kMilMapWidth ? r + 1 : r;
  s_map.at.top = t > 0 ? t - 1 : 0, s_map.at.bottom = b + 1 < kMilMapHeight ? b + 1 : b, s_map.at.here = on;
  if (!s_map.at.pointing) {
    s_map.at.x = on ? s->x : (l + r) / 2, s_map.at.y = on ? s->y : (t + b) / 2;
    MilMap_DrawFloor(p, &view);
    return;
  }
  static uint8_t way[kLongest], way_x[kLongest], way_y[kLongest];
  static int from_x, from_y, to_x = -1, to_y, length;
  if (on && (s_map.work_out || from_x != s->x || from_y != s->y || to_x != s_map.at.x || to_y != s_map.at.y)) {
    s_map.work_out = false;
    from_x = s->x, from_y = s->y, to_x = s_map.at.x, to_y = s_map.at.y;
    length = MilPlaces_Route(from_x, from_y, to_x, to_y, way, kLongest);
    for (int i = 0, at_x = from_x, at_y = from_y; i < length && i < kLongest; i++) {
      at_x += kStep[way[i]][0], at_y += kStep[way[i]][1];
      way_x[i] = (uint8_t)at_x, way_y[i] = (uint8_t)at_y;
    }
  }
  if (on && length > 0 && MilWalk_Enabled())
    view.route = way_x, view.route_y = way_y, view.route_length = length < kLongest ? length : kLongest;
  MilMap_DrawFloor(p, &view);
  Cursor(p, mx + mw / 2 + ((float)s_map.at.x - view.center_x) * cell, my + mh / 2 + ((float)s_map.at.y - view.center_y) * cell, cell);
  bool faded;
  int toward;
  const char *what = MilPlaces_SameFloor(MilPlaces_Area(s_map.at.x, s_map.at.y), area)
      ? MilMap_Legend(MilPlaces_At(s_map.at.x, s_map.at.y, &faded, &toward)) : NULL;
  const MilJournalEntry *goal = g_mil_config.journal ? MilJournal_Current() : NULL;
  for (int i = 0; goal && i < goal->place_count; i++)
    if (!goal->places[i].outdoors && goal->places[i].x == s_map.at.x && goal->places[i].y == s_map.at.y) what = goal->title;
  Info(p, mx, y + h - 8, mw, what, length);
}
