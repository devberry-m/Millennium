#include "game/screen_art.h"

#include <stdbool.h>

#include "gfx/unpack.h"
#include "rom/release.h"

/* ROM. Tiles come in the packed sets that MilUnpack_Set knows. Scenes have a packed map of 32 by 32 tiles each. */
enum { kScenes = 0x01AC28, kColors = 0x018303, kMoonTiles = 0x07F091 };
enum { kSetSize = 0x2000, kMapAcross = 32, kMapSize = 2 * kMapAcross * kMapAcross, kTilesAcross = 16, kTileMask = 0x3FF,
       kFlipX = 0x4000, kFlipY = 0x8000, kDeep = 4, kFlat = 2 /* bits for each dot */ };

static int Word(const uint8_t *from) { return from[0] | from[1] << 8; }

static uint32_t Color(int palette, int index) {
  const int c = Word(MilRom(kColors + 32 * (uint32_t)palette) + 2 * index);
  const uint32_t r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
  return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

/* The dot of a tile, as a number within its palette. */
static int Dot(const uint8_t *tiles, int tile, int bits, int x, int y) {
  const uint8_t *row = tiles + tile * 8 * bits + 2 * y;
  int out = 0;
  for (int i = 0; i < bits; i++) out |= (row[i / 2 * 16 + i % 2] >> (7 - x) & 1) << i;
  return out;
}

/* A part of a scene, from a place in dots. */
static void Scene(int scene, int set, int palette, int left, int top, int w, int h, uint32_t *out, int stride) {
  static uint8_t tiles[kSetSize], map[kMapSize];
  const uint8_t *at = MilRom(kScenes + 3 * (uint32_t)scene);
  MilUnpack_Set(set, tiles, sizeof(tiles));
  MilUnpack((uint32_t)Word(at) | (uint32_t)at[2] << 16, map, sizeof(map));
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const int column = left + x, row = top + y, cell = Word(map + 2 * (row / 8 * kMapAcross + column / 8));
      const int tile = cell & kTileMask, tx = cell & kFlipX ? 7 - column % 8 : column % 8, ty = cell & kFlipY ? 7 - row % 8 : row % 8;
      out[y * stride + x] = Color(palette, tile < kSetSize / (8 * kDeep) ? Dot(tiles, tile, kDeep, tx, ty) : 0);
    }
}

MilPicture MilArt_Moon(int frame) {
  enum { kSide = 16, kPalette = 7 };
  static const uint8_t kFirst[kMilMoonFrames] = {0x02, 0x04, 0x06, 0x08, 0x0A, 0x0C, 0x0E, 0x20};
  static uint32_t dots[kMilMoonFrames][kSide * kSide];
  static bool made;
  if (!made) {
    static uint8_t tiles[kSetSize];
    MilUnpack(MilRelease_At(kMoonTiles), tiles, sizeof(tiles));
    for (int i = 0; i < kMilMoonFrames * kSide * kSide; i++) {
      const int f = i / (kSide * kSide), x = i % kSide, y = i / kSide % kSide;
      const int color = Dot(tiles, kFirst[f] + y / 8 * kTilesAcross + x / 8, kDeep, x % 8, y % 8);
      dots[f][y * kSide + x] = color ? Color(kPalette, color) : 0;
    }
    made = true;
  }
  return (MilPicture){dots[(unsigned)frame % kMilMoonFrames], kSide, kSide, kSide};
}

/* One half of it is there, two tiles; the other is the same one mirrored. Only its white is the figure. */
MilPicture MilArt_Imp(void) {
  enum { kSet = 0, kTile = 0xED, kPalette = 0, kWhite = 3, kWhiteColor = 11, kLeft = 2, kTop = 2, kWide = 12, kHigh = 13 };
  static uint32_t dots[kHigh * kWide];
  static bool made;
  if (!made) {
    static uint8_t tiles[kSetSize];
    MilUnpack_Set(kSet, tiles, sizeof(tiles));
    for (int i = 0; i < kHigh * kWide; i++) {
      const int x = kLeft + i % kWide, y = kTop + i / kWide;
      dots[i] = Dot(tiles, kTile + y / 8, kFlat, x < 8 ? x : 15 - x, y % 8) == kWhite ? Color(kPalette, kWhiteColor) : 0;
    }
    made = true;
  }
  return (MilPicture){dots, kWide, kWide, kHigh};
}

MilPicture MilArt_Gear(int slot) {
  enum { kSet = 7, kPalette = 20, kFirstColor = 4, kLeft = 1, kTop = 3, kWide = 14, kHigh = kMilGearHeight };
  static uint32_t dots[kMilGearSlots][kHigh * kWide];
  static bool made;
  if (slot < 0 || slot >= kMilGearSlots) return (MilPicture){0};
  if (!made) {
    static uint8_t tiles[kSetSize];
    MilUnpack_Set(kSet, tiles, sizeof(tiles));
    for (int i = 0; i < kMilGearSlots * kHigh * kWide; i++) {
      const int s = i / (kHigh * kWide), x = kLeft + i % kWide, y = kTop + i / kWide % kHigh;
      const int color = Dot(tiles, 2 * s + y / 8 * kTilesAcross + x / 8, kFlat, x % 8, y % 8);
      dots[s][(y - kTop) * kWide + x - kLeft] = color ? Color(kPalette, kFirstColor + color) : 0xFF000000u;
    }
    made = true;
  }
  return (MilPicture){dots[slot], kWide, kWide, kHigh};
}

/* The game shows the left half and the same one mirrored. */
MilPicture MilArt_Face(void) {
  enum { kScene = 134, kSet = 103, kPalette = 288, kLeft = 64, kTop = 8, kWide = 128, kHigh = 88 };
  static uint32_t dots[kHigh * kWide];
  static bool made;
  if (!made) {
    Scene(kScene, kSet, kPalette, kLeft, kTop, kWide / 2, kHigh, dots, kWide);
    for (int y = 0; y < kHigh; y++)
      for (int x = 0; x < kWide / 2; x++) dots[y * kWide + kWide - 1 - x] = dots[y * kWide + x];
    made = true;
  }
  return (MilPicture){dots, kWide, kWide, kHigh};
}

MilPicture MilArt_Terminal(void) {
  enum { kScene = 3, kSet = 13, kPalette = 78, kLeft = 8, kWide = 240, kHigh = 108 };
  static uint32_t dots[kHigh * kWide];
  static bool made;
  if (!made) Scene(kScene, kSet, kPalette, kLeft, 0, kWide, kHigh, dots, kWide), made = true;
  return (MilPicture){dots, kWide, kWide, kHigh};
}
