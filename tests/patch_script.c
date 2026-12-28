/* Runs the reader of the other English script outside of the game. tools/check_patch.py and tests/test_patch_script.py
 * build it.
 *
 *   patch_script count ROM PATCH [PATCH2]    how much of the game's script the patch has English for, or the second
 *                                            patch on top of it; then also in how many places the two differ
 *   patch_script made-up            a small game and patch of its own, with made-up words
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "rom/release.h"
#include "script/file.h"
#include "script/message.h"
#include "script/pages.h"
#include "script/patch_file.h"
#include "script/patch_text.h"

enum { kRomSize = 0x200000, kTables = 7 };
static uint8_t s_rom[kRomSize];
static const char *s_path, *s_second;

/* What the framework does in the game. */
uint8 *RomPtr(uint32_t address) { return &s_rom[((address >> 16 & 0x3F) * 0x8000 + (address & 0x7FFF)) % kRomSize]; }
int snes_mod_runtime_resource_path_c(const char *package, const char *feature, const char *resource, char *out,
                                     uint32_t size);
int snes_mod_runtime_resource_path_c(const char *package, const char *feature, const char *resource, char *out,
                                     uint32_t size) {
  (void)package, (void)feature;
  const char *path = strcmp(resource, "a-friendly-irin") ? s_path : s_second;
  return path && snprintf(out, size, "%s", path) < (int)size;
}

static int Pages(const char *text) {
  int pages = 1;
  for (; (text = strchr(text, '\f')) != NULL; text++) pages++;
  return pages;
}

/* Whether every page fits the box. */
static bool Fits(const char *text) {
  char page[kMilPageText];
  for (;; text++) {
    const int length = (int)strcspn(text, "\f");
    snprintf(page, sizeof(page), "%.*s", length, text);
    if (!MilPages_Fits(page)) return false;
    text += length;
    if (!*text) return true;
  }
}

/* ---- Counting ---- */

static int CountMessages(const uint8_t *image) {
  int all_messages = 0, all_found = 0, all_pieces = 0, all_missing = 0, all_long = 0;
  printf("%-8s%10s%10s%10s%10s%10s%10s%10s\n", "table", "messages", "found", "pieces", "missing", "silent", "paged",
         "too long");
  for (int table = 0; table < kTables; table++) {
    int messages = 0, found = 0, pieces = 0, missing = 0, silent = 0, paged = 0, too_long = 0;
    const MilMessage *m;
    for (int i = 0; (m = MilMessage_First(table << 12 | i)) != NULL; i++) {
      char *english[kMilMessagePieces];
      if (!m->pieces) continue; /* nothing to see */
      messages++, pieces += m->pieces;
      if (!MilPatchText_Message(image, m, english)) {
        missing += m->pieces;
        continue;
      }
      found++;
      for (int k = 0; k < m->pieces; k++) {
        if (!english[k]) missing++;
        else silent += !*english[k], paged += Pages(english[k]) > 1, too_long += !Fits(english[k]);
        free(english[k]);
      }
    }
    printf("%-8d%10d%10d%10d%10d%10d%10d%10d\n", table, messages, found, pieces, missing, silent, paged, too_long);
    all_messages += messages, all_found += found, all_pieces += pieces, all_missing += missing, all_long += too_long;
  }
  printf("messages: %d of %d found, pieces: %d of %d, too long: %d\n", all_found, all_messages,
         all_pieces - all_missing, all_pieces, all_long);
  return all_long;
}

static const struct { const char *name; uint32_t list; int count; } kLists[] = {
    {"items", 0x00ED71, 300}, {"skills", 0x00E85B, 160}, {"demons", 0x04B842, 311}, {"races", 0x04B6E4, 43},
    {"terminals", 0x00F8D8, 16}, {"choices", 0x00E341, 132}, {"drinks", 0x00F95A, 9}, {"guests", 0x00F9B7, 23},
    {"answers", 0x2AD0E5, 114}, {"places", 0x03E501, 54}};

static void CountNames(const uint8_t *image) {
  int all = 0, all_found = 0;
  for (size_t i = 0; i < sizeof(kLists) / sizeof(kLists[0]); i++) {
    int found = 0;
    for (int k = 0; k < kLists[i].count; k++) {
      char *name = MilPatchText_Listed(image, kLists[i].list, k);
      found += name != NULL;
      free(name);
    }
    printf("%-10s%4d of %d\n", kLists[i].name, found, kLists[i].count);
    all += kLists[i].count, all_found += found;
  }
  printf("names: %d of %d found\n", all_found, all);
}

static bool Differ(char *a, char *b) {
  const bool differ = !a != !b || (a && strcmp(a, b));
  free(a), free(b);
  return differ;
}

static void CountChanges(const uint8_t *before, const uint8_t *after) {
  int names = 0, pieces = 0;
  const MilMessage *m;
  for (size_t i = 0; i < sizeof(kLists) / sizeof(kLists[0]); i++)
    for (int k = 0; k < kLists[i].count; k++)
      names += Differ(MilPatchText_Listed(before, kLists[i].list, k), MilPatchText_Listed(after, kLists[i].list, k));
  for (int number = 0; number < kTables << 12; number++) {
    char *was[kMilMessagePieces], *is[kMilMessagePieces];
    if (!(m = MilMessage_First(number))) {
      number |= 0xFFF; /* the next table */
      continue;
    }
    MilPatchText_Message(before, m, was);
    MilPatchText_Message(after, m, is);
    for (int k = 0; k < m->pieces; k++) pieces += Differ(was[k], is[k]);
  }
  printf("changed: %d names, %d pieces\n", names, pieces);
}

static int Count(const char *rom) {
  MilPlayerFile file = MilPlayerFile_Read(rom, kRomSize);
  if (file.size != kRomSize) return fprintf(stderr, "%s: not a ROM of 2 MB\n", rom), 2;
  memcpy(s_rom, file.data, kRomSize);
  free(file.data);
  MilRelease_Set(MilRelease_Of(s_rom, kRomSize));
  const uint8_t *image = MilPatch_Image(s_second ? kMilPatch_Irin : kMilPatch_AeonGenesis);
  if (!image) return 2; /* it has said why */
  MilPatchText_Begin(image);
  const int too_long = CountMessages(image);
  CountNames(image);
  if (s_second) CountChanges(MilPatch_Image(kMilPatch_AeonGenesis), image);
  return too_long != 0;
}

/* ---- A made-up game ---- */

static uint8_t *s_image;
static int s_failures;

#define CHECK(what) do { if (!(what)) printf("line %d: %s\n", __LINE__, #what), s_failures++; } while (0)

static void Put(uint8_t *to, uint32_t address, const void *bytes, size_t size) {
  memcpy(to + (address >> 16) * 0x8000 + (address & 0x7FFF), bytes, size);
}

/* The tree of the made-up game: a half byte is a character by itself, but 14 begins a command. */
static void PlantTree(uint32_t tree) {
  for (int i = 0; i < 16; i++) {
    const int leaf = i == 14 ? 0x20 : 0x8000 | (i ? 0x20 + i : 0);
    Put(s_rom, tree + 2 * (uint32_t)i, (uint8_t[]){leaf & 255, leaf >> 8}, 2);
    Put(s_rom, tree + 0x20 + 2 * (uint32_t)i, (uint8_t[]){(uint8_t)i, 0xC0}, 2);
  }
}

static void AddMessage(int index, const char *japanese, size_t japanese_size, const char *english, size_t size) {
  static uint32_t from = 0x219000, to = 0x408000;
  const uint32_t entry = 0x218000 + 3 * (uint32_t)index;
  Put(s_rom, entry, (uint8_t[]){from >> 16, from & 255, from >> 8 & 255}, 3);
  Put(s_rom, from, japanese, japanese_size);
  Put(s_image, entry, (uint8_t[]){to & 255, to >> 8 & 255, to >> 16}, 3);
  Put(s_image, to, english, size);
  from += (uint32_t)japanese_size, to += (uint32_t)size;
}
#define MESSAGE(index, japanese, english) AddMessage(index, japanese, sizeof(japanese) - 1, english, sizeof(english) - 1)

/* Letters of the translation: A is $0B, a is $25. */
#define ONE "\x19\x32\x29"                 /* One */
#define TWO "\x1E\x3B\x33"                 /* Two */
#define LONG_LINE "\x25\x26\x25\x26\x25\x26\x25\x26\x00\x25\x26\x25\x26\x25\x26\x25\x26\x00\x25\x26\x25\x26\x25" /* 23 */
#define LINE "\xFF\x03"
#define WAIT "\xFF\x01"
#define END "\xFF\x00"

static bool Is(int number, int piece, const char *wanted) {
  char *english[kMilMessagePieces];
  const MilMessage *m = MilMessage_Get(number);
  if (!m || piece >= m->pieces || !MilPatchText_Message(s_image, m, english)) return false;
  const bool same = english[piece] && !strcmp(english[piece], wanted);
  if (!same) printf("%04X.%d is \"%s\"\n", number, piece, english[piece] ? english[piece] : "(none)");
  for (int i = 0; i < m->pieces; i++) free(english[i]);
  return same;
}

static void TestPatches(void) {
  static const uint8_t kPatch[] = "PATCH" "\x00\x00\x02" "\x00\x03" "abc" "\x27\xFF\xFF" "\x00\x00" "\x00\x01" "z" "EOF";
  static uint8_t stock[kRomSize];
  uint8_t *image = MilPatch_Apply(stock, sizeof(stock), kPatch, sizeof(kPatch) - 1);
  CHECK(image && !memcmp(image, "\0\0abc\0", 6) && image[0x27FFFF] == 'z' && !image[0x200000]);
  free(image);
  for (size_t size = 0; size < sizeof(kPatch) - 1; size++) /* cut short anywhere */
    CHECK(!MilPatch_Apply(stock, sizeof(stock), kPatch, size));
  /* One that writes behind the image, and one that leaves it too small. */
  CHECK(!MilPatch_Apply(stock, sizeof(stock), (const uint8_t *)"PATCH" "\x27\xFF\xFF" "\x00\x02" "ab" "EOF", 15));
  CHECK(!MilPatch_Apply(stock, sizeof(stock), (const uint8_t *)"PATCH" "\x00\x00\x00" "\x00\x01" "a" "EOF", 14));
  for (int i = 0; i < kMilPatchCount; i++) CHECK(!MilPatch_Is((MilPatch)i, kPatch, sizeof(kPatch) - 1));
}

static void TestMessages(void) {
  s_image = calloc(1, kMilPatchImageSize);
  if (!s_image) exit(2);
  PlantTree(0x20EB19);
  for (int table = 0; table < kTables; table++) {
    const uint32_t top = table ? 0x22FFF0 : 0x218000;
    const uint8_t address[] = {top & 255, top >> 8 & 255, top >> 16};
    Put(s_rom, 0x03B13B + 3 * (uint32_t)table, address, 3);
    Put(s_image, 0x03B13B + 3 * (uint32_t)table, address, 3);
  }
  /* Four letters, a wait, and the end. */
  MESSAGE(0, "\x12\x34\xE1\xE0", ONE WAIT END);
  /* Two pieces, the second in two boxes: they go together. */
  MESSAGE(1, "\x12\xE1\x12\x34\x51\x23\x45\xE1\xE0", ONE "\x41" WAIT TWO LINE ONE WAIT TWO "\x40" WAIT END);
  /* The hero's name says which piece is which. */
  MESSAGE(2, "\x12\x34\x56\x78\xE1\xE4\xE1\xE0", ONE WAIT "\xFF\x04\x41" WAIT END);
  /* One box for two pieces: a sentence for each. */
  MESSAGE(3, "\x12\x34\xE1\x12\x34\xE1\xE0", ONE "\x40" LINE TWO "\x40" WAIT END);
  /* Or the same again, if there is only one. */
  MESSAGE(4, "\x12\x34\xE1\x12\x34\xE1\xE0", ONE WAIT END);
  /* More than the box holds: another page. */
  MESSAGE(5, "\x12\x34\xE1\xE0", LONG_LINE LINE LONG_LINE LINE LONG_LINE "\x40" WAIT LONG_LINE LINE LONG_LINE LINE LONG_LINE WAIT END);
  /* Two who speak, and the narrator. */
  MESSAGE(6, "\x12\x34\xE1\xE0", ONE "\x43\x00" TWO WAIT TWO "\x43" LINE ONE WAIT "\x46\x00" ONE WAIT END);
  /* The money's sign comes before the number there; two dots are one character. */
  MESSAGE(7, "\x12\x34\xE1\xE0", "\x4A\x02\x01\x01\x44\x40" WAIT END);
  /* Nothing is said. */
  MESSAGE(8, "\x12\x34\xE1\xE0", END);
  /* The end is missing, so the next message follows. */
  MESSAGE(9, "\x12\x34\xE1\xE0", ONE "\x00" TWO);
  /* This one shares its second half with the next. */
  MESSAGE(10, "\x12\x34\x12\x34\xE1\xE0", ONE "\x00\xFF\x0E");
  MESSAGE(11, "\x12\x34\xE1\xE0", TWO WAIT END);
  /* No space after the speaker's name. */
  MESSAGE(12, "\x12\x34\xE1\xE0", ONE "\x43\x40" ONE WAIT END);
  /* It never ends. */
  MESSAGE(13, "\x12\x34\xE1\xE0", ONE);
  const uint8_t *last = RomPtr(0x218000 + 3 * 13);
  memset(RomPtr(0x218000 + 3 * 14), 0, 3);
  CHECK(last[0] == 0x21);
  MilPatchText_Begin(s_image);

  CHECK(Is(0, 0, "One"));
  CHECK(Is(1, 0, "One!") && Is(1, 1, "Two One Two."));
  CHECK(Is(2, 0, "One") && Is(2, 1, "{hero}!"));
  CHECK(Is(3, 0, "One.") && Is(3, 1, "Two."));
  CHECK(Is(4, 0, "One") && Is(4, 1, "One"));
  CHECK(Is(6, 0, "One: Two\fTwo:\nOne\n> One"));
  CHECK(Is(7, 0, "100 Macca..."));
  CHECK(Is(8, 0, ""));
  CHECK(Is(12, 0, "One: .One"));
  CHECK(Is(9, 0, "One Two") && Is(10, 0, "One Two") && Is(11, 0, "Two"));

  char *english[kMilMessagePieces];
  const MilMessage *m = MilMessage_Get(5);
  CHECK(m && MilPatchText_Message(s_image, m, english));
  CHECK(english[0] && Pages(english[0]) == 2 && Fits(english[0]));
  free(english[0]);

  /* Fill the rest with letters: the reader has to stop by itself. */
  memset(s_image + 0x40 * 0x8000 + 0x4000, 0x25, kMilPatchImageSize - 0x40 * 0x8000 - 0x4000);
  Put(s_image, 0x218000 + 3 * 13, (uint8_t[]){0x00, 0xC0, 0x40}, 3);
  m = MilMessage_Get(13);
  CHECK(m && !MilPatchText_Message(s_image, m, english) && !english[0]);
  /* An address outside of the added part, and one at its very end. */
  Put(s_image, 0x218000 + 3 * 13, (uint8_t[]){0x00, 0x90, 0x7F}, 3);
  CHECK(!MilPatchText_Message(s_image, m, english));
  Put(s_image, 0x218000 + 3 * 13, (uint8_t[]){0xFF, 0xFF, 0x4F}, 3);
  CHECK(!MilPatchText_Message(s_image, m, english));
}

static void TestNames(void) {
  /* The second demon, whose Japanese is at $04:C000. */
  Put(s_rom, 0x04B842 + 2, "\x00\xC0", 2);
  Put(s_image, 0x40C30E + 2, "\x00\xD0", 2);
  Put(s_image, 0x40D000, TWO "\x51" ONE "\x00\xFF", 9);
  char *listed = MilPatchText_Listed(s_image, 0x04B842, 1), *found = MilPatchText_At(s_image, 0x04C000);
  CHECK(listed && !strcmp(listed, "Two One"));
  CHECK(found && !strcmp(found, "Two One"));
  CHECK(!MilPatchText_Listed(s_image, 0x04B842, 311) && !MilPatchText_Listed(s_image, 0x04B843, 1));
  /* The people's names lie in fields of eight bytes. */
  Put(s_image, 0x03AFA2, ONE "\xFF", 4);
  char *person = MilPatchText_At(s_image, 0x03AF9E);
  CHECK(person && !strcmp(person, "One"));
  /* Not a name: no end, a picture, blanks. */
  memset(s_image + 0x40 * 0x8000 + 0x5000, 0x25, 64);
  CHECK(!MilPatchText_String(s_image, 0x40D000));
  Put(s_image, 0x40D000, "\x25\x97\xFF", 3);
  CHECK(!MilPatchText_String(s_image, 0x40D000));
  Put(s_image, 0x40D000, "\x00\x51\xFF", 3);
  CHECK(!MilPatchText_String(s_image, 0x40D000));
  CHECK(!MilPatchText_String(s_image, 0xFFFFFF) && !MilPatchText_String(s_image, 0x401234));
  char *cut = MilPatchText_String(s_image, 0x4FFFFF); /* the last byte there is */
  CHECK(cut && !strcmp(cut, "a"));
  free(listed), free(found), free(person), free(cut);
}

int main(int argc, char **argv) {
  if ((argc == 4 || argc == 5) && !strcmp(argv[1], "count"))
    return s_path = argv[3], s_second = argv[4], Count(argv[2]);
  if (argc != 2 || strcmp(argv[1], "made-up")) return fprintf(stderr, "see the top of patch_script.c\n"), 2;
  TestPatches();
  TestMessages();
  TestNames();
  free(s_image);
  printf("%d failures\n", s_failures);
  return s_failures != 0;
}
