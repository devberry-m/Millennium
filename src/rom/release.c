#include "rom/release.h"

#include <stdatomic.h>

#include "common_rtl.h"

#define MIL_RELEASE(number, name, code, crc32, sha1, sha256) [number] = {name, code, crc32, sha1, sha256},
#define MIL_MOVED(from, one, two)
#define MIL_PARTED(message, parts)
const MilRelease kMilRelease[kMilReleases] = {
#include "releases.inc"
};
#undef MIL_RELEASE
#undef MIL_MOVED

typedef struct Move { uint32_t from; int16_t by[kMilReleases]; } Move;
#define MIL_RELEASE(number, name, code, crc32, sha1, sha256)
#define MIL_MOVED(from, one, two) {from, {0, one, two}},
static const Move kMoves[] = {
#include "releases.inc"
};
#undef MIL_MOVED
#undef MIL_PARTED

typedef struct Parted { uint16_t message; uint8_t parts; } Parted;
#define MIL_MOVED(from, one, two)
#define MIL_PARTED(message, parts) {message, parts},
static const Parted kParted[] = {
#include "releases.inc"
};

enum { kMoveCount = sizeof(kMoves) / sizeof(*kMoves), kPartedCount = sizeof(kParted) / sizeof(*kParted), kBanks = 0x40 };

/* Read by the thread that looks ahead in talks as well, also while the program ends and the ROM is gone. */
static atomic_int s_number;
static uint8_t s_first[kBanks + 1]; /* the first move of each bank */

int MilRelease_Of(const uint8_t *rom, size_t size) {
  enum { kNumberAt = 0x7FDB };
  return rom && size > kNumberAt && rom[kNumberAt] < kMilReleases ? rom[kNumberAt] : kMilNoRelease;
}

void MilRelease_Set(int number) {
  int move = 0;
  for (int bank = 0; bank <= kBanks; bank++) {
    while (move < kMoveCount && (int)(kMoves[move].from >> 16) < bank) move++;
    s_first[bank] = (uint8_t)move;
  }
  atomic_store_explicit(&s_number, number > 0 && number < kMilReleases ? number : 0, memory_order_release);
}

int MilRelease_Number(void) { return atomic_load_explicit(&s_number, memory_order_acquire); }

/* Whether anything of its bank has moved. The upper half of the banks mirrors the lower. */
static bool Moves(uint32_t at, int number, int *begin, int *end) {
  const uint32_t bank = at >> 16 & 0x7F;
  if (!number || bank >= kBanks || !(at & 0x8000)) return false;
  *begin = s_first[bank], *end = s_first[bank + 1];
  return *begin < *end;
}

uint32_t MilRelease_At(uint32_t first) {
  const int number = MilRelease_Number();
  int begin, end;
  if (!Moves(first, number, &begin, &end)) return first;
  while (end > begin && kMoves[end - 1].from > (first & 0x7FFFFF)) end--;
  return end > begin ? first + (uint32_t)kMoves[end - 1].by[number] : first;
}

void MilRelease_Stretch(uint32_t here, MilStretch *out) {
  const int number = MilRelease_Number();
  const uint32_t mirror = here & 0x800000, at = here & 0x7FFFFF, bank = at & 0xFF0000;
  int begin, end;
  if (!Moves(here, number, &begin, &end)) {
    *out = (MilStretch){here & 0xFF8000, (here & 0xFF8000) + 0x8000, here & 0xFF8000, false};
    return;
  }
  /* From the last on, so that what a later release left out belongs to what follows. */
  int i = end - 1;
  while (i >= begin && kMoves[i].from + (uint32_t)kMoves[i].by[number] > at) i--;
  const uint32_t from = i >= begin ? kMoves[i].from : bank | 0x8000;
  const int by = i >= begin ? kMoves[i].by[number] : 0;
  const uint32_t next = i + 1 < end ? kMoves[i + 1].from : bank + 0x10000;
  const uint32_t next_here = i + 1 < end ? next + (uint32_t)kMoves[i + 1].by[number] : next;
  const uint32_t last = next + (uint32_t)by < next_here ? next + (uint32_t)by : next_here;
  *out = at < last ? (MilStretch){from + (uint32_t)by, last, from, false} : (MilStretch){last, next_here, next - 1, true};
  out->from |= mirror, out->to |= mirror, out->first |= mirror;
}

uint32_t MilRelease_First(uint32_t here) {
  MilStretch s;
  if (!MilRelease_Number()) return here;
  MilRelease_Stretch(here, &s);
  return MilStretch_First(&s, here);
}

uint8_t *MilRom(uint32_t first) { return RomPtr(MilRelease_At(first)); }

void MilRelease_FirstMessage(int *number, int *part) {
  *part = 0;
  if (!MilRelease_Number()) return;
  for (int i = kPartedCount - 1; i >= 0; i--) {
    const int message = kParted[i].message, more = kParted[i].parts - 1;
    if (*number >> 12 != message >> 12 || *number <= message) continue;
    *part = *number <= message + more ? *number - message : 0;
    *number -= *part ? *part : more;
    return;
  }
}

int MilRelease_MessageParts(int first, int *here) {
  *here = first;
  if (!MilRelease_Number()) return 1;
  for (int i = 0; i < kPartedCount; i++) {
    if (kParted[i].message == first) return kParted[i].parts;
    if (kParted[i].message >> 12 == first >> 12 && first > kParted[i].message) *here += kParted[i].parts - 1;
  }
  return 1;
}
