#include "game/demons.h"

#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/ask.h"
#include "game/places.h"
#include "patches/bugfixes.h"
#include "patches/demon_memory.h"
#include "rom/release.h"
#include "ui/script.h"

/* ROM. */
enum {
  kDemonTable = 0x19D552, kDemonSize = 32,
  kAffinities = 0x3B9DB1, kAffinitySize = 8, /* four bits for each kind of attack, the first in the high ones */
  kBlows = 0x3B9CB1, kBlowRows = 15, kHabits = 0x3B9D29, kHabitRows = 17, kHurdles = 8,
  /* Who comes: for each place how often, an event and the group once it has happened, and the group before. */
  kZones = 0x3B9335, kZoneSize = 4, kZoneCount = 0x6C, kOutsideZones = 0x3B94E5, kOutsideCount = 29, kGroups = 0x3B9559, kGroupCount = 0x8C,
  kLists = 0x3B96B1, kListSize = 16,
};
/* WRAM. */
enum { kFlags = 0x0E00, kBeaten = 0x3700, kRecords = 0x10C0, kRecordSize = 0x60, kUsed = 0x80 };
/* The bytes of a demon. */
enum { kLevel, kHp, kMp = 3, kStats = 5, kAlignment = 11, kAffinityRow = 13, kBlowRow, kHabitRow, kSkills, kRewards = 24,
       kDrop, kMoney, kCost, kGem = 29 };
enum { kFirstLiving = 0xB2 /* these leave Magnetite, those before them gems */ };

static const uint8_t *Row(int number) { return MilRom(kDemonTable + (uint32_t)(number * kDemonSize)); }

bool MilDemon_Exists(int number) {
  return number >= 0 && number < kMilDemonsAndBosses && number != kMilDemons && Row(number)[kLevel];
}

/* A line of hurdles for a random byte, which ends at the first that is not below it. The odds are of 256. */
static void Hurdles(uint32_t at, int *odds) {
  int lowest = 0;
  for (int i = 0; i < kHurdles; i++) {
    const int hurdle = MilRom(at)[i];
    odds[i] = hurdle < lowest ? 0 : hurdle + 1 - lowest;
    if (hurdle >= lowest) lowest = hurdle + 1;
  }
}

/* The game's short scale for rewards: up to 7 it multiplies, from 8 on it starts again with an eighth. */
static int Scaled(int amount, int scale, bool small) { return amount * (scale < 8 ? scale : scale - 7) * (small ? 1 : 8); }
static int Permille(int scale) { return scale * scale / 2 * 1000 / 256; }

bool MilDemon_Read(int number, MilDemon *out) {
  memset(out, 0, sizeof(*out));
  if (!MilDemon_Exists(number)) return false;
  const uint8_t *d = Row(number);
  int odds[kHurdles];
  enum { kStrength, kWisdom, kMagic, kVitality, kSpeed, kLuck };
  int *s = out->stats;
  out->number = number, out->race = MilScript_RaceOf((uint32_t)number);
  out->level = d[kLevel], out->hp = d[kHp] | d[kHp + 1] << 8, out->mp = d[kMp] | d[kMp + 1] << 8;
  for (int i = 0; i < 6; i++) s[i] = d[kStats + i];
  out->alignment = d[kAlignment];
  /* As $02:B54F works them out. */
  out->attack = 2 * (out->level + s[kStrength]), out->defense = 2 * (out->level + s[kVitality]);
  out->accuracy = out->level + out->level / 2 + s[kSpeed] + (s[kStrength] + s[kLuck]) / 4;
  out->evasion = out->level + out->level / 2 + s[kSpeed] + (s[kWisdom] + s[kLuck]) / 4;
  out->magic_power = s[kMagic] + s[kWisdom] / 4, out->magic_effect = s[kWisdom] + s[kMagic] / 4;

  if (d[kBlowRow] < kBlowRows) {
    Hurdles(kBlows + (uint32_t)(d[kBlowRow] * kHurdles), odds);
    for (int i = 0; i < kHurdles; i++) {
      if (!odds[i]) continue;
      if (!out->blows_least) out->blows_least = i + 1;
      out->blows_most = i + 1;
    }
  }
  out->plain_chance = 100;
  if (d[kHabitRow] < kHabitRows) Hurdles(kHabits + (uint32_t)(d[kHabitRow] * kHurdles), odds);
  else memset(odds, 0, sizeof(odds));
  for (int i = 0; i < kMilDemonSkills; i++) {
    const int skill = d[kSkills + i];
    out->skills[i].skill = skill == 0xFF ? -1 : skill;
    out->skills[i].chance = skill == 0xFF ? 0 : (odds[i + 1] * 100 + 128) / 256;
    out->plain_chance -= out->skills[i].chance;
  }
  out->upkeep = d[kCost];

  const bool small = d[kMoney] & 0x80; /* the original looks at the scale for money in both cases */
  out->macca = 2 * Scaled(out->level, d[kMoney] >> 4, small);
  if (number >= kFirstLiving) out->magnetite =
    Scaled(out->level, d[kMoney] & 15, MilBugfixes_IsMended(kMilFault_Magnetite) ? d[kMoney] & 8 : small);
  else out->gem_permille = Permille(d[kGem] >> 4);
  out->drop_permille = Permille(d[kRewards] & 15);
  out->drop = out->drop_permille ? d[kDrop] : -1;
  return true;
}

int MilDemon_Stock(int *out) {
  int count = 0;
  for (int i = 0; i < kMilStock; i++) {
    const uint8_t *r = &g_ram[kRecords + i * kRecordSize];
    if (r[1] & kUsed) out[count++] = r[4] | r[5] << 8;
  }
  return count;
}

bool MilDemon_Owned(int number) {
  int stock[kMilStock];
  for (int i = MilDemon_Stock(stock) - 1; i >= 0; i--) if (stock[i] == number) return true;
  return false;
}

bool MilDemon_Beaten(int number) { return number >= 0 && number < kMilDemons && g_ram[kBeaten + number]; }

bool MilDemon_Known(int number) {
  return MilMemory_Known(number) || MilDemon_Beaten(number);
}

/* ---- What hurts it ---- */

/* What the game does with the damage, at $3B:B1E7. */
MilAffinity MilDemon_CodeTakes(int code) {
  static const MilAffinity kTakes[16] = {
    {kMilAffinity_Null, 0}, {kMilAffinity_Resist, 13}, {kMilAffinity_Resist, 25}, {kMilAffinity_Resist, 38},
    {kMilAffinity_Resist, 50}, {kMilAffinity_Resist, 63}, {kMilAffinity_Resist, 75}, {kMilAffinity_Resist, 88},
    {kMilAffinity_Normal, 100}, {kMilAffinity_Weak, 150}, {kMilAffinity_Weak, 200}, {kMilAffinity_Weak, 250},
    {kMilAffinity_Reflect, 50}, {kMilAffinity_Reflect, 100}, {kMilAffinity_Absorb, 50}, {kMilAffinity_Absorb, 100}};
  return kTakes[code & 15];
}

/* From a row of the list of affinities. */
static MilAffinity RowTakes(int row, int kind) {
  enum { kPlain = 8 };
  if (row < 0 || kind < 0 || kind >= kMilAttackKinds) return MilDemon_CodeTakes(kPlain);
  const int two = MilRom(kAffinities + (uint32_t)(row * kAffinitySize))[kind / 2];
  return MilDemon_CodeTakes(kind & 1 ? two : two >> 4);
}

MilAffinity MilDemon_Takes(int number, int kind) {
  return RowTakes(MilDemon_Exists(number) ? Row(number)[kAffinityRow] : -1, kind);
}

void MilDemon_PersonTakes(int person, MilAffinity out[kMilAttackKinds]) {
  enum { kFindRow = 0x3BBDDF /* for the record in X */, kAttackKind = 0x0880, kFound = 0x0881 };
  MilAsk_Begin();
  for (int kind = 0; kind < kMilAttackKinds; kind++) {
    MilAsk_Memory()[kAttackKind] = (uint8_t)kind;
    const bool found = MilAsk_Call(kFindRow, 0, (uint16_t)(person * kRecordSize), NULL);
    const int answer = MilAsk_Memory()[kFound];
    out[kind] = found && MilBugfixes_IsMended(kMilFault_Armor) ? MilDemon_CodeTakes(answer) : RowTakes(found ? answer : -1, kind);
  }
}

/* ---- Where it is met ---- */

typedef enum Story { kBefore, kAfter, kNow } Story;

/* The list of eight that waits in a place, or a part of the way between them, or NULL. */
static const uint8_t *ListOf(bool outside, int place, Story story) {
  if (place < 0 || place >= (outside ? kOutsideCount : kZoneCount)) return NULL;
  const uint8_t *zone = MilRom((outside ? kOutsideZones : kZones) + (uint32_t)(place * kZoneSize));
  if (!zone[0]) return NULL;
  const bool happened = story == kAfter || (story == kNow && (g_ram[kFlags + zone[1] / 8] >> zone[1] % 8 & 1));
  const int group = zone[1] && !happened ? zone[3] : zone[2];
  if (group >= kGroupCount) return NULL;
  return MilRom(kLists + (uint32_t)(MilRom(kGroups + 2 * (uint32_t)group)[1] * kListSize));
}

/* Adds one that counts to a list that begins with the likeliest. */
static int Insert(MilMeeting *list, int count, int max, MilMeeting one) {
  int at = count;
  while (at > 0 && list[at - 1].chance < one.chance) at--;
  if (at >= max) return count;
  if (count == max) count--;
  memmove(&list[at + 1], &list[at], (size_t)(count - at) * sizeof(*list));
  list[at] = one;
  return count + 1;
}

/* The chance, of 256, that one that comes is this demon. */
static int Share(const uint8_t *list, int number) {
  int odds[kHurdles], share = 0;
  if (!list) return 0;
  Hurdles((uint32_t)kLists + (uint32_t)(list - MilRom(kLists)), odds);
  for (int i = 0; i < kHurdles; i++) if (list[kHurdles + i] == number) share += odds[i];
  return share;
}
static int Percent(int share) { return share * 100 / 256 ? (share * 100 + 128) / 256 : 1; }

/* Only encounters with a nonzero chance somewhere belong in the shuffle. */
void MilDemon_MarkEncounters(bool present[kMilDemons + 1]) {
  for (int outside = 0; outside <= 1; outside++)
    for (int i = 0; i < (outside ? kOutsideCount : kZoneCount); i++)
      for (int branch = 0; branch < 2; branch++) {
        const uint8_t *list = ListOf(outside != 0, i, branch ? kAfter : kBefore);
        if (!list) continue;
        int odds[kHurdles];
        Hurdles(kLists + (uint32_t)(list - MilRom(kLists)), odds);
        for (int k = 0; k < kHurdles; k++)
          if (odds[k]) present[list[kHurdles + k]] = true;
      }
}

int MilDemon_MetAtStart(int x, int y, MilMeeting *out, int max) {
  const int area = MilPlaces_Used(x, y) ? MilPlaces_Area(x, y) : kMilNoArea;
  const uint8_t *list = area < 0 ? NULL : ListOf(false, area & 0x7F, kBefore);
  int count = 0;
  for (int i = 0; list && i < kHurdles; i++) {
    const int number = list[kHurdles + i], share = Share(list, number);
    if (memchr(&list[kHurdles], number, (size_t)i) || !share) continue;
    count = Insert(out, count, max, (MilMeeting){number, Percent(share)});
  }
  return count;
}

/* Parts of one place are told as one, with the most that any of them has. */
static int AddHome(MilHome *out, int count, int max, MilHome home) {
  int same = 0;
  while (same < count && MilPlaces_Name(out[same].area) != MilPlaces_Name(home.area)) same++;
  if (same < count) {
    if (out[same].chance > home.chance) return count;
    memmove(&out[same], &out[same + 1], (size_t)(--count - same) * sizeof(*out));
  }
  int at = count;
  while (at > 0 && out[at - 1].chance < home.chance) at--;
  if (at >= max) return count;
  if (count == max) count--;
  memmove(&out[at + 1], &out[at], (size_t)(count - at) * sizeof(*out));
  out[at] = home;
  return count + 1;
}

/* An area for each place that is really on the map. */
static const int *PlacesOnMap(void) {
  static int area[kZoneCount];
  static bool known;
  if (known) return area;
  for (int i = 0; i < kZoneCount; i++) area[i] = kMilNoArea;
  for (int y = 0; y < kMilMapHeight; y += 4)
    for (int x = 0; x < kMilMapWidth; x += 4) {
      const int here = MilPlaces_Area(x, y), place = here & 0x7F;
      if (here < 0 || place >= kZoneCount || area[place] >= 0) continue;
      for (int i = 0; i < 16 && area[place] < 0; i++)
        if (MilPlaces_Used(x + i % 4, y + i / 4)) area[place] = here;
    }
  known = true;
  return area;
}

int MilDemon_Homes(int number, MilHome *out, int max) {
  const int *area = PlacesOnMap();
  int count = 0;
  for (int i = 0; i < kZoneCount; i++) {
    const int share = area[i] < 0 || !MilPlaces_Name(area[i]) ? 0 : Share(ListOf(false, i, kNow), number);
    if (share) count = AddHome(out, count, max, (MilHome){area[i], Percent(share)});
  }
  for (int i = 0; i < kOutsideCount; i++) {
    const int share = Share(ListOf(true, i, kNow), number);
    if (share) count = AddHome(out, count, max, (MilHome){kMilOutside, Percent(share)});
  }
  return count;
}
