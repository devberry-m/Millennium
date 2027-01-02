#include "patches/gameplay.h"

#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "common_cpu_infra.h"
#include "mod_hook.h"
#include "mod_operand.h"
#include "game/foresight.h"
#include "patches/arm.h"
#include "patches/auto_walk.h"
#include "patches/demon_memory.h"
#include "patches/bugfixes.h"
#include "patches/difficulty.h"
#include "patches/world_memory.h"
#include "patches/game_state.h"
#include "patches/limits.h"
#include "patches/messages.h"
#include "patches/nuzlocke.h"
#include "patches/randomizer.h"
#include "patches/run.h"
#include "patches/tap.h"
#include "rom/release.h"
#include "ui/achievements.h"
#include "ui/script.h"
#include "snes/dma.h"
#include "snes/ppu.h"
#include "snes/snes.h"

void MilArm_Hooks(bool on, const uint32 *pcs, int count) {
  for (int i = 0; i < count; i++) {
    static bool warned;
    const uint32 pc = MilRelease_At(pcs[i]);
    if (snes_mod_hook_is_armed(pc) == on || snes_mod_hook_arm(pc, on) || warned) continue;
    warned = true;
    fprintf(stderr, "[millennium] the generated code predates this option's hooks; run tools/regen.sh\n");
  }
}

void MilArm_Operand(bool on, uint32 pc, uint16 value) {
  if (on) snes_mod_operand_set(MilRelease_At(pc), value);
  else snes_mod_operand_clear(MilRelease_At(pc));
}

/* WRAM offsets from $7E0000. */
enum {
  kMagnetiteSum = 0x00DA, /* sixteen times the tenths of Magnetite that the party's demons use in a step */
  kMotion = 0x00F2,       /* the part of a turn or step that is on, 0 if none */
  kChance = 0x0354,       /* of a random battle, in 256ths */
  kUpload = 0x0906,       /* the kind that the next vertical blank carries out: 0 none, 1 the DMA set up on channel 0 */
  kUploadTo = 0x0907,     /* in video memory */
};

enum { kBattlePause = 0x3B }; /* frames, less one, that a message stays in a battle */

static struct { int walk_last, stopped_since; } s_gp = {-1, 0}, s_gp_saved = {-1, 0};

void MilGameplay_Forget(void) { s_gp.walk_last = -1, s_gp.stopped_since = 0; }
void MilGameplay_SaveRollback(void) { s_gp_saved = s_gp; }
void MilGameplay_LoadRollback(void) { s_gp = s_gp_saved; }

/* $3B:BFCB, with a random byte in A. */
uint32 MilHook_Encounter(CpuState *cpu, uint32 pc24) {
  enum { kMeet = 0xBFD0, kNothing = 0xBF7E };
  return MilRelease_To(pc24, (cpu->A & 0xFF) * 100 < g_ram[kChance] * g_mil_config.encounter_rate ? kMeet : kNothing);
}

/* All squares with a Fiend share the script at $21:F386. It draws a number from 0 to 7, ends unless that is the phase of
 * the moon, and ends in 31 of 32 cases even then. The part from kWhich on chooses one of the five; it can end as well. */
enum { kScript = 0x90, kScriptBank = 0x92, kFiendBank = 0x21, kFirstChance = 0x21F38D, kWhich = 0x21F3DA, kNobody = 0x21F418 };

/* $03:C2D7, a step of a script that chance decides. */
uint32 MilHook_FiendChance(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  const uint32 which = MilRelease_At(kWhich);
  if ((uint32)(g_ram[kScriptBank] << 16 | g_ram[kScript] | g_ram[kScript + 1] << 8) != MilRelease_At(kFirstChance)) return 0;
  g_ram[kScript] = (uint8_t)which, g_ram[kScript + 1] = (uint8_t)(which >> 8);
  return MilRelease_To(pc24, 0xC2FA);
}

/* $03:C2F7, with the place in the script where chance leads in A. */
uint32 MilHook_FiendNobody(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  if (g_ram[kScriptBank] == kFiendBank && cpu->A == (uint16)MilRelease_At(kNobody))
    cpu->A = (uint16)MilRelease_At(kWhich); /* choose again */
  return 0;
}

/* $02:929E. Demons that cost nothing need no Magnetite in stock to stay healthy either. */
uint32 MilHook_MagnetiteFree(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  return g_mil_config.magnetite_use ? 0 : MilRelease_To(pc24, 0x9349);
}

/* $02:92BB, about to read the sum divided by ten. */
uint32 MilHook_MagnetiteCost(CpuState *cpu, uint32 pc24) {
  const int sum = g_ram[kMagnetiteSum] | g_ram[kMagnetiteSum + 1] << 8;
  cpu->A = (uint16)(sum * g_mil_config.magnetite_use / 1000);
  return MilRelease_To(pc24, 0x92BE);
}

/* Carries out the upload that waits, as the vertical blank would. */
static bool Upload(void) {
  const DmaChannel *c = &g_snes->dma->channel[0];
  if (!g_ram[kUpload]) return true;
  if (g_ram[kUpload] != 1 || c->mode != 1 || c->bAdr != 0x18 || c->aBank != 0x7E || c->fromB || !c->size ||
      c->aAdr + c->size > 0x10000 || g_ppu->vramIncrementOnHigh != true || g_ppu->vramIncrement != 1) return false;
  int to = g_ram[kUploadTo] | g_ram[kUploadTo + 1] << 8;
  for (int i = 0; i + 1 < c->size; i += 2, g_ppu->vramWriteCount++)
    g_ppu->vram[to++ & 0x7FFF] = (uint16_t)(g_ram[c->aAdr + i] | g_ram[c->aAdr + i + 1] << 8);
  g_ram[kUpload] = 0;
  return true;
}

/* $02:806C, asleep until the next frame. While a view turns, every other picture of it is left out. */
uint32 MilHook_WalkingFrame(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  if (!g_ram[kMotion] || s_gp.walk_last == snes_frame_counter || !Upload()) return 0;
  s_gp.walk_last = snes_frame_counter;
  return MilRelease_To(pc24, 0x806F);
}

/* $02:95B6. Four pictures of a step along a wall with openings are shown for two frames each, and take one to draw. */
uint32 MilHook_StepPause(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  return MilRelease_To(pc24, 0x95B9);
}

/* $00:AD9B and $00:ADB5. The screen fades in sixteen steps of a frame, with the level on the stack; every other one is
 * left out, as in the game's own quick fades at $00:ADC0, which nothing calls. Openings and endings, which call from
 * banks of their own, keep their time. PHA before PHP pushed one byte for 8-bit callers and two for 16-bit ones. */
uint32 MilHook_FadeStep(CpuState *cpu, uint32 pc24) {
  enum { kLevel = 1, kCallerFlags = 2, kFlagM = 0x20, kIn = 0x00AD9B, kStory = 0x1A, kStoryEnd = 0x1D };
  const int caller_bank = (g_ram[(cpu->S + kCallerFlags) & 0x1FFF] & kFlagM) ? 6 : 7;
  const int bank = g_ram[(cpu->S + caller_bank) & 0x1FFF] & 0x7F, level = g_ram[(cpu->S + kLevel) & 0x1FFF];
  const bool in = MilRelease_First(pc24 & 0x7FFFFF) == kIn;
  /* The last level of all is always shown: 15 on the way in, 0 on the way out. */
  if ((bank >= kStory && bank <= kStoryEnd) || (level & 1) == in) return 0;
  return MilRelease_To(pc24, in ? 0xAD9F : 0xADB9);
}

/* $3B:E806 waits for sixteen frames before it draws a demon. Nobody sees that while the screen is dark. */
uint32 MilHook_PicturePause(CpuState *cpu, uint32 pc24) {
  enum { kBrightness = 0x0943, kFrames = 0x07E0 };
  (void)cpu;
  if (g_ram[kBrightness]) return 0;
  g_ram[kFrames] = g_ram[kFrames + 1] = 0xFF; /* what the wait leaves there */
  return MilRelease_To(pc24, 0xE80A);
}

/* $03:B21E, a letter was drawn. The whole box is sent to the screen after each; once before the next command will do. */
uint32 MilHook_ShowLetter(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  return MilMessages_LetterFollows() ? MilRelease_To(pc24, 0xB22B) : 0;
}

/* $03:B227, about to wait as the message speed says. */
uint32 MilHook_LetterPause(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  return MilRelease_To(pc24, 0xB22B);
}

/* $03:B6F7. The text moves up in eight steps, counted down to 0 on the stack; a faster message speed shows every other one. */
uint32 MilHook_ScrollStep(CpuState *cpu, uint32 pc24) {
  const int left = g_ram[(cpu->S + 1) & 0x1FFF];
  MilMessages_Scrolled(8 - left);
  return g_mil_config.message_speed && left & 1 ? MilRelease_To(pc24, 0xB6FF) : 0;
}

/* $03:B6FB, another frame for each of them. */
uint32 MilHook_ScrollPause(CpuState *cpu, uint32 pc24) {
  (void)cpu;
  return MilRelease_To(pc24, 0xB6FF);
}

/* What is in the bag goes in the order of its numbers, which is by kind. A list of items, then one of how many. */
static void SortItems(void) {
  enum { kItems = 0x0440, kCounts = 0x0460, kSlots = 32, kNone = 0xFF };
  for (int i = 1; i < kSlots; i++)
    for (int k = i; k > 0 && g_ram[kItems + k] != kNone && g_ram[kItems + k - 1] > g_ram[kItems + k] &&
         g_ram[kItems + k - 1] != kNone; k--) {
      const uint8_t item = g_ram[kItems + k], count = g_ram[kCounts + k];
      g_ram[kItems + k] = g_ram[kItems + k - 1], g_ram[kCounts + k] = g_ram[kCounts + k - 1];
      g_ram[kItems + k - 1] = item, g_ram[kCounts + k - 1] = count;
    }
}

/* After "Take care that no demon takes over your body while you rest..." the game stops for good. */
static bool HasStopped(void) {
  enum { kGoodbye = 0x21BD, kReading = 150 };
  const MilSaying *saying;
  const int count = MilMessages_Now(&saying);
  s_gp.stopped_since = count && saying[count - 1].number == kGoodbye ? s_gp.stopped_since + 1 : 0;
  return s_gp.stopped_since > kReading;
}

void MilGameplay_BeforeFrame(void) {
  static MilRuntimeConfig applied;
  static bool started;
  const MilRuntimeConfig *c = &g_mil_config;
  const bool speculative = RtlSpeculativeFrame();
  MilGameState_Update();
  MilRun_Update();
  MilNuzlocke_Update();
  MilLimits_Update();
  MilRandomizer_Update();
  MilMessages_Update();
  MilMemory_Update();
  MilWorldMemory_Update();
  MilAchievements_Frame(); /* looks at what the last frame left, and at these records of it */
  MilRun_Store();
  if (!speculative) MilForesight_Update();
  if (c->sort_items && MilGameState_Idle()) SortItems();
  if (!speculative && c->title_after_save && HasStopped()) MilMessages_Forget(), RtlReset(1);
  static bool pressing; /* somebody else than the player may have a say in the buttons */
  const bool turns = c->english && MilScript_Now() != kMilScript_Own;
  if (pressing != (MilWalk_Active() || MilTap_Active() || turns)) pressing = !pressing, ARM(pressing, 0x008272);
  if (started && !memcmp(&applied, c, sizeof(applied))) return;
  started = true;
  applied = *c;
  ARM(true, 0x0483A3, 0x0483C2);
  ARM(true, 0x2A956A, 0x2A9600, 0x3BB6ED, 0x3BB745, 0x3BB80E);
  ARM(true, 0x03B081, 0x03B0C3, 0x03B0CF, 0x03B691, 0x03B6D0, 0x03B6F7);
  ARM(c->encounter_rate != 100, 0x3BBFCB);
  ARM(c->fiends, 0x03C2D7, 0x03C2F7);
  ARM(c->magnetite_use != 100, 0x02929E, 0x0292BB);
  ARM(c->fast_steps, 0x02806C, 0x0295B6);
  ARM(MilConfig_IsWide(), 0x00BF32, 0x00BE5C);
  MilBugfixes_Arm(c->bugfixes);
  MilDifficulty_Apply();
  MilLimits_Apply();
  ARM(c->message_speed != 0, 0x03B21E, 0x03B227, 0x03B6FB, 0x00AD9B, 0x00ADB5, 0x3BE806);
  MilArm_Operand(c->message_speed != 0, 0x04A4A2, 0);
  MilArm_Operand(c->message_speed != 0, 0x03E0B2, (uint16)(kBattlePause >> c->message_speed));
  MilArm_Operand(c->message_speed == 2, 0x03DA73, 0);
  MilArm_Operand(c->message_speed == 2, 0x2AC574, 0);
}
