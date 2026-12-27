#include "ui/text_layer.h"

#include "gfx/layers.h"

enum { kHidden = 0xFFFF };

int MilTextLayer_Rows(const MilTextLayer *l) { return l->high ? 64 : 32; }

uint16_t MilTextLayer_Cell(const MilTextLayer *l, int row, int column) {
  const int right = l->wide && column & 32, below = l->high && row & 32;
  const int at = l->map + (row & 31) * 32 + (column & 31) + (right ? 0x400 : 0) +
                 (below ? (l->wide ? 0x800 : 0x400) : 0);
  return MilLayers_Vram()[at & 0x7FFF];
}

void MilTextLayer_Read(MilTextLayer *l, int layer, int height) {
  const MilScanline *lines = MilLayers_Scanlines();
  l->layer = layer;
  l->shown = false;
  for (int y = height - 1; y >= 0; y--) { /* a picture above the text may be on the same background: the text counts */
    const MilScanline *s = &lines[y < kMilFieldHeight ? y : kMilFieldHeight - 1];
    l->source[y] = kHidden;
    if (y >= kMilFieldHeight || s->mode > 1 || !(s->enabled >> layer & 1) || (s->mode && layer == 3)) continue;
    if (!l->shown) {
      l->shown = true;
      l->map = s->map[layer], l->tiles = s->tiles[layer];
      l->depth = s->mode == 0 || layer == 2 ? 2 : 4;
      l->wide = s->wide >> layer & 1, l->high = s->high >> layer & 1;
      l->scroll_x = s->scroll_x[layer] & (l->wide ? 0x1FF : 0xFF);
    }
    if (s->map[layer] == l->map) l->source[y] = s->scroll_y[layer] & (8 * MilTextLayer_Rows(l) - 1);
  }
}

int MilTextLayer_Pixel(const MilTextLayer *l, int x, int y) {
  if (!l->shown || l->source[y] == kHidden) return 0;
  const uint16_t *vram = MilLayers_Vram();
  const int line = l->source[y], column = x + l->scroll_x;
  const uint16_t cell = MilTextLayer_Cell(l, line >> 3, column >> 3);
  const int across = cell & 0x4000 ? column & 7 : 7 - (column & 7), down = cell & 0x8000 ? 7 - (line & 7) : line & 7;
  const uint32_t at = l->tiles + (cell & 0x3FF) * (uint32_t)(4 * l->depth) + (uint32_t)down;
  const uint16_t low = vram[at & 0x7FFF];
  int pixel = (low >> across & 1) | (low >> (8 + across) & 1) << 1;
  if (l->depth == 4) {
    const uint16_t high = vram[(at + 8) & 0x7FFF];
    pixel |= (high >> across & 1) << 2 | (high >> (8 + across) & 1) << 3;
  }
  return pixel;
}

int MilTextLayer_RowTop(const MilTextLayer *l, int row, int height) {
  int y = height - 1;
  while (y >= 0 && l->source[y] >> 3 != row) y--;
  while (y > 0 && l->source[y - 1] >> 3 == row && l->source[y - 1] < l->source[y]) y--;
  return y < 0 ? -1 : y - (l->source[y] & 7);
}
