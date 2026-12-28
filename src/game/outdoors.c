#include "game/outdoors.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "game/places.h"
#include "gfx/world_picture.h"
#include "rom/release.h"

typedef enum World { kWorld_Millennium, kWorld_Below, kWorld_Demons } World;

static World WorldOf(int x, int y) {
  enum { kBelow = 128, kDemons = 64, kLower = 128 };
  x = (x & (kLower - 1)); /* the lower level under a bridge counts from there on */
  return y < kBelow ? kWorld_Millennium : x < kDemons ? kWorld_Below : kWorld_Demons;
}

const char *MilOutdoors_World(int x, int y) {
  static const char *const kNames[] = {"TOKYO Millennium", "Underground World", "Demon World"};
  return kNames[WorldOf(x, y)];
}

int MilOutdoors_WorldOf(int x, int y) { return (int)WorldOf(x, y); }

void MilOutdoors_Bounds(int world, int *left, int *top, int *right, int *bottom) {
  static const uint8_t kBounds[kMilWorlds][4] = {{0, 0, 127, 127}, {0, 128, 63, 207}, {64, 128, 127, 255}};
  const uint8_t *b = kBounds[world];
  *left = b[0], *top = b[1], *right = b[2], *bottom = b[3];
}

bool MilOutdoors_NamedNearby(const MilEntrance *entrance, int i) {
  enum { kNear = 5 };
  for (int k = 0; k < i; k++)
    if (entrance[k].visited && entrance[k].name == entrance[i].name && abs(entrance[k].x - entrance[i].x) <= kNear &&
        abs(entrance[k].y - entrance[i].y) <= kNear) return true;
  return false;
}

bool MilOutdoors_SameWorld(int x, int y, int other_x, int other_y) { return WorldOf(x, y) == WorldOf(other_x, other_y); }

/* Most doors are in a table of the game: x, y, then the square inside with the direction in the high bits of its y.
 * Others belong to an event, because somebody stands there or because they do not open at first. */
int MilOutdoors_Entrances(MilEntrance *out, int max) {
  enum { kTable = 0x29A36E, kSize = 6, kEnd = 0xFF, kRow = 0x3F };
  static const uint8_t kEvents[][4] = {
      {39, 6, 25, 1}, {76, 74, 103, 14}, {11, 58, 54, 0}, {10, 59, 49, 7}, {11, 59, 55, 6}, {113, 34, 66, 10},
      {12, 153, 99, 22}, {47, 155, 0, 38}, {57, 171, 99, 25}, {51, 163, 17, 34}, {98, 212, 62, 34}, {94, 138, 81, 41},
      {95, 157, 61, 59}, {112, 53, 74, 57}, {112, 62, 5, 26}, {24, 146, 119, 56},
  };
  int count = 0;
  for (uint32_t at = kTable; *MilRom(at) != kEnd && count < max; at += kSize, count++) {
    const uint8_t *door = MilRom(at);
    out[count] = (MilEntrance){.x = door[0], .y = door[1], .inside_x = door[2], .inside_y = door[3] & kRow};
  }
  for (size_t i = 0; i < sizeof(kEvents) / sizeof(*kEvents) && count < max; i++, count++)
    out[count] = (MilEntrance){.x = kEvents[i][0], .y = kEvents[i][1], .inside_x = kEvents[i][2], .inside_y = kEvents[i][3]};
  for (int i = 0; i < count; i++) {
    out[i].name = MilPlaces_Name(MilPlaces_Area(out[i].inside_x, out[i].inside_y));
    out[i].shown = MilPlaces_Shown(MilPlaces_Area(out[i].inside_x, out[i].inside_y));
    out[i].visited = MilPlaces_Visited(out[i].inside_x, out[i].inside_y);
  }
  return count;
}

void MilOutdoors_Seen(MilWorldSeen *seen) {
  static MilEntrance entrance[kMilEntrancesMax];
  MilWorldMemory_Read(seen);
  for (int i = MilOutdoors_Entrances(entrance, kMilEntrancesMax) - 1; i >= 0; i--)
    if (entrance[i].visited) MilWorldMemory_Look(seen, entrance[i].x, entrance[i].y);
}

bool MilOutdoors_HasSeen(const MilWorldSeen *seen, int x, int y) {
  return x >= 0 && y >= 0 && MilWorldMemory_Has(seen, x / kMilWorldPart, y / kMilWorldPart);
}

const int kMilOutdoorsStep[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

static uint8_t s_ground[(kMilWorldHeight + 2) * (kMilWorldWidth + 2)]; /* with a blocked rim */

static uint8_t *GroundAt(int x, int y) { return &s_ground[(y + 1) * (kMilWorldWidth + 2) + x + 1]; }

static bool Blocked(int x, int y, int direction) {
  const int *step = kMilOutdoorsStep[direction & 7];
  return *GroundAt(x + step[0], y + step[1]) == kMilGround_Blocked;
}

/* $01:B93B: a step at an angle also needs one of the squares beside it. */
static bool CanStep(int x, int y, int direction) {
  return !Blocked(x, y, direction) && (!(direction & 1) || !Blocked(x, y, direction + 7) || !Blocked(x, y, direction + 1));
}

static bool MayCross(int ground, bool events) {
  return ground == kMilGround_Free || (events && ground != kMilGround_Door && ground != kMilGround_OtherDoor);
}

int MilOutdoors_Route(int x, int y, int to_x, int to_y, uint8_t *way, int max) {
  enum { kWidth = kMilWorldWidth, kSquares = kWidth * kMilWorldHeight, kNever = -1, kStart = 8 };
  static int8_t came[kSquares];
  static uint16_t queue[kSquares];
  MilWorldSeen seen;
  if (x < 0 || y < 0 || y >= kMilWorldHeight || to_x < 0 || to_y < 0 || to_y >= kMilWorldHeight) return -1;
  x %= kWidth, to_x %= kWidth;
  const MilWorldPart part = MilWorldPicture_Part(x, y);
  const int start = y * kWidth + x, goal = to_y * kWidth + to_x;
  if (to_x < part.left || to_x > part.right || to_y < part.top || to_y > part.bottom) return -1;
  if (start == goal) return 0;
  MilOutdoors_Seen(&seen);
  memset(s_ground, kMilGround_Blocked, sizeof(s_ground));
  for (int j = part.top; j <= part.bottom; j++)
    for (int i = part.left; i <= part.right; i++) *GroundAt(i, j) = (uint8_t)MilWorldPicture_Ground(i, j);
  for (int pass = 0; pass < 2; pass++) {
    memset(came, kNever, sizeof(came));
    int tail = 0;
    queue[tail++] = (uint16_t)start, came[start] = kStart;
    for (int head = 0; head < tail && came[goal] == kNever; head++) {
      const int at_x = queue[head] % kWidth, at_y = queue[head] / kWidth;
      for (int i = 0; i < 8; i++) {
        const int d = i < 4 ? 2 * i : 2 * i - 7; /* straight on rather than at an angle, if both are as short */
        const int nx = at_x + kMilOutdoorsStep[d][0], ny = at_y + kMilOutdoorsStep[d][1], next = ny * kWidth + nx;
        if (nx < part.left || nx > part.right || ny < part.top || ny > part.bottom || came[next] != kNever ||
            !CanStep(at_x, at_y, d) || !MilOutdoors_HasSeen(&seen, nx, ny) ||
            (next != goal && !MayCross(*GroundAt(nx, ny), pass > 0))) continue;
        came[next] = (int8_t)d, queue[tail++] = (uint16_t)next;
      }
    }
    if (came[goal] != kNever) break;
  }
  if (came[goal] == kNever) return -1;
  int length = 0;
  for (int at = goal; at != start; length++) at -= kMilOutdoorsStep[came[at]][1] * kWidth + kMilOutdoorsStep[came[at]][0];
  int i = length;
  for (int at = goal; at != start; at -= kMilOutdoorsStep[came[at]][1] * kWidth + kMilOutdoorsStep[came[at]][0])
    if (--i < max) way[i] = (uint8_t)came[at];
  return length;
}
