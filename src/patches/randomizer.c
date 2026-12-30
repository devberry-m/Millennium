#include "patches/randomizer.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/demons.h"
#include "game/places.h"
#include "patches/run.h"
#include "rom/release.h"
#include "script/patch_file.h"

/* ROM. */
enum {
  kBoxes = 0x03DB3F, kBoxSize = 4, kMostBoxes = 128, kBoxKind = 2, kBoxItem = 3, /* ends with FF */
  kDemons = 0x19D552, kDemonSize = 32, kDemonCount = kMilDemons, kDemonLevel = 0, kDropChance = 24, kDrop = 25,
  kMeetings = 0x3B96B1, kMeetingSize = 16, kMeetingCount = 96, kMet = 8, /* eight chances, then eight demons */
  kShops = 0x2AABD0, kShopCount = 36, kShopBank = 0x2A0000, /* pointers to item numbers up to FF */
  kPrices = 0x2AA9BE, /* a word for each, in tens */
  kItemRecords = 0x03A5DF, kItemSize = 8, kItemCurse = 6,
};
enum { kBox_Item = 1 }; /* the low four bits of its kind; the others are money, Magnetite and traps */
enum { kItems = 256, kFirstUsed = 0xD0, kFirstIncense = 0xEA, kIncenses = 6 };

/* ---- Items ---- */

typedef enum Sort { kSort_Sword, kSort_Gun, kSort_Ammo, kSort_Helm, kSort_Suit, kSort_Gloves, kSort_Boots, kSort_Used, kSorts } Sort;

static Sort SortOf(int item) {
  static const uint8_t kEnd[kSorts - 1] = {0x58, 0x70, 0x80, 0x94, 0xA8, 0xBC, kFirstUsed};
  int sort = 0;
  while (sort < kSorts - 1 && item >= kEnd[sort]) sort++;
  return (Sort)sort;
}

/* The swords that can be fused, and that of the smith. They stay where they are and turn up nowhere else. The key items
 * have numbers of their own and are in none of these tables. */
static bool IsNeeded(int item) { return (item >= 0x40 && item < 0x50) || item == 0x56 || item == 0xFF; }

/* There is only one of each, in a box. These trade places. */
static bool IsTreasure(int item) {
  static const uint8_t kTreasures[] = {0x55, 0x57, 0x6A, 0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x7E, 0x7F, 0x8F, 0x90, 0x92, 0xA3,
                                       0xA4, 0xA6, 0xB7, 0xB8, 0xBA, 0xCB, 0xCC, 0xCE, 0xCF};
  return memchr(kTreasures, item, sizeof(kTreasures)) != NULL;
}

/* Things every shop that has them should keep: they cure. */
static bool IsStaple(int item) {
  static const uint8_t kStaples[] = {0xDA, 0xDC, 0xDD, 0xDE, 0xE4};
  return memchr(kStaples, item, sizeof(kStaples)) != NULL;
}

/* The value at `x` on a line through points (x, y) that rise. */
typedef struct Point { int x, y; } Point;
static int Along(const Point *p, int x) { /* up to one with an x of 0 */
  if (x <= p[0].x) return p[0].y;
  for (; p[1].x; p++)
    if (x <= p[1].x) return p[0].y + (p[1].y - p[0].y) * (x - p[0].x) / (p[1].x - p[0].x);
  return p[0].y;
}

/* The level of a party that would usually carry it, or 0 if it is no gear. From where the shops are that sell it, and
 * from the levels of the demons that drop it. */
static int LevelOf(int item, int price) {
  static const Point kSwords[] = {{250, 3}, {450, 8}, {700, 13}, {1200, 16}, {1700, 21}, {2500, 25}, {3500, 33},
                                  {7500, 36}, {11000, 40}, {18000, 42}, {30000, 45}, {38000, 50}, {0, 0}};
  static const Point kGuns[] = {{600, 6}, {1200, 10}, {6000, 18}, {12000, 26}, {32000, 36}, {62000, 46}, {95000, 55},
                                {120000, 65}, {0, 0}};
  static const Point kAmmo[] = {{50, 3}, {1000, 10}, {1500, 18}, {2400, 26}, {4500, 40}, {6000, 55}, {13200, 65}, {0, 0}};
  static const Point kArmor[] = {{300, 6}, {1200, 12}, {2600, 19}, {3500, 27}, {5000, 33}, {7500, 37}, {12000, 42},
                                 {17000, 48}, {23000, 52}, {30000, 55}, {42000, 65}, {0, 0}};
  const Sort sort = SortOf(item);
  return sort == kSort_Used ? 0 : Along(sort == kSort_Sword ? kSwords : sort == kSort_Gun ? kGuns : sort == kSort_Ammo ? kAmmo : kArmor, price);
}

static struct {
  bool gear, used;
  int level, price;
  Sort sort;
} s_items[kItems];

static void ReadItems(void) {
  for (int i = 0; i < kItems; i++) {
    const uint8_t *price = MilRom(kPrices + 2 * (uint32_t)i);
    const bool cursed = i < kFirstUsed && (*MilRom(kItemRecords + kItemSize * (uint32_t)i + kItemCurse) & 0xF0) == 0xF0;
    memset(&s_items[i], 0, sizeof(s_items[i]));
    s_items[i].price = 10 * (price[0] | price[1] << 8);
    s_items[i].sort = SortOf(i);
    s_items[i].level = LevelOf(i, s_items[i].price);
    if (!s_items[i].price || IsNeeded(i) || IsTreasure(i)) continue;
    s_items[i].gear = i < kFirstUsed && !cursed;
    s_items[i].used = i >= kFirstUsed && (i < kFirstIncense || i >= kFirstIncense + kIncenses);
  }
}

/* ---- Luck ---- */

static uint32_t s_luck;

/* The same place holds the same in one playthrough, whatever else is shuffled. */
static void Begin(int number, int kind, int place) {
  s_luck = (uint32_t)number * 0x9E3779B1u ^ (uint32_t)(kind * 1000 + place + 1) * 0x85EBCA6Bu;
}
static int Below(int count) {
  s_luck += 0x6D2B79F5u;
  uint32_t t = (s_luck ^ s_luck >> 15) * (1u | s_luck);
  t = (t + (t ^ t >> 7) * (61u | t)) ^ t;
  return (int)((t ^ t >> 14) % (uint32_t)count);
}

/* Gear for a level: a little below it to a little above. Something of nearly every sort is left for all of them. */
static int SomeGear(int level) {
  int found[kItems], count = 0;
  for (int below = 10, above = 6; count < 5 && below < 100; below += 5, above += 3) {
    count = 0;
    for (int i = 0; i < kItems; i++)
      if (s_items[i].gear && s_items[i].level >= level - below && s_items[i].level <= level + above)
        found[count++] = i;
  }
  if (!count) {
    for (int i = 0; i < kItems; i++)
      if (s_items[i].gear) found[count++] = i;
  }
  return count ? found[Below(count)] : 0;
}
static int SomethingUsed(void) {
  int found[kItems], count = 0;
  for (int i = 0; i < kItems; i++) if (s_items[i].used) found[count++] = i;
  return count ? found[Below(count)] : kFirstIncense;
}
static int SomeIncense(void) { return kFirstIncense + Below(kIncenses); }

/* ---- The tables ---- */

/* How strong the demons are that one meets by chance around a square: there, or else on the whole floor. */
static int LevelOfMet(int x, int y) {
  MilMeeting met[kMet];
  int sum = 0, chances = 0;
  for (int i = MilDemon_MetAtStart(x, y, met, kMet) - 1; i >= 0; i--) {
    sum += *MilRom(kDemons + (uint32_t)met[i].number * kDemonSize + kDemonLevel) * met[i].chance;
    chances += met[i].chance;
  }
  return chances ? sum / chances : 0;
}
static int LevelAround(int x, int y) {
  enum { kUnknown = 35 };
  int left, top, right, bottom, level = LevelOfMet(x, y), sum = 0, count = 0;
  const int area = MilPlaces_Area(x, y);
  if (level || !MilPlaces_Bounds(area, &left, &top, &right, &bottom)) return level ? level : kUnknown;
  for (int j = top; j <= bottom; j++)
    for (int i = left; i <= right; i++)
      if (MilPlaces_Used(i, j) && MilPlaces_Area(i, j) == area && (level = LevelOfMet(i, j)) > 0) sum += level, count++;
  return count ? sum / count : kUnknown;
}

static void Boxes(int number) {
  enum { kInRow = 0x7F, kInColumn = 0x3F };
  uint8_t *treasures[kMostBoxes];
  int count = 0;
  for (int i = 0; i < kMostBoxes; i++) {
    uint8_t *box = MilRom(kBoxes + (uint32_t)i * kBoxSize);
    if (box[0] == 0xFF) break;
    const int item = box[kBoxItem];
    if ((box[kBoxKind] & 15) != kBox_Item || IsNeeded(item)) continue;
    if (IsTreasure(item)) {
      treasures[count++] = box + kBoxItem;
      continue;
    }
    Begin(number, 1, i);
    const int kind = Below(100);
    box[kBoxItem] = (uint8_t)(kind < 45 ? SomeIncense() : kind < 80 ? SomeGear(LevelAround(box[0] & kInRow, box[1] & kInColumn))
                                                                    : SomethingUsed());
  }
  Begin(number, 2, 0);
  for (int i = count - 1; i > 0; i--) {
    const int other = Below(i + 1);
    const uint8_t item = *treasures[i];
    *treasures[i] = *treasures[other], *treasures[other] = item;
  }
}

static void Drops(int number) {
  for (int i = 1; i < kDemonCount; i++) {
    uint8_t *demon = MilRom(kDemons + (uint32_t)i * kDemonSize);
    const int item = demon[kDrop];
    if (!(demon[kDropChance] & 15) || IsNeeded(item) || IsTreasure(item)) continue;
    Begin(number, 3, i);
    demon[kDrop] = (uint8_t)(item < kFirstUsed ? SomeGear(demon[kDemonLevel]) : Below(10) ? SomethingUsed() : SomeIncense());
  }
}

/* The items on sale there, and how many. NULL for a list that a shop before it has already: some share one. */
static uint8_t *Shop(int shop, int *count) {
  const uint8_t *at = MilRom(kShops + (uint32_t)shop * 2);
  for (int i = 0; i < shop; i++) {
    const uint8_t *before = MilRom(kShops + (uint32_t)i * 2);
    if (before[0] == at[0] && before[1] == at[1]) return *count = 0, NULL;
  }
  uint8_t *list = RomPtr(kShopBank | at[0] | at[1] << 8);
  for (*count = 0; list[*count] != 0xFF; ) ++*count;
  return list;
}

static bool SimilarPrice(int a, int b) {
  const int x = s_items[a].price, y = s_items[b].price;
  return x <= 2 * y && y <= 2 * x;
}

/* Everything that is sold trades places with something of its sort and about its price. So all of it is still sold, and
 * nothing twice in one shop. */
static void Shops(int number) {
  enum { kNear = 3 };
  bool sold[kItems] = {false};
  uint8_t instead[kItems];
  int count;
  for (int i = 0; i < kItems; i++) instead[i] = (uint8_t)i;
  for (int s = 0; s < kShopCount; s++)
    for (const uint8_t *list = Shop(s, &count), *end = list + count; list < end; list++) sold[*list] = true;
  for (int sort = 0; sort < kSorts; sort++) {
    int row[kItems], length = 0;
    for (int i = 0; i < kItems; i++) {
      if (!sold[i] || IsNeeded(i) || IsStaple(i) || (int)s_items[i].sort != sort) continue;
      int at = length++;
      for (; at > 0 && s_items[row[at - 1]].price > s_items[i].price; at--) row[at] = row[at - 1];
      row[at] = i;
    }
    Begin(number, 4, sort);
    for (int i = 0; i < length; i++) {
      const int most = i + kNear < length ? i + kNear : length - 1, other = i + Below(most - i + 1);
      const uint8_t item = instead[row[i]];
      /* A previous swap may have moved either item. Check both against the
       * original price at their destination so repeated swaps cannot drift. */
      if (!SimilarPrice(row[i], instead[row[other]]) || !SimilarPrice(row[other], item)) continue;
      instead[row[i]] = instead[row[other]], instead[row[other]] = item;
    }
  }
  for (int s = 0; s < kShopCount; s++)
    for (uint8_t *list = Shop(s, &count), *end = list + count; list < end; list++) *list = instead[*list];
}

/* How many levels above a demon its stand-in may be. Two more are a lot at level 5 and little at level 50. */
static int Gap(int level) {
  enum { kLeast = 2, kMost = 6 };
  const int gap = kLeast + level / 10;
  return gap < kMost ? gap : kMost;
}

static uint8_t *Met(int group, int place) { return MilRom(kMeetings + (uint32_t)(group * kMeetingSize + kMet + place)); }

/* Everybody who is met by chance somewhere trades places with somebody of about the same level. So all of them can
 * still be met. */
static void Demons(int number) {
  enum { kNear = 8 };
  uint8_t instead[kDemonCount + 1];
  int row[kDemonCount], level[kDemonCount], length = 0;
  bool there[kDemonCount + 1] = {false};
  MilDemon_MarkEncounters(there);
  instead[kDemonCount] = kDemonCount;
  for (int i = 0; i < kDemonCount; i++) {
    instead[i] = (uint8_t)i;
    level[i] = MilRom(kDemons + (uint32_t)i * kDemonSize)[kDemonLevel];
    if (!there[i] || !level[i]) continue;
    int at = length++;
    for (; at > 0 && level[row[at - 1]] > level[i]; at--) row[at] = row[at - 1];
    row[at] = i;
  }
  Begin(number, 5, 0);
  for (int i = 0; i < length; i++) {
    int most = i;
    while (most + 1 < length && most - i < kNear && level[row[most + 1]] <= level[row[i]] + Gap(level[row[i]])) most++;
    /* Who has come here from below may not move up again: the gap would add up. */
    int other = i + Below(most - i + 1);
    const uint8_t demon = instead[row[i]];
    if (level[demon] + Gap(level[demon]) < level[row[other]]) other = i;
    instead[row[i]] = instead[row[other]], instead[row[other]] = demon;
  }
  for (int i = 0; i < kMeetingCount; i++)
    for (int k = 0; k < kMet; k++) *Met(i, k) = instead[*Met(i, k)];
}

/* From the copy that was taken before the first change. */
static void Restore(uint32_t address, int size) {
  const uint8_t *stock = MilPatch_Stock() + ((address >> 16) << 15 | (address & 0x7FFF));
  memcpy(RomPtr(address), stock, (size_t)size);
}
static void RestoreAll(void) {
  Restore(MilRelease_At(kBoxes), kMostBoxes * kBoxSize);
  Restore(MilRelease_At(kDemons), kDemonCount * kDemonSize);
  Restore(MilRelease_At(kMeetings), kMeetingCount * kMeetingSize);
  for (int s = 0, count; s < kShopCount; s++) { /* only what is before the end can have changed */
    const uint8_t *at = MilRom(kShops + (uint32_t)s * 2);
    if (Shop(s, &count)) Restore((uint32_t)(kShopBank | at[0] | at[1] << 8), count);
  }
}

void MilRandomizer_Update(void) {
  static int s_things, s_demons, s_number;
  const bool on = MilRun_IsOn();
  const int things = on ? g_mil_config.randomizer : kMilRandomizer_Off;
  const int demons = on && g_mil_config.random_demons;
  const int number = things || demons ? MilRun_Take() : 0;
  if (things == s_things && demons == s_demons && number == s_number) return;
  if (!MilPatch_Stock()) return;
  RestoreAll();
  s_things = things, s_demons = demons, s_number = number;
  if (things) {
    ReadItems();
    Boxes(number); /* looks up whom one meets around them, so it comes before those trade places */
    Drops(number);
  }
  if (things == kMilRandomizer_FindsAndShops) Shops(number);
  if (demons) Demons(number);
}
