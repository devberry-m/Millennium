#include "patches/demon_memory.h"

#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/demons.h"
#include "mod_hook.h"
#include "patches/game_state.h"
#include "patches/run.h"
#include "patches/world_memory.h"
#include "rom/release.h"
#include "ui/achievements.h"

/* A save file is 0x1000 bytes. The sum over it leaves out the first 0x100, of which the game uses a mark, whether it
 * was the last to be saved, and the sum itself. */
enum { kFree = 0x0040, kFile = 0x080A /* where the file being saved or loaded begins */ };
/* The two groups of enemies. */
enum { kFirstGroup = 0x079F, kSecondGroup = 0x07A1 };

typedef struct Memory { char mark[4]; uint8_t known[(kMilDemonsAndBosses + 7) / 8]; } Memory;
_Static_assert(kFree + sizeof(Memory) < 0xFF, "the record fits before the sum");

static const Memory kEmpty = {.mark = {'M', 'I', 'L', 1}};
static Memory s_memory = {.mark = {'M', 'I', 'L', 1}};

bool MilMemory_Known(int demon) {
  return demon >= 0 && demon < kMilDemonsAndBosses && s_memory.known[demon / 8] >> demon % 8 & 1;
}

static void Note(int demon) { if (MilDemon_Exists(demon)) s_memory.known[demon / 8] |= (uint8_t)(1 << demon % 8); }

/* Anything else than a record of ours counts as an empty one. */
static void Take(const void *from) {
  if (from && !memcmp(from, kEmpty.mark, sizeof(kEmpty.mark))) memcpy(&s_memory, from, sizeof(s_memory));
  else s_memory = kEmpty;
}

void MilMemory_Update(void) {
  MilGameState state;
  int stock[kMilStock];
  if (MilGameState_IsNone()) s_memory = kEmpty;
  MilGameState_Read(&state);
  if (!state.in_game) return;
  for (int i = MilDemon_Stock(stock) - 1; i >= 0; i--) Note(stock[i]);
}

/* ---- Where the game does these things ---- */

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

/* $3B:B6ED and $3B:B745 for the first group, $3B:B80E for the second: all of it was beaten, and the game looks whether
 * to count that. */
uint32 MilHook_GroupBeaten(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  Note(Word(MilRelease_First(pc24 & 0x7FFFFF) == 0x3BB80E ? kSecondGroup : kFirstGroup));
  return 0;
}

static uint8_t *File(void) {
  enum { kSize = 0x1000 };
  const int at = Word(kFile);
  return g_sram && at + kSize <= g_sram_size ? g_sram + at : NULL;
}

static bool UsesExtraSave(const uint8_t *file) {
  const MilRuntimeConfig *c = &g_mil_config;
  if (file && !memcmp(file + kFree, kEmpty.mark, sizeof(kEmpty.mark))) return true;
  return c->remaster || c->area_map || c->compendium || c->enemy_info || c->talk_hints || c->damage_forecast ||
         c->fusion_results || memcmp(&s_memory, &kEmpty, sizeof(s_memory)) != 0;
}

/* $2A:956A, when all of a save file has been written, and $2A:9600, when all of one has been read. */
uint32 MilHook_Saved(CpuState *cpu, uint32 pc24) {
  (void)cpu, (void)pc24;
  uint8_t *file = File();
  MilRun_Save(file);
  if (!file || !UsesExtraSave(file)) return 0;
  memcpy(file + kFree, &s_memory, sizeof(s_memory));
  MilWorldMemory_Save(file);
  return 0;
}

uint32 MilHook_Loaded(CpuState *cpu, uint32 pc24) {
  (void)cpu, (void)pc24;
  const uint8_t *file = File();
  MilGameState_FileRead();
  Take(file ? file + kFree : NULL);
  MilWorldMemory_Load(file);
  MilRun_Load(file);
  MilAchievements_SaveLoaded();
  return 0;
}

/* ---- Save states ---- */

const void *MilMemory_State(size_t *size) {
  *size = sizeof(s_memory);
  return &s_memory;
}

void MilMemory_Loaded(const void *data, size_t size) { Take(size == sizeof(s_memory) ? data : NULL); }
