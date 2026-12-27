#include "patches/world_memory.h"

#include <string.h>

#include "gfx/world_picture.h"
#include "patches/game_state.h"

/* Behind the record of the demons, and before the part of a file that the game sums up. */
enum { kPlace = 0x0070, kSummed = 0x0100, kAcross = kMilWorldPart * kMilWorldPartsAcross };

typedef struct Memory { char mark[4]; MilWorldSeen seen; } Memory;
_Static_assert(kPlace + sizeof(Memory) <= kSummed, "the record fits before the sum");

static const Memory kEmpty = {.mark = {'M', 'I', 'W', 1}};
static Memory s_memory = {.mark = {'M', 'I', 'W', 1}};

static void Take(const void *from) {
  if (from && !memcmp(from, kEmpty.mark, sizeof(kEmpty.mark))) memcpy(&s_memory, from, sizeof(s_memory));
  else s_memory = kEmpty;
}

void MilWorldMemory_Read(MilWorldSeen *seen) { *seen = s_memory.seen; }

bool MilWorldMemory_Has(const MilWorldSeen *seen, int part_x, int part_y) {
  return part_x >= 0 && part_x < kMilWorldPartsAcross && part_y >= 0 && part_y < kMilWorldPartsDown &&
         seen->part[part_y][part_x / 8] >> part_x % 8 & 1;
}

/* The first square on the screen, which follows the party but stops at the edge of a part. */
static int First(int at, int before, int shown, int least, int most) {
  const int first = at - before;
  return first < least ? least : first > most + 1 - shown ? most + 1 - shown : first;
}

/* A part of the record counts once its middle is on the screen. */
void MilWorldMemory_Look(MilWorldSeen *seen, int x, int y) {
  enum { kBefore = 8, kAbove = 7, kShownAcross = 16, kShownDown = 14 };
  if (x < 0 || y < 0 || y >= kMilWorldHeight) return;
  x %= kAcross; /* the lower level under a bridge counts from 128 on */
  const MilWorldPart part = MilWorldPicture_Part(x, y);
  const int left = First(x, kBefore, kShownAcross, part.left, part.right), top = First(y, kAbove, kShownDown, part.top, part.bottom);
  for (int j = 0; j < kMilWorldPartsDown; j++)
    for (int i = 0; i < kMilWorldPartsAcross; i++) {
      const int middle_x = i * kMilWorldPart + kMilWorldPart / 2, middle_y = j * kMilWorldPart + kMilWorldPart / 2;
      if (middle_x >= left && middle_x < left + kShownAcross && middle_y >= top && middle_y < top + kShownDown)
        seen->part[j][i / 8] |= (uint8_t)(1 << i % 8);
    }
}

void MilWorldMemory_Update(void) {
  static int last_x, last_y;
  MilGameState s;
  MilGameState_Read(&s);
  if (MilGameState_IsNone()) s_memory = kEmpty;
  if (!s.in_game || !s.outdoors) {
    last_x = -1;
    return;
  }
  /* Two frames in one place: while the party comes out, the numbers are set one after the other. */
  if (s.exploring && s.out_x == last_x && s.out_y == last_y) MilWorldMemory_Look(&s_memory.seen, s.out_x, s.out_y);
  last_x = s.out_x, last_y = s.out_y;
}

void MilWorldMemory_Save(uint8_t *file) { if (file) memcpy(file + kPlace, &s_memory, sizeof(s_memory)); }

void MilWorldMemory_Load(const uint8_t *file) { Take(file ? file + kPlace : NULL); }

const void *MilWorldMemory_State(size_t *size) {
  *size = sizeof(s_memory);
  return &s_memory;
}

void MilWorldMemory_Loaded(const void *data, size_t size) { Take(size == sizeof(s_memory) ? data : NULL); }
