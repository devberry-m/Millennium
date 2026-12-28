#include "script/patch_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_runtime.h"
#include "rom_patch.h"
#include "rom/release.h"
#include "script/file.h"
#include "sha256.h"

enum { kStockSize = 0x200000, kBank = 0x8000, kLargestFile = 0x400000 };

typedef struct Patch {
  const char *resource, *whose, *found;
  uint8_t known[2][32];
} Patch;

static const Patch kPatches[kMilPatchCount] = {
  [kMilPatch_AeonGenesis] = {"aeon-genesis", "Aeon Genesis", "Aeon Genesis's translation, version 1.00", {
    /* smt2e.ips */
    {0xf5, 0x57, 0x00, 0xff, 0x07, 0x12, 0x4a, 0xc5, 0x96, 0x36, 0xee, 0x3e, 0x5f, 0x8b, 0x86, 0xdb,
     0x28, 0x0b, 0x75, 0x36, 0xb4, 0x82, 0xec, 0x0d, 0xf9, 0x96, 0x39, 0xc2, 0xc3, 0x62, 0x16, 0xc8}}},
  [kMilPatch_Irin] = {"a-friendly-irin", "A Friendly Irin", "A Friendly Irin's improvements to it, version 1.09", {
    /* smt2e_QoL.ips and smt2e_QoL-alt.ips */
    {0x4a, 0xa9, 0xca, 0xd5, 0x6f, 0xe6, 0xa5, 0xf7, 0x8c, 0xa4, 0x29, 0x50, 0x64, 0x96, 0x86, 0x0d,
     0x77, 0xf8, 0xe7, 0xe9, 0x87, 0x85, 0x97, 0xd8, 0xe7, 0x54, 0x92, 0x8f, 0x9a, 0x3d, 0xbb, 0xf4},
    {0xf1, 0x57, 0x50, 0x77, 0x29, 0x31, 0x06, 0xae, 0xce, 0xdb, 0x27, 0x7f, 0xb8, 0xce, 0xc9, 0xc9,
     0xa1, 0x59, 0x5f, 0x7b, 0xb3, 0x29, 0x00, 0xc6, 0x76, 0x65, 0x71, 0x59, 0x44, 0x5d, 0xdb, 0xd8}}},
};

bool MilPatch_Is(MilPatch which, const uint8_t *data, size_t size) {
  static const uint8_t kNone[32];
  uint8_t digest[32];
  sha256_compute(data, size, digest);
  for (int i = 0; i < 2; i++) {
    const uint8_t *known = kPatches[which].known[i];
    if (memcmp(known, kNone, sizeof(digest)) && !memcmp(known, digest, sizeof(digest))) return true;
  }
  return false;
}

static bool IsAeonGenesis(const uint8_t *data, size_t size) { return MilPatch_Is(kMilPatch_AeonGenesis, data, size); }
static bool IsIrin(const uint8_t *data, size_t size) { return MilPatch_Is(kMilPatch_Irin, data, size); }

uint8_t *MilPatch_Apply(const uint8_t *base, size_t base_size, const uint8_t *patch, size_t size) {
  uint8_t *image = NULL;
  size_t image_size = 0;
  if (snes_rom_patch_detect(patch, size) != kRomPatchFormat_Ips ||
      snes_rom_patch_apply(base, base_size, patch, size, kMilPatchImageSize, &image, &image_size) != kRomPatch_Ok)
    return NULL;
  if (image_size != kMilPatchImageSize) free(image), image = NULL;
  return image;
}

/* The file the player chose for it, on its own or in the zip it came in. */
static MilPlayerFile Find(MilPatch which) {
  const Patch *patch = &kPatches[which];
  char path[1024];
  if (!snes_mod_runtime_resource_path_c("millennium.scripts", "scripts", patch->resource, path, sizeof(path)))
    return (MilPlayerFile){0};
  MilPlayerFile file = MilPlayerFile_Read(path, kLargestFile);
  if (!file.data) {
    MilPlayerFile_Refuse(patch->whose, "not found");
    return file;
  }
  const bool rar = file.size > 4 && !memcmp(file.data, "Rar!", 4);
  if (!MilPatch_Is(which, file.data, file.size)) {
    const MilPlayerFile inside =
        MilPlayerFile_Unzip(&file, kLargestFile, which == kMilPatch_Irin ? IsIrin : IsAeonGenesis);
    free(file.data);
    file = inside;
  }
  if (!file.data) MilPlayerFile_Refuse(patch->whose, rar ? "unpack the RAR first" : "not the one needed");
  return file;
}

const uint8_t *MilPatch_Stock(void) {
  static uint8_t *stock;
  if (stock) return stock;
  stock = malloc(kStockSize);
  for (uint32_t bank = 0; stock && bank < kStockSize / kBank; bank++)
    memcpy(stock + bank * kBank, RomPtr(bank << 16 | 0x8000), kBank);
  return stock;
}

static uint8_t *At(uint8_t *image, uint32_t address) { return image + (address >> 16) * kBank + (address & 0x7FFF); }

/* The patches were made for the first release and leave out what they do not change. So they need everything where that
 * has it: each byte is brought to its old place, and so are the addresses in the two lists that are left in part. */
static uint8_t *AsFirst(const uint8_t *stock) {
  enum { kChoices = 0x00E341, kChoiceCount = 132, kMessages = 0x03B13B, kMessageTables = 7 };
  uint8_t *first = stock ? malloc(kStockSize) : NULL;
  if (!first) return NULL;
  for (uint32_t bank = 0; bank < kStockSize / kBank; bank++)
    for (uint32_t at = bank << 16 | 0x8000; at >> 16 == bank; at++) {
      const uint32_t here = MilRelease_At(at);
      *At(first, at) = here >> 16 == bank && here & 0x8000 ? stock[bank * kBank + (here & 0x7FFF)] : 0xFF;
    }
  for (uint32_t i = 0; i < kChoiceCount; i++) {
    uint8_t *to = At(first, kChoices + 2 * i);
    const uint32_t was = MilRelease_First((uint32_t)(to[0] | to[1] << 8));
    to[0] = (uint8_t)was, to[1] = (uint8_t)(was >> 8);
  }
  for (uint32_t i = 0; i < kMessageTables; i++) {
    uint8_t *to = At(first, kMessages + 3 * i);
    const uint32_t was = MilRelease_First((uint32_t)(to[0] | to[1] << 8 | to[2] << 16));
    to[0] = (uint8_t)was, to[1] = (uint8_t)(was >> 8);
  }
  return first;
}

static uint8_t *Load(MilPatch which) {
  const Patch *patch = &kPatches[which];
  MilPlayerFile file = Find(which);
  if (!file.data) return NULL;
  uint8_t *image = NULL;
  if (which == kMilPatch_Irin) { /* made for a ROM that has the other one in it */
    const uint8_t *before = MilPatch_Image(kMilPatch_AeonGenesis);
    if (!before) return free(file.data), MilPlayerFile_Refuse(patch->whose, "needs Aeon Genesis's too"), NULL;
    image = MilPatch_Apply(before, kMilPatchImageSize, file.data, file.size);
  } else {
    uint8_t *first = AsFirst(MilPatch_Stock());
    if (first) image = MilPatch_Apply(first, kStockSize, file.data, file.size);
    free(first);
  }
  free(file.data);
  if (image) fprintf(stderr, "[millennium] script found: %s\n", patch->found);
  else MilPlayerFile_Refuse(patch->whose, "could not be read");
  return image;
}

const uint8_t *MilPatch_Image(MilPatch which) {
  static bool loaded[kMilPatchCount];
  static uint8_t *image[kMilPatchCount];
  if (!loaded[which]) loaded[which] = true, image[which] = Load(which);
  return image[which];
}
