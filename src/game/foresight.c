#include "game/foresight.h"

#include <stdatomic.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/machine.h"
#include "patches/game_state.h"
#include "desktop/sdl_compat.h"
#include "snes/interp816.h"
#include "rom/release.h"

enum {
  /* The main task, as the game's scheduler keeps it while it waits: */
  kTaskBank = 0x1900, kTaskData = 0x1904, kTaskFlags = 0x1908, kTaskAddress = 0x190C, kTaskStack = 0x1914,
  kAlignment = 0x104D, kLocked = 0x0E1C /* story flag $E0 */, kAnswer = 0x0808, kPressed = 0x092B, kHeld = 0x092D, kConfirm = 0x0860,
  kFades = 0x0380, kFadeWords = 4, kFadeDone = 0xFFFF,
  kColumn = 0x0612 /* and the row behind it */, kEntries = 0x0638, kListKind = 0x0610, kWords = 0x11, kTalking = 0x0523, kTalkEnd = 0x03F5, kDice = 0x03F7, kDiceSize = 5,
  kMoon = 0x030F, kMoreRoom = 0x0350, /* for three more demons each, at most 2 (twelve demons before $1540) */
  kLeader = 0x079F, kSecond = 0x07A1, kFighting = 0x07A5, kBattleFlags = 0x07AA, kStoryFlags = 0x0E00,
  kRecords = 0x1000, kRecordSize = 0x60, kHeroState = 0x1002, kHeroLevel = 0x100A, kFirstEnemy = 0x1540, kEnemies = 8,
};
enum {
  kYield = 0x0082E9, kYieldAndMakeSpace = 0x0082DE, kRollDice = 0x0480F9,
  kTalk = 0x2AB1B0, kTalkIsOver = 0x3B8DD5, kBack = 0x005000 /* there is nothing: the talk has returned */,
  kScroll = 0x03B6EC, kClear = 0x03B01F, /* of the message box, which nobody sees */
  kAsking = 0x03B8BC, kListing = 0x00CD9A,
};
enum {
  kAnswers = kMilMostAnswers, kAnswerBits = 2,
  kMostLater = 4, kPlans = 1 << kAnswerBits * kMostLater, /* later questions, and the ways to answer them */
  kThrows = 40, kFewThrows = 24, kEnough = 80000000,      /* how often luck is tried; fewer if there is much to do */
  kMostWaits = 30000, kMostWork = 6000000, kChunk = 20000, /* in instructions */
};

typedef enum Subject { kSubject_None, kSubject_Question, kSubject_Demon } Subject;

/* What there is to look into, and the game's memory at that moment. */
typedef struct Matter {
  int number;
  Subject subject;
  bool talk;
  uint8_t ram[kMilMemory];
} Matter;

typedef struct Findings {
  bool known[kAnswers], luck[kAnswers], varies[kAnswers], locks[kAnswers];
  struct { int throws, now, least, most, next[kMilTalk_Kinds], joins[kPlans]; } sum[kAnswers]; /* by the answer */
} Findings;

/* One way through what follows. */
typedef struct Run {
  int answer, plan, luck;  /* the first answer, the later ones two bits each, and the throw of the dice */
  int ways[kMostLater];    /* how many answers there are to the later ones */
  int spent;               /* on this first answer, in instructions */
  int asked, waits, work;
  bool rolled, over, lost;
  int first;               /* what it had come to at the next question */
  int end;                 /* of a talk */
} Run;

/* The work is done on a thread of its own, */
static struct {
  MilMachine *machine;
  Matter matter;
  Run run;
  int before;
  bool counted_throw;
  Findings found;
} s;

/* and handed over here. */
static struct {
  SDL_mutex *lock;
  SDL_cond *news;
  atomic_int number; /* of what is wanted now: anything older is dropped */
  Matter matter;
  Findings found;
} s_shared;

static int Word(int at) {
  const uint8_t *ram = MilMachine_Ram(s.machine);
  return ram[at] | ram[at + 1] << 8;
}
static void SetWord(int at, int value) {
  uint8_t *ram = MilMachine_Ram(s.machine);
  ram[at] = (uint8_t)value, ram[at + 1] = (uint8_t)(value >> 8);
}

static int Moved(void) { return Word(kAlignment) - s.before; }

/* Presses A, and lets what other tasks would have done meanwhile be done. */
static void Press(void) {
  SetWord(kPressed, Word(kConfirm)), SetWord(kHeld, Word(kConfirm));
  for (int i = 0; i < kFadeWords; i++) SetWord(kFades + 2 * i, kFadeDone);
}

static bool End(int talk_end) {
  s.run.over = true, s.run.end = talk_end;
  if (!s.run.asked) s.run.first = Moved();
  return true;
}

/* A question has two answers, and a list as many as there are entries, in two columns. */
static int Ways(uint32_t at) {
  if (at == kAsking) return 2;
  int count = 0;
  while (count < kAnswers && (Word(kEntries + count) & 0xFF) != 0xFF) count++;
  return count;
}

static void Answer(uint32_t at, int answer) {
  if (at == kListing) SetWord(kColumn, (answer & 1) | (answer >> 1) << 8);
  else SetWord(kAnswer, answer);
}

static bool Waits(uint32_t at) {
  Run *r = &s.run;
  Press();
  if (++r->waits > kMostWaits) return r->lost = r->over = true;
  switch (at) {
    case kListing: /* one of words, or one of the many others */
      if (Word(kListKind) != kWords) return End(kMilTalk_AsksOn);
      /* fall through */
    case kAsking:
      if (!r->asked) r->first = Moved();
      if (r->asked == kMostLater) return End(kMilTalk_AsksOn);
      r->ways[r->asked] = Ways(at);
      Answer(at, r->plan >> kAnswerBits * r->asked++ & (kAnswers - 1));
      return false;
    case 0x0280EA: case 0x00AE6D: return End(kMilTalk_AsksOn); /* walking, a row of buttons */
    default: return false;
  }
}

static bool Meet(MilMachine *m, uint32_t at) {
  if (at == kRollDice) {
    s.run.rolled = true;
  } else if (at == kYield || at == kYieldAndMakeSpace) {
    MilMachine_Return(m); /* no other task runs meanwhile */
    return Waits(MilRelease_First(MilMachine_Here(m)));
  } else if (at == kScroll || at == kClear) {
    MilMachine_Return(m);
  } else if (at == kBack || (s.matter.talk && at == kTalkIsOver)) {
    return End(Word(kTalkEnd) < kMilTalk_Ends ? Word(kTalkEnd) : kMilTalk_Nothing);
  }
  return false;
}

static bool GroupAlive(const uint8_t *ram, int demon) {
  if (demon < 0 || demon >= 0x100) return false;
  for (int i = 0; i < kEnemies; i++) {
    const uint8_t *r = &ram[kFirstEnemy + i * kRecordSize];
    if ((r[1] & 0x80) && (r[4] | r[5] << 8) == demon && !((r[2] | r[3] << 8) & 0x8000) && (r[0x10] | r[0x11] << 8) > 0)
      return true;
  }
  return false;
}

static bool CanInitiateTalk(const uint8_t *ram) {
  /* $3B:8D68..$3B:8D99: not in Virtual Space (flag $01), has STEVEN's program (flag $03), non-boss leader, no ambush. */
  const int leader = ram[kLeader] | ram[kLeader + 1] << 8, flags = ram[kBattleFlags] | ram[kBattleFlags + 1] << 8;
  return !(ram[kStoryFlags] & 0x02) && (ram[kStoryFlags] & 0x08) && !(leader & 0x7F00) && !(flags & 0x0040);
}

/* Sets the copy up as the game was, with the dice thrown anew on our own seed so the live roll is never leaked. */
static void Start(void) {
  Run *r = &s.run;
  uint8_t *ram = MilMachine_Ram(s.machine);
  Interp816 *cpu = MilMachine_Cpu(s.machine);
  r->asked = r->waits = r->work = 0, r->rolled = r->over = r->lost = false;
  if (!r->plan) s.counted_throw = false;
  memcpy(ram, s.matter.ram, kMilMemory);
  uint32_t dice = 0x9E3779B9u * (uint32_t)(r->luck + 1);
  for (int i = 0; i < kDiceSize; i++, dice = dice * 1664525u + 1013904223u) ram[kDice + i] ^= (uint8_t)(dice >> 24);
  s.before = Word(kAlignment);
  const uint16_t sp = (uint16_t)Word(kTaskStack);
  if (s.matter.subject == kSubject_Question) {
    const uint32_t at = MilRelease_First((uint32_t)(ram[kTaskBank] << 16 | Word(kTaskAddress)));
    MilMachine_Reset(s.machine, at, sp);
    cpu->mf = ram[kTaskFlags] >> 5 & 1, cpu->xf = ram[kTaskFlags] >> 4 & 1, cpu->db = ram[kTaskData];
    Answer(at, r->answer);
  } else {
    const int first = Word(kLeader), second = Word(kSecond);
    const int target = r->answer ? second : first, other = r->answer ? first : second;
    if (!CanInitiateTalk(ram) || !GroupAlive(ram, target)) {
      r->over = true, r->end = kMilTalk_Nothing;
      return;
    }
    ram[0xD6] = (uint8_t)r->answer, ram[0xD7] = 0;
    ram[sp] = kBack >> 16, ram[sp - 1] = (uint8_t)((kBack - 1) >> 8), ram[sp - 2] = (uint8_t)(kBack - 1);
    MilMachine_Reset(s.machine, kTalk, (uint16_t)(sp - 3));
    cpu->a = (uint16_t)target, cpu->x = (uint16_t)(other & 0x8000 ? target : other);
  }
  Press();
}

static void Count(void) {
  const Run *r = &s.run;
  if (r->lost) return;
  const int moved = Moved(), a = r->answer;
  if (!s.counted_throw) {
    s.counted_throw = true;
    if (!s.found.sum[a].throws++) s.found.sum[a].now = r->first, s.found.sum[a].least = s.found.sum[a].most = moved;
    else if (r->first != s.found.sum[a].now) s.found.varies[a] = true;
    s.found.sum[a].next[r->asked ? kMilTalk_AsksOn : r->end]++;
  }
  if (MilMachine_Ram(s.machine)[kLocked] & 1 && !(s.matter.ram[kLocked] & 1)) s.found.locks[a] = true;
  if (moved < s.found.sum[a].least) s.found.sum[a].least = moved;
  if (moved > s.found.sum[a].most) s.found.sum[a].most = moved;
  if (r->end == kMilTalk_Joins || r->end == kMilTalk_Obeys) /* so it is for all plans that begin with these answers */
    for (int i = r->plan; i < kPlans; i += 1 << kAnswerBits * r->asked) s.found.sum[a].joins[i]++;
  if (r->rolled) s.found.luck[a] = true;
}

/* The next way through: other answers to the last questions that came up, then other luck, then the other answer. */
static bool Next(void) {
  Run *r = &s.run;
  for (int i = r->asked - 1; i >= 0; i--) {
    const int at = kAnswerBits * i, next = (r->plan >> at & (kAnswers - 1)) + 1;
    if (next >= r->ways[i]) continue;
    r->plan = (r->plan & ((1 << at) - 1)) | next << at;
    return true;
  }
  r->plan = 0;
  r->luck++;
  if (s.found.luck[r->answer] && r->luck < (!s.matter.talk || r->spent > kEnough ? kFewThrows : kThrows)) return true;
  s.found.known[r->answer] = s.found.sum[r->answer].throws != 0;
  r->luck = r->spent = 0;
  if (s.matter.subject == kSubject_Demon) {
    if (r->answer == 0 && !( (s.matter.ram[kSecond] | s.matter.ram[kSecond + 1] << 8) & 0x8000 )) {
      r->answer = 1;
      return true;
    }
    return false;
  }
  if (s.matter.subject != kSubject_Question) return false;
  memcpy(MilMachine_Ram(s.machine), s.matter.ram, kMilMemory);
  return ++r->answer < Ways(MilRelease_First((uint32_t)(s.matter.ram[kTaskBank] << 16 | Word(kTaskAddress))));
}

static int Work(void *unused) {
  (void)unused;
  for (;;) {
    SDL_LockMutex(s_shared.lock);
    while (s_shared.matter.number == s.matter.number || !s_shared.matter.subject) SDL_CondWait(s_shared.news, s_shared.lock);
    s.matter = s_shared.matter;
    SDL_UnlockMutex(s_shared.lock);
    memset(&s.run, 0, sizeof(s.run)), memset(&s.found, 0, sizeof(s.found));
    Start();
    for (bool more = true; more && atomic_load(&s_shared.number) == s.matter.number;) {
      MilMachine_Run(s.machine, kChunk);
      s.run.work += kChunk, s.run.spent += kChunk;
      if (!s.run.over && s.run.work > kMostWork) s.run.lost = s.run.over = true;
      if (!s.run.over) continue;
      Count();
      more = Next();
      if (more) Start();
      SDL_LockMutex(s_shared.lock);
      if (s_shared.matter.number == s.matter.number) s_shared.found = s.found;
      SDL_UnlockMutex(s_shared.lock);
    }
  }
  return 0;
}

static Subject s_subject_before;
static uint32_t s_key_before;

static bool Ready(void) {
  static bool tried, ready;
  if (tried) return ready;
  tried = true;
  s.machine = MilMachine_NewBackground(Meet), s_shared.lock = SDL_CreateMutex(), s_shared.news = SDL_CreateCond();
  SDL_Thread *thread = s.machine && s_shared.lock && s_shared.news ? SDL_CreateThread(Work, "foresight", NULL) : NULL;
  if (thread) SDL_DetachThread(thread);
  return ready = thread != NULL;
}

static Subject Asked(uint32_t *key) {
  const MilWait wait = MilGameState_Wait();
  const uint8_t *g = g_ram;
  const bool talk = g[kTalking] & 1, fighting = g[kFighting] & 1;
  const bool asks = wait == kMilWait_YesNo || (wait == kMilWait_Menu && (g[kListKind] | g[kListKind + 1] << 8) == kWords);
  if (asks && (talk ? g_mil_config.talk_hints > 1 : !fighting && g_mil_config.alignment_hints > 1)) {
    const int stack = g[kTaskStack] | g[kTaskStack + 1] << 8;
    *key = (uint32_t)(g[0x90] | g[0x91] << 8 | g[0x92] << 16) ^ (uint32_t)stack << 8;
    return kSubject_Question;
  }
  if (MilGameState_WaitsAt() == 0x00AE6D && fighting && g_mil_config.talk_hints) {
    uint32_t h = (uint32_t)(g[kLeader] | g[kLeader + 1] << 8 | g[kSecond] << 16 | (uint32_t)g[kSecond + 1] << 24);
    h ^= (uint32_t)g[kMoon] ^ (uint32_t)g[kStoryFlags] << 8 ^ (uint32_t)(g[kBattleFlags] | g[kBattleFlags + 1] << 8) << 16;
    h ^= (uint32_t)(g[kHeroState] | g[kHeroState + 1] << 8) ^ (uint32_t)g[kHeroLevel] << 16;
    h ^= (uint32_t)GroupAlive(g, g[kLeader] | g[kLeader + 1] << 8) << 24;
    h ^= (uint32_t)GroupAlive(g, g[kSecond] | g[kSecond + 1] << 8) << 25;
    *key = h;
    return kSubject_Demon;
  }
  return kSubject_None;
}

/* Ensures one free COMP slot on the copy without pushing $0350 past 2 (12 slots), where $2A:B49E would scan enemy RAM
 * at $1540, and without hiding a duplicate of the demon being talked to. */
static void MakeFreeSlot(uint8_t *ram) {
  enum { kFirstDemon = 2, kMaxDemons = 14, kTalker = 0x0573 };
  const int room = ram[kMoreRoom] | ram[kMoreRoom + 1] << 8;
  if (room < 2) {
    const int base = 8 + 3 * (room < 0 ? 0 : room);
    for (int i = 0; i < 3 && base + i < kMaxDemons; i++) ram[kRecords + (base + i) * kRecordSize + 1] = 0;
    ram[kMoreRoom] = (uint8_t)((room < 0 ? 0 : room) + 1), ram[kMoreRoom + 1] = 0;
    return;
  }
  ram[kMoreRoom] = 2, ram[kMoreRoom + 1] = 0;
  for (int i = kFirstDemon; i < kMaxDemons; i++)
    if (!(ram[kRecords + i * kRecordSize + 1] & 0x80)) return;
  const int g1 = ram[kLeader] | ram[kLeader + 1] << 8, g2 = ram[kSecond] | ram[kSecond + 1] << 8;
  const int talker = ram[kTalker] | ram[kTalker + 1] << 8;
  for (int i = kMaxDemons - 1; i >= kFirstDemon; i--) {
    const int at = kRecords + i * kRecordSize, kind = ram[at + 4] | ram[at + 5] << 8;
    if (kind != g1 && kind != g2 && kind != talker) {
      ram[at + 1] = 0;
      return;
    }
  }
}

void MilForesight_Forget(void) {
  s_subject_before = kSubject_None;
  s_key_before = 0;
  if (!s_shared.lock) return;
  SDL_LockMutex(s_shared.lock);
  s_shared.matter.number++;
  s_shared.matter.subject = kSubject_None;
  memset(&s_shared.found, 0, sizeof(s_shared.found));
  atomic_store(&s_shared.number, s_shared.matter.number);
  SDL_UnlockMutex(s_shared.lock);
}

void MilForesight_Update(void) {
  uint32_t key = 0;
  const Subject subject = Asked(&key);
  if (subject == s_subject_before && (!subject || key == s_key_before)) return;
  s_subject_before = subject, s_key_before = key;
  if (!Ready()) return;
  SDL_LockMutex(s_shared.lock);
  Matter *m = &s_shared.matter;
  m->number++, m->subject = subject, m->talk = subject == kSubject_Demon || g_ram[kTalking] & 1;
  memcpy(m->ram, g_ram, sizeof(m->ram));
  /* With no free place the game asks for somebody to part with, then goes on as ever: the talk is what counts here. */
  MakeFreeSlot(m->ram);
  memset(&s_shared.found, 0, sizeof(s_shared.found));
  atomic_store(&s_shared.number, m->number);
  SDL_CondSignal(s_shared.news);
  SDL_UnlockMutex(s_shared.lock);
}

static bool Tell(Subject subject, int answer, MilProspect *out) {
  if (!s_shared.lock || answer < 0 || answer >= kAnswers) return false;
  SDL_LockMutex(s_shared.lock);
  const Findings f = s_shared.found;
  const Subject about = s_shared.matter.subject;
  const bool talk = s_shared.matter.talk;
  SDL_UnlockMutex(s_shared.lock);
  if (about != subject || !f.known[answer]) return false;
  const int throws = f.sum[answer].throws;
  *out = (MilProspect){.now = f.sum[answer].now, .least = f.sum[answer].least, .most = f.sum[answer].most,
                       .certain = !f.varies[answer], .locks = f.locks[answer], .talk = talk};
  for (int i = 0; i < kMilTalk_Kinds; i++) out->next[i] = 100 * f.sum[answer].next[i] / throws;
  for (int i = 0; i < kPlans; i++) {
    int share = 100 * f.sum[answer].joins[i] / throws;
    if (share > 100) share = 100;
    if (share > out->joins) out->joins = share;
  }
  return true;
}

bool MilForesight_Answer(int answer, MilProspect *out) { return Tell(kSubject_Question, answer, out); }

bool MilForesight_TalkDemon(int demon, MilProspect *out) {
  const int first = g_ram[kLeader] | g_ram[kLeader + 1] << 8, second = g_ram[kSecond] | g_ram[kSecond + 1] << 8;
  if (demon == first) return Tell(kSubject_Demon, 0, out);
  if (demon == second) return Tell(kSubject_Demon, 1, out);
  return false;
}

bool MilForesight_Talk(MilProspect *out) {
  const int first = g_ram[kLeader] | g_ram[kLeader + 1] << 8;
  return GroupAlive(g_ram, first) ? Tell(kSubject_Demon, 0, out) : Tell(kSubject_Demon, 1, out);
}
