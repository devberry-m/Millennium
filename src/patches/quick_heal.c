#include "patches/quick_heal.h"

#include <stdint.h>
#include <string.h>

#include "common_rtl.h"
#include "game/ask.h"

enum {
  kRecords = 0x1000, kRecordSize = 0x60, kRecordCount = 14 /* two people and twelve demons */, kOwnRecords = kRecordSize * kRecordCount,
  kUsed = 0x8000, kConditions = 2, kDead = 0x8000, kHp = 0x10, kMaxHp = 0x12, kMp = 0x14,
  kCounts = 0x0460, kItems = 0x0440, kSlots = 32,
  kRandom = 0x03F7, kRandomSize = 5,
  kAutoRecover = 0x2997C4, /* everything, but in the first release it never cures any condition */
  kCure = 0x2998FF,        /* the first spell that helps the one in X; carry set if there is none */
  kCurable = 0x307E,
};

/* What draws, plays or waits. */
static const uint32_t kSilent[] = {
  0x04B2E7, 0x04B308, /* messages */
  0x0082E9,           /* the wait for a frame */
  0x04A4BF,           /* a window goes away */
  0x088000,           /* a spell's animation */
  0x009D5F,
};

static int Word(const uint8_t *at) { return at[0] | at[1] << 8; }

bool MilQuickHeal(MilHealing *out) {
  memset(out, 0, sizeof(*out));
  uint8_t *then = MilAsk_Begin();
  memset(then + kItems, 0xFF, kSlots);
  memset(then + kCounts, 0, kSlots);
  MilAsk_Silence(kSilent, sizeof(kSilent) / sizeof(*kSilent));
  bool done = true, none;
  for (int at = 0; done && at < kOwnRecords; at += kRecordSize) {
    const uint8_t *r = &then[kRecords + at];
    enum { kMost = 8 };
    for (int i = 0; i < kMost && Word(r) & kUsed && !(Word(r + kConditions) & kDead) &&
         Word(r + kConditions) & kCurable; i++) {
      done = MilAsk_Call(kCure, 0, (uint16_t)at, &none);
      if (!done || none) break;
    }
  }
  /* The later releases go on to the dead, and one of the spells for them may lose a demon for good: they are out of
   * sight until it is over. */
  bool hidden[kRecordCount] = {false};
  for (int i = 0; i < kRecordCount; i++) {
    uint8_t *r = &then[kRecords + i * kRecordSize];
    if ((hidden[i] = Word(r) & kUsed && Word(r + kConditions) & kDead)) r[1] &= (uint8_t)~(kUsed >> 8);
  }
  done = done && MilAsk_Call(kAutoRecover, 0, 0, NULL);
  for (int i = 0; i < kRecordCount; i++) if (hidden[i]) then[kRecords + i * kRecordSize + 1] |= kUsed >> 8;
  MilAsk_Silence(NULL, 0);
  bool changed = false;
  for (int i = 0; i < kRecordCount; i++) {
    const uint8_t *before = &g_ram[kRecords + i * kRecordSize], *after = &then[kRecords + i * kRecordSize];
    if (!(Word(before) & kUsed)) continue;
    const int was = Word(before + kConditions), is = Word(after + kConditions);
    const uint8_t *now = done ? after : before;
    if (Word(now + kConditions) & kDead) out->dead = true;
    else out->hurt |= Word(now + kConditions) || Word(now + kHp) < Word(now + kMaxHp);
    if (!done) continue;
    out->healed += Word(after + kHp) - Word(before + kHp);
    out->cost += Word(before + kMp) - Word(after + kMp);
    if (was & ~is) out->cured++;
    changed |= memcmp(before, after, kRecordSize) != 0;
  }
  if (!changed) return false;
  memcpy(g_ram + kRecords, then + kRecords, kOwnRecords);
  memcpy(g_ram + kRandom, then + kRandom, kRandomSize);
  return true;
}
