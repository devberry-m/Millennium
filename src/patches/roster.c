#include "patches/roster.h"

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "patches/game_state.h"
#include "rom/release.h"

/* WRAM offsets. */
enum {
  kStackAt = 0x1914, kStackEnd = 0x1F7D, /* of the game's first task */
  kFresh = 0x092B,                       /* the buttons that have just been pressed */
  kParty = 0x0400, kPartySize = 6,       /* records, as offsets from the first */
  kRecords = 0x1000, kRecordSize = 0x60, kRecordCount = 14,
  kShown = 0x0638,                       /* whose page is open */
  kNext = 0x0700,                        /* and whose is drawn when the game does so again */
};
enum { kButtonL = 0x20, kButtonR = 0x10 };

static bool s_turned, s_turned_saved;
static int s_asked, s_asked_saved; /* -1 or 1, by a key that is not the game's */

void MilRoster_Forget(void) { s_turned = false, s_asked = 0; }
void MilRoster_SaveRollback(void) { s_turned_saved = s_turned, s_asked_saved = s_asked; }
void MilRoster_LoadRollback(void) { s_turned = s_turned_saved, s_asked = s_asked_saved; }

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

/* The menu's Status and nothing else that shows such a page: the game is in that routine of bank 0, by the places on the
 * stack that it will return to. */
static bool Open(void) {
  enum { kFrom = 0xBD45, kTo = 0xBED1 };
  for (int s = Word(kStackAt) + 1; s < kStackEnd; s++)
    if (!g_ram[s + 2]) {
      const uint32_t back = MilRelease_First((uint32_t)Word(s));
      if (back >= kFrom && back <= kTo) return true;
    }
  return false;
}

/* Everybody there is; returns how many. The first `party` are in the party. */
static int Order(int list[kRecordCount], int *party) {
  bool listed[kRecordCount] = {false};
  int count = 0;
  for (int i = 0; i < kPartySize; i++) {
    const int record = Word(kParty + 2 * i), number = record / kRecordSize;
    if (number >= kRecordCount || record % kRecordSize || listed[number] || !(g_ram[kRecords + record + 1] & 0x80))
      continue;
    listed[number] = true;
    list[count++] = record;
  }
  *party = count;
  for (int i = 0; i < kRecordCount; i++)
    if (!listed[i] && g_ram[kRecords + i * kRecordSize + 1] & 0x80) list[count++] = i * kRecordSize;
  return count;
}

bool MilRoster_Viewing(MilViewing *v) {
  int list[kRecordCount], party;
  if (!MilConfig_IsWide() || !Open()) return false;
  const int count = Order(list, &party);
  *v = (MilViewing){.place = -1, .count = count};
  for (int i = 0; i < count; i++) if (list[i] == Word(kShown)) v->place = i;
  if (v->place < 0) return false;
  v->party = party < count && v->place < party, v->reserve = v->place >= party;
  v->previous = list[(v->place + count - 1) % count], v->next = list[(v->place + 1) % count];
  return true;
}

bool MilRoster_Turn(bool next) {
  enum { kWaits = 0x00BF2D };
  MilViewing v;
  if (MilGameState_WaitsAt() != kWaits || !MilRoster_Viewing(&v) || v.count < 2) return false;
  s_asked = next ? 1 : -1;
  return true;
}

/* As the game does it at $3C:80C0, but for waiting until the last one has been taken. */
static void Sound(CpuState *cpu, int number) {
  enum { kPort = 0x2140, kFlags = 0x0E00, kSilent = 0xC6 };
  if (g_ram[kFlags + kSilent / 8] >> kSilent % 8 & 1) return;
  if (!cpu_read8(cpu, 0, kPort + 1)) cpu_write8(cpu, 0, kPort, (uint8)number);
}

/* $00:BF32, waiting for a button on either of the two pages that somebody has. Leaving the second leads to the first
 * again, of the record in kNext; leaving the first only does so when s_turned tells $00:BE5C to loop back. */
uint32 MilHook_StatusWaits(CpuState *cpu, uint32 pc24) {
  enum { kLeave = 0xBF5A, kFirstPageReturn = 0xBE5B };
  MilViewing v;
  const int fresh = (Word(kFresh) & (kButtonL | kButtonR)) | (s_asked > 0 ? kButtonR : s_asked < 0 ? kButtonL : 0);
  s_turned = false, s_asked = 0;
  if (!fresh || !MilRoster_Viewing(&v) || v.count < 2) return 0;
  const int to = fresh & kButtonR ? v.next : v.previous;
  g_ram[kNext] = (uint8)to, g_ram[kNext + 1] = (uint8)(to >> 8);
  Sound(cpu, 1);
  const int ret = cpu->ram[(cpu->S + 2) & 0x1FFF] | cpu->ram[(cpu->S + 3) & 0x1FFF] << 8;
  s_turned = MilRelease_First((uint32_t)ret) == kFirstPageReturn;
  return MilRelease_To(pc24, kLeave);
}

/* $00:BE5C, back from the first page. Leaving it would lead to the list. */
uint32 MilHook_StatusTurns(CpuState *cpu, uint32 pc24) {
  enum { kAgain = 0xBE7C };
  (void)cpu;
  const bool turned = s_turned;
  s_turned = false;
  return turned ? MilRelease_To(pc24, kAgain) : 0;
}
