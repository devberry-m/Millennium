#include "patches/messages.h"

#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "patches/game_state.h"

/* WRAM offsets from $7E0000. */
enum {
  kCoins = 0x03B0,     /* 32-bit, one for each casino */
  kFormer = 0x03BC,    /* a demon the talk is about */
  kMapX = 0x0418,
  kBits = 0x0502,      /* left in the byte that is read, less one */
  kCode = 0x0504,
  kCursorX = 0x0508, kCursorY = 0x050A, kBottom = 0x050E,
  kItem = 0x0566, kPlace = 0x056E, kDemon = 0x056F, kDemon2 = 0x0571, kTalker = 0x0573, kWho = 0x0578,
  kNumber = 0x057A, kNumber2 = 0x057C, kSkill = 0x057E, kStat = 0x0678,
  kReading = 0x00B0,   /* 24-bit */
  kPeople = 0x1000, kPersonSize = 0x60,
  kNoMessage = 0x0052, /* shown for numbers there are none for */
};

enum { kSayings = 6, kRuns = 4, kPushed = 20 /* bytes the printer keeps on the stack */ };

typedef struct Run {
  uint16_t number, codes, stack;
  uint32_t at;         /* where the reading stood after the code before */
  int8_t saying;       /* the one that is typed now, or -1 */
  bool insert;         /* it only fills in a word of another */
} Run;

typedef struct Messages {
  int32_t sayings, runs;
  bool read;
  uint8_t page;
  uint8_t leaving;     /* so many sayings are on their way out of the box; none of them counts in `sayings` */
  uint8_t steps;       /* that the box has moved up since it began to be emptied, and one more; 0 once something is said */
  MilSaying saying[kSayings];
  Run run[kRuns];
} Messages;
static Messages s_now;
static int s_moved;  /* the frame in which the box last moved up */
static bool s_lost; /* a state was loaded that does not tell what is in the box */

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

int MilMessages_Now(const MilSaying **sayings) {
  *sayings = s_now.saying;
  return s_now.sayings;
}

bool MilMessages_Read(void) { return s_now.read; }
int MilMessages_Page(void) { return s_now.page; }
void MilMessages_TurnPage(void) { s_now.page++; }

/* ---- What the inserts stand for ---- */

static uint32_t Character(int at) {
  enum { kFoes = 0x540 }; /* their records are behind those of the party and the computer */
  const int who = at < 0x1000 ? Word(kPeople + at + 4) : 0;
  return (uint32_t)(who & 0x8000 ? kMilPerson | (who & 15) : who) | (at >= kFoes ? kMilFoe : 0);
}

/* The first of the people who can act ($03:D759). */
static uint32_t Leader(void) {
  for (int i = 0; i < 6; i++) {
    const int at = kPeople + i * kPersonSize;
    if (Word(at) & 0x8000 && !(Word(at + 2) & 0xA000)) return kMilPerson | (uint32_t)(Word(at + 4) & 15);
  }
  return kMilPerson;
}

static void TakeValues(MilSaying *s) {
  const bool talk = s->number >> 12 == 4 || s->number >> 12 == 5;
  const int casino = g_ram[kMapX] >> 2 & 3, coins = kCoins + 4 * (casino ? casino - 1 : 0);
  uint32_t *v = s->value;
  for (int i = kMilInsert_Hero; i <= kMilInsert_Zayin; i++) v[i] = kMilPerson | (uint32_t)(i - kMilInsert_Hero);
  v[kMilInsert_Leader] = Leader();
  v[kMilInsert_Who] = talk ? kMilPerson | (uint32_t)(Word(kPeople + kPersonSize + 4) & 15) : Character(Word(kWho));
  v[kMilInsert_Demon] = v[kMilInsert_Race] = (uint32_t)Word(talk ? kTalker : kDemon);
  v[kMilInsert_Demon2] = (uint32_t)Word(talk ? kFormer : kDemon2);
  v[kMilInsert_Race2] = (uint32_t)Word(kDemon2);
  v[kMilInsert_Item] = v[kMilInsert_About] = (uint32_t)Word(kItem);
  v[kMilInsert_Skill] = g_ram[kSkill];
  v[kMilInsert_Stat] = g_ram[kStat] & 15;
  v[kMilInsert_Terminal] = g_ram[kPlace];
  v[kMilInsert_Number] = (uint32_t)Word(kNumber);
  v[kMilInsert_Number2] = (uint32_t)Word(kNumber2);
  v[kMilInsert_Coins] = (uint32_t)Word(coins) | (uint32_t)Word(coins + 2) << 16;
}

/* ---- The printer ---- */

static void Empty(void) {
  s_now.sayings = 0;
  s_now.read = false;
  s_now.page = 0;
  s_now.leaving = s_now.steps = 0;
  s_lost = false;
  for (int i = 0; i < s_now.runs; i++) s_now.run[i].saying = -1;
}

static Run *Begin(int number, uint16_t stack, bool insert) {
  if (s_now.runs == kRuns) return NULL;
  Run *run = &s_now.run[s_now.runs++];
  *run = (Run){.number = (uint16_t)number, .stack = stack, .saying = -1, .insert = insert};
  return run;
}

/* Runs that were cut off, by a loaded state or the end of a task, are not on the stack any more. */
static void Drop(uint16_t stack, bool same) {
  while (s_now.runs) {
    const uint16_t top = s_now.run[s_now.runs - 1].stack;
    if (same ? top == stack : top > stack) break;
    s_now.runs--;
  }
}

/* $03:B081, with the number in A. One byte is on the stack already. */
uint32 MilHook_MessageBegins(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  const int number = cpu->A >= 0x7000 ? kNoMessage : cpu->A;
  const uint16_t stack = (uint16_t)(cpu->S + 1);
  Drop(stack, false);
  bool insert = false;
  if (s_now.runs) {
    const Run *outer = &s_now.run[s_now.runs - 1];
    const MilMessage *m = MilMessage_Get(outer->number);
    insert = outer->insert || (m && outer->codes && outer->codes <= m->count &&
                               MilMessage_InsertFor(outer->number, m->code[outer->codes - 1]) != kMilInsert_None);
  }
  Begin(number, stack, insert);
  return 0;
}

static void Say(Run *run, const MilMessage *m, int at) {
  const int piece = m->piece_of[at];
  if (piece == 0xFF) {
    run->saying = -1;
    return;
  }
  const bool letter = !(m->code[at] & kMilCommand) || MilMessage_InsertFor(m->number, m->code[at]) != kMilInsert_None;
  if (run->saying >= 0 && s_now.saying[run->saying].piece != piece) run->saying = -1;
  if (run->saying < 0) {
    if (!letter) return;
    if (s_now.read || s_now.steps || (!Word(kCursorX) && !Word(kCursorY))) Empty();
    if (s_now.sayings == kSayings) {
      memmove(s_now.saying, s_now.saying + 1, (kSayings - 1) * sizeof(s_now.saying[0]));
      s_now.sayings--;
    }
    run->saying = (int8_t)s_now.sayings++;
    MilSaying *s = &s_now.saying[run->saying];
    *s = (MilSaying){.number = run->number, .piece = (uint8_t)piece,
                     .same_line = s_now.sayings > 1 && Word(kCursorX)};
    TakeValues(s);
  }
  s_now.saying[run->saying].shown = (uint16_t)(at + 1 - m->piece[piece].first);
}

/* $03:B0C3: a code was read and is about to be printed or carried out. */
uint32 MilHook_MessageCode(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  const uint16_t stack = (uint16_t)(cpu->S + kPushed);
  Drop(stack, true);
  Run *run = s_now.runs ? &s_now.run[s_now.runs - 1] : NULL;
  if (!run) {
    int codes = 0;
    const MilMessage *m = MilMessage_Around((uint32_t)(Word(kReading) | g_ram[kReading + 2] << 16),
                                            (Word(kBits) & 7) == 3, &codes);
    if (!m || !codes || !(run = Begin(m->number, stack, false))) return 0;
    run->codes = (uint16_t)(codes - 1);
  }
  /* A hook runs again if the interpreter hands over to compiled code, or the other way round, right at its address. */
  const uint32_t reading = (uint32_t)(Word(kReading) | g_ram[kReading + 2] << 16) << 1 | ((Word(kBits) & 7) == 3);
  if (run->at == reading) return 0;
  run->at = reading;
  const MilMessage *m = MilMessage_Get(run->number);
  const int at = run->codes++;
  if (m && !run->insert && at < m->count) Say(run, m, at);
  return 0;
}

bool MilMessages_LetterFollows(void) {
  if (!s_now.runs) return false;
  const Run *run = &s_now.run[s_now.runs - 1];
  const MilMessage *m = MilMessage_Get(run->number);
  return m && run->codes && run->codes < m->count && !(m->code[run->codes] & kMilCommand);
}

/* $03:B0CF: it is through. */
uint32 MilHook_MessageEnds(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  Drop((uint16_t)(cpu->S + kPushed), true);
  if (s_now.runs) s_now.runs--;
  return 0;
}

/* $03:B691 waits for a button, $03:B6D0 empties the box. Event scripts call both as well. */
uint32 MilHook_ButtonAwaited(CpuState *cpu, uint32 pc24) {
  (void)cpu, (void)pc24;
  s_now.read = true;
  return 0;
}

uint32 MilHook_BoxEmptied(CpuState *cpu, uint32 pc24) {
  (void)cpu, (void)pc24;
  if (s_now.steps == 1) return 0; /* the hook ran again */
  const uint8_t leaving = (uint8_t)s_now.sayings, page = s_now.page;
  Empty();
  s_now.leaving = leaving, s_now.page = page, s_now.steps = 1;
  s_moved = snes_frame_counter;
  return 0;
}

void MilMessages_Scrolled(int step) {
  enum { kSteps = 8 }; /* for a line */
  if (!s_now.steps || s_now.steps == UINT8_MAX || (s_now.steps - 1) % kSteps == step % kSteps) return;
  s_now.steps++;
  s_moved = snes_frame_counter;
}

int MilMessages_Leaving(const MilSaying **sayings, int *gone) {
  enum { kStep = 2, kStalled = 8, kShown = 2 }; /* pixels; frames without a step, and until the last one is on the screen */
  const int all = Word(kBottom) & ~15, since = abs(snes_frame_counter - s_moved); /* a rollback turns the time back */
  *sayings = s_now.saying;
  *gone = s_now.steps ? (s_now.steps - 1) * kStep : 0;
  return since <= (*gone < all ? kStalled : kShown) ? s_now.leaving : 0;
}

bool MilMessages_Emptied(void) { return s_now.steps != 0; }

void MilMessages_Update(void) {
  int codes = 0;
  if (!s_lost) return;
  if (MilGameState_Idle()) {
    s_lost = false;
    return;
  }
  if (MilGameState_Wait() != kMilWait_Message) return;
  s_lost = false;
  const MilMessage *m = MilMessage_Around((uint32_t)(Word(kReading) | g_ram[kReading + 2] << 16),
                                          (Word(kBits) & 7) == 3, &codes);
  /* The last code is the wait itself. */
  for (int i = codes - 1; m && i >= 0; i--) {
    if (m->piece_of[i] == 0xFF) continue;
    MilSaying *s = &s_now.saying[0];
    *s = (MilSaying){.number = (uint16_t)m->number, .piece = m->piece_of[i], .shown = 0xFFFF};
    TakeValues(s);
    s_now.sayings = 1, s_now.read = true;
    return;
  }
}

/* ---- Save states ---- */

void MilMessages_Forget(void) { memset(&s_now, 0, sizeof(s_now)); }

const void *MilMessages_State(size_t *size) {
  *size = sizeof(s_now);
  return &s_now;
}

void MilMessages_Loaded(const void *data, size_t size) {
  Messages read;
  MilMessages_Forget();
  s_lost = true;
  if (!data || size != sizeof(read)) return;
  memcpy(&read, data, sizeof(read));
  bool sound = read.sayings >= 0 && read.sayings <= kSayings && read.leaving <= kSayings && read.runs >= 0 && read.runs <= kRuns;
  for (int i = 0; sound && i < read.runs; i++) sound = read.run[i].saying < read.sayings;
  if (sound) s_now = read, s_lost = false;
}
