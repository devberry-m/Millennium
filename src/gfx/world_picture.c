#include "gfx/world_picture.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "common_rtl.h"
#include "gfx/unpack.h"
#include "rom/release.h"

/* A map is made of blocks of 2 by 2 squares, a square of 2 by 2 tiles. There are two maps, of Millennium and of the
 * worlds below, with two layers each. The game loads them at $01:B047 for the part of the world that it is in. */
enum {
  kSquares = 0x01B219, kBlocks = 0x01B22D, kNear = 0x01B241, kFar = 0x01B255, kDataBank = 7,
  kKinds = 0x01B269, kKindCount = 0x200,
  kSets = 0x01B1B5, kSetCount = 4, kSetSize = 0x2000,
  kColorSets = 0x01B1DD, kColorSetCount = 6, kFirstColorSet = 2, kColors = 0x018303,
  kBounds = 0x01BB66, /* of each part: top, bottom, left, right */
  kParts = 10, kPartMillennium = 0, kPartBelow = 6, kHalf = 128, kTileBytes = 32, kSide = 8,
};

typedef struct Map {
  bool there;
  uint8_t square[0x1000], block[0x2000], near[0x2000], far[0x2000], tiles[kSetCount * kSetSize];
} Map;

static int Word(const uint8_t *from) { return from[0] | from[1] << 8; }

static uint32_t Listed(uint32_t list, int part) { return (uint32_t)kDataBank << 16 | (uint32_t)Word(MilRom(list + 2 * part)); }

static const Map *MapOf(int y) {
  static Map maps[2];
  Map *m = &maps[y >= kHalf];
  const int part = y >= kHalf ? kPartBelow : kPartMillennium;
  if (m->there) return m;
  m->there = true;
  MilUnpack(Listed(kSquares, part), m->square, sizeof(m->square));
  MilUnpack(Listed(kBlocks, part), m->block, sizeof(m->block));
  MilUnpack(Listed(kNear, part), m->near, sizeof(m->near));
  MilUnpack(Listed(kFar, part), m->far, sizeof(m->far));
  for (int i = 0; i < kSetCount; i++) {
    const int set = *MilRom(kSets + kSetCount * part + i);
    if (set) MilUnpack_Set(set, m->tiles + i * kSetSize, kSetSize);
  }
  return m;
}

/* The part a square belongs to says which colors it has. Some small parts lie within a large one. */
static int PartOf(int x, int y) {
  static const uint8_t kOrder[kParts] = {8, 9, 0, 1, 2, 3, 4, 5, 6, 7};
  const bool below = y >= kHalf;
  for (int i = 0; i < kParts; i++) {
    const int part = kOrder[i];
    const uint8_t *b = MilRom(kBounds + 4 * part);
    if ((part == kPartBelow || part == kPartBelow + 1) != below) continue;
    if (y % kHalf >= b[0] && y % kHalf < b[1] && x >= b[2] && x < b[3]) return part;
  }
  return below ? kPartBelow : kPartMillennium;
}

static bool Happened(int flag) {
  enum { kFlags = 0x0E00 };
  return g_ram[kFlags + flag / 8] >> flag % 8 & 1;
}

/* $01:D59D: the story changes some squares of a part. Of each change there are the part, the flag, the first square,
 * how many there are, and where the new ones are in two lists. Returns the place in those, or -1. */
enum { kChanges = 0x01D828, kChangeSize = 6, kNewSquares = 0x01D642, kNewKinds = 0x01D7F2, kLast = 0xFF };
static int Changed(int part, int square) {
  int found = -1;
  for (uint32_t at = kChanges; *MilRom(at) != kLast; at += kChangeSize) {
    const uint8_t *c = MilRom(at);
    const int first = Word(c + 2);
    if (c[0] == part && square >= first && square < first + c[4] && Happened(c[1])) found = c[5] + square - first;
  }
  return found;
}

/* $01:B134: one part has other colors once something has happened there. */
enum { kPaintedFlag = 0x11, kPainted = 2 };
static const uint8_t *ColorsOf(int part, int set) {
  if (part == kPainted && Happened(kPaintedFlag)) part = kPartMillennium;
  const int number = *MilRom(kColorSets + kColorSetCount * part + set);
  return MilRom(kColors + kTileBytes * number);
}

static uint32_t Color(int part, int palette, int index) {
  if (palette < kFirstColorSet) return 0xFF000000;
  const int c = Word(ColorsOf(part, palette - kFirstColorSet) + 2 * index);
  const uint32_t r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
  return 0xFF000000 | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

static void Tile(const Map *m, int part, int word, uint32_t *out, int stride) {
  const uint8_t *tile = m->tiles + (word & 0x3FF) * kTileBytes;
  for (int y = 0; y < kSide; y++, out += stride) {
    const uint8_t *row = tile + 2 * (word & 0x8000 ? kSide - 1 - y : y);
    for (int x = 0; x < kSide; x++) {
      const int bit = word & 0x4000 ? x : kSide - 1 - x;
      const int index = (row[0] >> bit & 1) | (row[1] >> bit & 1) << 1 | (row[16] >> bit & 1) << 2 | (row[17] >> bit & 1) << 3;
      if (index) out[x] = Color(part, word >> 10 & 7, index);
    }
  }
}

static int SquareAt(const Map *m, const uint8_t *layer, int x, int y) {
  const int block = Word(layer + (y >> 1) * kMilWorldWidth + (x & ~1)) & (sizeof(m->block) / 8 - 1);
  return Word(m->block + 8 * block + 4 * (y & 1) + 2 * (x & 1)) & (sizeof(m->square) / 8 - 1);
}

static void Square(const Map *m, const uint8_t *layer, int part, int x, int y, uint32_t *out, int stride) {
  const int square = SquareAt(m, layer, x, y), changed = Changed(part, square);
  const uint8_t *tiles = changed < 0 ? m->square + 8 * square : MilRom(kNewSquares + 8 * changed);
  for (int i = 0; i < 4; i++)
    Tile(m, part, Word(tiles + 2 * i), out + (i >> 1) * kSide * stride + (i & 1) * kSide, stride);
}

int MilWorldPicture_PartNumber(int x, int y) {
  return x >= 0 && x < kMilWorldWidth && y >= 0 && y < kMilWorldHeight ? PartOf(x, y) : -1;
}

MilWorldPart MilWorldPicture_Part(int x, int y) {
  const uint8_t *b = MilRom(kBounds + 4 * PartOf(x, y));
  const int above = y >= kHalf ? kHalf : 0;
  return (MilWorldPart){.left = b[2], .top = above + b[0], .right = b[3] - 1, .bottom = above + b[1] - 1};
}

/* The game asks the farther layer, $01:BA55. The low four bits say what may happen on a square. */
int MilWorldPicture_Ground(int x, int y) {
  if (x < 0 || x >= kMilWorldWidth || y < 0 || y >= kMilWorldHeight) return kMilGround_Blocked;
  const Map *m = MapOf(y);
  const int part = PartOf(x, y), square = SquareAt(m, m->far, x, y % kHalf) & (kKindCount - 1), changed = Changed(part, square);
  return *(changed < 0 ? RomPtr(Listed(kKinds, part) + (uint32_t)square) : MilRom(kNewKinds + (uint32_t)changed)) & 0x0F;
}

uint32_t MilWorldPicture_State(void) {
  uint32_t state = Happened(kPaintedFlag), bit = 2;
  for (uint32_t at = kChanges; *MilRom(at) != kLast; at += kChangeSize, bit <<= 1)
    if (Happened(*MilRom(at + 1))) state |= bit;
  return state;
}

void MilWorldPicture_Draw(int x, int y, int w, int h, uint32_t *out) {
  const int stride = w * kMilWorldSquare;
  for (size_t i = 0; i < (size_t)stride * (size_t)h * kMilWorldSquare; i++) out[i] = 0xFF000000;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      const int at_x = x + i, at_y = y + j;
      if (at_x < 0 || at_x >= kMilWorldWidth || at_y < 0 || at_y >= kMilWorldHeight) continue;
      const Map *m = MapOf(at_y);
      const int part = PartOf(at_x, at_y);
      uint32_t *to = out + (size_t)j * kMilWorldSquare * stride + (size_t)i * kMilWorldSquare;
      Square(m, m->far, part, at_x, at_y % kHalf, to, stride);
      Square(m, m->near, part, at_x, at_y % kHalf, to, stride);
    }
}
