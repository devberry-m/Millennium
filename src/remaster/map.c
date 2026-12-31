#include "remaster/map.h"

#include <math.h>

#include "config/runtime_config.h"
#include "game/journal.h"

/* The map of a floor: squares the party has been on, with walls, doors and what stands there. */

static const int kStep[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
static const uint32_t kFloorInk = 0xFF22406B, kDarkInk = 0xFF16223A, kWallInk = 0xFFDCE6F4, kDoorInk = 0xFFFFA84C,
                      kUnknownInk = 0x60FFFFFF;

typedef struct Mark {
  MilIcon icon;
  const char *legend;
  uint32_t color;
} Mark;

static const Mark kMarks[kMilPlace_Count] = {
  [kMilPlace_Fusion] = {kMilIcon_Star, "Cathedral of Shadows", 0xFFC79BFF},
  [kMilPlace_Terminal] = {kMilIcon_Terminal, "Terminal", 0xFF5FE8E0},
  [kMilPlace_Messian] = {kMilIcon_Cross, "Messian Church", 0xFF7EB6FF},
  [kMilPlace_Gaian] = {kMilIcon_Torii, "Gaian Temple", 0xFFFF7A66},
  [kMilPlace_Garage] = {kMilIcon_Entrance, "Garage", 0xFFC8D4E6},
  [kMilPlace_Healer] = {kMilIcon_Heart, "Healer", 0xFFFF8AB6},
  [kMilPlace_StairsUp] = {kMilIcon_StairsUp, "Stairs up", 0xFFFFD84A},
  [kMilPlace_StairsDown] = {kMilIcon_StairsDown, "Stairs down", 0xFFFFD84A},
  [kMilPlace_Lift] = {kMilIcon_Lift, "Elevator", 0xFF9AD0FF},
  [kMilPlace_Exit] = {kMilIcon_Exit, "Exit", 0xFF7FE08A},
  [kMilPlace_Valhalla] = {kMilIcon_Exit, "To Valhalla", 0xFF7FE08A},
  [kMilPlace_Arcadia] = {kMilIcon_Exit, "To Arcadia", 0xFF7FE08A},
  [kMilPlace_Town] = {kMilIcon_Exit, "To town", 0xFF7FE08A},
  [kMilPlace_Factory] = {kMilIcon_Exit, "To the Factory", 0xFF7FE08A},
  [kMilPlace_Center] = {kMilIcon_Exit, "To the Center", 0xFF7FE08A},
  [kMilPlace_Weapons] = {kMilIcon_Sword, "Weapon shop", 0xFFEBC76E},
  [kMilPlace_Armor] = {kMilIcon_Shield, "Armor shop", 0xFFEBC76E},
  [kMilPlace_Junk] = {kMilIcon_Bottle, "Junk shop", 0xFFEBC76E},
  [kMilPlace_Bar] = {kMilIcon_Mug, "Bar", 0xFFE0AC6C},
  [kMilPlace_Casino] = {kMilIcon_Gem, "Casino", 0xFFFFD84A},
  [kMilPlace_Virtual] = {kMilIcon_Terminal, "Virtual Battler", 0xFF7FE08A},
  [kMilPlace_Fortune] = {kMilIcon_Star, "Fortune teller", 0xFFFFD84A},
  [kMilPlace_Appraiser] = {kMilIcon_Gem, "Appraiser", 0xFFEBC76E},
  [kMilPlace_Rags] = {kMilIcon_Gem, "Rag's", 0xFF7FE0C8},
  [kMilPlace_Training] = {kMilIcon_Person, "Training", 0xFFC8D4E6},
  [kMilPlace_BioLab] = {kMilIcon_Bottle, "Bio lab", 0xFF7FE08A},
  [kMilPlace_Arsenal] = {kMilIcon_Sword, "Arsenal", 0xFFC8D4E6},
  [kMilPlace_Control] = {kMilIcon_Entrance, "Control room", 0xFFC8D4E6},
  [kMilPlace_Disco] = {kMilIcon_Cup, "Disco", 0xFFFF8AB6},
  [kMilPlace_Gym] = {kMilIcon_Person, "Gym", 0xFFC8D4E6},
  [kMilPlace_Cashier] = {kMilIcon_Gem, "Cashier", 0xFFFFD84A},
  [kMilPlace_Keno] = {kMilIcon_Gem, "Keno", 0xFF9AD0FF},
  [kMilPlace_Baccarat] = {kMilIcon_Gem, "Baccarat", 0xFFFF7668},
  [kMilPlace_Slots] = {kMilIcon_Gem, "Slot machines", 0xFF7FE08A},
  [kMilPlace_CodeBreaker] = {kMilIcon_Gem, "Code Breaker", 0xFFC79BFF},
  [kMilPlace_BigSmall] = {kMilIcon_Gem, "Big & Small", 0xFFFF8AB6},
  [kMilPlace_Drugs] = {kMilIcon_Bottle, "Druggist", 0xFF9FE88D},
  [kMilPlace_Turner] = {kMilIcon_Turner, "Spinning floor", 0xFFFF7668},
  [kMilPlace_Hole] = {kMilIcon_Hole, "Pit", 0xFFFF7668},
  [kMilPlace_Warp] = {kMilIcon_Warp, "Warp", 0xFFC79BFF},
  [kMilPlace_Hurts] = {kMilIcon_Hurts, "Damage floor", 0xFFFF7668},
  [kMilPlace_Belt] = {kMilIcon_Arrow, "Conveyor belt", 0xFF9AD0FF},
};

const char *MilMap_Legend(MilPlaceKind kind) {
  return kind > kMilPlace_None && kind < kMilPlace_Count ? kMarks[kind].legend : NULL;
}

static bool Known(int area, int x, int y) {
  return MilPlaces_Visited(x, y) && MilPlaces_SameFloor(area, MilPlaces_Area(x, y));
}

/* The next square on from a known one, through an opening or a door the player can see. */
static bool Unexplored(int area, int x, int y) {
  if (MilPlaces_Visited(x, y) || !MilPlaces_Used(x, y) || !MilPlaces_SameFloor(area, MilPlaces_Area(x, y))) return false;
  for (int d = 0; d < 4; d++) {
    const int nx = x + kStep[d][0], ny = y + kStep[d][1];
    if (!Known(area, nx, ny)) continue;
    const MilWall wall = MilPlaces_SideKnown(nx, ny, (d + 2) % 4);
    if (wall == kMilWall_Open || wall == kMilWall_Door) return true;
  }
  return false;
}

bool MilMap_MoreToSee(int area) {
  int left, top, right, bottom;
  if (!MilPlaces_Bounds(area, &left, &top, &right, &bottom)) return false;
  for (int y = top; y <= bottom; y++)
    for (int x = left; x <= right; x++)
      if (Unexplored(area, x, y)) return true;
  return false;
}

void MilMap_UnexploredMark(MilPaint *p, float x, float y, float size) {
  MilPaint_Spot(p, x, y, size * 0.2f, kUnknownInk);
}

static void DrawSide(MilPaint *p, float x, float y, float cell, int d, MilWall wall) {
  const float line = fmaxf(cell / 11, 1.6f);
  const bool flat = d == 0 || d == 2;
  const float sx = d == 1 ? x + cell - line : x, sy = d == 2 ? y + cell - line : y;
  const float w = flat ? cell : line, h = flat ? line : cell;
  if (wall == kMilWall_Open) return;
  if (wall == kMilWall_OneWay) {
    for (int i = 0; i < 3; i++) {
      const float at = cell * (0.08f + 0.33f * (float)i);
      MilPaint_Fill(p, flat ? sx + at : sx, flat ? sy : sy + at, flat ? cell * 0.18f : line, flat ? line : cell * 0.18f,
                    0xFF9FE88D);
    }
    return;
  }
  MilPaint_Fill(p, sx, sy, w, h, kWallInk);
  if (wall != kMilWall_Door) return;
  if (flat) MilPaint_Fill(p, sx + cell * 0.28f, sy - line * 0.6f, cell * 0.44f, line * 2.2f, kDoorInk);
  else MilPaint_Fill(p, sx - line * 0.6f, sy + cell * 0.28f, line * 2.2f, cell * 0.44f, kDoorInk);
}

void MilMap_Mark(MilPaint *p, MilPlaceKind kind, float x, float y, float size, bool faded, int toward) {
  const Mark *mark = &kMarks[kind];
  const uint32_t ink = faded ? (mark->color & 0xFFFFFF) | 0x90000000 : mark->color;
  if (kind == kMilPlace_Belt) MilIcon_DrawTurned(p, mark->icon, x, y, size * 0.7f, ink, toward);
  else MilIcon_Draw(p, mark->icon, x, y, size, ink);
}

void MilMap_QuestMark(MilPaint *p, float x, float y, float size, bool sign) {
  const float thick = fmaxf(floorf(size * p->scale / 11 + 0.15f), 1) / p->scale, half = size / 2, arm = size * 0.28f;
  for (int i = 0; i < 4; i++) {
    const float cx = i & 1 ? x + half : x - half, cy = i & 2 ? y + half : y - half;
    MilPaint_Fill(p, i & 1 ? cx - arm : cx, i & 2 ? cy - thick : cy, arm, thick, MilTheme_Gold());
    MilPaint_Fill(p, i & 1 ? cx - thick : cx, i & 2 ? cy - arm : cy, thick, arm, MilTheme_Gold());
  }
  if (sign) MilIcon_Draw(p, kMilIcon_Quest, x, y, size * 0.75f, MilTheme_Gold());
}

/* Whether the goal of the moment is on this square. */
static bool GoalAt(const MilJournalEntry *goal, int x, int y) {
  for (int i = 0; goal && i < goal->place_count; i++)
    if (!goal->places[i].outdoors && goal->places[i].x == x && goal->places[i].y == y) return true;
  return false;
}

void MilMap_DrawFloor(MilPaint *p, const MilMapView *v) {
  const MilJournalEntry *goal = g_mil_config.journal ? MilJournal_Current() : NULL;
  const float across = v->w / v->cell / 2, down = v->h / v->cell / 2;
  const int first_x = (int)floorf(v->center_x - across) - 1, last_x = (int)ceilf(v->center_x + across) + 1;
  const int first_y = (int)floorf(v->center_y - down) - 1, last_y = (int)ceilf(v->center_y + down) + 1;
  const float ox = v->x + v->w / 2 - v->center_x * v->cell, oy = v->y + v->h / 2 - v->center_y * v->cell;
  for (int pass = 0; pass < 2; pass++) /* the ground first: doors reach over into the next square */
    for (int y = first_y; y <= last_y; y++)
      for (int x = first_x; x <= last_x; x++) {
        const float cx = ox + (float)x * v->cell, cy = oy + (float)y * v->cell, mx = cx + v->cell / 2, my = cy + v->cell / 2;
        if (cx < v->x - 0.5f || cy < v->y - 0.5f || cx + v->cell > v->x + v->w + 0.5f || cy + v->cell > v->y + v->h + 0.5f)
          continue;
        const bool known = Known(v->area, x, y);
        if (!pass) {
          if (known) MilPaint_Fill(p, cx, cy, v->cell + 0.5f, v->cell + 0.5f, MilPlaces_Dark(x, y) ? kDarkInk : kFloorInk);
          else if (Unexplored(v->area, x, y)) MilPaint_Spot(p, mx, my, v->cell * 0.12f, kUnknownInk);
          continue;
        }
        for (int d = 0; known && d < 4; d++) DrawSide(p, cx, cy, v->cell, d, MilPlaces_SideKnown(x, y, d));
        bool faded;
        int toward;
        if (!MilPlaces_SameFloor(v->area, MilPlaces_Area(x, y))) continue;
        const bool here = v->here_x == x && v->here_y == y;
        const MilPlaceKind kind = here ? kMilPlace_None : MilPlaces_At(x, y, &faded, &toward);
        if (kind != kMilPlace_None) MilMap_Mark(p, kind, mx, my, v->cell * 0.86f, faded, toward);
        if (GoalAt(goal, x, y)) MilMap_QuestMark(p, mx, my, v->cell, kind == kMilPlace_None && !here);
      }
  for (int i = 0; i < v->route_length; i++)
    MilPaint_Spot(p, ox + ((float)v->route[i] + 0.5f) * v->cell, oy + ((float)v->route_y[i] + 0.5f) * v->cell,
                  v->cell * 0.13f, MilTheme_Gold());
  if (v->here_x < 0) return;
  const float mx = ox + ((float)v->here_x + 0.5f) * v->cell, my = oy + ((float)v->here_y + 0.5f) * v->cell;
  if (mx > v->x && my > v->y && mx < v->x + v->w && my < v->y + v->h)
    MilIcon_DrawTurned(p, kMilIcon_Arrow, mx, my, v->cell * 0.9f, 0xFFFFEF00, v->facing);
}

bool MilMap_KnownBounds(int area, int *left, int *top, int *right, int *bottom) {
  int l, t, r, b;
  *left = *top = 999, *right = *bottom = -1;
  if (!MilPlaces_Bounds(area, &l, &t, &r, &b)) return false;
  for (int j = t; j <= b; j++)
    for (int i = l; i <= r; i++) {
      if (!Known(area, i, j)) continue;
      if (i < *left) *left = i;
      if (i > *right) *right = i;
      if (j < *top) *top = j;
      if (j > *bottom) *bottom = j;
    }
  return *right >= 0;
}

bool MilMap_SquareAt(const MilMapView *v, float x, float y, int *square_x, int *square_y) {
  if (v->cell <= 0 || x < v->x || y < v->y || x >= v->x + v->w || y >= v->y + v->h) return false;
  *square_x = (int)floorf((x - v->x - v->w / 2) / v->cell + v->center_x);
  *square_y = (int)floorf((y - v->y - v->h / 2) / v->cell + v->center_y);
  return true;
}

/* As the original's automap has it: the way the party looks is lit. */
static void Compass(MilPaint *p, float x, float y, int facing) {
  enum { kAcross = 64 };
  static const char *const kLetters[] = {"N", "E", "S", "W"};
  const float d = MilPaint_Dot(p, 1), mid = kAcross / 2.0f;
  MilPaint_Fill(p, x, y, kAcross, kAcross, 0xD0000000);
  for (int i = 0; i < 4; i++) {
    MilPaint_Fill(p, i & 1 ? x + kAcross - 4 * d : x, i & 2 ? y + kAcross - d : y, 4 * d, d, 0xFF087B00);
    MilPaint_Fill(p, i & 1 ? x + kAcross - d : x, i & 2 ? y + kAcross - 4 * d : y, d, 4 * d, 0xFF087B00);
    const float lx = x + mid + (i == 1 ? 21 : i == 3 ? -21 : 0), ly = y + mid + (i == 0 ? -21 : i == 2 ? 21 : 0);
    MilPaint_Text(p, kMilFace_Strong, 18, lx, ly - 12, kMilAlign_Center, i == facing ? 0xFFFF6B00 : 0xFF3973C6, kLetters[i]);
  }
  MilIcon_DrawTurned(p, kMilIcon_Arrow, x + mid, y + mid, 20, 0xFFBDE7E7, facing);
}

/* A few squares around the party, in the corner of the view. */
void MilUi_Minimap(MilFrame *f) {
  enum { kSize = 272, kAcross = 11, kEdge = 9 };
  const MilGameState *s = &f->state;
  if (g_mil_config.area_map != kMilAreaMap_Corner || !s->exploring || s->outdoors || f->page->lines || !MilPlaces_Visited(s->x, s->y)) return;
  MilPaint *p = &f->paint;
  const float x = f->view_x + f->view_w - f->margin - kSize, y = f->margin, inner = kSize - 2 * kEdge;
  MilUi_Box(p, kMilBox_Plate, x, y, kSize, kSize, MilTheme_Edge());
  MilUi_MapScreen(p, x + kEdge - 3, y + kEdge - 3, inner + 6, inner + 6);
  const MilMapView view = {.area = MilPlaces_Area(s->x, s->y), .x = x + kEdge, .y = y + kEdge, .w = inner, .h = inner,
                           .cell = inner / kAcross, .center_x = (float)s->x + 0.5f, .center_y = (float)s->y + 0.5f,
                           .here_x = s->x, .here_y = s->y, .facing = s->facing};
  MilMap_DrawFloor(p, &view);
  Compass(p, x + kSize - kEdge - 66, y + kEdge + 2, s->facing);
}
