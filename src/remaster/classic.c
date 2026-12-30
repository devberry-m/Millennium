#include "remaster/classic.h"

#include <math.h>
#include <string.h>

#include "common_rtl.h"
#include "config.h"
#include "config/runtime_config.h"
#include "desktop/frame_views.h"
#include "display_aspect.h"
#include "gfx/hd_sprites.h"
#include "gfx/layers.h"
#include "gfx/soften.h"
#include "remaster/ui.h"
#include "ui/settings_menu.h"
#include "ui/text.h"

typedef MilArea Area;

static const Area kView = {16, 11, 240, 115}; /* what the frame leaves open */
static const Area kOutdoors = {16, 11, 240, 215};
static const Area kMoon = {0, 3, 64, 35}, kPanel = {184, 3, 256, 43} /* direction, floor and Magnetite, in menus the money too */;
static const Area kFoes = {56, 0, 200, 22}; /* a little figure for each enemy */
static const Area kCards = {8, 138, 248, 219};  /* the party, three beside each other, or a list in its place */
enum { kButtonLeft = 28, kButtonTop = 105, kButtonWidth = 40, kButtonHeight = 10 };
enum { kLarge = 4 /* pixels of `whole` for one of the game's */, kPicture = kMilFieldWidth * kLarge * kMilFieldHeight * kLarge };

/* Where the game's picture lies on the window: its corner and the size of one of its pixels, in units. */
typedef struct Grid { float x, y, w, h; } Grid;

typedef struct Colors { uint32_t ground, light; } Colors;

static bool s_fills;
static int s_drawn_at; /* the last frame that was put together anew, or 0 */

void MilClassic_Reset(void) { s_fills = false; }
void MilClassic_Forget(void) { s_fills = false, s_drawn_at = 0; }
bool MilClassic_FillsWindow(void) { return s_fills; }

static Grid Moved(const Grid *g, float across, float down) {
  return (Grid){g->x + across * g->w, g->y + down * g->h, g->w, g->h};
}

/* The grid that has the corner of an area at this place. */
static Grid CornerAt(const Grid *g, const Area *a, float x, float y) {
  return (Grid){x - (float)a->left * g->w, y - (float)a->top * g->h, g->w, g->h};
}

/* A part of a picture that has `large` pixels for each of the game's, where the grid has it. */
static void Put(MilPaint *p, const Grid *g, const uint32_t *source, int large, const Area *a) {
  MilPaint_Picture(p, source, kMilFieldWidth * large, a->left * large, a->top * large, (a->right - a->left) * large,
                   (a->bottom - a->top) * large, g->x + (float)a->left * g->w, g->y + (float)a->top * g->h,
                   (float)(a->right - a->left) * g->w, (float)(a->bottom - a->top) * g->h);
}

/* The same for one that is clear in places. */
static void PutClear(MilPaint *p, const Grid *g, const uint32_t *source, const Area *a) {
  if (a->right <= a->left || a->bottom <= a->top) return;
  MilPaint_Cutout(p, source, kMilFieldWidth * kLarge, a->left * kLarge, a->top * kLarge, (a->right - a->left) * kLarge,
                  (a->bottom - a->top) * kLarge, g->x + (float)a->left * g->w, g->y + (float)a->top * g->h,
                  (float)(a->right - a->left) * g->w, (float)(a->bottom - a->top) * g->h, 1);
}

/* The game's frame is one color with lit edges, in every place another. 0 where there is none. */
static uint32_t FrameColor(const MilLayers *l, const MilPage *page, int x, int y) {
  const uint32_t c = l->pixels[kMilText][y][x];
  return l->valid && !page->bare && page->screen != kMilScreen_None && c >> 24 ? c | 0xFF000000u : 0;
}

static uint32_t Lit(uint32_t ground) {
  uint32_t lit = 0xFF000000u;
  for (int shift = 0; shift < 24; shift += 8) {
    const uint32_t part = (ground >> shift & 255) * 0x6B / 0x29;
    lit |= (part > 255 ? 255 : part) << shift;
  }
  return lit;
}

/* The edge around an opening in the frame, as wide as a pixel of the grid. */
static void Edge(MilPaint *p, const Grid *g, float x, float y, float w, float h, const Colors *c) {
  MilPaint_Fill(p, x - g->w, y - g->h, w + 2 * g->w, g->h, 0xFF000000);
  MilPaint_Fill(p, x - g->w, y, g->w, h, 0xFF000000);
  MilPaint_Fill(p, x + w, y, g->w, h, c->light);
  MilPaint_Fill(p, x - g->w, y + h, w + 2 * g->w, g->h, c->light);
}

/* ---- The game's picture in parts ---- */

static bool Opaque(const MilLayers *l, int layer, int x, int y) { return l->pixels[layer][y][x] >> 24 != 0; }

/* Boxes in front of the view: there where the frame leaves it open otherwise. */
static bool HasMoon(const MilLayers *l) { return Opaque(l, kMilText, 40, 14); }
static bool HasFoes(const MilLayers *l) { return Opaque(l, kMilText, 100, 14) && Opaque(l, kMilText, 160, 14); }

/* The box at the right, which is a line of text shorter while the party walks. */
static bool FindPanel(const MilLayers *l, Area *panel) {
  enum { kLeft = 188, kTop = 14, kRight = 236, kLeast = 30 };
  *panel = kPanel;
  if (!Opaque(l, kMilText, kLeft, kTop) || !Opaque(l, kMilText, kRight, kLeast)) return false;
  while (!Opaque(l, kMilText, kRight, panel->bottom - 1)) panel->bottom--;
  return true;
}

/* The first background holds windows or scenery, by the tiles it is drawn with on that line. */
static bool HasWindow(const MilLayers *l, int x, int y) {
  const MilScanline *line = &MilLayers_Scanlines()[y];
  return line->mode <= 1 && line->tiles[kMilFigures] == line->tiles[kMilText] && Opaque(l, kMilFigures, x, y);
}

/* The frame with all that is written on it, as large as `whole` and without the windows over it. Clear elsewhere. */
static const uint32_t *Frame(const MilLayers *l) {
  static uint32_t pixels[kPicture];
  enum { kWidth = kMilFieldWidth * kLarge };
  for (int y = 0; y < kMilFieldHeight; y++) {
    uint32_t *to = pixels + (size_t)y * kLarge * kWidth;
    for (int x = 0; x < kMilFieldWidth; x++) {
      const uint32_t front = l->pixels[kMilInterface][y][x], c = front >> 24 ? front : l->pixels[kMilText][y][x];
      for (int k = 0; k < kLarge; k++) to[x * kLarge + k] = c >> 24 ? c | 0xFF000000u : 0;
    }
    for (int k = 1; k < kLarge; k++) memcpy(to + k * kWidth, to, kWidth * sizeof(*to));
  }
  MilCanvas canvas = {pixels, kWidth, kMilFieldHeight * kLarge};
  if (g_mil_config.english) MilText_DrawFrame(&canvas, kLarge);
  return pixels;
}

/* The windows alone, and the lines each group of them takes up. Returns how many groups. */
enum { kGroups = 4 };
static int Windows(const MilLayers *l, const MilCanvas *whole, const uint32_t **out, Area *group) {
  static uint32_t pixels[kPicture];
  int count = 0;
  bool open = false;
  *out = pixels;
  for (int y = 0; y < kMilFieldHeight; y++) {
    int first = -1, last = -1;
    for (int x = 0; x < kMilFieldWidth; x++)
      if (HasWindow(l, x, y)) first = first < 0 ? x : first, last = x;
    if (first < 0) {
      open = false;
      continue;
    }
    if (!open && count == kGroups) return count;
    if (!open) group[count++] = (Area){first, y, last + 1, y + 1}, open = true;
    Area *a = &group[count - 1];
    a->left = first < a->left ? first : a->left, a->right = last + 1 > a->right ? last + 1 : a->right, a->bottom = y + 1;
    for (int k = 0; k < kLarge; k++) {
      const size_t at = (size_t)(y * kLarge + k) * kMilFieldWidth * kLarge;
      for (int x = 0; x < kMilFieldWidth; x++) {
        if (HasWindow(l, x, y)) memcpy(pixels + at + x * kLarge, whole->pixels + at + x * kLarge, kLarge * sizeof(*pixels));
        else memset(pixels + at + x * kLarge, 0, kLarge * sizeof(*pixels));
      }
    }
  }
  return count;
}

/* The scene without what the game lays over it. `large` is how many pixels it has for one of the game's. */
static const uint32_t *Scene(const MilLayers *l, const uint32_t *field, const Area *a, int *large) {
  static uint32_t view[kMilFieldWidth * kMilFieldHeight], enlarged[kPicture];
  MilLayers_ComposeView(l, field, view);
  MilSoften_Apply(kMilSoften_View, view + a->top * kMilFieldWidth + a->left, a->right - a->left, a->bottom - a->top,
                  kMilFieldWidth);
  *large = 1;
  if (!g_mil_config.hd_sprites) return view;
  *large = kLarge;
  for (int y = 0; y < kMilFieldHeight * kLarge; y++)
    for (int x = 0; x < kMilFieldWidth * kLarge; x++)
      enlarged[y * kMilFieldWidth * kLarge + x] = view[y / kLarge * kMilFieldWidth + x / kLarge];
  MilHdSprites_Draw(enlarged, view, kMilFieldWidth, kMilFieldHeight, kLarge);
  return enlarged;
}

/* ---- Drawing ---- */

/* What the strip with the status leaves of the window's height. */
static float High(const MilPaint *p) {
  enum { kStrip = 44 };
  return p->height - (g_mil_config.hud ? kStrip : 0);
}

/* Part of the frame that is made `extra` pixels wider: what is written stays together in the middle of it, and between
 * that and its edges one empty column goes on. */
static void PutWider(MilPaint *p, const Grid *g, const uint32_t *frame, const Area *a, float extra) {
  enum { kEdge = 4 };
  const Area left = {a->left, a->top, a->left + kEdge, a->bottom}, right = {a->right - kEdge - 1, a->top, a->right, a->bottom},
             middle = {left.right, a->top, right.left, a->bottom};
  const Grid in = Moved(g, extra / 2, 0), end = Moved(g, extra, 0);
  const float y = g->y + (float)a->top * g->h, w = extra / 2 * g->w, h = (float)(a->bottom - a->top) * g->h;
  Put(p, g, frame, kLarge, &left);
  for (int i = 0; i < 2 && extra > 0; i++) {
    const int column = i ? middle.right : middle.left;
    MilPaint_Picture(p, frame, kMilFieldWidth * kLarge, column * kLarge, a->top * kLarge, 1, (a->bottom - a->top) * kLarge,
                     g->x + (float)column * g->w + (float)i * w, y, w, h);
  }
  Put(p, &in, frame, kLarge, &middle);
  Put(p, &end, frame, kLarge, &right);
}

/* The party or the list in its place, `extra` pixels wider in all. */
static void DrawCards(MilPaint *p, const Grid *g, const uint32_t *frame, bool party, float extra) {
  enum { kAcross = 3 };
  if (!party) {
    PutWider(p, g, frame, &kCards, extra);
    return;
  }
  const int wide = (kCards.right - kCards.left) / kAcross;
  for (int i = 0; i < kAcross; i++) {
    const Area card = {kCards.left + i * wide, kCards.top, kCards.left + (i + 1) * wide, kCards.bottom};
    const Grid at = Moved(g, extra / kAcross * (float)i, 0);
    PutWider(p, &at, frame, &card, extra / kAcross);
  }
}

/* The sign on the door in front of the party. */
static void DrawSign(MilPaint *p, const Grid *g, const uint32_t *frame, const MilLayers *l, const MilPage *page) {
  static const Area kAround = {80, 12, 176, 56};
  Area sign;
  if (*page->sign && MilLayers_Inside(l, kMilText, &kAround, &sign)) PutClear(p, g, frame, &sign);
}

/* The strip with the enemies, whose left end is under the box of the moon. */
static void DrawFoes(MilPaint *p, const Grid *g, const uint32_t *frame, const MilLayers *l, const Colors *c) {
  Put(p, g, frame, kLarge, &kFoes);
  if (!HasMoon(l)) return;
  const float x = g->x + (float)kFoes.left * g->w, y = g->y, w = (float)(kMoon.right - kFoes.left) * g->w,
              h = (float)(kFoes.bottom - 1) * g->h;
  MilPaint_Fill(p, x, y, w, h, c->ground);
  MilPaint_Fill(p, x, y, g->w, h, c->light);
  MilPaint_Fill(p, x + g->w, y + h, w - g->w, g->h, 0xFF000000);
}

static Area ButtonArea(int i) {
  const int left = kButtonLeft + i * kButtonWidth;
  return (Area){left, kButtonTop, left + kButtonWidth, kButtonTop + kButtonHeight};
}

/* The original picture in the middle. What is beside it goes on in the color of its frame, if it has one. */
static void DrawWhole(MilPaint *p, const MilLayers *l, const MilPage *page, const MilCanvas *whole, float aspect) {
  enum { kX = 3, kY = 60 };
  static const Area kAll = {0, 0, kMilFieldWidth, kMilFieldHeight};
  Grid g = {0, 0, High(p) / kMilFieldHeight * aspect, High(p) / kMilFieldHeight};
  if (g.w * kMilFieldWidth > p->width) g.w = p->width / kMilFieldWidth, g.h = g.w / aspect;
  g.x = (p->width - g.w * kMilFieldWidth) / 2, g.y = (High(p) - g.h * kMilFieldHeight) / 2;
  const uint32_t left = FrameColor(l, page, kX, kY), right = FrameColor(l, page, kMilFieldWidth - 1 - kX, kY);
  MilPaint_Fill(p, 0, 0, p->width, p->height, left && right ? left : 0xFF000000);
  Put(p, &g, whole->pixels, kLarge, &kAll);
}

static MilCorner CornerIn(const MilPaint *p, float x, float y, float side) {
  return (MilCorner){(int)lroundf(x * p->scale), (int)lroundf(y * p->scale), (int)(side * p->scale)};
}

/* The frame of 1994, wider: the scene in the middle, the moon at its left, direction and commands at its right and the
 * party below, over the whole width. False if the window is too narrow for that. */
static bool DrawFrame(MilPaint *p, const MilLayers *l, const MilPage *page, const uint32_t *field, const MilCanvas *whole,
                      float aspect, const Colors *c, MilCorner *corner) {
  enum { kNarrowest = 300, kUsual = 341, kWidest = 400, kMargin = 4, kLine = 115, kFoot = 218, kColumnTop = 46, kStep = 12 };
  Grid g = {0, 0, High(p) / kMilFieldHeight * aspect, High(p) / kMilFieldHeight};
  float across = p->width / g.w;
  if (across < kNarrowest) return false;
  if (across < kUsual) g.w *= across / kUsual, g.h *= across / kUsual, across = kUsual;
  if (across > kWidest) across = kWidest;
  g.x = (p->width - across * g.w) / 2, g.y = (High(p) - kMilFieldHeight * g.h) / 2;
  const float beside = (across - kMilFieldWidth) / 2; /* where the game's own picture begins */
  const Grid middle = Moved(&g, beside, 0), end = Moved(&g, 2 * beside, 0);
  const uint32_t *frame = Frame(l), *windows;
  const float lines = (across - 2 * kMargin) * g.w, left = g.x + kMargin * g.w;
  MilPaint_Fill(p, 0, 0, p->width, p->height, c->ground);
  MilPaint_Fill(p, left, g.y + (kLine - 1) * g.h, lines, g.h, 0xFF000000);
  MilPaint_Fill(p, left, g.y + kLine * g.h, lines, g.h, c->light);
  MilPaint_Fill(p, left, g.y + (kFoot - 1) * g.h, lines, g.h, 0xFF000000);
  MilPaint_Fill(p, left, g.y + kFoot * g.h, lines, g.h, c->light);

  int large;
  const uint32_t *scene = Scene(l, field, &kView, &large);
  Edge(p, &g, middle.x + (float)kView.left * g.w, g.y + (float)kView.top * g.h, (float)(kView.right - kView.left) * g.w,
       (float)(kView.bottom - kView.top) * g.h, c);
  Put(p, &middle, scene, large, &kView);
  DrawSign(p, &middle, frame, l, page);
  if (HasMoon(l)) Put(p, &g, frame, kLarge, &kMoon);
  Area panel, bar;
  const bool has_panel = FindPanel(l, &panel);
  if (has_panel) Put(p, &end, frame, kLarge, &panel);
  if (HasFoes(l)) DrawFoes(p, &middle, frame, l, c);

  /* What is free beside the scene, below the panel. */
  const float free_left = beside + (float)kView.right + 1, room = across - free_left;
  for (int i = 0; i < page->buttons; i++) {
    const Area a = ButtonArea(i);
    const float x = g.x + (free_left + (room - kButtonWidth) / 2) * g.w, y = g.y + (float)(kColumnTop + i * kStep) * g.h;
    const Grid at = CornerAt(&g, &a, x, y);
    Put(p, &at, frame, kLarge, &a);
    MilPaint_Fill(p, x, y + kButtonHeight * g.h, kButtonWidth * g.w, g.h, 0xFF000000);
  }
  if (!page->buttons) {
    const int top = has_panel ? panel.bottom + 3 : kView.top;
    const float side = fminf((room - 6) * g.w, (float)(kLine - top - 4) * g.h);
    *corner = CornerIn(p, g.x + (free_left + room / 2) * g.w - side / 2, g.y + (float)top * g.h, side);
  }

  if (MilPage_DangerBar(l, false, &bar)) Put(p, &middle, frame, kLarge, &bar);
  DrawCards(p, &g, frame, page->party, across - kMilFieldWidth);
  Area group[kGroups];
  const int groups = Windows(l, whole, &windows, group);
  for (int i = 0; i < groups; i++) PutClear(p, &middle, windows, &group[i]);
  return true;
}

/* The scene as wide as the window, with everything else in the size it had over it, and the party below. */
static void DrawScene(MilPaint *p, const MilLayers *l, const MilPage *page, const uint32_t *field, const MilCanvas *whole,
                      float aspect, const Colors *c, MilCorner *corner) {
  enum { kLeastBelow = 312, kSill = 4, kAround = 8, kLow = 144 /* one line of a message ends there */, kGap = 2 };
  const bool outdoors = page->screen == kMilScreen_World;
  Grid g = {0, 0, High(p) / kMilFieldHeight * aspect, High(p) / kMilFieldHeight};
  if (g.w * kMilFieldWidth > p->width) g.w = p->width / kMilFieldWidth, g.h = g.w / aspect;
  Area view = outdoors ? kOutdoors : kView;
  int large;
  const uint32_t *scene = Scene(l, field, &view, &large), *frame = Frame(l), *windows;
  if (outdoors) { /* as many lines as the window has room for, with the party in their middle */
    enum { kPartyAt = 112 };
    const int half = (int)((float)(view.right - view.left) * aspect * High(p) / p->width / 2);
    if (kPartyAt - half > view.top) view.top = kPartyAt - half;
    if (kPartyAt + half < view.bottom) view.bottom = kPartyAt + half;
  }
  const float shape = (float)(view.right - view.left) * aspect / (float)(view.bottom - view.top);
  const float most = High(p) - (outdoors ? 0 : kLeastBelow);
  float w = p->width, h = w / shape;
  if (h > most) h = most, w = h * shape;
  const float x = (p->width - w) / 2;
  MilPaint_Fill(p, 0, 0, p->width, p->height, c->ground);
  const Grid far = {x - (float)view.left * w / (float)(view.right - view.left), -(float)view.top * h / (float)(view.bottom - view.top),
                    w / (float)(view.right - view.left), h / (float)(view.bottom - view.top)};
  Put(p, &far, scene, large, &view);
  if (x > 0) {
    MilPaint_Fill(p, x - kSill, 0, kSill, h, 0xFF000000);
    MilPaint_Fill(p, x + w, 0, kSill, h, c->light);
  }
  if (h < p->height) {
    MilPaint_Fill(p, 0, h, p->width, kSill, 0xFF000000);
    MilPaint_Fill(p, 0, h + kSill, p->width, kSill, c->light);
  }

  const float center = p->width / 2 - kMilFieldWidth / 2 * g.w;
  Area bar, panel = kPanel;
  bool has_panel = false;
  if (outdoors) {
    if (MilPage_DangerBar(l, true, &bar)) {
      const Grid at = CornerAt(&g, &bar, x + kAround * g.w, h - (float)(bar.bottom - bar.top + kAround) * g.h);
      Put(p, &at, frame, kLarge, &bar);
    }
  } else {
    /* The bar and the cards are as large as what is left below allows. What is over then is shared out between them.
     * The bar keeps its room while it is not there, so that nothing moves when a fight begins. */
    enum { kBar = 6, kGaps = 3 };
    const float room = High(p) - h - 2 * kSill, wide = (float)(kCards.right - kCards.left),
                lines = (float)(kCards.bottom - kCards.top + kBar);
    Grid t = {0, 0, 0, (room - kGaps * kAround) / lines};
    t.w = t.h * aspect;
    if (t.w * wide > p->width - 2 * kAround) t.w = (p->width - 2 * kAround) / wide, t.h = t.w / aspect;
    const float extra = fminf((p->width - 2 * kAround) / t.w - wide, 0.55f * (p->width / t.w - wide));
    const float gap = (room - lines * t.h) / kGaps, bar_y = h + 2 * kSill + gap;
    t.x = (p->width - (wide + extra) * t.w) / 2 - (float)kCards.left * t.w;
    t.y = bar_y + kBar * t.h + gap - (float)kCards.top * t.h;
    DrawCards(p, &t, frame, page->party, extra);
    if (MilPage_DangerBar(l, false, &bar)) {
      const Grid at = CornerAt(&t, &bar, (p->width - (float)(bar.right - bar.left) * t.w) / 2, bar_y);
      Put(p, &at, frame, kLarge, &bar);
    }

    const Grid signs = {center, (float)(kFoes.bottom - kView.top) * far.h - (float)kFoes.bottom * g.h, g.w, g.h};
    DrawSign(p, &signs, frame, l, page);
    has_panel = FindPanel(l, &panel);
    if (has_panel) {
      const Grid at = CornerAt(&g, &panel, x + w - (float)(panel.right - panel.left) * g.w, 0);
      Put(p, &at, frame, kLarge, &panel);
    }
    if (HasFoes(l)) {
      const Grid at = {center, 0, g.w, g.h};
      DrawFoes(p, &at, frame, l, c);
    }
  }

  if (HasMoon(l)) {
    const Grid at = CornerAt(&g, &kMoon, x, 0);
    Put(p, &at, frame, kLarge, &kMoon);
  }

  /* One line stands on the end of the scene. More of them begin there and go on over the cards, as in 1994, so that
   * whoever talks can be seen. The commands stand on either. */
  Area group[kGroups];
  float floor = h;
  const int groups = Windows(l, whole, &windows, group);
  for (int i = 0; i < groups; i++) {
    Grid at = {center, h - (float)kView.bottom * g.h, g.w, g.h};
    if (group[i].bottom <= kLow) at.y = h - (float)(group[i].bottom + kGap) * g.h;
    if (outdoors) at.y = 0;
    at.y = fminf(at.y, High(p) - (float)(group[i].bottom + kGap) * g.h);
    PutClear(p, &at, windows, &group[i]);
    floor = fminf(floor, at.y + (float)group[i].top * g.h);
  }
  if (outdoors) return;
  if (page->buttons) {
    const Area row = {kButtonLeft, kButtonTop, kButtonLeft + kMilButtons * kButtonWidth, kButtonTop + kButtonHeight};
    const Grid at = CornerAt(&g, &row, center + kButtonLeft * g.w, floor - (kButtonHeight + 1) * g.h);
    Put(p, &at, frame, kLarge, &row);
    MilPaint_Fill(p, center + kButtonLeft * g.w, floor - g.h, kMilButtons * kButtonWidth * g.w, g.h, 0xFF000000);
  } else {
    enum { kSide = 56, kAway = 6 };
    const int above = has_panel ? panel.bottom - panel.top : 0;
    *corner = CornerIn(p, x + w - kSide * g.h - kAway * g.w, (float)(above + kAway) * g.h, kSide * g.h);
  }
}

static void Hand(const MilPaint *p, SnesDesktopPresentSurface *out) {
  *out = (SnesDesktopPresentSurface){.pixels = p->pixels, .width = p->pixel_width, .height = p->pixel_height,
                                     .pitch = (size_t)p->pixel_width * sizeof(uint32_t)};
  s_fills = true;
}

static float PixelAspect(void) {
  int across, down;
  SnesDisplayAspect_GetPixelAspect(SnesDisplayAspect_Clamp(g_config.display_aspect), &across, &down);
  return (float)across / (float)down;
}

bool MilClassic_Present(const uint32_t *field, const MilCanvas *whole, int drawable_width, int drawable_height,
                        MilCorner *corner, SnesDesktopPresentSurface *out) {
  enum { kLeast = 540, kMost = 1440, kMostWide = 7680, kFrameX = 3, kFrameY = 60, kGap = 6 };
  static MilPaint paint;
  MilPaint *p = &paint;
  *corner = (MilCorner){0};
  s_fills = false;
  const MilLayers *l = MilLayers_Get();
  if (!l || drawable_width < drawable_height || drawable_height <= 0) return false;
  const int height = drawable_height < kLeast ? kLeast : drawable_height > kMost ? kMost : drawable_height;
  int width = (int)lroundf((float)drawable_width * (float)height / (float)drawable_height);
  if (width > kMostWide) width = kMostWide;
  const bool same_size = p->pixel_width == width && p->pixel_height == height;
  if (!MilPaint_Begin(p, width, height)) return false;
  p->fade = 1; /* the colors here are the game's, and dark when it is */
  const MilPage *page = MilPage_Read(l, g_mil_config.english);
  const float aspect = PixelAspect();
  const bool scene = g_mil_config.remaster == kMilScreenMode_ClassicScene, view = page->screen == kMilScreen_View;
  const uint32_t ground = FrameColor(l, page, kFrameX, kFrameY);
  const Colors colors = {ground, Lit(ground)};
  const bool anew = ground && (view || (scene && page->screen == kMilScreen_World));
  const int now = snes_frame_counter;
  if (!anew && page->screen == kMilScreen_None && same_size && s_drawn_at && now >= s_drawn_at && now - s_drawn_at <= kGap) {
    Hand(p, out); /* the game only clears its screen for the next page: the last picture stays */
    return true;
  }
  s_drawn_at = anew && !MilMenu_IsOpen() ? now : 0;
  if (!anew) DrawWhole(p, l, page, whole, aspect);
  else if (scene) DrawScene(p, l, page, field, whole, aspect, &colors, corner);
  else if (!DrawFrame(p, l, page, field, whole, aspect, &colors, corner)) DrawWhole(p, l, page, whole, aspect);
  MilSoften_Apply(kMilSoften_Wide, p->pixels, width, height, width);
  Hand(p, out);
  return true;
}
