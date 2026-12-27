#pragma once
#include <stddef.h>
#include <stdint.h>

/* The game's packed graphics. */
enum { kMilPictureSets = 110, kMilPictureSetSize = 0x2003 };

/* Unpacks what starts at a ROM address, as $04:8281 does. Returns how many bytes there are; no more than `size` are
 * written. */
size_t MilUnpack(uint32_t address, uint8_t *out, size_t size);
/* The set with this number in the list at $01:8131. */
size_t MilUnpack_Set(int number, uint8_t *out, size_t size);
