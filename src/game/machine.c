#include "game/machine.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "patches/bugfixes.h"
#include "patches/difficulty.h"
#include "rom/release.h"
#include "snes/interp816.h"

Interp816 *machine816_init(void *mem, Interp816ReadHandler read, Interp816WriteHandler write);
void machine816_reset(Interp816 *cpu);
int machine816_runOpcode(Interp816 *cpu);

Interp816 *foresight816_init(void *mem, Interp816ReadHandler read, Interp816WriteHandler write);
void foresight816_reset(Interp816 *cpu);
int foresight816_runOpcode(Interp816 *cpu);

typedef struct CpuOps {
  Interp816 *(*init)(void *mem, Interp816ReadHandler read, Interp816WriteHandler write);
  void (*reset)(Interp816 *cpu);
  int (*step)(Interp816 *cpu);
} CpuOps;

static const CpuOps kMainOps = {machine816_init, machine816_reset, machine816_runOpcode};
static const CpuOps kBackgroundOps = {foresight816_init, foresight816_reset, foresight816_runOpcode};

struct MilMachine {
  uint8_t ram[kMilMemory];
  const uint8_t *rom;
  const CpuOps *ops;
  struct Interp816 *cpu;
  MilMeet meet;
  const MilFix *more;                                                  /* besides those that are in force */
  int more_count;
  struct { uint8_t factor; uint16_t whole, quotient, product; } math; /* the console's multiplier and divider */
  struct { uint8_t last; int16_t a; int8_t b; } picture;              /* the picture chip multiplies as well, with signs */
  uint8_t sound[4];                                                   /* the sound chip says back what it is told */
  uint8_t bus;                                                        /* the last byte read, which stays where nothing answers */
  MilStretch stretch;                                                 /* of the ROM, where it runs */
};

static uint8_t *Ram(MilMachine *m, uint32_t at) {
  const uint32_t bank = at >> 16, address = at & 0xFFFF;
  if (bank == 0x7E || bank == 0x7F) return &m->ram[at & 0x1FFFF];
  return (bank & 0x7F) < 0x40 && address < 0x2000 ? &m->ram[address] : NULL;
}

static uint8_t Answer(MilMachine *m, uint32_t at) {
  const uint8_t *ram = Ram(m, at);
  if (ram) return *ram;
  if (at & 0x8000) return m->rom[(at >> 16 & 0x3F) << 15 | (at & 0x7FFF)];
  const uint32_t product = (uint32_t)(m->picture.a * m->picture.b);
  switch (at & 0xFFFF) {
    case 0x2134: return (uint8_t)product;
    case 0x2135: return (uint8_t)(product >> 8);
    case 0x2136: return (uint8_t)(product >> 16);
    case 0x2140: case 0x2141: case 0x2142: case 0x2143: return m->sound[at & 3];
    case 0x4214: return (uint8_t)m->math.quotient;
    case 0x4215: return (uint8_t)(m->math.quotient >> 8);
    case 0x4216: return (uint8_t)m->math.product;
    case 0x4217: return (uint8_t)(m->math.product >> 8);
    default: return m->bus;
  }
}

static uint8_t Read(void *mem, uint32_t at) {
  MilMachine *m = mem;
  return m->bus = Answer(m, at);
}

static void Write(void *mem, uint32_t at, uint8_t value) {
  MilMachine *m = mem;
  uint8_t *ram = Ram(m, at);
  if (ram) {
    *ram = value;
    return;
  }
  switch (at & 0xFFFF) {
    case 0x211B: m->picture.a = (int16_t)(value << 8 | m->picture.last), m->picture.last = value; break;
    case 0x211C: m->picture.b = (int8_t)value, m->picture.last = value; break;
    case 0x2140: case 0x2141: case 0x2142: case 0x2143: m->sound[at & 3] = value; break;
    case 0x4202: m->math.factor = value; break;
    case 0x4203: m->math.product = (uint16_t)(m->math.factor * value); break;
    case 0x4204: m->math.whole = (uint16_t)((m->math.whole & 0xFF00) | value); break;
    case 0x4205: m->math.whole = (uint16_t)((m->math.whole & 0x00FF) | value << 8); break;
    case 0x4206:
      m->math.quotient = value ? m->math.whole / value : 0xFFFF;
      m->math.product = value ? m->math.whole % value : m->math.whole;
      break;
    default: break;
  }
}

/* A copy, which is still there when the game's is taken away at the end. */
static const uint8_t *Rom(void) {
  enum { kBank = 0x8000, kBanks = 0x40 };
  static uint8_t rom[kBanks * kBank];
  static atomic_bool filled;
  if (!atomic_load_explicit(&filled, memory_order_acquire)) {
    for (uint32_t i = 0; i < kBanks; i++) memcpy(rom + i * kBank, RomPtr(i << 16 | kBank), kBank);
    atomic_store_explicit(&filled, true, memory_order_release);
  }
  return rom;
}

static MilMachine *NewWithOps(MilMeet meet, const CpuOps *ops) {
  MilMachine *m = calloc(1, sizeof(*m));
  if (!m) return NULL;
  m->meet = meet;
  m->rom = Rom();
  m->ops = ops;
  m->cpu = ops->init(m, Read, Write);
  if (!m->cpu) {
    free(m);
    return NULL;
  }
  m->cpu->brkHookEnabled = false;
  return m;
}

MilMachine *MilMachine_New(MilMeet meet) { return NewWithOps(meet, &kMainOps); }
MilMachine *MilMachine_NewBackground(MilMeet meet) { return NewWithOps(meet, &kBackgroundOps); }

void MilMachine_AlsoFix(MilMachine *m, const MilFix *more, int count) { m->more = more, m->more_count = count; }
uint8_t *MilMachine_Ram(MilMachine *m) { return m->ram; }
struct Interp816 *MilMachine_Cpu(MilMachine *m) { return m->cpu; }

uint32_t MilMachine_Here(MilMachine *m) { return (uint32_t)m->cpu->k << 16 | m->cpu->pc; }

void MilMachine_Reset(MilMachine *m, uint32_t at, uint16_t sp) {
  struct Interp816 *cpu = m->cpu;
  m->ops->reset(cpu);
  cpu->e = cpu->mf = cpu->xf = cpu->d = cpu->i = cpu->waiting = cpu->stopped = false;
  cpu->a = cpu->x = cpu->y = cpu->dp = 0, cpu->sp = sp;
  cpu->db = cpu->k = (uint8_t)(at >> 16), cpu->pc = (uint16_t)MilRelease_At(at);
}

/* The game as the player has it: with its faults put right, unless they are to be kept. */
static void Fix(MilMachine *m, const MilFix *fix) {
  struct Interp816 *cpu = m->cpu;
  CpuState c = {.A = cpu->a, .X = cpu->x, .Y = cpu->y, .S = cpu->sp, .D = cpu->dp, .DB = cpu->db, .PB = cpu->k,
                .m_flag = cpu->mf, .x_flag = cpu->xf, .ram = m->ram};
  const uint32 to = fix->run(&c, fix->pc);
  cpu->a = c.A, cpu->x = c.X, cpu->y = c.Y;
  if (to) cpu->pc = (uint16_t)to;
}

/* Where it is, as an address of the first release. */
static uint32_t Place(MilMachine *m) {
  const uint32_t here = MilMachine_Here(m);
  if (!MilStretch_Holds(&m->stretch, here)) MilRelease_Stretch(here, &m->stretch);
  return MilStretch_First(&m->stretch, here);
}

bool MilMachine_Run(MilMachine *m, int most) {
  enum { kFixed = 0x3B }; /* the bank of the code for fights, where all are that change a result */
  enum { kSets = 3 };
  int count[kSets] = {0};
  /* A background machine only plays talks, where nobody strikes a blow, and the settings belong to the main thread. */
  const bool blows = !m->more && m->ops != &kBackgroundOps;
  const MilFix *set[kSets] = {MilBugfixes_InForce(&count[0]), blows ? MilDifficulty_InForce(&count[1]) : NULL, m->more};
  if (m->more) count[2] = m->more_count;
  uint8_t marked[0x1000] = {0}; /* a bit for each address of the upper half of the bank */
  for (int s = 0; s < kSets; s++)
    for (int k = 0; k < count[s]; k++)
      if (set[s][k].pc >> 16 == kFixed) marked[(set[s][k].pc & 0x7FFF) >> 3] |= (uint8_t)(1 << (set[s][k].pc & 7));
  for (int i = 0; i < most; i++) {
    const uint32_t at = Place(m);
    if (m->meet(m, at)) return true;
    if (m->cpu->k == kFixed && at & 0x8000 && marked[(at & 0x7FFF) >> 3] >> (at & 7) & 1)
      for (int s = 0; s < kSets; s++)
        for (int k = 0; k < count[s]; k++)
          if (set[s][k].pc == at) Fix(m, &set[s][k]);
    m->ops->step(m->cpu);
  }
  return false;
}

void MilMachine_Return(MilMachine *m) {
  struct Interp816 *cpu = m->cpu;
  const uint8_t *top = m->ram;
  cpu->pc = (uint16_t)((top[(cpu->sp + 1) & 0x1FFF] | top[(cpu->sp + 2) & 0x1FFF] << 8) + 1);
  cpu->k = top[(cpu->sp + 3) & 0x1FFF], cpu->sp = (uint16_t)(cpu->sp + 3);
}
