#include <stdlib.h>
#include "remaster/options.h"

/* The pictures on the cards of the presets: a hall and the screens around it, in a few shapes. Nothing in them comes
 * from the game. */

enum { kW = kMilCardWidth, kH = kMilCardHeight };
static const uint32_t kSlate = 0xFF212929, kSlateLit = 0xFF5A6B73, kLine = 0xFFE7E7E7, kGold = 0xFFFFB529, kGood = 0xFF39DE84,
    kBlue = 0xFF5282E6, kDim = 0xFFA3B8B5, kTab = 0xFF63737B, kCursor = 0xFFC60808, kCursorGround = 0xFF2B0204,
    kArrow = 0xFFFFEF00, kBlack = 0xFF000000;

/* A rectangle by its first and last pixels, and one with a line around it. */
static void Rect(MilPaint *p, int x0, int y0, int x1, int y1, uint32_t color) {
  MilPaint_Fill(p, (float)x0, (float)y0, (float)(x1 - x0 + 1), (float)(y1 - y0 + 1), color);
}

static void Framed(MilPaint *p, int x0, int y0, int x1, int y1, uint32_t fill, uint32_t line) {
  Rect(p, x0, y0, x1, y1, line);
  Rect(p, x0 + 1, y0 + 1, x1 - 1, y1 - 1, fill);
}

static void Box(MilPaint *p, int x0, int y0, int x1, int y1, uint32_t fill, uint32_t line) {
  Rect(p, x0 - 1, y0 - 1, x1 + 1, y1 + 1, kBlack);
  Framed(p, x0, y0, x1, y1, fill, line);
}

/* A plate of the frame, lit from the upper left. */
static void Plate(MilPaint *p, int x0, int y0, int x1, int y1) {
  Rect(p, x0 - 1, y0 - 1, x1 + 1, y1 + 1, kBlack);
  Rect(p, x0, y0, x1, y1, kSlateLit);
  Rect(p, x0 + 1, y0 + 1, x1, y1, kSlate);
}

/* A screen of the computer: a grid that is green toward the bottom. */
static void Screen(MilPaint *p, int x0, int y0, int x1, int y1) {
  enum { kCell = 6, kSteps = 4 };
  static const uint32_t kLight[] = {0xFF000000, 0xFF001000, 0xFF001C00, 0xFF002900, 0xFF003600};
  Rect(p, x0 - 1, y0 - 1, x1 + 1, y1 + 1, kSlateLit);
  for (int y = y0; y <= y1; y++) {
    const int up = kSteps - (y1 - y) / kCell, step = up < 0 ? 0 : up;
    Rect(p, x0, y, x1, y, (y1 - y) % kCell ? kLight[step] : kLight[step < 1 ? 1 : step == kSteps ? kSteps : step + 1]);
    for (int x = x0 + kCell - 1; x <= x1; x += kCell) Rect(p, x, y, x, y, kLight[step < 1 ? 1 : step == kSteps ? kSteps : step + 1]);
  }
}

/* A line of writing seen from afar: the lengths of its words, up to a 0. */
static void Words(MilPaint *p, int x, int y, const int *lengths, uint32_t color) {
  for (; *lengths; x += *lengths++ + 2) Rect(p, x, y, x + *lengths - 1, y + 1, color);
}
#define WORDS(x, y, color, ...) Words(p, x, y, (const int[]){__VA_ARGS__, 0}, color)

/* A hall with a door at its end. */
static void Hall(MilPaint *p, int left, int top, int w, int h) {
  enum { kDepth = 4 };
  static const float kFar[kDepth + 1] = {0, .22f, .42f, .58f, .70f};
  static const uint32_t kColors[kDepth][4] = { /* left wall, right wall, floor, ceiling */
    {0xFF565048, 0xFF423E3A, 0xFF601A14, 0xFF262222}, {0xFF4A443E, 0xFF363230, 0xFF521410, 0xFF201D1D},
    {0xFF3C3834, 0xFF2C2928, 0xFF42100D, 0xFF1B1818}, {0xFF2E2B29, 0xFF22201F, 0xFF320C0A, 0xFF161414}};
  float x0 = (float)left, y0 = (float)top, x1 = (float)(left + w), y1 = (float)(top + h);
  Rect(p, left, top, left + w - 1, top + h - 1, kBlack);
  for (int i = 0; i < kDepth; i++) {
    const float t = kFar[i + 1], nx0 = (float)left + (float)w / 2 * t, nx1 = (float)(left + w) - (float)w / 2 * t;
    const float ny0 = (float)top + (float)h * .42f * t, ny1 = (float)(top + h) - (float)h * .36f * t;
    const MilPoint sides[4][4] = {{{x0, y0}, {nx0, ny0}, {nx0, ny1}, {x0, y1}},
                                     {{x1, y0}, {nx1, ny0}, {nx1, ny1}, {x1, y1}},
                                     {{x0, y1}, {nx0, ny1}, {nx1, ny1}, {x1, y1}},
                                     {{x0, y0}, {nx0, ny0}, {nx1, ny0}, {x1, y0}}};
    for (int k = 0; k < 4; k++) MilPaint_Shape(p, sides[k], 4, kColors[i][k]);
    x0 = nx0, y0 = ny0, x1 = nx1, y1 = ny1;
  }
  Framed(p, (int)x0, (int)y0, (int)x1 - 1, (int)y1 - 1, 0xFF1E1C1E, 0xFF782216);
  const int middle = (int)((x0 + x1) / 2);
  Framed(p, middle - 6, (int)y0 + 4, middle + 6, (int)y1 - 1, 0xFF0C0A0E, 0xFF967E46);
  Rect(p, middle + 3, (int)((y0 + y1) / 2) + 2, middle + 3, (int)((y0 + y1) / 2) + 2, kGold);
}

/* The moon, a quest and the party as the game shows them, in as many dots as fit here. */
static void Moon(MilPaint *p, int x, int y, bool full) {
  static const int kHalf[] = {4, 4, 3, 3, 1}, kDark[] = {5, 5, 4, 4, 1}; /* from the middle on */
  for (int row = -4; row <= 4; row++) {
    const int half = kHalf[abs(row)], dark = kDark[abs(row)];
    Rect(p, x - half, y + row, x + half, y + row, row < -1 ? 0xFFE7DF94 : row < 1 ? 0xFFD6AD73 : 0xFF9C7331);
    if (!full) Rect(p, x - half, y + row, x - half + dark - 1, y + row, 0xFF3A3A3C);
  }
  if (full) Rect(p, x - 2, y - 2, x, y - 1, kLine);
}

/* The screen of 1994. */
static void Original(MilPaint *p) {
  enum { kLeft = 25, kWide = 146, kAcross = 3, kCards = 6, kCardWide = 43, kCardHigh = 17 };
  static const int kNames[] = {15, 12, 18, 10};
  Rect(p, 0, 0, kW - 1, kH - 1, kBlack);
  Plate(p, kLeft, 0, kLeft + kWide - 1, kH - 1);
  Hall(p, kLeft + 9, 5, 128, 55);
  Plate(p, kLeft + 1, 1, kLeft + 36, 17);
  Moon(p, kLeft + 27, 9, true);
  WORDS(kLeft + 5, 8, kLine, 13);
  Plate(p, kLeft + 104, 1, kLeft + 144, 17);
  WORDS(kLeft + 110, 5, kLine, 9, 14);
  WORDS(kLeft + 110, 11, kLine, 12, 11);
  for (int i = 0; i < kCards; i++) {
    const int x = kLeft + 6 + i % kAcross * (kCardWide + 2), y = 68 + i / kAcross * (kCardHigh + 3);
    Plate(p, x, y, x + kCardWide, y + kCardHigh);
    if (i >= 4) continue;
    WORDS(x + 4, y + 3, kLine, kNames[i]);
    WORDS(x + 14, y + 8, kLine, 3, 10);
    WORDS(x + 14, y + 13, kLine, 3, 10);
  }
}

static void Quest(MilPaint *p, int x, int y) {
  for (int row = -2; row <= 2; row++) Rect(p, x - 2 + abs(row), y + row, x + 2 - abs(row), y + row, kGold);
}

static void Party(MilPaint *p, int x, int y) {
  for (int row = 0; row < 6; row++) Rect(p, x - row / 2, y + row, x + row / 2, y + row, kArrow);
}

static void Wide(MilPaint *p, bool experimental) {
  static const int kWay[][2] = {{156, 34}, {156, 24}, {166, 24}, {166, 12}, {182, 12}, {182, 28}, {174, 28}};
  enum { kTurns = sizeof(kWay) / sizeof(*kWay) };
  static const int kNames[] = {15, 12, 18, 10}, kMagic[] = {27, 20, 27, 24};
  Rect(p, 0, 0, kW - 1, kH - 1, kSlate);
  Hall(p, 0, 0, kW, 76);
  Rect(p, 0, 76, kW - 1, 76, kBlack);
  Rect(p, 0, 77, kW - 1, 77, kSlateLit);
  Plate(p, 4, 4, 48, 19);
  Moon(p, 11, 11, false);
  WORDS(19, 8, kGold, 14, 9);
  WORDS(19, 13, kLine, 7, 11);
  Plate(p, 148, 4, 191, 41);
  Screen(p, 151, 7, 188, 38);
  for (int pass = 0; pass < 1 + experimental; pass++)
    for (int i = 0; i + 1 < kTurns; i++) {
      const int *a = kWay[i], *b = kWay[i + 1];
      const int dx = (b[0] > a[0]) - (b[0] < a[0]), dy = (b[1] > a[1]) - (b[1] < a[1]);
      const int length = dx ? (b[0] - a[0]) * dx : (b[1] - a[1]) * dy;
      for (int k = 0; k <= length; k += pass ? 3 : 1) {
        const int x = a[0] + dx * k, y = a[1] + dy * k, wide = pass ? 0 : 2;
        Rect(p, x - wide, y - wide, x + wide, y + wide, pass ? kGold : 0xFF3E68AA);
      }
    }
  if (experimental) {
    Rect(p, 171, 25, 177, 31, kBlack);
    Quest(p, 174, 28);
    Plate(p, 4, 24, 60, 33);
    Quest(p, 8, 28);
    WORDS(13, 28, kLine, 10, 14, 16);
    Plate(p, 4, 38, 48, 68);
    WORDS(8, 42, kLine, 20);
    Rect(p, 8, 46, 43, 47, 0xFFD24637);
    for (int i = 0; i < 3; i++) {
      static const uint32_t kTakes[] = {0xFFFF5A42, 0xFF7BE75A, 0xFF5AADFF};
      WORDS(8, 51 + 5 * i, kTakes[i], 8);
      WORDS(19, 51 + 5 * i, kLine, 17 - 4 * i);
    }
  }
  Party(p, 156, 32);
  for (int i = 0; i < 6; i++) {
    const int x = 3 + i * 32;
    Plate(p, x, 81, x + 29, kH - 4);
    if (i >= 4) continue;
    WORDS(x + 3, 84, kLine, kNames[i]);
    Rect(p, x + 3, 92, x + 27, 93, kGood);
    Rect(p, x + 3, 99, x + kMagic[i], 100, kBlue);
  }
}

static void Custom(MilPaint *p) {
  static const struct { int name[2], steps, at; bool off; } kRows[] = {
    {{22, 14}, 2, 1, false}, {{18}, 2, 0, true}, {{26, 10}, 3, 2, false}, {{16, 20}, 4, 1, false}, {{30}, 2, 1, false},
    {{14, 18}, 2, 0, true}};
  Rect(p, 0, 0, kW - 1, kH - 1, kSlate);
  for (int i = 0; i < 5; i++) {
    const int x = 5 + i * 38;
    if (i == 2) Box(p, x, 5, x + 33, 15, kTab, kLine);
    else Plate(p, x, 5, x + 33, 15);
    WORDS(x + 7, 9, kLine, 20);
  }
  Screen(p, 5, 21, 190, 104);
  for (int i = 0; i < 6; i++) {
    const int y = 27 + i * 13;
    if (i == 3) Framed(p, 8, y - 4, 187, y + 7, kCursorGround, kCursor);
    Words(p, 14, y, (const int[]){kRows[i].name[0], kRows[i].name[1], 0}, kLine);
    for (int k = 0; k < kRows[i].steps; k++) {
      const int x = 182 - (kRows[i].steps - k) * 14;
      Framed(p, x, y - 2, x + 11, y + 4, k != kRows[i].at ? 0xFF282C2E : kRows[i].off ? kDim : kGood, kBlack);
    }
  }
}

const uint32_t *MilUi_CardPicture(MilPreset preset) {
  static uint32_t pixels[kMilPresetCount][kW * kH];
  static bool drawn;
  if (!drawn) {
    drawn = true;
    for (int i = 0; i < kMilPresetCount; i++) {
      MilPaint p = {pixels[i], kW, kH, 1, kW, kH, 1, true};
      for (int k = 0; k < kW * kH; k++) pixels[i][k] = kBlack;
      if (i == kMilPreset_Original) Original(&p);
      else if (i == kMilPreset_Custom) Custom(&p);
      else Wide(&p, i == kMilPreset_Experimental);
    }
  }
  return pixels[preset];
}
