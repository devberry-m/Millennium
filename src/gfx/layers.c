#include "gfx/layers.h"

#include <limits.h>
#include <string.h>

#include "beam_frame_driver.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes/snes.h"

enum { kObjects = 128 };

static MilLayers s_layers;
static bool s_wanted, s_kept;
static MilScanline s_line[kMilFieldHeight];
static uint16_t s_vram[0x8000];

static uint32_t Color(const Ppu *ppu, int index) {
  const uint16_t c = ppu->cgram[index & 255];
  return 0xFF000000u | (uint32_t)ppu->brightnessMult[c & 31] << 16 |
         (uint32_t)ppu->brightnessMult[c >> 5 & 31] << 8 | ppu->brightnessMult[c >> 10 & 31];
}

/* One pixel of a tile whose planes come in pairs of eight words. */
static int TilePixel(const uint16_t *vram, int at, int bits, int x) {
  const uint16_t low = vram[at & 0x7FFF];
  int pixel = (low >> (7 - x) & 1) | (low >> (15 - x) & 1) << 1;
  if (bits == 4) {
    const uint16_t high = vram[(at + 8) & 0x7FFF];
    pixel |= (high >> (7 - x) & 1) << 2 | (high >> (15 - x) & 1) << 3;
  }
  return pixel;
}

static void KeepBackground(const Ppu *ppu, int layer, int y) {
  const uint16_t *vram = PpuRenderVram(ppu);
  const int mode = PPU_mode(ppu), bits = mode == 0 || layer == 2 ? 2 : 4;
  const int palettes = mode == 0 ? layer * 32 : 0;
  const int size = PPU_bigTiles(ppu, layer) ? 16 : 8, row = y + 1 + ppu->vScroll[layer];
  const int map = PPU_bgTilemapAdr(ppu, layer), tiles = PPU_bgTileAdr(ppu, layer);
  const bool wide = PPU_bgTilemapWider(ppu, layer), high = PPU_bgTilemapHigher(ppu, layer);
  uint32_t *out = s_layers.pixels[layer][y];
  const int down = row / size;
  const int page = map + (high && down & 32 ? (wide ? 0x800 : 0x400) : 0) + (down & 31) * 32;
  /* Eight pixels at a time, which are of one tile. */
  for (int x = -(ppu->hScroll[layer] & 7); x < kMilFieldWidth; x += 8) {
    const int column = x + ppu->hScroll[layer], across = column / size;
    const uint16_t entry = vram[(page + (wide && across & 32 ? 0x400 : 0) + (across & 31)) & 0x7FFF];
    int fx = column % size, fy = row % size;
    if (entry & 0x4000) fx = size - 8 - fx;
    if (entry & 0x8000) fy = size - 1 - fy;
    const int tile = (entry & 0x3FF) + (fx >> 3) + (fy >> 3) * 16, at = tiles + tile * 4 * bits + (fy & 7);
    if (!(vram[at & 0x7FFF] | (bits == 4 ? vram[(at + 8) & 0x7FFF] : 0))) continue;
    const int palette = palettes + (entry >> 10 & 7) * (1 << bits), turned = entry & 0x4000 ? 7 : 0;
    for (int i = x < 0 ? -x : 0; i < 8 && x + i < kMilFieldWidth; i++) {
      const int pixel = TilePixel(vram, at, bits, i ^ turned);
      if (pixel) out[x + i] = Color(ppu, palette + pixel);
    }
  }
}

/* The moon, the bar below the view and the cursor's frame. */
static bool IsInterface(int attributes) {
  enum { kPalettes = 2, kTiles = 0x60 };
  return (attributes >> 9 & 7) < kPalettes && (attributes & 0x1FF) < kTiles;
}

static void NoteCursor(int tile, int left, int right, int y) {
  enum { kFirst = 0x40, kLast = 0x57, kArrow = 0x48, kArrowEnd = 0x50 }; /* the arrow marks who is next in a new order */
  if (tile < kFirst || tile > kLast || (tile >= kArrow && tile < kArrowEnd)) return;
  int *c = s_layers.cursor;
  if (c[2] <= c[0]) c[0] = left, c[1] = y, c[2] = right, c[3] = y + 1;
  if (left < c[0]) c[0] = left;
  if (right > c[2]) c[2] = right;
  c[3] = y + 1;
}

static void KeepSprites(const Ppu *ppu, int y) {
  static const uint8_t kWidth[2][8] = {{8, 8, 8, 16, 16, 32, 16, 16}, {16, 32, 64, 32, 64, 64, 32, 32}};
  static const uint8_t kHeight[2][8] = {{8, 8, 8, 16, 16, 32, 32, 32}, {16, 32, 64, 32, 64, 64, 64, 32}};
  const uint16_t *vram = PpuRenderVram(ppu);
  for (int slot = kObjects - 1; slot >= 0; slot--) { /* lower slots are in front */
    const int high = ppu->highOam[slot >> 2] >> ((slot & 3) * 2), large = high >> 1 & 1;
    const int h = kHeight[large][PPU_objSize(ppu)], line = (y - (ppu->oam[slot * 2] >> 8)) & 0xFF;
    if (line >= h) continue;
    const int w = kWidth[large][PPU_objSize(ppu)], left = (ppu->oam[slot * 2] & 0xFF) - (high & 1 ? 256 : 0);
    if (left + w <= 0) continue;
    const int attributes = ppu->oam[slot * 2 + 1];
    uint32_t *out = s_layers.pixels[IsInterface(attributes) ? kMilInterface : kMilSprites][y];
    if (IsInterface(attributes)) NoteCursor(attributes & 0x1FF, left, left + w, y);
    const int base = attributes & 0x100 ? PPU_objTileAdr2(ppu) : PPU_objTileAdr1(ppu);
    const int fy = attributes & 0x8000 ? h - 1 - line : line, palette = (int)PpuObjPaletteBase((uint16_t)attributes);
    for (int i = 0; i < w; i++) {
      const int x = left + i, fx = attributes & 0x4000 ? w - 1 - i : i;
      if (x < 0 || x >= kMilFieldWidth) continue;
      const int tile = ((attributes + (fy >> 3) * 16) & 0xF0) | ((attributes + (fx >> 3)) & 0x0F);
      const int pixel = TilePixel(vram, base + tile * 16 + (fy & 7), 4, fx & 7);
      if (pixel) out[x] = Color(ppu, palette + pixel);
    }
  }
}

/* A bit for each layer that can be seen. What is only on the sub screen shows where colour math adds it to something of the
 * main screen, and nowhere else: the game leaves pages there that it is done with. */
static uint8_t Seen(const Ppu *ppu) {
  enum { kBackdrop = 0x20 };
  const int main = ppu->screenEnabled[0];
  const bool adds = PPU_preventMathMode(ppu) != 3 && PPU_addSubscreen(ppu) && PPU_mathEnabled(ppu) & (main | kBackdrop);
  return (uint8_t)(main | (adds ? ppu->screenEnabled[1] : 0));
}

static void KeepLine(const Ppu *ppu, unsigned line, void *context) {
  (void)context;
  const int y = (int)line - 1, mode = PPU_mode(ppu);
  if (y < 0 || y >= kMilFieldHeight) return;
  for (int i = 0; i < kMilLayerCount; i++) memset(s_layers.pixels[i][y], 0, sizeof(s_layers.pixels[i][y]));
  const bool dark = PPU_forcedBlank(ppu) != 0;
  s_layers.mode[y] = dark ? 0xFF : (uint8_t)mode;
  if (y == kMilFieldHeight / 2) s_layers.brightness = dark ? 0 : PPU_brightness(ppu);
  for (int i = 0; i < 4; i++) s_layers.row[i][y] = (uint8_t)(y + 1 + ppu->vScroll[i]);
  if (dark || mode > 1) return;
  s_layers.valid = true;
  const int enabled = Seen(ppu);
  s_layers.shown |= (uint8_t)enabled;
  for (int layer = 0; layer < (mode ? 3 : 4); layer++)
    if (enabled >> layer & 1) KeepBackground(ppu, layer, y);
  if (enabled >> kMilSprites & 1) KeepSprites(ppu, y);
}

static void Note(const Ppu *ppu, unsigned line, void *context) {
  const int y = (int)line - 1;
  if (y < 0 || y >= kMilFieldHeight) return;
  MilScanline *l = &s_line[y];
  *l = (MilScanline){.mode = PPU_forcedBlank(ppu) ? 0xFF : (uint8_t)PPU_mode(ppu),
                     .enabled = Seen(ppu)};
  for (int i = 0; i < 4; i++) {
    l->map[i] = (uint16_t)PPU_bgTilemapAdr(ppu, i), l->tiles[i] = (uint16_t)PPU_bgTileAdr(ppu, i);
    l->wide |= (uint8_t)((PPU_bgTilemapWider(ppu, i) != 0) << i);
    l->high |= (uint8_t)((PPU_bgTilemapHigher(ppu, i) != 0) << i);
    l->scroll_x[i] = ppu->hScroll[i] & 0x3FF, l->scroll_y[i] = (uint16_t)((y + 1 + ppu->vScroll[i]) & 0x3FF);
  }
  if (y == kMilFieldHeight - 1) memcpy(s_vram, PpuRenderVram(ppu), sizeof(s_vram));
  if (s_kept) KeepLine(ppu, line, context);
}

const MilScanline *MilLayers_Scanlines(void) { return s_line; }
const uint16_t *MilLayers_Vram(void) { return s_vram; }

void MilLayers_Want(bool wanted) { s_wanted = wanted; }

const MilLayers *MilLayers_Get(void) { return s_kept ? &s_layers : NULL; }

bool MilLayers_Inside(const MilLayers *l, int layer, const MilArea *where, MilArea *found) {
  MilArea a = {kMilFieldWidth, kMilFieldHeight, 0, 0};
  for (int y = where->top; y < where->bottom; y++)
    for (int x = where->left; x < where->right; x++) {
      if (!(l->pixels[layer][y][x] >> 24)) continue;
      if (x < a.left) a.left = x;
      if (x >= a.right) a.right = x + 1;
      if (y < a.top) a.top = y;
      if (y >= a.bottom) a.bottom = y + 1;
    }
  *found = a.right ? a : (MilArea){0};
  return a.right != 0;
}

void MilLayers_DrawFrame(void) {
  s_kept = s_wanted;
  if (!s_wanted && g_snes->disableRender) { /* somebody is in a hurry */
    snes_beam_frame_driver_draw_ppu_frame();
    return;
  }
  s_layers.valid = false;
  s_layers.shown = 0;
  memset(s_layers.cursor, 0, sizeof(s_layers.cursor));
  snes_beam_frame_driver_draw_ppu_frame_observed(Note, NULL);
}

/* The colour math darkens or tints the view line by line. What it made of a colour is known from the pixels that
 * nothing covers, so the covered ones get the same. */
typedef struct Tones { uint32_t from[16], to[16]; int count; } Tones;

static uint32_t Tone(const Tones *t, uint32_t color) {
  for (int i = 0; i < t->count; i++)
    if (t->from[i] == color) return t->to[i];
  return color;
}

static void NoteTone(Tones *t, uint32_t from, uint32_t to) {
  for (int i = 0; i < t->count; i++)
    if (t->from[i] == from) {
      t->to[i] = to;
      return;
    }
  if (t->count < 16) t->from[t->count] = from, t->to[t->count++] = to;
}

enum { kSteadyPixels = kMilFieldWidth * kMilFieldHeight, kSteadyKept = 4 };
static uint32_t s_steady_kept[kSteadyKept][kSteadyPixels];
static int s_steady_frame[kSteadyKept] = {INT_MIN, INT_MIN, INT_MIN, INT_MIN}; /* which frame each is of */

void MilLayers_Forget(void) {
  for (int i = 0; i < kSteadyKept; i++) s_steady_frame[i] = INT_MIN;
}

/* Ghostly demons are drawn in every other frame, which a television of the time showed as half transparent. Where a
 * place goes to and fro between two colours, it gets the one between them. That takes four frames in a row: at twice
 * the speed every other one has no picture, and on a busy computer some are left out. */
static void Steady(uint32_t *view) {
  const int now = snes_frame_counter;
  if (s_steady_frame[now & 3] != now) memcpy(s_steady_kept[now & 3], view, sizeof(s_steady_kept[0]));
  s_steady_frame[now & 3] = now;
  for (int i = 1; i < kSteadyKept; i++)
    if (s_steady_frame[(now - i) & 3] != now - i) return;
  const uint32_t *here = s_steady_kept[now & 3], *before = s_steady_kept[(now + 3) & 3],
                 *third = s_steady_kept[(now + 2) & 3], *fourth = s_steady_kept[(now + 1) & 3];
  for (int i = 0; i < kSteadyPixels; i++)
    if (here[i] != before[i] && here[i] == third[i] && before[i] == fourth[i])
      view[i] = 0xFF000000u | (((here[i] ^ before[i]) & 0xFEFEFE) >> 1) + (here[i] & before[i] & 0xFFFFFF);
}

void MilLayers_ComposeView(const MilLayers *l, const uint32_t *field, uint32_t *out) {
  enum { kOpen = 16 /* the frame's width at either side */, kClear = 1 /* no colour in here */ };
  static Tones tones;
  uint32_t *const view_out = out;
  for (int y = 0; y < kMilFieldHeight; y++) {
    /* The first background holds the message box or scenery, by the tiles it is drawn with. */
    const bool box = s_line[y].tiles[kMilFigures] == s_line[y].tiles[kMilText];
    const uint32_t *text = l->pixels[kMilText][y], *menu = l->pixels[kMilInterface][y], *front = l->pixels[kMilFigures][y],
                   *people = l->pixels[kMilSprites][y], *view = l->pixels[kMilView][y];
    if (y < kMilFieldHeight / 2 || !box) tones.count = 0;
    for (int x = kOpen; x < kMilFieldWidth - kOpen; x++) {
      if (text[x] >> 24 || menu[x] >> 24 || front[x] >> 24 || people[x] >> 24) continue;
      NoteTone(&tones, view[x] >> 24 ? view[x] : kClear, field[x] | 0xFF000000u);
    }
    for (int x = 0; x < kMilFieldWidth; x++, field++, out++) {
      if (!((text[x] | menu[x] | (box ? front[x] : 0)) >> 24)) {
        *out = *field | 0xFF000000u;
        continue;
      }
      uint32_t p = people[x];
      if (!(p >> 24) && !box) p = front[x];
      if (!(p >> 24)) p = Tone(&tones, view[x] >> 24 ? view[x] : kClear);
      *out = p | 0xFF000000u;
    }
  }
  Steady(view_out);
}
