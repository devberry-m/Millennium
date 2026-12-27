#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The fan translations that a player may bring as patch files for the cartridge. A patch is applied to a copy of the
 * ROM in memory. The game never runs from that copy: only its English is read. */

typedef enum MilPatch {
  kMilPatch_AeonGenesis,
  kMilPatch_Irin, /* goes on top of the other */
  kMilPatchCount,
} MilPatch;

enum { kMilPatchImageSize = 0x280000 }; /* the translation adds half a megabyte */

/* The patched copy, or NULL if the player has not chosen the file. */
const uint8_t *MilPatch_Image(MilPatch which);
/* The player's own ROM as it was when the game started, laid out the same way. */
const uint8_t *MilPatch_Stock(void);
/* Whether this is the version that is known, by its checksum: another one could be read as nonsense. */
bool MilPatch_Is(MilPatch which, const uint8_t *data, size_t size);
/* Applies an IPS patch to a ROM. NULL if it is damaged or does not make an image of the size above. To be freed. */
uint8_t *MilPatch_Apply(const uint8_t *base, size_t base_size, const uint8_t *patch, size_t size);

/* A byte of the copy, by the address the console sees; $FF where there is none. */
static inline uint8_t MilPatch_Byte(const uint8_t *image, uint32_t address) {
  const uint32_t at = (address >> 16) * 0x8000 + (address & 0x7FFF);
  return address & 0x8000 && at < kMilPatchImageSize ? image[at] : 0xFF;
}
