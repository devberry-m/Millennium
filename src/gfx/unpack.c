#include "gfx/unpack.h"

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "rom/release.h"

/* A byte says what follows: below $80 a piece of what is there already, then bytes as they are, pairs of a zero and a
 * byte, one byte repeated, and zeros. $7F $FF ends it. */
size_t MilUnpack(uint32_t address, uint8_t *out, size_t size) {
  enum { kMost = 0x10000, kEnd = 0x7F };
  size_t n = 0;
#define PUT(value) do { const uint8_t put_ = (uint8_t)(value); if (n < size) out[n] = put_; n++; } while (0)
  while (n < kMost) {
    const int code = *RomPtr(address), low = code & 31, next = *RomPtr(address + 1);
    if (code == kEnd && next == 0xFF) break;
    if (code < 0x80) {
      const size_t back = 0x400 - ((code & 3) << 8 | next);
      for (int i = (code >> 2) + 2; i; i--) PUT(back <= n && n - back < size ? out[n - back] : 0);
      address += 2;
    } else if (code < 0xC0) {
      for (int i = 0; i <= low; i++) {
        if (code >= 0xA0) PUT(0);
        PUT(*RomPtr(address + 1 + i));
      }
      address += low + 2;
    } else if (code < 0xE0) {
      for (int i = low + 2; i; i--) PUT(next);
      address += 2;
    } else {
      for (int i = code == 0xFF ? next + 32 : low + 1; i; i--) PUT(0);
      address += code == 0xFF ? 2 : 1;
    }
  }
#undef PUT
  return n;
}

size_t MilUnpack_Set(int number, uint8_t *out, size_t size) {
  enum { kList = 0x018131 };
  const uint32_t at = MilRelease_At(kList + 3 * (uint32_t)number);
  if (number < 0 || number >= kMilPictureSets) return 0;
  return MilUnpack(*RomPtr(at) | *RomPtr(at + 1) << 8 | (uint32_t)*RomPtr(at + 2) << 16, out, size);
}
