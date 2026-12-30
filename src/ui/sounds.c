#include "ui/sounds.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "mod_audio.h"
#include "snes/apu.h"
#include "snes/dsp.h"
#include "snes/spc.h"

enum { kRate = 32040, kBoth = 2 };

static const uint8_t kNumbers[kMilSoundCount] = {0, 1, 3, 2}; /* as the game calls them */
static SNESModAudioClip s_clips[kMilSoundCount];
static MilSound s_wanted;

/* ---- The chip ---- */

static int Word(const uint8_t *p) { return p[0] | p[1] << 8; }

/* The game first gives the chip a small loader, block by block, and then has it take its program and the instruments,
 * which are a list of blocks as well. Here all of it is put in place at once. */
static bool Loader(Apu *chip) {
  enum { kBlocks = 0x3D8000, kMost = 16 };
  const uint8_t *from = RomPtr(kBlocks);
  for (int i = 0; from && i < kMost; i++) {
    const int size = Word(from), to = Word(from + 2);
    if (!size) {
      chip->spc->pc = (uint16_t)to;
      return i > 0;
    }
    if (to + size > (int)sizeof(chip->ram)) return false;
    memcpy(chip->ram + to, from + 4, (size_t)size);
    from += 4 + size;
  }
  return false;
}

static bool Program(Apu *chip) {
  enum { kReadsTable = 0x3C80DD, kLongLoad = 0xBF, kBank = 0x3C0000, kMost = 16, kSize = 0x7FFF, kStart = 0x0405 };
  /* This instruction is at the same place in all releases, but the table that it reads is not. */
  const uint8_t *code = RomPtr(kReadsTable);
  if (!code || code[0] != kLongLoad || code[3] != kBank >> 16) return false;
  const uint8_t *list = RomPtr(kBank | Word(RomPtr(kBank | Word(code + 1)))); /* its first entry */
  int i = 0;
  for (; i < kMost && Word(list); i++, list += 3) {
    const uint8_t *block = RomPtr((uint32_t)(list[2] << 16 | Word(list)));
    const int size = Word(block) & kSize, to = Word(block + 2);
    if (to + size > (int)sizeof(chip->ram)) return false;
    memcpy(chip->ram + to, block + 4, (size_t)size);
  }
  chip->spc->pc = kStart; /* the part of the loader that starts the program */
  return i > 0 && i < kMost;
}

/* ---- Making them ---- */

static struct {
  Apu *chip;
  int16_t *samples;
  int count, first, end; /* so far, and from where to where it can be heard */
  MilSound now;
  bool program;          /* is in place, not only the loader */
  bool asked;            /* the chip for this sound */
  int slices;
  bool over;
} s_work;

static void Finish(void) {
  if (s_work.chip) apu_free(s_work.chip);
  free(s_work.samples);
  s_work.chip = NULL, s_work.samples = NULL;
  s_work.over = true;
}

static bool Begin(void) {
  enum { kLongest = kRate / 2 };
  s_work.chip = apu_init();
  s_work.samples = malloc((size_t)kLongest * kBoth * sizeof(*s_work.samples));
  if (!s_work.chip || !s_work.samples) return false;
  apu_reset(s_work.chip);
  s_work.chip->outPorts[1] = 0xFF; /* the program clears it when it is ready */
  s_work.now = kMilSound_None + 1;
  return Loader(s_work.chip);
}

/* A little at a time, so that no picture comes late. */
static void Work(void) {
  enum { kSlice = 8192 /* cycles, 8 ms of sound */, kMostSlices = 500, kLongest = kRate / 2, kQuiet = 16,
         kPause = kRate / 20 };
  if (s_work.over || !g_rom) return;
  if ((!s_work.chip && !Begin()) || ++s_work.slices > kMostSlices) {
    Finish();
    return;
  }
  Apu *chip = s_work.chip;
  if (!s_work.program && !chip->outPorts[1]) {
    s_work.program = true;
    chip->outPorts[1] = 0xFF;
    if (!Program(chip)) {
      Finish();
      return;
    }
  }
  if (!s_work.asked && !chip->outPorts[1]) {
    s_work.asked = true;
    s_work.count = s_work.end = 0;
    apu_writePortNow(chip, 0, kNumbers[s_work.now]);
  }
  RtlApuLock(); /* what the framework counts is shared by all chips */
  apu_runCycles(chip, kSlice);
  int16_t *to = s_work.samples + s_work.count * kBoth;
  const int got = (int)dsp_getSamples(chip->dsp, to, kLongest - s_work.count);
  RtlApuUnlock();
  if (!s_work.asked) return;
  for (int i = 0; i < got; i++) {
    if (abs(to[i * kBoth]) <= kQuiet && abs(to[i * kBoth + 1]) <= kQuiet) continue;
    if (!s_work.end) s_work.first = s_work.count + i;
    s_work.end = s_work.count + i + 1;
  }
  s_work.count += got;
  if (s_work.count < kLongest && (!s_work.end || s_work.count - s_work.end < kPause)) return;
  if (s_work.end)
    s_clips[s_work.now] = snes_mod_audio_register_pcm_s16(s_work.samples + s_work.first * kBoth,
                                                          (uint32_t)(s_work.end - s_work.first), kRate, kBoth);
  s_work.asked = false;
  if (++s_work.now == kMilSoundCount) Finish();
}

/* ---- Playing them ---- */

void MilSounds_Play(MilSound sound) {
  if (sound > s_wanted) s_wanted = sound;
}

void MilSounds_Update(void) {
  static SNESModAudioVoice playing; /* one at a time, as in the game */
  const MilSound sound = s_wanted;
  s_wanted = kMilSound_None;
  Work();
  if (!sound || !g_mil_config.menu_sounds || !s_clips[sound]) return;
  snes_mod_audio_stop_voice(playing);
  playing = snes_mod_audio_play_voice(s_clips[sound], 100);
}
