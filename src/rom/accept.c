#include "rom/accept.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "crc32.h"
#include "host_main.h"
#include "rom/release.h"

#ifdef SNESRECOMP_SETUP_HOST
static const int g_mil_built_from = kMilNoRelease;
#else
extern const int g_mil_built_from; /* tools/releases.py writes it beside the generated code */
#endif

#define GAME "Shin Megami Tensei II (Japan)"
static const char *const kNames[kMilReleases] = {GAME, GAME " (Rev 1)", GAME " (Rev 2)"};

static bool Takes(int release) { return g_mil_built_from == kMilNoRelease || release == g_mil_built_from; }

static int ReleaseWith(const char *sha256) {
  for (int i = 0; sha256 && i < kMilReleases; i++)
    if (!strcmp(kMilRelease[i].sha256, sha256)) return i;
  return kMilNoRelease;
}

bool MilAccept_Digest(const char *sha256) {
  const int release = ReleaseWith(sha256);
  return release != kMilNoRelease && Takes(release);
}

static const char *OtherRom(void) {
  static char text[256];
  snprintf(text, sizeof(text), "This copy of Millennium was built from %s. For another version of the game, unpack the "
           "download into a new folder and set it up there.", kNames[g_mil_built_from]);
  return text;
}

void MilAccept_Tell(SnesDesktopHostGame *host) {
  static SnesRomRevision known[kMilReleases];
  const bool all = g_mil_built_from == kMilNoRelease;
  for (int i = 0; i < kMilReleases; i++) {
    const MilRelease *r = &kMilRelease[i];
    known[i] = (SnesRomRevision){.label = kNames[i], .sha256_hex = r->sha256, .sha1_hex = r->sha1, .crc32_hex = r->crc32,
                                 .note = Takes(i) ? NULL : OtherRom()};
  }
  const MilRelease *own = &kMilRelease[all ? 0 : g_mil_built_from];
  host->expected_sha256_hex = own->sha256, host->expected_crc32_hex = own->crc32;
  host->rom_revisions = known, host->num_rom_revisions = kMilReleases;
  host->rom_help = all ? "Rev 1 and Rev 2 of the Japanese cartridge work as well. Copies with a copier header (.smc) are fine; "
                         "translated or changed ones are not."
                       : "Copies with a copier header (.smc) are fine; translated or changed ones are not.";
}

void MilAccept_Loaded(const uint8_t *rom, size_t size) {
  enum { kCopierHeader = 512 };
  if (rom && size % 1024 == kCopierHeader) rom += kCopierHeader, size -= kCopierHeader;
  int release = MilRelease_Of(rom, size);
  char crc[9] = "";
  if (rom) snprintf(crc, sizeof(crc), "%08x", (unsigned)crc32_compute(rom, size));
  /* A changed ROM only gets here from the command line, with a warning. */
  if (release != kMilNoRelease && !Takes(release) && !strcmp(crc, kMilRelease[release].crc32)) Die(OtherRom());
  if (g_mil_built_from != kMilNoRelease) release = g_mil_built_from;
  MilRelease_Set(release);
}
