#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The game's cartridge was released three times. Rev 1 and Rev 2 mend faults, and most of their code and some of their
 * tables lie a little further on than in the first release. Everywhere in Millennium a place in the ROM is named by its
 * address in the FIRST release. The functions here translate where that name meets the ROM that is running.
 * recomp/releases.inc is the list behind them. */

enum { kMilReleases = 3, kMilNoRelease = -1 };

typedef struct MilRelease {
  const char *name, *code; /* "Rev 1", and what is printed on the cartridge */
  const char *crc32, *sha1, *sha256;
} MilRelease;
extern const MilRelease kMilRelease[kMilReleases];

/* Which of them this ROM, without copier header, says it is; kMilNoRelease for none. Only a checksum proves it. */
int MilRelease_Of(const uint8_t *rom, size_t size);
/* The one that runs: 0 for the first. Tell it when the ROM is there and before anything else asks. */
void MilRelease_Set(int number);
int MilRelease_Number(void);

/* Where this ROM has what the first release has at that address. */
uint32_t MilRelease_At(uint32_t first);
/* The other way round. What the first release does not have counts as the byte before the next thing that it has, where
 * no instruction starts. */
uint32_t MilRelease_First(uint32_t here);
/* For a hook that goes on somewhere else in its bank: `first` has 16 bits. */
static inline uint32_t MilRelease_To(uint32_t pc24, uint32_t first) { return MilRelease_At((pc24 & 0xFF0000) | first); }
/* The bytes at an address of the first release. */
uint8_t *MilRom(uint32_t first);

/* A stretch of this ROM, for whoever translates address after address: `first` belongs to `from`. */
typedef struct MilStretch { uint32_t from, to, first; bool added; } MilStretch;
void MilRelease_Stretch(uint32_t here, MilStretch *out);
static inline bool MilStretch_Holds(const MilStretch *s, uint32_t here) { return here >= s->from && here < s->to; }
static inline uint32_t MilStretch_First(const MilStretch *s, uint32_t here) { return s->added ? s->first : s->first + (here - s->from); }

/* A message that later releases have in several parts, one after another, which moves the numbers behind it in its table.
 * Both take and give a number and one of its pieces. */
void MilRelease_FirstMessage(int *number, int *part);
/* How many messages of this ROM make up that one of the first release, and the number of the first of them. */
int MilRelease_MessageParts(int first, int *here);
