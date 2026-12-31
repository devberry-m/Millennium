#include <math.h>

#include "config/runtime_config.h"
#include "remaster/ui.h"

/* The look of the remaster layout, put together from what the game's own menus are made of: the slate plates around the
 * scene, the green grid of the computer on the pages, black windows with a light frame, the thin red cursor and the
 * meters in small blocks. */

static uint32_t Pick(uint32_t usual, uint32_t contrast) {
  return g_mil_config.high_contrast && contrast ? contrast : usual;
}
uint32_t MilTheme_Edge(void) { return Pick(0xFF5A6B73, 0xFFFFFFFF); }
uint32_t MilTheme_Text(void) { return Pick(0xFFE7EFE7, 0xFFFFFFFF); }
uint32_t MilTheme_Dim(void) { return Pick(0xFFA3B8B5, 0xFFFFFFFF); }
uint32_t MilTheme_Gold(void) { return 0xFFFFB529; }
uint32_t MilTheme_Good(void) { return 0xFF39DE84; }
uint32_t MilTheme_Bad(void) { return 0xFFFF6352; }
uint32_t MilTheme_Law(void) { return 0xFF5AADFF; }
uint32_t MilTheme_Neutral(void) { return 0xFFD6D6C6; }
uint32_t MilTheme_Chaos(void) { return 0xFFFF6352; }
uint32_t MilTheme_Skill(bool in_hp) { return in_hp ? 0xFFFFAD18 : 0xFF21DE7B; }

uint32_t MilTheme_RowInk(bool chosen, uint32_t color) {
  return chosen && color != MilTheme_Gold() ? 0xFFFFFFFF : color;
}

uint32_t MilTheme_Alignment(MilAlignment alignment) {
  return alignment == kMilAlignment_Law ? MilTheme_Law() : alignment == kMilAlignment_Chaos
      ? MilTheme_Chaos() : MilTheme_Neutral();
}

/* ---- The game's own parts, in its own colors ---- */

static const uint32_t kBlack = 0xFF000000, kLine = 0xFFE7E7E7, kFrameLit = 0xFFE7EFE7, kFrameShade = 0xFF637363,
                      kTab = 0xFF63737B, kTabShade = 0xFF39474A, kTabRed = 0xFFBD0000, kMark = 0xFFD61010,
                      kCursor = 0xFFC60808, kCursorGround = 0xFF2B0204;

static MilTone s_tone;
static bool s_see_through;
void MilUi_SetTone(MilTone tone) { s_tone = tone; }
void MilUi_SeeThrough(bool on) { s_see_through = on; }

static uint32_t Slate(void) {
  static const uint32_t kSlate[] = {[kMilTone_Walk] = 0xFF212929, [kMilTone_Person] = 0xFF182931, [kMilTone_Fusion] = 0xFF292921};
  return Pick(kSlate[s_tone], kBlack);
}
static uint32_t SlateLit(void) { return s_tone == kMilTone_Fusion ? 0xFF6B6B5A : 0xFF5A6B73; }

static uint32_t Shade(uint32_t color, uint32_t toward, float t) {
  uint32_t out = 0xFF000000u;
  for (int shift = 0; shift < 24; shift += 8) {
    const float from = (float)(color >> shift & 255), to = (float)(toward >> shift & 255);
    out |= (uint32_t)(from + (to - from) * t + 0.5f) << shift;
  }
  return out;
}

/* A frame `dots` thick just inside the box; the right and the lower side may have a colour of their own. */
static void Frame(MilPaint *p, float x, float y, float w, float h, float dots, uint32_t color, uint32_t far) {
  const float d = MilPaint_Dot(p, dots);
  MilPaint_Fill(p, x, y, w, d, color);
  MilPaint_Fill(p, x, y + d, d, h - d, color);
  MilPaint_Fill(p, x + w - d, y + d, d, h - d, far);
  MilPaint_Fill(p, x + d, y + h - d, w - 2 * d, d, far);
}

static void Around(MilPaint *p, float x, float y, float w, float h, uint32_t color, uint32_t far) {
  const float d = MilPaint_Dot(p, 1);
  Frame(p, x - d, y - d, w + 2 * d, h + 2 * d, 1, color, far);
}

/* The dark side of an edge. Black on black needs the whole outline. */
static uint32_t Unlit(uint32_t lit) { return g_mil_config.high_contrast ? lit : kBlack; }

/* A plate of the frame: lit from the upper left, with a black joint around it. */
static void Plate(MilPaint *p, float x, float y, float w, float h, uint32_t fill, uint32_t lit) {
  const float d = MilPaint_Dot(p, 1);
  Around(p, x, y, w, h, kBlack, kBlack);
  MilPaint_Fill(p, x, y, w, h, fill);
  if (g_mil_config.high_contrast) {
    Frame(p, x, y, w, h, 1, lit, lit);
    return;
  }
  MilPaint_Fill(p, x, y, w, d, lit);
  MilPaint_Fill(p, x, y, d, h, lit);
}

/* The screen of the computer: squares of light on black, brighter from row to row toward `bottom`, and toward `top` as
 * well unless that is negative. */
static void Grid(MilPaint *p, float x, float y, float w, float h, float top, float bottom) {
  enum { kSteps = 7, kCell = 12 };
  static const uint32_t kLight[kSteps + 2] = {0x000000, 0x000800, 0x001000, 0x001800, 0x002100, 0x002900, 0x003100, 0x003900, 0x004A00};
  const float d = MilPaint_Dot(p, 1), cell = kCell * d, first = top < 0 ? y : top;
  if (g_mil_config.high_contrast) {
    MilPaint_Fill(p, x, y, w, h, kBlack);
    return;
  }
  const uint32_t alpha = s_see_through ? 0xC4000000 : 0xFF000000;
  for (float row = floorf((y - first) / cell) * cell + first; row < y + h; row += cell) {
    const float from = fmaxf(row, y), to = fminf(row + cell, y + h);
    if (to <= from) continue;
    const int above = top < 0 ? 0 : kSteps - (int)((row - top) / cell + 0.01f);
    const int below = kSteps - (int)ceilf((bottom - row - cell) / cell - 0.01f);
    int step = above > below ? above : below;
    step = step < 0 ? 0 : step > kSteps ? kSteps : step;
    const uint32_t line = kLight[step < 1 ? 2 : step + 1] | alpha;
    MilPaint_Fill(p, x, from, w, to - from, kLight[step] | alpha);
    if (row + cell <= y + h + 0.5f && row + cell - d >= y) MilPaint_Fill(p, x, row + cell - d, w, d, line);
    for (float at = floorf(x / cell) * cell; at < x + w; at += cell)
      if (at >= x && at + d <= x + w) MilPaint_Fill(p, at, from, d, to - from, line);
  }
}

/* Let into the frame, so the light is on the far sides. All of a page's screens are parts of one grid. */
static void Screen(MilPaint *p, float x, float y, float w, float h) {
  enum { kHeader = 104, kFooter = 26 };
  Around(p, x, y, w, h, Unlit(SlateLit()), SlateLit());
  Grid(p, x, y, w, h, kHeader, p->height - kFooter);
}

void MilUi_MapScreen(MilPaint *p, float x, float y, float w, float h) {
  Around(p, x, y, w, h, Unlit(SlateLit()), SlateLit());
  Grid(p, x, y, w, h, -1, y + h);
}

/* The frame of a list, two dots wide and beveled where its corners meet. */
static void List(MilPaint *p, float x, float y, float w, float h, uint32_t lit, uint32_t shade) {
  const float d = MilPaint_Dot(p, 1);
  Around(p, x, y, w, h, kBlack, kBlack);
  Frame(p, x, y, w, h, 2, lit, shade);
  MilPaint_Fill(p, x, y + h - 2 * d, w, 2 * d, shade);
  MilPaint_Fill(p, x, y + h - 2 * d, 2 * d, d, lit);
  MilPaint_Fill(p, x + 2 * d, y + 2 * d, w - 4 * d, h - 4 * d, kBlack);
}

void MilUi_Box(MilPaint *p, MilBox kind, float x, float y, float w, float h, uint32_t edge) {
  const bool marked = edge && edge != MilTheme_Edge();
  const float d = MilPaint_Dot(p, 1);
  switch (kind) {
    case kMilBox_Plate: case kMilBox_Button: Plate(p, x, y, w, h, Slate(), SlateLit()); break;
    case kMilBox_Card:
      Plate(p, x, y, w, h, Slate(), SlateLit());
      if (marked) Frame(p, x, y, w, h, 2, kMark, kMark);
      break;
    case kMilBox_Inset:
      Screen(p, x, y, w, h);
      if (marked) Frame(p, x, y, w, h, 1, kLine, kLine);
      break;
    case kMilBox_Chosen:
      Plate(p, x, y, w, h, kTab, kTabShade);
      MilPaint_Fill(p, x, y + h - d, w, d, kLine);
      MilPaint_Fill(p, x + w - d, y, d, h, kLine);
      break;
    case kMilBox_ChosenCommand:
      Plate(p, x, y, w, h, Slate(), SlateLit());
      MilPaint_Fill(p, x + 3 * d, y + 3 * d, w - 5 * d, h - 5 * d, kTabRed);
      break;
    case kMilBox_List: List(p, x, y, w, h, marked ? edge : kFrameLit, marked ? edge : kFrameShade); break;
    case kMilBox_Tag:
      Around(p, x, y, w, h, kBlack, kBlack);
      MilPaint_Fill(p, x, y, w, h, kBlack);
      if (edge) Frame(p, x, y, w, h, 1, marked ? edge : SlateLit(), marked ? edge : SlateLit());
      break;
    case kMilBox_Window:
      Around(p, x, y, w, h, kBlack, kBlack);
      MilPaint_Fill(p, x, y, w, h, kBlack);
      Frame(p, x, y, w, h, 1, marked ? edge : kLine, marked ? edge : kLine);
      break;
  }
}

/* The red line that the game draws around what is chosen. */
void MilUi_Cursor(MilPaint *p, float x, float y, float w, float h) {
  MilPaint_Fill(p, x, y, w, h, kCursorGround);
  Frame(p, x, y, w, h, 1, kCursor, kCursor);
}

/* One block of a meter: lit from the upper left. */
static void Block(MilPaint *p, float x, float y, float w, float h, uint32_t deep, uint32_t light) {
  const float d = MilPaint_Dot(p, 1);
  MilPaint_Fill(p, x, y, w, h, Shade(deep, kBlack, 0.45f));
  MilPaint_Fill(p, x, y, w - d, h - d, Shade(deep, light, 0.25f));
  MilPaint_Fill(p, x, y, w, d, light);
  MilPaint_Fill(p, x, y, d, h - d, light);
}

/* The blocks need some height to look like that; a thin meter grows both ways. */
static void Grow(const MilPaint *p, float *y, float *h) {
  const float least = MilPaint_Dot(p, 4);
  if (*h < least) *y -= (least - *h) / 2, *h = least;
}

/* How wide a block is with the gap after it, so that a whole number of them fills the meter. */
static float Blocks(const MilPaint *p, float w, int *count) {
  const float d = MilPaint_Dot(p, 1), pitch = w < 120 ? 3 * d : 4 * d;
  *count = (int)((w + d) / pitch);
  if (*count < 1) *count = 1;
  return pitch;
}

void MilUi_Gauge(MilPaint *p, float x, float y, float w, float h, float part, uint32_t from, uint32_t to) {
  static const uint32_t kEmpty = 0xFF060A0A, kEmptyLight = 0xFF3F4E4A;
  part = part < 0 ? 0 : part > 1 ? 1 : part;
  int count;
  Grow(p, &y, &h);
  const float pitch = Blocks(p, w, &count), block = pitch - MilPaint_Dot(p, 1);
  int lit = (int)lroundf(part * (float)count);
  if (part > 0 && !lit) lit = 1;
  if (part < 1 && lit == count) lit = count - 1;
  for (int i = 0; i < count; i++) Block(p, x + (float)i * pitch, y, block, h, i < lit ? from : kEmpty, i < lit ? to
                                        : kEmptyLight);
}

void MilUi_AbilityGauge(MilPaint *p, float x, float y, float w, float h, float part) {
  MilUi_Gauge(p, x, y, w, h, part, 0xFFAD0000, 0xFFFF7363);
}

/* Law on the left, chaos on the right; `neutral` and `chaos` are where the sides begin. */
void MilUi_AlignmentScale(MilPaint *p, float x, float y, float w, float h, float neutral, float chaos) {
  int count;
  Grow(p, &y, &h);
  const float pitch = Blocks(p, w, &count), block = pitch - MilPaint_Dot(p, 1);
  for (int i = 0; i < count; i++) {
    const float at = (float)i * pitch, middle = at + block / 2;
    const float inward = middle < neutral ? middle / neutral : middle < chaos ? 0 : (w - middle) / (w - chaos);
    const uint32_t color = Shade(middle < neutral ? 0xFF2173DE : middle < chaos ? 0xFF8C8C84 : 0xFFD62118, kBlack,
                                 0.6f * inward);
    Block(p, x + at, y, block, h, Shade(color, kBlack, 0.35f), color);
  }
}

/* ---- What a page stands on ---- */

void MilUi_Ground(MilPaint *p, float x, float y, float w, float h) { MilPaint_Ground(p, x, y, w, h, Slate()); }

void MilUi_Page(MilPaint *p) {
  const float d = MilPaint_Dot(p, 1);
  MilUi_Ground(p, 0, 0, p->width, p->height);
  for (int i = 0; i < 2; i++) { /* the bars at the sides, and the one between them */
    const float at = i ? p->width - 7 * d : 6 * d;
    MilPaint_Fill(p, at, 0, d, p->height, kBlack);
    MilPaint_Fill(p, at + d, 0, d, p->height, SlateLit());
  }
  MilPaint_Fill(p, 8 * d, p->height - 6 * d, p->width - 15 * d, d, kBlack);
  MilPaint_Fill(p, 8 * d, p->height - 5 * d, p->width - 15 * d, d, SlateLit());
}

void MilUi_Header(MilPaint *p, float h) { Plate(p, 0, 0, p->width, h - MilPaint_Dot(p, 1), Slate(), SlateLit()); }

/* Where the game's picture ends and the page below it begins. */
void MilUi_Sill(MilPaint *p, float x, float y, float w, float h) {
  const float d = MilPaint_Dot(p, 1);
  const bool flat = w > h;
  MilPaint_Fill(p, x, y, flat ? w : d, flat ? d : h, kBlack);
  MilPaint_Fill(p, flat ? x : x + d, flat ? y + d : y, flat ? w : d, flat ? d : h, SlateLit());
}
