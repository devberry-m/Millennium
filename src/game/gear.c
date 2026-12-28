#include "game/gear.h"

#include "common_rtl.h"
#include "game/ask.h"
#include "rom/release.h"

enum {
  kRecords = 0x1000, kRecordSize = 0x60, kUsed = 0x8000, kWorn = 0x31, kNothing = 0xFF, kSlots = 7, kGun = 1, kAmmunition = 2,
  kStats = 0x19, kBonuses = 0x1F, kStatCount = 6,
  kMenuPerson = 0x0638,    /* whose menu it is: where the record begins */
  kMayWear = 0x00C3E7,     /* the item in A; carry set if not */
  kWorkOut = 0x00C58A,     /* all figures of the record in X */
};
static const uint8_t kSlotEnd[kSlots] = {0x58, 0x70, 0x80, 0x94, 0xA8, 0xBC, 0xD0}; /* as at $00:C67B */
static const char *const kStatNames[kStatCount] = {"Strength", "Wisdom", "Magic", "Vitality", "Speed", "Luck"};
static const struct { const char *name; int at; } kFigures[] = {
  {"Sword attack", 0x39}, {"Sword accuracy", 0x3B}, {"Gun attack", 0x41}, {"Gun accuracy", 0x43}, {"Defense", 0x45},
  {"Evasion", 0x47}, {"Magic power", 0x49}, {"Magic effect", 0x4B}, {"Most HP", 0x12}, {"Most MP", 0x16},
};

static int Slot(int item) {
  for (int i = 0; item >= 0 && i < kSlots; i++)
    if (item < kSlotEnd[i]) return i;
  return -1;
}

static const uint8_t *Person(int person) {
  const uint8_t *r = &g_ram[kRecords + person * kRecordSize];
  return (r[0] | r[1] << 8) & kUsed ? r : NULL;
}

static int Stat(const uint8_t *record, int stat) { return record[kStats + stat] + (int8_t)record[kBonuses + stat]; }
static int Word(const uint8_t *at) { return at[0] | at[1] << 8; }

const char *MilGear_Lacks(int person, int item) {
  const uint8_t *r = Person(person);
  const int slot = Slot(item);
  if (r && slot == kGun && r[kWorn + kAmmunition] == kNothing) return "ammunition";
  return r && slot == kAmmunition && r[kWorn + kGun] == kNothing ? "a gun" : NULL;
}

int MilGear_Worn(int person, int item) {
  const uint8_t *r = Person(person);
  const int slot = Slot(item);
  return r && slot >= 0 && r[kWorn + slot] != kNothing ? r[kWorn + slot] : -1;
}

MilWear MilGear_Try(int person, int item, MilGearChange *changes, int *count) {
  const int slot = Slot(item), at = person * kRecordSize;
  const uint8_t *now = Person(person);
  *count = 0;
  if (!now || slot < 0) return kMilWear_Nothing;
  if (now[kWorn + slot] == item) return kMilWear_Worn;
  const int worn = now[kWorn + slot];
  if (worn != kNothing && (*MilRom(0x03A5DE + 8u * (uint32_t)worn + 7u) & 0xF0)) return kMilWear_Cannot;
  uint8_t *then = MilAsk_Begin() + kRecords + at;
  MilAsk_SetWord(kMenuPerson, at);
  bool refused;
  if (!MilAsk_Call(kMayWear, (uint16_t)item, 0, &refused)) return kMilWear_Nothing;
  if (refused) return kMilWear_Cannot;
  then[kWorn + slot] = (uint8_t)item;
  if (!MilAsk_Call(kWorkOut, 0, (uint16_t)at, NULL)) return kMilWear_Nothing;
  for (unsigned i = 0; i < sizeof(kFigures) / sizeof(*kFigures); i++) {
    const int a = Word(now + kFigures[i].at), b = Word(then + kFigures[i].at);
    if (a != b) changes[(*count)++] = (MilGearChange){kFigures[i].name, a, b};
  }
  for (int i = 0; i < kStatCount; i++)
    if (Stat(now, i) != Stat(then, i)) changes[(*count)++] = (MilGearChange){kStatNames[i], Stat(now, i), Stat(then, i)};
  return kMilWear_Can;
}
