#include "game/pictures.h"

#include <string.h>

#include "common_rtl.h"
#include "game/demons.h"
#include "gfx/unpack.h"
#include "rom/release.h"

/* ROM. Sheets are packed and hold 64 tiles; a list gives the address of each. */
enum {
  kDemonSheets = 0x348000, kPalettes = 0x3BEB0E,
  kLooks = 0x34F2DE, kLookSize = 8,          /* four words: sheets, palette, animation in front, animation behind */
  kBossLooks = 0x34FC1E, kBossLookSize = 10, /* a word for two more sheets comes second */
  kBosses = 0x100, kBossesEnd = 0x130,       /* the others follow each other in the first list */
  kLayoutBank = 0x2B0000, kAnimationBank = 0x060000,
  /* What stands in scenes: words for the animation and the palette, then a byte for each sheet. */
  kFigures = 0x278000, kFigureSize = 10, kFigureSheets = 0x248000, kFigurePalettes = 0x018303, kFigureSheetCount = 6,
  kNoSheet = 0xFF,
  /* The last boss, in both of its shapes, is a background: packed tiles and three packed maps. The other three pictures
   * are the same ones mirrored. */
  kLast = 0x12D, kLastAfter = 0x12E, kLastTiles = 0x19C8A7, kLastMaps = 0x19C7B0, kLastPalettes = 0x19D512,
  kLastAcross = 8, kLastDown = 10, kLastMapCount = 3, kLastTime = 9,
};
enum { kUpperTiles = 0x80 /* what a layout calls the first tile of two sheets; with four it is 0 */ };
enum { kSheetSize = 0x800, kTileSize = 32, kTiles = 384, kTilesAcross = 16, kFlipX = 0x4000, kFlipY = 0x8000 };
/* Room for every demon. Layouts count from the corner of the usual part, and giants reach out of it on all sides. */
enum { kWidth = 128, kHeight = 144, kUsualLeft = 32, kUsualTop = 16, kUsualWidth = 64, kUsualHeight = 80, kGiant = 128,
       kMixed = 4 };

typedef struct Look {
  uint8_t tiles[kTiles * kTileSize];
  uint32_t color[16];
  int animation[2]; /* in front, behind; 0 for none */
  int first_tile, left, top; /* where layouts begin */
  uint8_t maps[kLastMapCount * kLastDown * kLastAcross * 2];
  bool map;         /* it is made of those */
  int part_left, part_top, part_width, part_height; /* what there is to show */
} Look;

typedef uint8_t Dots[kHeight][kWidth]; /* colors; 0 is see-through */

static int Word(uint32_t at) { return RomPtr(at)[0] | RomPtr(at)[1] << 8; }

static void ReadColors(uint32_t from, Look *look) {
  for (int i = 0; i < 16; i++) {
    const int c = Word(from + 2 * (uint32_t)i);
    look->color[i] = 0;
    for (int k = 0; k < 3; k++) {
      const uint32_t part = c >> 5 * k & 31;
      look->color[i] |= (part << 3 | part >> 2) << (16 - 8 * k);
    }
  }
}

static void ReadSheet(uint32_t list, int sheet, uint8_t *to) {
  const uint32_t at = MilRelease_At(list + 3 * (uint32_t)sheet);
  MilUnpack((uint32_t)Word(at) | (uint32_t)RomPtr(at)[2] << 16, to, kSheetSize);
}

static void ReadSheets(int two, uint8_t *to) {
  ReadSheet(kDemonSheets, two & 0xFF, to);
  ReadSheet(kDemonSheets, two >> 8, to + kSheetSize);
}

static void ReadLook(int demon, Look *look) {
  memset(look, 0, sizeof(*look));
  look->left = kUsualLeft, look->top = kUsualTop, look->first_tile = kUpperTiles;
  if (demon == kLast || demon == kLastAfter) {
    look->map = true;
    MilUnpack(MilRelease_At(kLastTiles), look->tiles, sizeof(look->tiles));
    MilUnpack(MilRelease_At(kLastMaps), look->maps, sizeof(look->maps));
    ReadColors(MilRelease_At(kLastPalettes + 32 * (uint32_t)(demon - kLast)), look);
    return;
  }
  const bool boss = demon >= kBosses && demon < kBossesEnd;
  const int row = boss ? demon - kBosses : demon < kBosses ? demon : demon - kBossesEnd + kBosses;
  uint32_t at = MilRelease_At(boss ? kBossLooks + (uint32_t)(row * kBossLookSize) : kLooks + (uint32_t)(row * kLookSize));
  ReadSheets(Word(at), look->tiles);
  if (boss) {
    enum { kUriel = 0x10F, kRaphael = 0x110 }; /* they name two more sheets that belong to others */
    at += 2;
    if (Word(at) && demon != kUriel && demon != kRaphael)
      ReadSheets(Word(at), look->tiles + 2 * kSheetSize), look->first_tile = 0;
  }
  ReadColors(MilRelease_At(kPalettes + (uint32_t)(Word(at + 2) & 0xFFF) * 32), look);
  for (int i = 0; i < 2; i++) look->animation[i] = Word(at + 4 + 2 * (uint32_t)i);
}

/* Someone in a scene, 32 across and most of them 64 high. */
static void ReadFigure(int figure, int height, Look *look) {
  enum { kFigureWidth = 32 };
  const uint32_t at = MilRelease_At(kFigures + (uint32_t)(figure * kFigureSize));
  memset(look, 0, sizeof(*look));
  for (int i = 0; i < kFigureSheetCount; i++) {
    const int sheet = RomPtr(at + 4 + (uint32_t)i)[0];
    if (sheet != kNoSheet) ReadSheet(kFigureSheets, sheet, look->tiles + i * kSheetSize);
  }
  ReadColors(MilRelease_At(kFigurePalettes + (uint32_t)(Word(at + 2) & 0x7FF) * 32), look);
  look->animation[0] = Word(at), look->first_tile = kUpperTiles;
  look->left = (kWidth - kFigureWidth) / 2, look->top = kUsualTop + kUsualHeight - height;
}

/* The layout that is up at that time. An animation is a list of layouts and how long each stays; one without end stays
 * until something happens in the fight, and 0 leads back to the start. */
static uint32_t LayoutAt(int animation, uint32_t time) {
  enum { kMostSteps = 256 };
  const uint32_t first = kAnimationBank | (uint32_t)animation;
  const uint32_t end = first + 4 * kMostSteps;
  uint32_t length = 0;
  for (uint32_t at = first; at < end && Word(at); at += 4) {
    if (!Word(at + 2)) return kLayoutBank | (uint32_t)Word(at);
    length += (uint32_t)Word(at + 2);
  }
  uint32_t at = first;
  for (time = length ? time % length : 0; length && at < end && time >= (uint32_t)Word(at + 2); at += 4)
    time -= (uint32_t)Word(at + 2);
  return kLayoutBank | (uint32_t)Word(at);
}

/* What is there already stays in front. */
static void DrawTile(const Look *look, int tile, int left, int top, bool flip_x, bool flip_y, Dots out) {
  if (tile < 0 || tile >= kTiles) return;
  const uint8_t *from = look->tiles + tile * kTileSize;
  for (int j = 0; j < 8; j++) {
    const int y = top + (flip_y ? 7 - j : j);
    for (int i = 0; i < 8 && y >= 0 && y < kHeight; i++) {
      const int x = left + (flip_x ? 7 - i : i), bit = 7 - i;
      const int color = (from[2 * j] >> bit & 1) | (from[2 * j + 1] >> bit & 1) << 1 |
          (from[2 * j + 16] >> bit & 1) << 2 | (from[2 * j + 17] >> bit & 1) << 3;
      if (color && x >= 0 && x < kWidth && !out[y][x]) out[y][x] = (uint8_t)color;
    }
  }
}

/* A grid of sprites, row by row. */
static void DrawLayout(const Look *look, uint32_t at, Dots out) {
  enum { kLeftward = 1, kUpward = 2, kInOrder = 0x40, kLarge = 0x80 }; /* the first byte */
  const uint8_t *head = RomPtr(at);
  const int size = head[0] & kLarge ? 32 : 16, columns = head[1] + 1, count = columns * (head[2] + 1);
  const int left = head[3] - (head[0] & kLeftward ? 256 : 0) + look->left;
  const int top = head[4] - (head[0] & kUpward ? 256 : 0) + look->top;
  at += 5;
  int sprite = 0;
  for (int i = 0, steps = 0; i < count; steps++) {
    if (steps && head[0] & kInOrder) sprite++;
    else {
      sprite = Word(at), at += 2;
      if (!(sprite & 0x1FF)) { /* so many places stay empty */
        if (!(sprite >> 9)) return;
        i += sprite >> 9;
        continue;
      }
    }
    const int x = left + i % columns * size, y = top + i / columns * size, tiles = size / 8;
    const bool flip_x = sprite & kFlipX, flip_y = sprite & kFlipY;
    for (int k = 0; k < tiles * tiles; k++) {
      const int across = k % tiles, down = k / tiles;
      DrawTile(look, (sprite & 0x1FF) - look->first_tile + down * kTilesAcross + across,
               x + 8 * (flip_x ? tiles - 1 - across : across), y + 8 * (flip_y ? tiles - 1 - down : down), flip_x,
               flip_y, out);
    }
    i++;
  }
}

static void DrawMap(const Look *look, int picture, Dots out) {
  const bool mirrored = picture >= kLastMapCount;
  const uint8_t *map = look->maps + picture % kLastMapCount * kLastDown * kLastAcross * 2;
  for (int i = 0; i < kLastDown * kLastAcross; i++) {
    const int cell = map[2 * i] | map[2 * i + 1] << 8, across = i % kLastAcross;
    DrawTile(look, cell & 0x3FF, kUsualLeft + 8 * (mirrored ? kLastAcross - 1 - across : across),
             kUsualTop + 8 * (i / kLastAcross), !(cell & kFlipX) == mirrored, cell & kFlipY, out);
  }
}

static void Draw(const Look *look, uint32_t time, Dots out) {
  memset(out, 0, sizeof(Dots));
  if (look->map) DrawMap(look, (int)(time / kLastTime % (2 * kLastMapCount)), out);
  for (int i = 0; i < 2; i++)
    if (look->animation[i]) DrawLayout(look, LayoutAt(look->animation[i], time), out);
}

/* The part to show: the usual one, or for a giant all of its width and the height it needs while it moves. */
static void FindPart(Look *look) {
  enum { kWatched = 240, kStep = 8 };
  static Dots dots;
  bool giant = false;
  int top = kHeight, bottom = 0;
  for (uint32_t time = 0; time < kWatched; time += kStep) {
    Draw(look, time, dots);
    for (int y = 0; y < kHeight; y++)
      for (int x = 0; x < kWidth; x++) {
        if (!dots[y][x]) continue;
        if (y < top) top = y;
        if (y >= bottom) bottom = y + 1;
        /* Some reach a dot further, and that alone makes no giant. */
        giant |= x < kUsualLeft - 1 || x > kUsualLeft + kUsualWidth || y < kUsualTop || y >= kUsualTop + kUsualHeight;
      }
  }
  look->part_left = giant ? 0 : kUsualLeft, look->part_width = giant ? kGiant : kUsualWidth;
  look->part_top = giant ? top : kUsualTop, look->part_height = giant ? bottom - top : kUsualHeight;
}

static void Show(const Look *look, const uint32_t *picture, MilPicture *out) {
  *out = (MilPicture){picture + look->part_top * kWidth + look->part_left, kWidth, look->part_width, look->part_height};
}

bool MilPicture_Demon(int demon, uint32_t time, MilPicture *out) {
  static uint32_t picture[kHeight * kWidth], shown_time;
  static Look look;
  static int shown = -1;
  if (!MilDemon_Exists(demon)) return false;
  time -= time % kMixed;
  if (demon != shown) ReadLook(demon, &look), FindPart(&look);
  if (demon != shown || time != shown_time) {
    static Dots dots[kMixed];
    for (int i = 0; i < kMixed; i++) Draw(&look, time + (uint32_t)i, dots[i]);
    for (int at = 0; at < kHeight * kWidth; at++) {
      uint32_t red = 0, green = 0, blue = 0, count = 0;
      for (int i = 0; i < kMixed; i++) {
        const int color = dots[i][at / kWidth][at % kWidth];
        if (!color) continue;
        red += look.color[color] >> 16, green += look.color[color] >> 8 & 0xFF, blue += look.color[color] & 0xFF;
        count++;
      }
      picture[at] = !count ? 0 : count * 255 / kMixed << 24 | red / count << 16 | green / count << 8 | blue / count;
    }
  }
  shown = demon, shown_time = time;
  Show(&look, picture, out);
  return true;
}

bool MilPicture_Person(int person, MilPicture *out) {
  static const struct { uint8_t figure, height; } kPeople[] = {{0x7D, 64}, {0x09, 64}, {0x06, 64}, {0x10, 64}, {0x26, 80},
                                                               {0x12, 80}};
  static uint32_t picture[kHeight * kWidth];
  static Look look;
  static int shown = -1;
  if (person < 0 || person >= (int)(sizeof(kPeople) / sizeof(*kPeople))) return false;
  if (person != shown) {
    static Dots dots;
    ReadFigure(kPeople[person].figure, kPeople[person].height, &look), FindPart(&look);
    Draw(&look, 0, dots);
    for (int at = 0; at < kHeight * kWidth; at++) {
      const int color = dots[at / kWidth][at % kWidth];
      picture[at] = color ? 0xFF000000 | look.color[color] : 0;
    }
    shown = person;
  }
  Show(&look, picture, out);
  return true;
}
