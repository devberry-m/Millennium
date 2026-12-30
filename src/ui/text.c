#include "ui/text.h"

#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "gfx/layers.h"
#include "snes/ppu.h"
#include "ui/box.h"
#include "ui/names.h"
#include "ui/script.h"
#include "ui/text_layer.h"

enum {
  kTextSize = 13, /* native pixels; the letters are 8 high in the middle of that */
  kLetterHeight = 8, kAbove = (kTextSize - kLetterHeight) / 2,
  kFont = 0x5000, /* where the letters are in video memory */
  kPaper = 1,      /* the colour behind the game's letters; the letters are the ones above it */
};

/* The backgrounds of the picture being drawn. Text is on the first one, the third and the fourth. */
static MilTextLayer s_layer[4];

static unsigned Luma(uint32_t p) { return (p >> 16 & 255) + (p >> 8 & 255) * 2 + (p & 255); }

static bool s_alone; /* the frame is drawn without what is in front of it */

/* Whether a background in front hides this pixel. Good enough for the windows the game opens over its text. */
static bool Covered(int layer, int x, int y) {
  if (s_alone || x < 0 || x >= kMilFieldWidth || y < 0 || y >= kMilFieldHeight) return false;
  const MilTextLayer *third = &s_layer[2];
  if (layer == 0) return third->shown && MilLayers_Scanlines()[y].mode == 1 && MilTextLayer_Pixel(third, x, y) &&
      MilTextLayer_Cell(third, third->source[y] >> 3, (x + third->scroll_x) >> 3) & 0x2000;
  return MilTextLayer_Pixel(&s_layer[0], x, y) != 0;
}

/* ---- Pixels that were in front of the text go back there ---- */

typedef struct Area { int x0, y0, x1, y1; } Area; /* native pixels, the ends not included */

static uint32_t *s_kept;
static size_t s_kept_room;

static void Keep(const MilCanvas *c) {
  const size_t size = (size_t)c->width * (size_t)c->height;
  if (size > s_kept_room) {
    free(s_kept);
    s_kept = malloc(size * sizeof(*s_kept));
    s_kept_room = s_kept ? size : 0;
  }
  if (s_kept) memcpy(s_kept, c->pixels, size * sizeof(*s_kept));
}

static void PutBack(MilCanvas *c, int scale, int layer, Area a) {
  if (!s_kept) return;
  for (int y = a.y0 < 0 ? 0 : a.y0; y < a.y1 && y < kMilFieldHeight && (y + 1) * scale <= c->height; y++)
    for (int x = a.x0 < 0 ? 0 : a.x0; x < a.x1 && x < kMilFieldWidth && (x + 1) * scale <= c->width; x++) {
      if (!Covered(layer, x, y)) continue;
      for (int i = y * scale; i < (y + 1) * scale; i++)
        memcpy(c->pixels + (size_t)i * c->width + (size_t)(x * scale), s_kept + (size_t)i * c->width + (size_t)(x * scale),
               (size_t)scale * sizeof(*s_kept));
    }
}

/* All pixels of these rows, whatever is in front. */
static void PutBackRows(MilCanvas *c, int scale, int x0, int x1, int y0, int y1) {
  if (!s_kept) return;
  for (int i = (y0 < 0 ? 0 : y0) * scale; i < y1 * scale && i < c->height; i++)
    memcpy(c->pixels + (size_t)i * c->width + (size_t)(x0 * scale), s_kept + (size_t)i * c->width + (size_t)(x0 * scale),
           (size_t)((x1 - x0) * scale) * sizeof(*s_kept));
}

/* Paints over the letters in one cell with what is behind them, and returns their colour if it is brighter than `ink`.
 * Only on lines that show `row` of the map: some pages push the rows into each other. `mark`: the cell above the letters
 * may also have the edge of a card in it, a line without a gap. */
static uint32_t Wipe(MilCanvas *c, int scale, int layer, int row, int left, int top, uint32_t ink, bool mark) {
  const MilTextLayer *l = &s_layer[layer];
  const int x0 = left < 0 ? 0 : left, x1 = left + 8 < kMilFieldWidth ? left + 8 : kMilFieldWidth;
  if (x0 >= x1) return ink;
  for (int y = top < 0 ? 0 : top; y < top + 8 && y < kMilFieldHeight && (y + 1) * scale <= c->height; y++) {
    int paper = -1;
    if (l->source[y] >> 3 != row) continue;
    for (int x = x0; x < x1 && (x + 1) * scale <= c->width && paper < 0; x++)
      if (MilTextLayer_Pixel(l, x, y) <= kPaper && !Covered(layer, x, y)) paper = x;
    if (paper < 0 && mark) continue;
    for (int x = x0; x < x1 && (x + 1) * scale <= c->width; x++) {
      if (MilTextLayer_Pixel(l, x, y) <= kPaper || Covered(layer, x, y)) continue;
      uint32_t *at = c->pixels + (size_t)y * (size_t)scale * (size_t)c->width + (size_t)(x * scale);
      const uint32_t color = *at;
      const uint32_t behind = paper < 0 ? 0xFF000000 : c->pixels[(size_t)y * (size_t)scale * (size_t)c->width + (size_t)(paper * scale)];
      if (Luma(color) > Luma(ink)) ink = color;
      for (int i = 0; i < scale; i++)
        for (int j = 0; j < scale; j++) at[(size_t)i * c->width + j] = behind;
    }
  }
  return ink;
}

/* ---- The message box ---- */

enum { kMaxLines = 12 };

typedef struct Lines {
  int count;
  char *line[kMaxLines];
  char text[3 * kMilMaxEnglish];
} Lines;

/* Breaks the text at spaces so that every line fits. */
static void Wrap(Lines *w, int size, int width) {
  char *text = w->text;
  w->count = 0;
  while (*text && w->count < kMaxLines) {
    char *line = text, *space = NULL, *s = text;
    for (;; s++) {
      if (*s && *s != ' ' && *s != '\n') continue;
      const char end = *s;
      *s = 0;
      const bool fits = MilCanvas_TextWidth(size, line) <= width;
      if (!fits && space) {
        *s = end;
        *space = 0;
        text = space + 1;
        break;
      }
      if (end != ' ') {
        text = end ? s + 1 : s;
        break;
      }
      *s = ' ';
      space = s;
    }
    w->line[w->count++] = line;
  }
}

/* The window for YES and NO can lie over a corner of the box. */
static bool IsOfBox(int x, int y) {
  const MilTextLayer *l = &s_layer[0];
  const int tile = (MilTextLayer_Cell(l, l->source[y] >> 3, (x + l->scroll_x) >> 3 & 31) & 0x3FF) - kBoxTile;
  return tile >= 0 && tile < kBoxColumns * kBoxRows;
}

/* The mark that there is another page: a small triangle in the corner of the box. */
static void DrawMore(MilCanvas *c, int scale, int right, int bottom, uint32_t ink) {
  for (int y = 0; y < 3 * scale; y++)
    for (int x = y; x < 6 * scale - y; x++) {
      const int at_x = right * scale + x, at_y = (bottom - 3) * scale + y;
      if (at_x < c->width && at_y < c->height) c->pixels[(size_t)at_y * (size_t)c->width + (size_t)at_x] = ink;
    }
}

static void DrawBox(MilCanvas *c, int scale) {
  static char whole[3 * kMilMaxEnglish];
  static Lines w;
  static uint32_t last_ink = 0xFF000000;
  const int height = c->height / scale, size = kTextSize * scale;
  int left = 0, top = 0, right = 0, bottom = 0, shown = 0, gone = 0; /* pixels that the text has moved up, on its way out */
  if (!MilBox_Find(&s_layer[0], height, &left, &top, &right, &bottom)) return;
  if (!MilBox_Text(whole, sizeof(whole), &shown) && !MilBox_Leaving(whole, sizeof(whole), &shown, &gone)) return;
  const Area area = {left, top, right, bottom};
  uint32_t ink = 0xFF000000;
  Keep(c);
  int over_left = right, over_top = bottom;
  for (int y = top; y < bottom; y += 8)
    for (int x = left; x < right; x += 8) {
      if (IsOfBox(x, y)) ink = Wipe(c, scale, 0, s_layer[0].source[y] >> 3, x, y, ink, false);
      else over_left = x < over_left ? x : over_left, over_top = y < over_top ? y : over_top;
    }
  if (gone && ink == 0xFF000000) ink = last_ink; /* the original may have fewer lines, and be out already */
  last_ink = ink;
  if (ink == 0xFF000000 || !shown) return; /* the window is still opening, or was opened anew */

  /* Three lines as the game has them, or more that are closer together; and narrower letters if that is not enough. */
  const int room = (bottom - top) / 8 * 8, most = room / 9;
  MilLetters letters = kMilLetters_Usual;
  for (;; letters++) {
    MilFont_Tighten(letters);
    strcpy(w.text, whole);
    Wrap(&w, size, (right - left - 2) * scale);
    if (w.count > (over_top - top) / 16) strcpy(w.text, whole), Wrap(&w, size, (over_left - left - 2) * scale);
    if (w.count <= most || letters == kMilLetters_Narrow) break;
  }
  int pitch = 16;
  if (w.count * pitch > room) pitch = w.count <= most ? room / w.count : 9;
  int last = 0; /* the line that is typed now */
  while (last + 1 < w.count && w.line[last + 1] - w.text < shown) last++;
  const int first = last + 1 > most ? last + 1 - most : 0;
  for (int i = first; i <= last; i++) {
    const int start = (int)(w.line[i] - w.text), len = (int)strlen(w.line[i]);
    if (start + len > shown) {
      int cut = shown > start ? shown - start : 0;
      while (cut > 0 && ((uint8_t)w.line[i][cut] & 0xC0) == 0x80) cut--;
      w.line[i][cut] = 0;
    }
    const int y = top + (i - first) * pitch + (pitch - kLetterHeight) / 2 - gone;
    if (y + kLetterHeight + kAbove <= top) continue;
    MilCanvas_Text(c, left * scale, (y - kAbove) * scale - scale / 2, size, ink, w.line[i]);
  }
  MilFont_Tighten(kMilLetters_Usual);
  if (gone) PutBackRows(c, scale, left, right, top - kTextSize, top);
  PutBack(c, scale, 0, area);
  if (!gone && MilBox_HasMore()) DrawMore(c, scale, right, bottom, ink);
}

/* ---- Names ---- */

/* The width a name may take: up to the next text or frame, less a small gap. */
static int NameRoom(const MilTextLayer *l, const MilTextRow *row, int first, int last) {
  enum { kGap = 2 };
  int next = last + 1;
  while (next < 31) {
    const int tile = MilTextLayer_Cell(l, row->map_row, next) & 0x3FF;
    if (tile && tile != kMilBlank && tile != 0xFF) break;
    next++;
  }
  return (next - first) * 8 - kGap;
}

static bool IsTooWide(int size, const char *text, int width, MilLetters letters) {
  MilFont_Tighten(letters);
  const bool wide = MilCanvas_TextWidth(size, text) > width;
  MilFont_Tighten(kMilLetters_Usual);
  return wide;
}

/* The mark above a letter. The row it is in may show only a part of itself. */
static void WipeMark(MilCanvas *c, int scale, int layer, int row, int left, int top) {
  const MilTextLayer *l = &s_layer[layer];
  int first = top;
  while (first > 0 && first > top - 8 && l->source[first - 1] >> 3 == row) first--;
  Wipe(c, scale, layer, row, left, first, 0, true);
}

static void DrawNames(MilCanvas *c, int scale, int layer) {
  static MilNames names[4];
  MilNames *n = &names[layer];
  const MilTextLayer *l = &s_layer[layer];
  const int height = c->height / scale, size = kTextSize * scale;
  MilNames_Read(n, l, height);
  if (!n->labels) return;
  Keep(c);
  for (int i = 0; i < n->labels; i++) {
    const MilLabel *label = &n->label[i];
    const MilTextRow *row = &n->rows[label->row];
    const int top = MilTextLayer_RowTop(l, row->map_row, height), left = label->first * 8 - l->scroll_x;
    uint32_t ink = 0xFF000000;
    if (top < 0 || !label->english) continue;
    for (int x = label->first; x <= label->last; x++) {
      if (row->cells[x] >> 8) WipeMark(c, scale, layer, row->map_row - 1, x * 8 - l->scroll_x, top);
      ink = Wipe(c, scale, layer, row->map_row, x * 8 - l->scroll_x, top, ink, false);
    }
    if (ink == 0xFF000000) continue;
    const int room = NameRoom(l, row, label->first, label->last);
    const char *text = label->english;
    if (label->brief && IsTooWide(size, text, room * scale, kMilLetters_Close)) text = label->brief;
    MilLetters letters = kMilLetters_Usual;
    while (letters < kMilLetters_Narrow && IsTooWide(size, text, room * scale, letters)) letters++;
    MilFont_Tighten(letters);
    MilCanvas_Text(c, left * scale, (top - kAbove) * scale - scale / 2, size, ink, text);
    MilFont_Tighten(kMilLetters_Usual);
    PutBack(c, scale, layer, (Area){left, top - 8, left + room, top + 9});
  }
}

void MilText_Draw(MilCanvas *c, int scale) {
  const int height = c->height / scale;
  if (!MilScript_Load() || height > 256 || PPU_forcedBlank(g_ppu) || PPU_mode(g_ppu) > 1) return;
  for (int i = 0; i < 4; i++) MilTextLayer_Read(&s_layer[i], i, height);
  if (PPU_mode(g_ppu) == 0) DrawNames(c, scale, 3);
  if (s_layer[1].shown && s_layer[1].tiles == kFont) DrawNames(c, scale, 1); /* the pages with somebody's figures */
  DrawNames(c, scale, 2);
  DrawBox(c, scale);
}

void MilText_DrawFrame(MilCanvas *c, int scale) {
  if (!MilScript_Load() || PPU_forcedBlank(g_ppu) || PPU_mode(g_ppu) > 1) return;
  for (int i = 0; i < 4; i++) MilTextLayer_Read(&s_layer[i], i, c->height / scale);
  s_alone = true;
  DrawNames(c, scale, 2);
  s_alone = false;
}
