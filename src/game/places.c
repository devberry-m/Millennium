#include "game/places.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "rom/release.h"
#include "ui/script.h"

/* ROM: the grid with a word for each square, the areas with a word for every four by four, the place names, and the
 * signs on doors: x, y with the side in the top bits, and which sign. */
enum {
  kGrid = 0x05BDE5, kAreas = 0x10FB2C, kAreaSize = 4, kNameOfPlace = 0x03E495, kNames = 0x03E503, kNamesBank = 0x030000,
  kSigns = 0x02BB45, kSignCount = 460, kSignKinds = 37,
  kPlaces = 0x6C, kPlaceMask = 0x7F, kBelowGround = 0x40, kFloorMask = 0x3F,
};
/* A bit for each square the party has been on, in words of four by four squares. */
enum { kSeen = 0x3800 };
/* The high byte of a square, and what it can say. */
enum { kDark = 0x80, kKindMask = 0x3F, kFilling = 0x1C };
enum { kTurner = 1, kHole = 5, kWarp = 6, kStairsUp = 8, kStairsDown = 9, kLift = 12, kFirstBelt = 18, kLastBelt = 21,
       kFirstHurts = 22, kLastHurts = 25 };

static const int kStep[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

static int Rom(uint32_t at) { return *MilRom(at); }
static bool Inside(int x, int y) { return x >= 0 && y >= 0 && x < kMilMapWidth && y < kMilMapHeight; }

static int Square(int x, int y) {
  if (!Inside(x, y)) return kFilling << 8;
  const uint32_t at = kGrid + 2 * (uint32_t)(y * kMilMapWidth + x);
  return Rom(at) | Rom(at + 1) << 8;
}

static int Kind(int x, int y) { return Square(x, y) >> 8 & kKindMask; }

/* ---- Squares ---- */

bool MilPlaces_Used(int x, int y) { return Kind(x, y) != kFilling; }

bool MilPlaces_Visited(int x, int y) {
  if (!Inside(x, y)) return false;
  const int at = kSeen + 2 * (y / 4 * (kMilMapWidth / 4) + x / 4), bit = y % 4 * 4 + x % 4;
  return (g_ram[at] | g_ram[at + 1] << 8) >> bit & 1;
}

bool MilPlaces_Dark(int x, int y) { return Square(x, y) >> 8 & kDark; }

/* Two bits for each side, from the west in the lowest ones round to the north. */
MilWall MilPlaces_Side(int x, int y, int direction) {
  return (MilWall)(Square(x, y) >> 2 * (3 - (direction & 3)) & 3);
}

MilWall MilPlaces_SideKnown(int x, int y, int direction) {
  const MilWall side = MilPlaces_Side(x, y, direction);
  const int d = direction & 3;
  return side == kMilWall_OneWay && !MilPlaces_Visited(x + kStep[d][0], y + kStep[d][1]) ? kMilWall_Wall : side;
}

/* ---- Areas ---- */

int MilPlaces_Area(int x, int y) {
  if (!Inside(x, y)) return kMilNoArea;
  const uint32_t at = kAreas + 2 * (uint32_t)(y / kAreaSize * (kMilMapWidth / kAreaSize) + x / kAreaSize);
  return Rom(at) | Rom(at + 1) << 8;
}

int MilPlaces_NameNumber(int area) {
  const int place = area & kPlaceMask;
  return area < 0 || place >= kPlaces ? -1 : Rom(kNameOfPlace + (uint32_t)place);
}

static const char *NameBy(const char *(*script)(MilThing thing, int number), int area) {
  const int name = MilPlaces_NameNumber(area);
  if (name < 0) return NULL;
  const uint32_t at = kNames + 2 * (uint32_t)name;
  return script(kMilThing_Text, (int)MilRelease_First((uint32_t)(kNamesBank | Rom(at) | Rom(at + 1) << 8)));
}

const char *MilPlaces_Name(int area) { return NameBy(MilScript_NameOf, area); }
const char *MilPlaces_Shown(int area) { return NameBy(MilScript_Shown, area); }

int MilPlaces_Floor(int area) {
  const int floor = (area >> 8 & kFloorMask) + 1;
  return area >> 8 & kBelowGround ? -floor : floor;
}

bool MilPlaces_SameFloor(int area, int other) {
  return area == other || (area >= 0 && other >= 0 && MilPlaces_Floor(area) == MilPlaces_Floor(other) &&
                           MilPlaces_NameNumber(area) == MilPlaces_NameNumber(other));
}

void MilPlaces_FloorLabel(int area, char *out, int size) {
  const int floor = MilPlaces_Floor(area);
  if (area < 0) snprintf(out, (size_t)size, "%s", "");
  else if (floor < 0) snprintf(out, (size_t)size, "B%d", -floor);
  else snprintf(out, (size_t)size, "%dF", floor);
}

bool MilPlaces_Bounds(int area, int *left, int *top, int *right, int *bottom) {
  *left = kMilMapWidth, *top = kMilMapHeight, *right = *bottom = -1;
  for (int y = 0; y < kMilMapHeight; y++)
    for (int x = 0; x < kMilMapWidth; x++) {
      if (!MilPlaces_Used(x, y) || !MilPlaces_SameFloor(area, MilPlaces_Area(x, y))) continue;
      if (x < *left) *left = x;
      if (x > *right) *right = x;
      if (y < *top) *top = y;
      *bottom = y;
    }
  return *right >= 0;
}

int MilPlaces_Known(int *areas, int max) {
  int count = 0;
  for (int y = 0; y < kMilMapHeight; y++)
    for (int x = 0; x < kMilMapWidth; x++) {
      const int area = MilPlaces_Visited(x, y) ? MilPlaces_Area(x, y) : kMilNoArea;
      int at = 0;
      if (area < 0) continue;
      while (at < count && !MilPlaces_SameFloor(areas[at], area)) at++;
      if (at < count || count >= max) continue;
      /* In its place among the others. */
      for (at = count++; at > 0; at--) {
        const int before = MilPlaces_NameNumber(areas[at - 1]) - MilPlaces_NameNumber(area);
        if (before < 0 || (!before && MilPlaces_Floor(areas[at - 1]) > MilPlaces_Floor(area))) break;
        areas[at] = areas[at - 1];
      }
      areas[at] = area;
    }
  return count;
}

bool MilPlaces_WalkedAll(void) {
  enum { kNameNumbers = 256, kLeast = 60 };
  int squares[kNameNumbers] = {0};
  bool missing[kNameNumbers] = {false};
  for (int y = 0; y < kMilMapHeight; y++)
    for (int x = 0; x < kMilMapWidth; x++) {
      const int kind = Kind(x, y), name = MilPlaces_NameNumber(MilPlaces_Area(x, y));
      if (!MilPlaces_Used(x, y) || kind == kHole || kind == kWarp || name < 0) continue;
      squares[name]++;
      if (!MilPlaces_Visited(x, y)) missing[name] = true;
    }
  for (int i = 0; i < kNameNumbers; i++)
    if (squares[i] >= kLeast && !missing[i]) return true;
  return false;
}

/* ---- What is there ---- */

MilPlaceKind MilPlaces_Sign(int x, int y, int direction) {
  enum { kSideShift = 6, kX = 0x7F, kY = 0x3F };
  for (int i = 0; i < kSignCount; i++) {
    const uint32_t at = kSigns + 3 * (uint32_t)i;
    if ((Rom(at) & kX) != x || Rom(at + 1) != ((direction & 3) << kSideShift | y)) continue;
    const int sign = Rom(at + 2);
    return sign < kSignKinds ? (MilPlaceKind)(kMilPlace_Fusion + sign) : kMilPlace_None;
  }
  return kMilPlace_None;
}

MilPlaceKind MilPlaces_At(int x, int y, bool *faded, int *toward) {
  const bool visited = MilPlaces_Visited(x, y);
  *faded = !visited, *toward = 0;
  for (int d = 0; d < 4; d++) { /* the sign is on the other side of a door to here */
    const int nx = x - kStep[d][0], ny = y - kStep[d][1];
    enum { kHasSigns = 10 };
    if (Kind(nx, ny) != kHasSigns || !MilPlaces_Visited(nx, ny)) continue;
    const MilPlaceKind sign = MilPlaces_Sign(nx, ny, d);
    if (sign != kMilPlace_None) return sign;
  }
  const int kind = Kind(x, y);
  if (!visited) return kMilPlace_None;
  if (kind >= kFirstBelt && kind <= kLastBelt) {
    *toward = kind - kFirstBelt;
    return kMilPlace_Belt;
  }
  if (kind >= kFirstHurts && kind <= kLastHurts) return kMilPlace_Hurts;
  switch (kind) {
    case kTurner: return kMilPlace_Turner;
    case kHole: return kMilPlace_Hole;
    case kWarp: return kMilPlace_Warp;
    case kStairsUp: return kMilPlace_StairsUp;
    case kStairsDown: return kMilPlace_StairsDown;
    case kLift: return kMilPlace_Lift;
    default: return kMilPlace_None;
  }
}

/* ---- Ways ---- */

typedef enum Care { kCare_Nothing, kCare_People, kCare_Hurts } Care; /* what the way may lead over */

static bool MayCross(int x, int y, Care care) {
  enum { kHasEvent = 0x40, kPlainKind = 0, kDoorSign = 10 };
  const int high = Square(x, y) >> 8, kind = high & kKindMask;
  if (kind >= kFirstHurts && kind <= kLastHurts) return care >= kCare_Hurts;
  if (kind == kTurner || kind == kHole || kind == kWarp || kind == kStairsUp || kind == kStairsDown || kind == kLift ||
      (kind >= kFirstBelt && kind <= kLastBelt)) return false;
  return care >= kCare_People || ((kind == kPlainKind || kind == kDoorSign) && !(high & kHasEvent));
}

int MilPlaces_Route(int from_x, int from_y, int to_x, int to_y, uint8_t *directions, int max) {
  enum { kSquares = kMilMapWidth * kMilMapHeight };
  static int8_t came[kSquares]; /* the direction that led there, or -1 */
  static uint16_t queue[kSquares];
  const int start = from_y * kMilMapWidth + from_x, goal = to_y * kMilMapWidth + to_x, area = MilPlaces_Area(from_x, from_y);
  if (!Inside(from_x, from_y) || !Inside(to_x, to_y) || !MilPlaces_Visited(to_x, to_y) ||
      !MilPlaces_SameFloor(area, MilPlaces_Area(to_x, to_y))) return -1;
  if (start == goal) return 0;
  for (Care care = kCare_Nothing; care <= kCare_Hurts; care++) {
    memset(came, -1, sizeof(came));
    int tail = 0;
    queue[tail++] = (uint16_t)start;
    for (int head = 0; head < tail && came[goal] < 0; head++) {
      const int x = queue[head] % kMilMapWidth, y = queue[head] / kMilMapWidth;
      for (int d = 0; d < 4; d++) {
        const int nx = x + kStep[d][0], ny = y + kStep[d][1], next = ny * kMilMapWidth + nx;
        if (!MilPlaces_Visited(nx, ny) || next == start || came[next] >= 0 || MilPlaces_SideKnown(x, y, d) == kMilWall_Wall ||
            !MilPlaces_SameFloor(area, MilPlaces_Area(nx, ny)) || (next != goal && !MayCross(nx, ny, care))) continue;
        came[next] = (int8_t)d, queue[tail++] = (uint16_t)next;
      }
    }
    if (came[goal] < 0) continue;
    int length = 0;
    for (int pass = 0; pass < 2; pass++) {
      int left = length;
      for (int at = goal; at != start; at -= kStep[came[at]][0] + kStep[came[at]][1] * kMilMapWidth) {
        if (!pass) length++;
        else if (--left < max) directions[left] = (uint8_t)came[at];
      }
    }
    return length;
  }
  return -1;
}
