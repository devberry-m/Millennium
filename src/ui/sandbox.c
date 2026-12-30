#include "ui/sandbox.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "config.h"
#include "config/options.h"
#include "config/runtime_config.h"
#include "desktop/host_main.h"
#include "desktop/presentation_history.h"
#include "game/difficulty.h"
#include "game/sandbox_save.h"
#include "game_rtl.h"
#include "patches/game_state.h"
#include "patches/gameplay.h"
#include "patches/run.h"

extern void snes_rewind_clear(void);

/* The main game is suspended for the whole visit. Keep its exact image even if its
 * file becomes unreadable while the sandbox is open. */
static uint8_t *s_main;
static char s_main_root[RTL_SAVE_PATH_MAX];
static bool s_on;

bool MilSandbox_Exists(void) { return true; }
bool MilSandbox_IsOn(void) { return s_on; }

/* What the host's Reset key does; the cartridge's save memory is kept. */
static void Reset(void) {
  RtlReset(1);
  snes_rewind_clear();
  SnesPresentationHistoryClear();
  snesrecomp_desktop_request_clock_reset();
}

static bool FirstFileIsEmpty(void) {
  for (int i = 0; i < kMilSandboxSaveSize; i++)
    if (g_sram[i]) return false;
  return true;
}

/* The button that leads on from the pages before the game: "Load" and the first file. */
static uint32_t WayIn(int frame) {
  enum { kStart = 0x008, kLeft = 0x040, kRight = 0x080, kA = 0x100, kPress = 4, kEvery = 24,
         kChoosingTab = 0x2A93BE, kChoosingFile = 0x2A9329, kTitle = 0x3290BB, kTab = 0x0614, kLoad = 1, kFile = 0x0612 };
  if (frame % kEvery >= kPress) return 0;
  switch (MilGameState_WaitsAt()) {
    case kChoosingTab: return g_ram[kTab] < kLoad ? kRight : g_ram[kTab] > kLoad ? kLeft : kA;
    case kChoosingFile: return g_ram[kFile] ? kLeft : kA;
    case kTitle: return kStart;
    default: return frame / kEvery % 2 ? kA : kStart;
  }
}

/* Runs through the logos, the title and the page of the files without showing them, until the party can walk. If that
 * does not come about, the player is left where it got to. */
static void GoOnFromFirstFile(void) {
  enum { kMost = 60 * 60, kSettled = 60 };
  int settled = 0;
  RtlAudioSetFastForward(true);
  for (int frame = 0; frame < kMost && settled < kSettled; frame++) {
    MilGameState state;
    MilGameState_Read(&state);
    settled = state.in_game && MilGameState_Idle() ? settled + 1 : 0;
    MilGameplay_BeforeFrame();
    RtlRunFrame(state.in_game && MilGameState_Idle() ? 0 : WayIn(frame));
  }
  RtlAudioSetFastForward(false);
  snesrecomp_desktop_request_clock_reset();
}

static bool ReadSandbox(void) {
  char path[RTL_SAVE_PATH_MAX];
  RtlSetSaveRoot("saves/sandbox");
  RtlEnsureSaveDir();
  RtlSramFilePath(path, sizeof(path));
  if (!path[0]) return false;
  FILE *file = fopen(path, "rb");
  if (!file) {
    if (errno != ENOENT) return false;
    memset(g_sram, 0, (size_t)g_sram_size);
    return true;
  }
  const size_t size = fread(g_sram, 1, (size_t)g_sram_size, file);
  return fclose(file) == 0 && size == (size_t)g_sram_size;
}

static void RestoreMain(void) {
  RtlSetSaveRoot(*s_main_root ? s_main_root : "saves");
  memcpy(g_sram, s_main, (size_t)g_sram_size);
  free(s_main);
  s_main = NULL;
}

/* What there is to try. The language, the controls and what the player needs to see or hear stay. */
static void UseSandboxPreset(void) {
  const MilRuntimeConfig kept = g_mil_config;
  MilPreset_Use(kMilPreset_Experimental);
  MilRuntimeConfig *c = &g_mil_config;
  c->english = kept.english, c->script = kept.script;
  c->pad_layout = kept.pad_layout, c->menu_sounds = kept.menu_sounds, c->second_screen = kept.second_screen;
  c->less_flashing = kept.less_flashing, c->readable_font = kept.readable_font, c->speech = kept.speech;
  c->difficulty = kMilDifficulty_Normal;
  c->damage_taken = c->damage_dealt = c->experience = c->money = 100;
  c->level_cap = c->battle_items = c->party_demons = c->nuzlocke = 0;
  c->randomizer = c->random_demons = c->seed = 0;
}

static bool Fits(void) { return g_sram && g_sram_size >= kMilSandboxSaveSize; }

bool MilSandbox_Enter(void) {
  if (s_on || !Fits()) return false;
  GameFinishSaving();
  MilRun_FlushStore();
  if (g_config.autosave && MilRun_IsOn()) RtlSaveLoad(kSaveLoad_Save, 0);
  if (!RtlTryWriteSram()) {
    fprintf(stderr, "[millennium] the game's save could not be written, so the Demo Sandbox stays closed\n");
    return false;
  }
  const char *root = RtlSaveRoot();
  snprintf(s_main_root, sizeof(s_main_root), "%s", root && *root ? root : "saves");
  s_main = malloc((size_t)g_sram_size);
  if (!s_main) return false;
  memcpy(s_main, g_sram, (size_t)g_sram_size);
  if (!ReadSandbox()) {
    fprintf(stderr, "[millennium] the Demo Sandbox's save could not be read, so it stays closed\n");
    RestoreMain();
    return false;
  }
  s_on = true;
  MilConfig_Hold(true);
  UseSandboxPreset();
  if (FirstFileIsEmpty()) memcpy(g_sram, kMilSandboxSave, kMilSandboxSaveSize);
  Reset();
  GoOnFromFirstFile();
  return true;
}

void MilSandbox_StartOver(void) {
  if (!s_on) return;
  GameFinishSaving();
  memcpy(g_sram, kMilSandboxSave, kMilSandboxSaveSize);
  Reset();
  GoOnFromFirstFile();
}

bool MilSandbox_Leave(bool anyway) {
  if (!s_on) return true;
  GameFinishSaving();
  MilRun_FlushStore();
  if (!RtlTryWriteSram()) {
    fprintf(stderr, "[millennium] the Demo Sandbox's save could not be written%s\n", anyway ? "; left without it" : "");
    if (!anyway) return false;
  }
  s_on = false;
  RestoreMain();
  MilConfig_Hold(false);
  Reset();
  return true;
}
