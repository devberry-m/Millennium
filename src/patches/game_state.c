#include "patches/game_state.h"

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "rom/release.h"

/* WRAM offsets from $7E0000. */
enum {
  kFacing = 0x00FB,
  kMapKind = 0x0304,      /* bit 7: on the map of a whole world */
  kMoney = 0x0305,        /* 32-bit */
  kMagnetite = 0x0309, kHeroAlignment = 0x104D,    /* 32-bit */
  kMoon = 0x030F,         /* phase in the high nibble, steps in the low */
  kHeroName = 0x0310,
  kMapX = 0x0418,
  kMapY = 0x0419,
  kOutX = 0x070A,         /* the half of the world is apart */
  kOutY = 0x070C,
  kOutEast = 0x0722,
  kOutSouth = 0x073A,
  kTaskBank = 0x1900,     /* resume address of each cooperative task */
  kTaskAddress = 0x190C,
};

static uint32_t Read32(int at) {
  return g_ram[at] | g_ram[at + 1] << 8 | g_ram[at + 2] << 16 | (uint32_t)g_ram[at + 3] << 24;
}

uint32_t MilGameState_WaitsAt(void) {
  return MilRelease_First((uint32_t)(g_ram[kTaskAddress] | g_ram[kTaskAddress + 1] << 8 | g_ram[kTaskBank] << 16));
}

MilWait MilGameState_Wait(void) {
  switch (MilGameState_WaitsAt()) {
    case 0x0280EA: case 0x01AF17: return kMilWait_Walking; /* inside, and outdoors */
    case 0x00CD9A: return kMilWait_Menu;
    case 0x03B69B: return kMilWait_Message;
    case 0x2AA39A: return kMilWait_Typing;
    case 0x03B8BC: return kMilWait_YesNo;
    case 0x2A93BE: case 0x2A9329: return kMilWait_Files;
    default: return kMilWait_Other;
  }
}

/* A step passes through other waits, so remember when the game last was at the first one. Counting guest frames gives
 * the same answer however often this is asked, and a loaded state starts afresh. */
static bool s_exploring;
static int s_last_walked;

/* A save file has been read, and the file screen is still fading out. */
static bool s_file_read;

void MilGameState_Forget(bool session_reset) {
  s_exploring = false;
  if (session_reset) s_file_read = false; /* a state brings its own */
}

void MilGameState_FileRead(void) { s_file_read = true; }

const void *MilGameState_State(size_t *size) {
  *size = sizeof(s_file_read);
  return &s_file_read;
}

void MilGameState_Loaded(const void *data, size_t size) {
  s_file_read = size == sizeof(s_file_read) && *(const uint8_t *)data;
}

static bool IsExploring(void) {
  enum { kStepFrames = 64 }; /* a step or turn is shorter than this */
  const int since = snes_frame_counter - s_last_walked;
  if (since < 0 || since > kStepFrames) s_exploring = false;
  switch (MilGameState_Wait()) {
    case kMilWait_Walking: s_exploring = true, s_last_walked = snes_frame_counter; break;
    case kMilWait_Other: break;
    default: s_exploring = false; break;
  }
  return s_exploring;
}

MilAlignment MilGameState_AlignmentOf(int value) {
  return value < 0x70 ? kMilAlignment_Law : value < 0x90 ? kMilAlignment_Neutral : kMilAlignment_Chaos;
}

/* Boot copies default names into $0310 before the logos, title and file list ($00:8F66). The game itself only begins
 * once $00:8FB2 (the file screen) returns into $00:8FB8..$00:905D, which stays at the top of the main task's stack. */
static bool IsInGame(void) {
  enum { kStackAt = 0x1914, kStackTop = 0x1F7D, kStackBase = 0x1F7F, kLoopStart = 0x008FB8, kLoopEnd = 0x00905E };
  const int sp = g_ram[kStackAt] | g_ram[kStackAt + 1] << 8;
  if (sp <= 0 || sp > kStackBase || g_ram[kHeroName] == 0x00 || g_ram[kHeroName] == 0xFF) return false;
  const uint32_t outer = sp < kStackTop
      ? MilRelease_First((uint32_t)(g_ram[kStackTop] | g_ram[kStackTop + 1] << 8 | g_ram[kStackTop + 2] << 16))
      : MilGameState_WaitsAt();
  return outer >= kLoopStart && outer <= kLoopEnd;
}

void MilGameState_Update(void) {
  if (IsInGame()) s_file_read = false;
}

bool MilGameState_IsNone(void) { return !s_file_read && !IsInGame(); }

void MilGameState_Read(MilGameState *s) {
  s->exploring = IsExploring();
  s->in_game = IsInGame();
  s->x = g_ram[kMapX];
  s->y = g_ram[kMapY];
  s->facing = g_ram[kFacing] & 3;
  s->outdoors = g_ram[kMapKind] >> 7;
  s->out_x = (g_ram[kOutX] + g_ram[kOutEast]) & 0xFF;
  s->out_y = ((g_ram[kOutY] ? g_ram[kOutY] - 1 : 0) | g_ram[kOutSouth]) & 0xFF;
  s->moon = g_ram[kMoon] >> 4;
  s->money = Read32(kMoney);
  s->magnetite = Read32(kMagnetite);
  s->alignment = g_ram[kHeroAlignment] | g_ram[kHeroAlignment + 1] << 8;
}

bool MilGameState_Idle(void) { return MilGameState_Wait() == kMilWait_Walking; }
