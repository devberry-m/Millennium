#include "ui/sandbox.h"

#include <stdio.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "config/runtime_config.h"
#include "desktop/host_main.h"
#include "desktop/presentation_history.h"
#include "game/sandbox_save.h"
#include "patches/game_state.h"
#include "patches/gameplay.h"

static bool s_on;

bool MilSandbox_Exists(void) { return true; }
bool MilSandbox_IsOn(void) { return s_on; }

/* What the host's Reset key does; the cartridge's save memory is kept. */
static void Reset(void) {
  RtlReset(1);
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

static void Load(const char *root) {
  RtlSetSaveRoot(root);
  RtlEnsureSaveDir();
  memset(g_sram, 0, (size_t)g_sram_size);
  RtlReadSram();
}

static bool Fits(void) { return g_sram && g_sram_size >= kMilSandboxSaveSize; }

bool MilSandbox_Enter(void) {
  if (s_on || !Fits()) return false;
  if (!RtlTryWriteSram()) {
    fprintf(stderr, "[millennium] the game's save could not be written, so the Demo Sandbox stays closed\n");
    return false;
  }
  s_on = true;
  MilConfig_Hold(true);
  Load("saves/sandbox");
  if (FirstFileIsEmpty()) memcpy(g_sram, kMilSandboxSave, kMilSandboxSaveSize);
  Reset();
  GoOnFromFirstFile();
  return true;
}

void MilSandbox_StartOver(void) {
  if (!s_on) return;
  memcpy(g_sram, kMilSandboxSave, kMilSandboxSaveSize);
  Reset();
  GoOnFromFirstFile();
}

bool MilSandbox_Leave(bool anyway) {
  if (!s_on) return true;
  if (!RtlTryWriteSram()) {
    fprintf(stderr, "[millennium] the Demo Sandbox's save could not be written%s\n", anyway ? "; left without it" : "");
    if (!anyway) return false;
  }
  s_on = false;
  Load("saves");
  MilConfig_Hold(false);
  Reset();
  return true;
}
