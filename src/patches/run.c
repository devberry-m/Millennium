#include "patches/run.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "config.h"
#include "config/runtime_config.h"
#include "desktop/sdl_compat.h"
#include "game/battle.h"
#include "game/difficulty.h"
#include "game/places.h"
#include "game_rtl.h"
#include "gfx/world_picture.h"
#include "patches/game_state.h"
#include "recomp_persistence/atomic_file.h"
#include "remaster/ui.h"
#include "ui/script.h"

/* In a save file, behind patches/world_memory.c and before the part of a file that the game sums up. */
enum { kPlace = 0x00B8, kSum = 0x00FF };
enum { kAreas = 128, kNames = 112 /* the rest are the maps outdoors */, kLastLost = 16 };
typedef struct Run {
  char mark[4];
  uint8_t flags;
  uint8_t lost;           /* 255 for any more */
  uint8_t number[2];      /* the seed, which two playthroughs may share */
  uint8_t own[2];         /* with the number, tells Nuzlocke runs apart. 0 for games that are none */
  uint8_t areas[kAreas / 8];
  uint8_t last[kLastLost]; /* demons, the latest first. Their numbers fit into a byte */
  uint8_t falling[2];     /* a bit for each demon whose fall is taken down, but which the game still has to remove */
  uint8_t items_used;     /* in this fight */
} Run;
_Static_assert(kPlace + sizeof(Run) < kSum, "the record fits before the sum");
/* The last two are notes: that the whole playthrough so far was on Hard or Merciless, and with random items and demons. */
enum { kFlag_Nuzlocke = 1, kFlag_Left = 4, kFlag_Hard = 8, kFlag_Random = 16, kNotes = kFlag_Hard | kFlag_Random };
#define MARK {'M', 'I', 'R', 1}
static const char kMark[4] = MARK;
static Run s_run;

/* A save file: the head of 0x100 bytes, the records, and then the memory from kVariables on. */
enum { kFiles = 2, kFileSize = 0x1000, kFileRecords = 0x100, kFileParty = 0x700 };
enum { kRecords = 0x1000, kDemons = 0x0C0, kDemonsEnd = 0x540, kRecordSize = 0x60 };
enum { kState = 0x00, kNumber = 0x04, kPartySize = 6 };

static Run *Now(void) { return &s_run; }
static bool Is(const Run *r) { return !memcmp(r->mark, kMark, sizeof(kMark)); }

/* Anything else than a record of ours counts as an empty one. */
static void TakeOver(const void *from) {
  if (from && Is(from)) memcpy(&s_run, from, sizeof(s_run));
  else memset(&s_run, 0, sizeof(s_run));
}

const void *MilRun_State(size_t *size) {
  *size = sizeof(s_run);
  return &s_run;
}

/* A game without a number can still have used items in the fight that is on. */
void MilRun_Loaded(const void *data, size_t size) {
  if (size == sizeof(s_run)) memcpy(&s_run, data, sizeof(s_run));
  else TakeOver(NULL);
}

void MilRun_Save(uint8_t *file) {
  if (file && Is(Now())) memcpy(file + kPlace, &s_run, sizeof(s_run));
  else if (file && Is((const Run *)(file + kPlace))) memset(file + kPlace, 0, sizeof(s_run));
}

bool MilRun_IsOn(void) {
  MilGameState state;
  MilGameState_Read(&state);
  return state.in_game;
}

int MilRun_Number(void) { return Is(Now()) ? Now()->number[0] | Now()->number[1] << 8 : 0; }

int MilRun_Take(void) {
  enum { kRandom = 0x03F7, kHeroName = 0x0310, kNameSize = 8 };
  if (MilRun_Number()) return MilRun_Number();
  /* The game's own chance is still at its start when the hero gets a name, but nobody takes equally long to get there.
   * A recording of the same buttons comes to the same number. */
  uint32_t h = 2166136261u;
  for (int i = 0; i < 5; i++) h = (h ^ g_ram[kRandom + i]) * 16777619u;
  for (int i = 0; i < kNameSize; i++) h = (h ^ g_ram[kHeroName + i]) * 16777619u;
  for (int i = 0; i < 4; i++) h = (h ^ ((uint32_t)snes_frame_counter >> 8 * i & 0xFF)) * 16777619u;
  h = (h ^ h >> 15) * 0x85EBCA6Bu;
  h ^= h >> 13;
  const int number = g_mil_config.seed ? g_mil_config.seed : (int)(h & 0xFFFF) | 1;
  *Now() = (Run){.mark = MARK, .number = {(uint8_t)number, (uint8_t)(number >> 8)}, .items_used = Now()->items_used};
  return MilRun_Number();
}

bool MilRun_IsNuzlocke(void) { return Is(Now()) && Now()->flags & kFlag_Nuzlocke; }
bool MilRun_WasNuzlocke(void) { return Is(Now()) && Now()->flags & kFlag_Left; }
bool MilRun_WasHard(void) { return Is(Now()) && Now()->flags & kFlag_Hard; }
bool MilRun_WasRandom(void) { return Is(Now()) && Now()->flags & kFlag_Random; }
bool MilRun_MayGoBack(void) {
  if (!MilRun_IsOn() || !MilRun_IsNuzlocke()) return true;
  MilUi_Notify("No rewinding or save states in a Nuzlocke run", MilTheme_Dim());
  return false;
}

/* ---- Saves of the same run ---- */

/* A save file that has a run in it, or NULL. */
static uint8_t *AnyFile(int file) {
  if (!g_sram || (file + 1) * kFileSize > g_sram_size) return NULL;
  uint8_t *at = g_sram + file * kFileSize;
  return Is((Run *)(at + kPlace)) ? at : NULL;
}

/* Whether it is the playthrough that is on. */
static bool IsNow(const Run *run) {
  return !memcmp(run->number, Now()->number, sizeof(run->number)) && !memcmp(run->own, Now()->own, sizeof(run->own));
}

static uint8_t *File(int file) {
  uint8_t *at = AnyFile(file);
  return at && IsNow((const Run *)(at + kPlace)) ? at : NULL;
}

bool MilRun_FileNote(int file, char *text, size_t size) {
  const uint8_t *at = AnyFile(file);
  const Run *run = at ? (const Run *)(at + kPlace) : NULL;
  if (!run || !(run->flags & kFlag_Nuzlocke)) return false;
  if (run->lost) snprintf(text, size, "Nuzlocke run, %d lost", run->lost);
  else snprintf(text, size, "Nuzlocke run");
  return true;
}

static int Word(const uint8_t *at) { return at[0] | at[1] << 8; }

/* Out of the party and the computer of a save file. A free place in the party is FFFF, wherever it is. */
static void Remove(uint8_t *file, int demon) {
  for (int record = kDemons; record < kDemonsEnd; record += kRecordSize) {
    uint8_t *at = file + kFileRecords + record;
    if (!(Word(at + kState) & 0x8000) || Word(at + kNumber) != demon) continue;
    at[kState] = at[kState + 1] = 0;
    for (int i = 0; i < kPartySize; i++) {
      uint8_t *member = file + kFileParty + 2 * i;
      if (Word(member) == record) member[0] = member[1] = 0xFF;
    }
  }
  uint8_t sum = 0;
  for (int i = kSum + 1; i < kFileSize; i++) sum = (uint8_t)(sum + file[i]);
  file[kSum] = sum;
}

/* Everything but the areas: a demon that joined after the file was saved is not in it, so its area is open again. */
static void WriteThrough(void) {
  for (int i = 0; i < kFiles; i++) {
    uint8_t *file = File(i);
    if (!file) continue;
    Run *saved = (Run *)(file + kPlace);
    saved->flags = (uint8_t)((saved->flags & kNotes) | (Now()->flags & ~kNotes));
    saved->lost = Now()->lost;
    memcpy(saved->last, Now()->last, sizeof(saved->last));
  }
}

/* What the disk does not know yet. */
static struct {
  bool files, autosave, told;
  int pause;
  char path[RTL_SAVE_PATH_MAX];
  Run run;
} s_store;

static void StoreAutosave(void) {
  if (RtlSpeculativeFrame()) return;
  s_store.autosave = g_config.autosave;
  s_store.pause = 0;
  s_store.run = *Now();
  RtlSaveSlotPath(0, s_store.path, sizeof(s_store.path));
}

static void StoreFiles(void) {
  if (RtlSpeculativeFrame()) return;
  if (File(0) || File(1)) s_store.files = true;
  StoreAutosave();
}

/* A state of this moment, in place of the one there. False if it could not be written, and the old one is still there. */
static bool WriteState(const char *path) {
  size_t size = RtlSaveSnapshotToMemory(NULL, 0);
  void *state = size ? malloc(size) : NULL;
  size = state ? RtlSaveSnapshotToMemory(state, size) : 0;
  const bool written = size && recomp_atomic_file_store(path, state, size);
  free(state);
  return written;
}

/* Only replace an existing autosave. A failed open can also mean a temporary storage error. */
static bool UpdateState(const char *path) {
  if (!path[0]) return false;
  FILE *file = fopen(path, "rb");
  if (!file) return errno == ENOENT;
  fclose(file);
  return WriteState(path);
}

/* Persist the two changes independently. In particular, before the first Terminal save an old
 * autosave is the only recovery point. Keep it until a replacement succeeds. */
void MilRun_Store(void) {
  enum { kAgain = 300 };
  if ((!s_store.files && !s_store.autosave) || RtlSpeculativeFrame() || (s_store.pause && s_store.pause--)) return;
  char path[RTL_SAVE_PATH_MAX];
  RtlSaveSlotPath(0, path, sizeof(path));
  if (strcmp(path, s_store.path)) { /* changed save root, e.g. entering the sandbox */
    s_store.files = s_store.autosave = s_store.told = false;
    return;
  }
  if (s_store.files && RtlTryWriteSram()) s_store.files = false;
  if (!s_store.files && s_store.autosave &&
      (!g_config.autosave || !IsNow(&s_store.run) || UpdateState(path))) s_store.autosave = false;
  if (!s_store.files && !s_store.autosave) {
    s_store.told = false;
    return;
  }
  if (!s_store.told) MilUi_Notify(s_store.files ? "Your save file could not be written. Trying again."
                                               : "Autosave failed. Trying again.", MilTheme_Bad());
  s_store.told = true, s_store.pause = kAgain;
}

void MilRun_FlushStore(void) {
  if (!s_store.files && !s_store.autosave) return;
  s_store.pause = 0;
  MilRun_Store();
}

static void End(Run *run) { run->flags = (uint8_t)((run->flags & ~kFlag_Nuzlocke) | kFlag_Left); }

/* A standard game that began as a copy of a run. The run itself may go on, and must not take the copy for its own. */
static void EndCopy(Run *run) {
  End(run);
  run->own[0] = run->own[1] = 0;
}

void MilRun_EndNuzlocke(void) {
  GameFinishSaving();
  if (!MilRun_IsNuzlocke()) return;
  End(Now());
  WriteThrough();
  StoreFiles();
}

/* ---- Areas ---- */

int MilRun_Area(void) {
  MilGameState state;
  MilGameState_Read(&state);
  if (!state.in_game) return -1;
  if (state.outdoors) {
    const int map = MilWorldPicture_PartNumber(state.out_x % kMilWorldWidth, state.out_y);
    return map < 0 || map >= kAreas - kNames ? -1 : kNames + map;
  }
  const int name = MilPlaces_NameNumber(MilPlaces_Area(state.x, state.y));
  return name >= kNames ? -1 : name;
}

bool MilRun_AreaUsed(int area) {
  return Is(Now()) && area >= 0 && area < kAreas && Now()->areas[area / 8] >> area % 8 & 1;
}

void MilRun_UseArea(int area) {
  if (!Is(Now()) || area < 0 || area >= kAreas || MilRun_AreaUsed(area)) return;
  Now()->areas[area / 8] |= (uint8_t)(1 << area % 8);
  if (MilRun_IsNuzlocke()) StoreAutosave(); /* or closing the program would give a second chance there */
}

int MilRun_ItemsUsed(void) { return Now()->items_used; }

void MilRun_SetItemsUsed(int count) {
  Now()->items_used = (uint8_t)(count < 255 ? count : 255);
}

/* ---- Losses ---- */

static int FallingBit(int record) { return (record - kDemons) / kRecordSize; }

void MilRun_Lose(int record) {
  if (!MilRun_IsNuzlocke() || record < kDemons || record >= kDemonsEnd) return;
  Run *run = Now();
  const int bit = FallingBit(record), demon = Word(g_ram + kRecords + record + kNumber);
  if (run->falling[bit / 8] >> bit % 8 & 1) return;
  run->falling[bit / 8] |= (uint8_t)(1 << bit % 8);
  if (run->lost < 255) run->lost++;
  memmove(run->last + 1, run->last, sizeof(run->last) - 1);
  run->last[0] = (uint8_t)demon;
  WriteThrough();
  for (int i = 0; i < kFiles; i++)
    if (File(i)) Remove(File(i), demon);
  StoreFiles();
}

void MilRun_FreeRecord(int record) {
  const int bit = FallingBit(record);
  if (Is(Now()) && record >= kDemons && record < kDemonsEnd) Now()->falling[bit / 8] &= (uint8_t)~(1 << bit % 8);
}

int MilRun_Lost(void) { return Is(Now()) ? Now()->lost : 0; }

int MilRun_LostDemons(int *demons, int max) {
  int count = MilRun_Lost();
  if (count > kLastLost) count = kLastLost;
  if (count > max) count = max;
  for (int i = 0; i < count; i++) demons[i] = Now()->last[i];
  return count > 0 ? count : 0;
}

/* ---- A new game ---- */

bool MilRun_AtStart(void) {
  enum { kProgress = 0x0E00, kTrained = 1 << 2, kExperience = 0x100C };
  /* The first fights are those of Okamoto's training, flag 02. */
  if (!MilRun_IsOn() || MilBattle_On() || g_ram[kProgress] & kTrained) return false;
  for (int i = 0; i < 3; i++)
    if (g_ram[kExperience + i]) return false;
  for (int record = kDemons; record < kDemonsEnd; record += kRecordSize)
    if (Word(g_ram + kRecords + record + kState) & 0x8000) return false;
  return true;
}

void MilRun_BeginNuzlocke(void) {
  if (MilRun_IsNuzlocke() || MilRun_WasNuzlocke() || !MilRun_AtStart()) return;
  MilRun_Take();
  uint64_t time = SDL_GetPerformanceCounter();
  time = (time ^ time >> 29) * 0x9E3779B97F4A7C15u;
  Now()->own[0] = (uint8_t)(time >> 48) | 1;
  Now()->own[1] = (uint8_t)(time >> 56);
  Now()->flags |= kFlag_Nuzlocke;
  MilUi_Notify("Nuzlocke run started", MilTheme_Gold());
}

/* The game that is on comes from a save file or a save state. Only a new one becomes a run by itself. */
static bool s_went_on;
static bool s_noted; /* whether this game has had its chance of a note */
static bool s_resuming;

void MilRun_Resuming(bool on) { s_resuming = on; }
bool MilRun_IsResuming(void) { return s_resuming; }

/* Notes can only be made at the one moment when a new game begins. Once its setting is turned down a note is gone for good. */
static void TakeNotes(void) {
  const MilRuntimeConfig *c = &g_mil_config;
  const int notes = (c->difficulty > kMilDifficulty_Normal ? kFlag_Hard : 0) |
                    (c->randomizer && c->random_demons ? kFlag_Random : 0);
  if (!s_noted && MilRun_AtStart()) {
    s_noted = true;
    if (notes) MilRun_Take(), Now()->flags |= (uint8_t)notes;
  }
  if (Is(Now())) Now()->flags &= (uint8_t)(notes | ~kNotes);
}

void MilRun_Update(void) {
  if (MilGameState_IsNone()) TakeOver(NULL), s_went_on = s_noted = false;
  if (MilRun_IsOn() && !s_went_on && g_mil_config.nuzlocke) MilRun_BeginNuzlocke();
  if (MilRun_IsOn()) TakeNotes();
}

/* ---- Loading ---- */

void MilRun_Load(const uint8_t *file) {
  TakeOver(file ? file + kPlace : NULL);
  s_went_on = s_noted = file != NULL;
  if (MilRun_IsNuzlocke()) MilUi_Notify("Nuzlocke run", MilTheme_Gold());
}

/* A state also holds the save files, as they were when it was made. */
static uint8_t s_files[kFiles][kFileSize];
static bool s_kept;

void MilRun_StateComes(void) {
  s_kept = g_sram && g_sram_size >= (int)sizeof(s_files);
  if (s_kept) memcpy(s_files, g_sram, sizeof(s_files));
}

static const Run *Kept(int file) {
  const Run *run = (const Run *)(s_files[file] + kPlace);
  return s_kept && Is(run) ? run : NULL;
}

/* The files of a run stay as they are, or a state would bring back whom it has lost. Runs that only the state knows go
 * on as standard games, unless there is nothing yet that they could go back behind. */
static void KeepFiles(void) {
  const bool known = !s_resuming || Kept(0) || Kept(1);
  for (int i = 0; s_kept && i < kFiles; i++) {
    uint8_t *file = AnyFile(i);
    const Run *saved = Kept(i);
    if (saved && (saved->flags & (kFlag_Nuzlocke | kFlag_Left)))
      memcpy(g_sram + i * kFileSize, s_files[i], kFileSize);
    else if (known && file && ((Run *)(file + kPlace))->flags & kFlag_Nuzlocke) EndCopy((Run *)(file + kPlace));
  }
}

/* Whether one of the files, as they were before the state came, knows of a later point in the same run. */
static bool IsBehindFiles(void) {
  for (int i = 0; i < kFiles; i++) {
    const Run *run = Kept(i);
    if (!run || !IsNow(run)) continue;
    if (!(run->flags & kFlag_Nuzlocke) || run->lost > Now()->lost) return true;
    for (size_t k = 0; k < sizeof(run->areas); k++)
      if (run->areas[k] & ~Now()->areas[k]) return true;
  }
  return false;
}

void MilRun_StateLoaded(void) {
  KeepFiles();
  const bool behind = IsBehindFiles();
  s_kept = false;
  s_went_on = s_noted = MilRun_IsOn();
  if (!MilRun_IsNuzlocke() || (s_resuming && !behind)) return;
  EndCopy(Now());
  MilUi_Notify("Loaded from a save state: now a standard game", MilTheme_Dim());
}
