#include "patches/state_tail.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "patches/demon_memory.h"
#include "patches/game_state.h"
#include "patches/messages.h"
#include "patches/run.h"
#include "patches/world_memory.h"
#include "rom/release.h"
#include "snes/saveload.h"

typedef struct Footer { uint32_t size; char mark[8]; } Footer; /* the size is that of everything, with the footer */
typedef struct Header { char tag[4]; uint32_t size; } Header;
static const char kMark[8] = "MILTAIL";
#define kReleaseTag "ROM1"

/* The release of the ROM, one byte. States from before there was a choice do not have it. */
static const void *Release_State(size_t *size) {
  static uint8_t number;
  number = (uint8_t)MilRelease_Number(), *size = 1;
  return &number;
}
static void Release_Loaded(const void *data, size_t size) { (void)data, (void)size; }

/* Change the tag when the layout changes. */
static const struct {
  char tag[5];
  const void *(*state)(size_t *size);
  void (*loaded)(const void *data, size_t size); /* NULL if the state has none */
} kParts[] = {
  {"SAY2", MilMessages_State, MilMessages_Loaded},
  {"KNOW", MilMemory_State, MilMemory_Loaded},
  {"SEEN", MilWorldMemory_State, MilWorldMemory_Loaded},
  {"RUN1", MilRun_State, MilRun_Loaded},
  {"FILE", MilGameState_State, MilGameState_Loaded},
  {kReleaseTag, Release_State, Release_Loaded},
};
enum { kPartCount = sizeof(kParts) / sizeof(*kParts) };

void MilStateTail_Save(SaveLoadInfo *sli) {
  Footer footer = {.size = sizeof(footer)};
  for (int i = 0; i < kPartCount; i++) {
    size_t size;
    const void *data = kParts[i].state(&size);
    Header header = {.size = (uint32_t)size};
    memcpy(header.tag, kParts[i].tag, sizeof(header.tag));
    sli->func(sli, &header, sizeof(header));
    sli->func(sli, (void *)data, size);
    footer.size += (uint32_t)(sizeof(header) + size);
  }
  memcpy(footer.mark, kMark, sizeof(kMark));
  sli->func(sli, &footer, sizeof(footer));
}

size_t MilStateTail_Size(const void *state, size_t size) {
  Footer footer;
  if (!state || size < sizeof(footer)) return 0;
  memcpy(&footer, (const uint8_t *)state + size - sizeof(footer), sizeof(footer));
  return !memcmp(footer.mark, kMark, sizeof(kMark)) && footer.size >= sizeof(footer) && footer.size < size ? footer.size : 0;
}

static const uint8_t *Find(const uint8_t *tail, size_t end, const char *tag, size_t *size) {
  Header header;
  for (size_t at = 0; end - at >= sizeof(header); at += sizeof(header) + header.size) {
    memcpy(&header, tail + at, sizeof(header));
    if (header.size > end - at - sizeof(header)) break;
    if (!memcmp(header.tag, tag, sizeof(header.tag))) return *size = header.size, tail + at + sizeof(header);
  }
  return *size = 0, NULL;
}

int MilStateTail_Release(const void *state, size_t size) {
  const size_t tail = MilStateTail_Size(state, size);
  size_t found = 0;
  const uint8_t *number = tail ? Find((const uint8_t *)state + size - tail, tail - sizeof(Footer), kReleaseTag, &found) : NULL;
  return found ? *number : 0;
}

void MilStateTail_Load(SaveLoadInfo *sli) {
  enum { kMost = 1 << 20 };
  const size_t size = RtlStateBytesRemaining(sli);
  uint8_t *tail = size > sizeof(Footer) && size < kMost ? malloc(size) : NULL;
  size_t end = 0;
  if (tail) {
    sli->func(sli, tail, size);
    Footer footer;
    memcpy(&footer, tail + size - sizeof(footer), sizeof(footer));
    if (footer.size == size && !memcmp(footer.mark, kMark, sizeof(kMark))) end = size - sizeof(footer);
  }
  for (int i = 0; i < kPartCount; i++) {
    size_t found = 0;
    const uint8_t *data = Find(tail, end, kParts[i].tag, &found);
    kParts[i].loaded(data, found);
  }
  free(tail);
}
