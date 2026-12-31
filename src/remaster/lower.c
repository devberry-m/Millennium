#include "remaster/lower.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/battle.h"
#include "game/outdoors.h"
#include "patches/auto_walk.h"
#include "remaster/book.h"
#include "remaster/map.h"
#include "remaster/pages.h"
#include "remaster/remaster.h"
#include "ui/script.h"
#include "ui/second_window.h"
#include "ui/settings_menu.h"
#include "ui/sounds.h"

/* In units. A handheld is held closer than a monitor stands, but its lower screen is small: letters are half as large
 * again as on the upper one. There is always room for this much. */
enum { kWidth = 827, kHeight = 720, kPad = 14, kGap = 10, kSide = 236, kBar = 58, kMostAreas = 64 };

/* Page: something is chosen on the upper screen, which only needs buttons for yes and no here. */
typedef enum Mode { kMode_Title, kMode_Walk, kMode_Battle, kMode_Page, kMode_Menu, kMode_List } Mode;
typedef enum Own { kOwn_Heal, kOwn_Database, kOwn_Maps, kOwn_Settings } Own;

/* What the picture was drawn from, as far as a change has to show at once. */
typedef struct Key {
  int mode, page[10], state[6];
  MilRuntimeConfig config;
} Key;

static struct {
  MilFrame frame;
  MilPage page; /* of the frame, for the game's next one can come before the picture is drawn */
  MilNames names;
  unsigned version; /* of the script that its texts are from */
  bool there, idle, stale; /* there: a frame to draw from */
  Mode mode;
  int waited, age;
  Key key;
  uint32_t *pixels;
  int width, height;
  unsigned drawn;
  float units_x, units_y; /* the frame is replaced before the picture is */
  MilTapArea area[kMostAreas];
  int areas;
  MilMapView map; /* w is 0 where none is shown */
  bool outdoors;  /* it is the map outdoors, with these squares: */
  MilMapCursor world;
} s_low;

bool MilLower_IsOn(void) { return g_mil_config.second_screen && MilSecond_IsThere(); }

/* ---- When to draw ---- */

static Mode ModeOf(MilFrame *f, bool ready) {
  float w, h;
  if (!ready) return kMode_Title;
  if (MilUi_OpenList(f, &w, &h)) return kMode_List;
  if (!f->plain || f->page->cursor_member >= 0 || f->page->cursor_upper >= 0) return kMode_Page;
  if (f->page->buttons) return kMode_Menu;
  return MilBattle_On() ? kMode_Battle : kMode_Walk;
}

void MilLower_Forget(void) {
  s_low.there = s_low.idle = s_low.stale = false;
  s_low.mode = kMode_Title, s_low.waited = s_low.age = 0;
  s_low.areas = 0, s_low.map.w = 0;
  memset(&s_low.key, 0, sizeof(s_low.key));
}

void MilLower_Update(const MilFrame *f, bool ready, bool idle) {
  enum { kSettle = 8, kOften = 10 };
  const MilPage *page = f->page;
  if (!MilLower_IsOn()) {
    MilLower_Forget();
    return;
  }
  MilTap_See(page);
  s_low.idle = idle;
  /* Between two pages the last picture stays. */
  if (s_low.there && page->screen == kMilScreen_None) return;
  MilFrame next = *f;
  const Mode mode = ModeOf(&next, ready);
  /* A menu often goes only to make room for the next one. */
  if (s_low.there && mode < s_low.mode && ++s_low.waited < kSettle) return;
  s_low.waited = 0, s_low.mode = mode, s_low.there = true;
  s_low.frame = next;
  MilPage_Copy(&s_low.page, &s_low.names, page);
  s_low.frame.page = &s_low.page;
  s_low.version = MilScript_Version();
  static Key key;
  key = (Key){.mode = (int)mode,
              .page = {page->lines, page->buttons, page->chosen, page->cursor_line, page->cursor_first,
                       page->cursor_last, page->cursor_member, page->cursor_upper, page->asks ? page->answer : -1,
                       page->waiting | page->more_above << 1 | page->more_below << 2},
              .state = {f->state.outdoors ? f->state.out_x : f->state.x, f->state.outdoors ? f->state.out_y : f->state.y,
                        f->state.facing, f->state.outdoors, f->state.moon, f->state.alignment},
              .config = g_mil_config};
  if (++s_low.age < kOften && !memcmp(&key, &s_low.key, sizeof(key))) return;
  s_low.key = key, s_low.age = 0, s_low.stale = true;
}

/* ---- Parts ---- */

static void Add(float x, float y, float w, float h, MilTapKind kind, int index) {
  if (s_low.areas < kMostAreas)
    s_low.area[s_low.areas++] = (MilTapArea){x, y, w, h, {kind, index, -1, -1}, true};
}

static void Knob(MilPaint *p, float x, float w, const char *name, MilTapKind kind, int index) {
  const float h = kBar - 4, y = p->height - kPad - h;
  MilUi_Box(p, kMilBox_Button, x, y, w, h, MilTheme_Edge());
  MilPaint_TextFit(p, kMilFace_Strong, 28, x + w / 2, y + 10, w - 16, kMilAlign_Center, MilTheme_Text(),
                      name);
  Add(x, y, w, h, kind, index);
}

/* What has a key or a button of its own otherwise. */
static void Bar(MilPaint *p) {
  const struct { bool offered; const char *name; MilTapKind kind; int index; } keys[] = {
    {true, "Menu", kMilTap_Press, kMilPress_A},
    {g_mil_config.quick_heal, "Heal", kMilTap_Own, kOwn_Heal},
    {true, "Database", kMilTap_Own, kOwn_Database},
    {g_mil_config.area_map, "Maps", kMilTap_Own, kOwn_Maps},
    {true, "Settings", kMilTap_Own, kOwn_Settings}};
  enum { kKeys = sizeof(keys) / sizeof(*keys) };
  int count = 0;
  for (int i = 0; i < kKeys; i++) count += keys[i].offered;
  const float w = (p->width - 2 * kPad - (float)(count - 1) * kGap) / (float)count;
  for (int i = 0, k = 0; i < kKeys; i++)
    if (keys[i].offered) Knob(p, kPad + (float)k++ * (w + kGap), w, keys[i].name, keys[i].kind, keys[i].index);
}

/* All of what is known of the floor if it fits, or else what lies around the party. */
static void Fit(MilMapView *v) {
  enum { kLeast = 26, kMost = 58, kNear = 40 };
  int left, top, right, bottom;
  v->cell = kNear, v->center_x = (float)v->here_x + 0.5f, v->center_y = (float)v->here_y + 0.5f;
  if (!MilMap_KnownBounds(v->area, &left, &top, &right, &bottom)) return;
  const float cell = fminf(fminf(v->w / (float)(right - left + 3), v->h / (float)(bottom - top + 3)), kMost);
  if (cell < kLeast) return;
  v->cell = cell, v->center_x = (float)(left + right + 1) / 2, v->center_y = (float)(top + bottom + 1) / 2;
}

/* The map in a box. The column at its right has the key, unless something else goes there. */
static void Map(MilFrame *f, float x, float y, float w, float h, bool key) {
  MilPaint *p = &f->paint;
  const int hx = f->state.x, hy = f->state.y;
  const bool outdoors = f->state.outdoors, known = outdoors ? MilWorldPage_Known(MilOutdoors_WorldOf(f->state.out_x, f->state.out_y))
      : MilPlaces_Visited(hx, hy);
  MilMapView view = {.x = x + 10, .y = y + 10, .w = w - 20 - (key && !outdoors ? kSide : 0), .h = h - 20};
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  if (!g_mil_config.area_map || !known) {
    MilPaint_Text(p, kMilFace_Text, 28, x + w / 2, y + h / 2 - 16, kMilAlign_Center, MilTheme_Dim(),
                     g_mil_config.area_map ? "No map for this area" : "The map is turned off");
    return;
  }
  s_low.outdoors = outdoors;
  if (outdoors) {
    s_low.world.pointing = false;
    MilWorldPage_Draw(f, MilOutdoors_WorldOf(f->state.out_x, f->state.out_y), view.x, view.y, view.w, view.h, &s_low.world);
  } else {
    view.area = MilPlaces_Area(hx, hy), view.here_x = hx, view.here_y = hy, view.facing = f->state.facing;
    Fit(&view);
    MilMap_DrawFloor(p, &view);
    if (key) {
      const float at = x + w - kSide;
      MilUi_Sill(p, at, y + 10, 2, h - 20);
      MilMap_DrawLegend(p, view.area, at + 14, y + 16, y + h - 40);
    }
  }
  s_low.map = view;
}

/* The game's buttons in the order it has them, one below the other, so that the control pad goes the way it looks. */
static void Buttons(MilFrame *f, float x, float top, float bottom) {
  enum { kTallest = 92 };
  MilPaint *p = &f->paint;
  const MilPage *page = f->page;
  const float tall = fminf((bottom - top + kGap) / (float)page->buttons - kGap, kTallest);
  float y = bottom - (float)page->buttons * (tall + kGap) + kGap;
  for (int i = 0; i < page->buttons; i++, y += tall + kGap) {
    MilUi_Box(p, i == page->chosen ? kMilBox_ChosenCommand : kMilBox_Button, x, y, kSide, tall, MilTheme_Edge());
    MilPaint_TextFit(p, kMilFace_Strong, 38, x + kSide / 2, y + tall / 2 - 24, kSide - 30, kMilAlign_Center, MilTheme_Text(),
                     page->button[i] ? page->button[i] : "?");
    Add(x, y, kSide, tall, kMilTap_Button, i);
  }
}

/* ---- Pages. Each returns the height it needs; what is too tall is drawn again, smaller. ---- */

static float MenuPage(MilFrame *f) {
  MilPaint *p = &f->paint;
  const bool menu = s_low.mode == kMode_Menu, buttons = menu || s_low.mode == kMode_Page;
  const float bottom = p->height - kPad - (buttons || s_low.mode == kMode_Walk ? kBar + 6 : 0), w = p->width - 2 * kPad;
  const float left = w - kSide - kGap;
  const float foes = MilUi_FoesPage(f, kPad, kPad, left, false, true);
  float used = kPad + foes, top = kPad;
  if (foes > 0) {
    used += kGap;
    used += MilUi_CommandBox(f, kPad, used, left, true);
  } else {
    top += MilUi_PlaceBand(f, kPad, kPad, w) + kGap;
    Map(f, kPad, top, menu ? left : w, bottom - top, !menu);
  }
  if (menu) Buttons(f, kPad + left + kGap, top, bottom);
  if (buttons) Knob(p, kPad, 180, "Back", kMilTap_Press, kMilPress_B);
  if (s_low.mode == kMode_Page) Knob(p, kPad + 180 + kGap, 180, "OK", kMilTap_Press, kMilPress_A);
  if (s_low.mode == kMode_Walk) Bar(p);
  return foes > 0 ? used + p->height - bottom : p->height;
}

/* What is told above the list. It gets smaller where there is little room, for the list has to stay where it is while
 * the cursor moves on it. Returns whether there was anything. */
static bool Above(MilFrame *f, float room) {
  enum { kTries = 4 };
  MilPaint *p = &f->paint;
  const MilPaint whole = *p;
  bool any = false;
  for (int i = 0; i < kTries; i++) {
    const float shrunk = p->scale / whole.scale, w = p->width - 2 * kPad, half = (w - kGap) / 2;
    const bool foes = MilUi_FoesPage(f, kPad, kPad, half, true, false) > 0;
    const float x = foes ? kPad + half + kGap : kPad, each = foes ? half : w;
    const float left = MilUi_FoesPage(f, kPad, kPad, half, true, false),
        right = MilUi_OpenListDetails(f, 0, 0, each, false), needed = fmaxf(left, right) + kPad;
    any = foes || right > 0;
    if (any && needed > room / shrunk + 1) {
      p->scale *= room / shrunk / needed;
      p->width = (float)p->pixel_width / p->scale, p->height = (float)p->pixel_height / p->scale;
      continue;
    }
    MilUi_FoesPage(f, kPad, kPad, half, true, true);
    MilUi_OpenListDetails(f, x, foes ? kPad : room / shrunk - right, each, true);
    break;
  }
  p->scale = whole.scale, p->width = whole.width, p->height = whole.height;
  return any;
}

static float ListPage(MilFrame *f, bool last_try) {
  enum { kLeastAbove = 200, kLeastMap = 240 };
  MilPaint *p = &f->paint;
  float list_w, list_h;
  if (!MilUi_OpenList(f, &list_w, &list_h)) return p->height;
  const float w = p->width - 2 * kPad, bottom = p->height - kPad - kBar - 6, room = bottom - list_h - kGap;
  if (!last_try && (room < kLeastAbove - 1 || list_w > w + 1))
    return fmaxf(p->height + kLeastAbove - room, p->height * list_w / fmaxf(w, 1));
  s_low.areas = MilUi_DrawOpenList(f, kPad + (w - list_w) / 2, bottom, s_low.area, kMostAreas - 1);
  Knob(p, kPad, 180, "Back", kMilTap_Press, kMilPress_B);
  if (room > 0 && Above(f, room)) return p->height;
  const float top = kPad + MilUi_PlaceBand(f, kPad, kPad, w) + kGap;
  if (room - top >= kLeastMap) Map(f, kPad, top, w, room - top, true);
  s_low.map.w = 0; /* the list is what is asked for */
  return p->height;
}

static float TitlePage(MilFrame *f) {
  MilPaint *p = &f->paint;
  MilPaint_Text(p, kMilFace_Strong, 60, p->width / 2, p->height / 2 - 40, kMilAlign_Center, MilTheme_Dim(),
                   "Millennium");
  return 0;
}

const uint32_t *MilLower_Picture(int pixel_width, int pixel_height) {
  enum { kTries = 4, kMostSide = 8192 };
  if (pixel_width <= 0 || pixel_height <= 0 || pixel_width > kMostSide || pixel_height > kMostSide) return NULL;
  if (!s_low.pixels || s_low.width != pixel_width || s_low.height != pixel_height) {
    free(s_low.pixels);
    s_low.pixels = calloc((size_t)pixel_width * (size_t)pixel_height, sizeof(*s_low.pixels));
    s_low.width = pixel_width, s_low.height = pixel_height, s_low.stale = true;
  }
  if (!s_low.pixels || !MilLower_IsOn() || !s_low.stale || !s_low.there || s_low.version != MilScript_Version())
    return s_low.pixels;
  s_low.stale = false;
  MilFrame *f = &s_low.frame;
  MilPaint *p = &f->paint;
  float scale = fminf((float)pixel_width / kWidth, (float)pixel_height / kHeight);
  for (int i = 0; i < kTries; i++) {
    MilPaint_On(p, s_low.pixels, pixel_width, pixel_height);
    p->scale = scale, p->width = (float)pixel_width / scale, p->height = (float)pixel_height / scale;
    s_low.areas = 0, s_low.map.w = 0;
    MilUi_Ground(p, 0, 0, p->width, p->height);
    const float needed = s_low.mode == kMode_Title ? TitlePage(f) : s_low.mode == kMode_List
        ? ListPage(f, i + 1 == kTries) : MenuPage(f);
    if (needed <= p->height + 1) break;
    scale *= p->height / needed;
  }
  s_low.units_x = p->width, s_low.units_y = p->height;
  s_low.drawn++;
  return s_low.pixels;
}

unsigned MilLower_Drawn(void) { return s_low.drawn; }

/* ---- Taps ---- */

static void Do(Own what) {
  if (what == kOwn_Settings) {
    if (MilMenu_IsOpen()) MilMenu_Close();
    else MilBook_Close(), MilMenu_Open();
  } else if (MilMenu_IsOpen()) {
    return;
  } else if (MilBook_IsOpen()) {
    MilSounds_Play(kMilSound_Cancel);
    MilBook_Close();
  } else if (what == kOwn_Heal) {
    MilRemaster_Heal();
  } else if (what == kOwn_Maps) {
    MilBook_ShowMap();
  } else {
    MilBook_Show();
  }
}

static bool SquareAt(float x, float y, int *square_x, int *square_y) {
  const MilMapView *v = &s_low.map;
  const MilMapCursor *c = &s_low.world;
  if (!s_low.outdoors) return MilMap_SquareAt(v, x, y, square_x, square_y);
  if (!c->here || c->draw_size <= 0 || x < v->x || y < v->y || x >= v->x + v->w || y >= v->y + v->h) return false;
  *square_x = c->x + (int)floorf((x - c->draw_x) / c->draw_size), *square_y = c->y + (int)floorf((y - c->draw_y) / c->draw_size);
  return *square_x >= c->left && *square_x <= c->right && *square_y >= c->top && *square_y <= c->bottom;
}

void MilLower_Tap(float x, float y) {
  int square_x, square_y;
  if (!s_low.there || !MilLower_IsOn()) return;
  x *= s_low.units_x, y *= s_low.units_y;
  const bool stands_still = MilMenu_IsOpen() || MilBook_IsOpen();
  for (int i = 0; i < s_low.areas; i++) {
    const MilTapArea *t = &s_low.area[i];
    if (x < t->x || y < t->y || x >= t->x + t->w || y >= t->y + t->h) continue;
    if (t->tap.kind == kMilTap_Own) Do((Own)t->tap.index);
    /* The first tap on a row shows what there is to know about it, the second takes it. */
    else if (!stands_still) MilTap_Start(t->tap, t->at_once || MilTap_IsChosen(t->tap));
    return;
  }
  if (stands_still || !s_low.idle || !MilWalk_Enabled() || s_low.map.w <= 0 ||
      !SquareAt(x, y, &square_x, &square_y)) return;
  if (!MilWalk_Start(square_x, square_y)) MilUi_Notify("No known route", MilTheme_Dim());
}
