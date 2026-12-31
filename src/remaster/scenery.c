#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/screen_art.h"
#include "gfx/layers.h"
#include "remaster/ui.h"
#include "sdl_compat.h"

/* The original's own pictures on the pages of the remaster layout, and what demons and people stand before. */

uint32_t MilUi_Time(void) {
  return g_mil_config.less_flashing ? 0 : (uint32_t)((uint64_t)SDL_GetTicks() * 60 / 1000);
}

/* `units` for a dot, as a whole number of pixels. */
static float Whole(const MilPaint *p, float units) { return fmaxf(roundf(units * p->scale), 1) / p->scale; }

static void Show(MilPaint *p, const MilPicture *s, float x, float y, float dot) {
  MilPaint_Cutout(p, s->dots, s->stride, 0, 0, s->width, s->height, x, y, (float)s->width * dot, (float)s->height * dot, p->fade);
}

/* The original's ball turns and always shines. Here as many eighths of its width are lit as the game says: from the right
 * while the moon grows, from the left after that. */
void MilUi_Moon(MilPaint *p, float x, float y, float size, int phase, bool turns) {
  enum { kAcross = 16, kSteps = 5, kPictures = 8 /* so many steps in so many pictures */ };
  const MilPicture s = MilArt_Moon(turns && !g_mil_config.less_flashing ? (int)(MilUi_Time() * kSteps / kPictures % kMilMoonFrames)
                                                                        : kMilMoonFrames - 1);
  const float dot = Whole(p, size / kAcross - 0.2f / p->scale), w = kAcross * dot;
  const int lit = phase <= 8 ? phase : 16 - phase;
  uint32_t ball[kAcross * kAcross];
  for (int row = 0; row < kAcross; row++) {
    const uint32_t *from = s.dots + row * s.stride;
    int first = 0, last = kAcross - 1;
    while (first < last && !from[first]) first++;
    while (last > first && !from[last]) last--;
    const int bright = (2 * (last - first + 1) * lit + 8) / 16;
    for (int i = 0; i < kAcross; i++) {
      const uint32_t c = from[i];
      const bool light = phase <= 8 ? i > last - bright : i < first + bright;
      ball[row * kAcross + i] = !c || light ? c : 0xFF000000u | ((c >> 16 & 255) / 5 + 14) << 16 | ((c >> 8 & 255) / 5 + 18) << 8 |
                                                      ((c & 255) / 4 + 26);
    }
  }
  const MilPicture out = {ball, kAcross, kAcross, kAcross};
  Show(p, &out, x - w / 2, y - w / 2, dot);
}

void MilUi_Imp(MilPaint *p, float x, float y, float dot) {
  const MilPicture s = MilArt_Imp();
  Show(p, &s, x, y, Whole(p, dot));
}

void MilUi_GearIcon(MilPaint *p, int slot, float x, float middle, float dot) {
  const MilPicture s = MilArt_Gear(slot);
  if (!s.dots) return;
  dot = Whole(p, dot);
  Show(p, &s, x, middle - (float)s.height * dot / 2, dot);
}

/* A wall at the end of a corridor of lines, as in the game's virtual space. */
void MilUi_VirtualSpace(MilPaint *p, float x, float y, float w, float h, float dot) {
  static const uint32_t kInk = 0xFF00521A;
  MilUi_MapScreen(p, x, y, w, h); /* for its frame */
  MilPaint_Fill(p, x, y, w, h, 0xFF000000);
  const int across = (int)(w / dot), down = (int)(h / dot), wide = across * 9 / 20, high = down * 11 / 20;
  const int left = (across - wide) / 2, top = down * 15 / 100, right = left + wide, bottom = top + high;
  if (left < 1 || down < 2) return;
  for (int i = 0; i < left; i++) { /* the edges that come towards us */
    const int up = top - (left - i) * top / left, low = bottom + (left - i) * (down - bottom) / left;
    for (int side = 0; side < 2; side++) {
      const float at = x + (float)(side ? across - 1 - i : i) * dot;
      MilPaint_Fill(p, at, y + (float)(up > 0 ? up : 0) * dot, dot, dot, kInk);
      if (low < down) MilPaint_Fill(p, at, y + (float)low * dot, dot, dot, kInk);
    }
  }
  for (int ring = 0; ring < 2; ring++) { /* the wall and the joint before it */
    const int out = ring * left * 45 / 100, l = left - out, r = right + out, t = top - out * top / left,
              b = bottom + out * (down - bottom) / left;
    MilPaint_Fill(p, x + (float)l * dot, y + (float)t * dot, dot, (float)(b - t) * dot, kInk);
    MilPaint_Fill(p, x + (float)(r - 1) * dot, y + (float)t * dot, dot, (float)(b - t) * dot, kInk);
    if (ring) continue;
    MilPaint_Fill(p, x + (float)l * dot, y + (float)t * dot, (float)(r - l) * dot, dot, kInk);
    MilPaint_Fill(p, x + (float)l * dot, y + (float)b * dot, (float)(r - l) * dot, dot, kInk);
  }
}

/* The relief without the stone around it, as light on a green page. */
void MilUi_Face(MilPaint *p, float x, float y, float dot) {
  enum { kWide = 128, kHigh = 88, kMiddleX = 64, kMiddleY = 43, kStone = 88 /* how light that is */, kNoise = 20, kShade = 62 };
  static uint32_t relief[kHigh * kWide];
  static bool made;
  if (g_mil_config.high_contrast) return; /* nothing behind text */
  if (!made) {
    const MilPicture s = MilArt_Face();
    for (int i = 0; i < kHigh * kWide; i++) {
      const uint32_t c = s.dots[i];
      const int by = (int)((c >> 16 & 255) * 3 + (c >> 8 & 255) * 5 + (c & 255) * 2) / 10 - kStone;
      const float ax = (float)(i % kWide - kMiddleX) / 36.5f, ay = (float)(i / kWide - kMiddleY) / 41.5f;
      const int shade = kShade + (abs(by) < kNoise ? 0 : by < 0 ? by * kShade / kStone : by * 2);
      relief[i] = ax * ax + ay * ay < 1 ? 0xB0000000u | (uint32_t)(shade < 0 ? 0 : shade > 255 ? 255 : shade) << 8 : 0;
    }
    made = true;
  }
  dot = Whole(p, dot);
  MilPaint_Sprite(p, relief, kWide, kWide, kHigh, x - kMiddleX * dot, y - kMiddleY * dot, kWide * dot, kHigh * dot, 1);
}

/* It fills the page, so in one of another shape something is cut off at the sides or above. */
void MilUi_Terminal(MilPaint *p) {
  const MilPicture s = MilArt_Terminal();
  int wide = (int)lroundf((float)s.height * p->width / p->height), high = s.height;
  if (wide > s.width) wide = s.width, high = (int)lroundf((float)s.width * p->height / p->width);
  MilPaint_Picture(p, s.dots, s.stride, (s.width - wide) / 2, s.height - high, wide, high, 0, 0, p->width, p->height);
  MilPaint_Fill(p, 0, 0, p->width, p->height, 0x58000000);
}

/* The face is on a slab that takes up half of the view, with black beside and below it. Here the stone goes on. The dots
 * come from the view itself, so that they go dark together. */
enum { kSlabLeft = 64, kSlabRight = 192, kSlabTop = 7, kSlabHigh = 88, kViewLeft = 16, kViewRight = 240, kViewBottom = 115 };

static bool Widen(uint32_t *view) {
  enum { kPattern = 16, kEach = 37, kMostColors = 16, kLeastColors = 4 };
  const MilPicture s = MilArt_Face();
  uint32_t seen[kMostColors], stands_for[kMostColors];
  int colors = 0;
  /* It is there if every color of the picture has one of its own in the view, whatever that is. */
  for (int i = 0; i < s.width * s.height; i += kEach) {
    const uint32_t art = s.dots[i], there = view[(kSlabTop + i / s.width) * kMilFieldWidth + kSlabLeft + i % s.width];
    int k = 0;
    while (k < colors && seen[k] != art) k++;
    if (k == colors) {
      if (colors == kMostColors) return false;
      seen[colors] = art, stands_for[colors++] = there;
    } else if (stands_for[k] != there) return false;
  }
  int different = 0;
  for (int k = 0; k < colors; k++) {
    int first = 0;
    while (stands_for[first] != stands_for[k]) first++;
    different += first == k;
  }
  if (different < kLeastColors) return false;
  for (int y = kSlabTop; y < kViewBottom; y++)
    for (int x = kViewLeft; x < kViewRight; x++) {
      const int row = y - kSlabTop, column = x - kSlabLeft;
      if (row < s.height && column >= 0 && column < s.width) continue;
      /* Its right half is the left one mirrored, and so is the stone. */
      const int from_side = column < s.width / 2 ? column : s.width - 1 - column, at = (from_side + kViewRight / kPattern * kPattern) % kPattern;
      view[y * kMilFieldWidth + x] = view[(kSlabTop + row % kPattern) * kMilFieldWidth + kSlabLeft + at];
    }
  return true;
}

/* How far the halves of the slab have slid apart, out of the half of its width; 0 if this is not what the view shows. */
static int Apart(const uint32_t *view, const uint32_t *whole) {
  enum { kHalf = (kSlabRight - kSlabLeft) / 2 };
  for (int by = 1; by < kHalf; by++) {
    bool same = true;
    for (int y = kSlabTop; y < kSlabTop + kSlabHigh && same; y++) {
      const uint32_t *now = view + y * kMilFieldWidth, *then = whole + y * kMilFieldWidth;
      for (int i = 0; i < kHalf - by && same; i++)
        same = now[kSlabLeft + i] == then[kSlabLeft + i + by] && now[kSlabRight - 1 - i] == then[kSlabRight - 1 - i - by];
    }
    if (same) return by;
  }
  return 0;
}

void MilUi_WidenFace(uint32_t *view) {
  enum { kMiddle = kMilFieldWidth / 2, kSize = kMilFieldWidth * kMilFieldHeight };
  static uint32_t slab[kSize], whole[kSize], before[kSize];
  static bool made, there;
  if (!made) {
    const MilPicture s = MilArt_Face();
    for (int y = 0; y < s.height; y++)
      memcpy(slab + (kSlabTop + y) * kMilFieldWidth + kSlabLeft, s.dots + y * s.stride, (size_t)s.width * sizeof(*slab));
    Widen(slab);
    made = true;
  }
  if (Widen(view)) {
    memcpy(whole, view, sizeof(whole));
    there = true;
    return;
  }
  /* It comes the same way as it goes: its halves close over what was there, and open on black. */
  const uint32_t *picture = there ? whole : slab;
  const int by = Apart(view, picture);
  if (!by) {
    memcpy(before, view, sizeof(before));
    there = false;
    return;
  }
  /* The halves have further to go here, and take the same time. */
  const int slide = by * (kMiddle - kViewLeft) / (kMiddle - kSlabLeft);
  for (int y = kSlabTop; y < kViewBottom; y++)
    for (int x = kViewLeft; x < kViewRight; x++) {
      const int at = y * kMilFieldWidth + x, from = x < kMiddle ? x + slide : x - slide;
      const bool past = x < kMiddle ? from >= kMiddle : from < kMiddle;
      view[at] = !past ? picture[y * kMilFieldWidth + from] : there ? 0xFF000000 : before[at];
    }
}
