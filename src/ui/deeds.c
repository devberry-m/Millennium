#include "ui/deeds.h"

#include "common_rtl.h"
#include "game/demons.h"
#include "game/fusion.h"
#include "game/places.h"
#include "patches/demon_memory.h"
#include "patches/game_state.h"
#include "patches/run.h"

/* ---- What is so from some moment on ---- */

/* Kinds of demons that the party has had or beaten: the entries of the Compendium. */
static int Entries(void) {
  int count = 0;
  for (int demon = 0; demon < kMilDemonsAndBosses; demon++) count += MilMemory_Known(demon);
  return count;
}

static bool KnowsFifty(void) { return Entries() >= 50; }
static bool KnowsMany(void) { return Entries() >= 150; }

/* The last battle is won. What follows is the ending of the side the hero is on. */
static bool IsOver(void) {
  enum { kFlags = 0x0E00, kWon = 0xAE };
  return g_ram[kFlags + (kWon >> 3)] >> (kWon & 7) & 1;
}

/* Alice and the four others that come as seldom as she does. */
static bool HasBeatenFiend(void) {
  enum { kFirstFiend = 0x130, kLastFiend = 0x134 };
  for (int demon = kFirstFiend; demon <= kLastFiend; demon++) if (MilMemory_Known(demon)) return true;
  return false;
}

static bool WasHard(void) { return IsOver() && MilRun_WasHard(); }
static bool WasNuzlocke(void) { return IsOver() && MilRun_IsNuzlocke(); }
static bool WasRandom(void) { return IsOver() && MilRun_WasRandom(); }
static bool HasLost(void) { return MilRun_IsNuzlocke() && MilRun_Lost(); }

static struct {
  const char *name;
  bool (*done)(void);
  bool told;
} s_lasting[] = {
  {"compendium_50", KnowsFifty, false}, {"compendium_150", KnowsMany, false}, {"whole_place", MilPlaces_WalkedAll, false},
  {"hard_ending", WasHard, false}, {"nuzlocke_ending", WasNuzlocke, false}, {"random_ending", WasRandom, false},
  {"nuzlocke_loss", HasLost, false}, {"fiend", HasBeatenFiend, false},
};
enum { kLasting = sizeof(s_lasting) / sizeof(*s_lasting) };

/* ---- In the house of fusion ---- */

static MilHouse s_house; /* the last choice there, with nothing to fuse in it if that is over */
static int s_demons, s_things;

static int Demons(void) {
  int stock[kMilStock];
  return MilDemon_Stock(stock);
}

/* In the bag, where swords come from and go to. */
static int Things(void) {
  enum { kItems = 0x0440, kCounts = 0x0460, kPlaces = 32, kNothing = 0xFF };
  int count = 0;
  for (int i = 0; i < kPlaces; i++) if (g_ram[kItems + i] != kNothing) count += g_ram[kCounts + i];
  return count;
}

/* What was given has gone and what was made of it is there: a sword, if one was given, or else a demon. */
static const char *Fused(void) {
  MilHouse house;
  if (MilFusion_House(&house)) {
    s_house = house, s_demons = Demons(), s_things = Things();
    return NULL;
  }
  const int swords = s_house.swords, parts = s_house.demons + swords;
  if (!parts) return NULL;
  if (Demons() == s_demons - s_house.demons + !swords && Things() == s_things - swords + !!swords) {
    s_house = (MilHouse){0};
    return swords ? "fused_sword" : parts > 2 ? "fused_three" : "fused_two";
  }
  if (MilGameState_Idle()) s_house = (MilHouse){0};
  return NULL;
}

/* ---- Telling ---- */

/* Frames at the start of a game, new or loaded, in which everything still counts as part of the save. */
enum { kSettling = 60, kSeldom = 30 };
static int s_settling = kSettling;

void MilDeeds_Loaded(void) {
  s_settling = kSettling;
  s_house = (MilHouse){0};
}

void MilDeeds_Look(MilDeedFn tell) {
  static int pause;
  if (MilGameState_IsNone()) { /* the next game begins with nothing */
    for (int i = 0; i < kLasting; i++) s_lasting[i].told = false;
    MilDeeds_Loaded();
    return;
  }
  if (!MilRun_IsOn()) return;
  const char *fused = Fused();
  if (fused) tell(fused, false);
  const bool earlier = s_settling > 0;
  if (earlier) s_settling--;
  if (pause-- > 0) return;
  pause = earlier ? 0 : kSeldom;
  for (int i = 0; i < kLasting; i++) {
    const bool done = s_lasting[i].done();
    if (done && !s_lasting[i].told) tell(s_lasting[i].name, earlier);
    s_lasting[i].told = done;
  }
}
