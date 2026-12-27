#include "game/forecast.h"

#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/difficulty.h"
#include "game/machine.h"
#include "game/trial.h"
#include "snes/interp816.h"

enum {
  kRecords = 0x1000, kRecord = 0x60, kFirstEnemy = 0x1540, kEnemies = 8, kAllRecords = 0x1840,
  kFlags = 0x00, kThere = 0x80 /* of the second byte */, kState = 0x02, kKind = 0x04, kHp = 0x10, kSkill = 0x55, kItem = 0x58,
  kDead = 0x8000, kGroup1 = 0x079F, kGroup2 = 0x07A1, kUser = 0xDA,
  kTakeHp = 0x3BB28D, kGiveHp = 0x3BBEA1, kTriple = 0x3BAEF5, kDouble = 0x3BAF0A,
  kTaken = 0x3BB1E1 /* X: twice the code of the affinity */, kTarget = 0x0578, kPeopleEnd = 0xC0,
};
enum { kThrows = 192, kThrowsAtOnce = 3, kMostBlows = 32, kConditions = 16, kCodes = 16, kPlain = 8, kSlots = 12 };

typedef struct Key { int actor, order, id, group; uint32_t fight; } Key;
typedef struct Slot {
  Key key;
  bool used, failed;
  unsigned last_asked;
  int throws, struck, healed, returned, fallen, least, most, blows_least, blows_most, caused[kConditions], code[kCodes];
} Slot;

static struct {
  MilMachine *machine;
  Slot slot[kSlots];
  unsigned clock;
  uint32_t dice;
  int code[kCodes];
  int blow[kMostBlows], blows; /* of the attack that is running; 0 for a critical one */
  bool critical, healed, returned;
} s;

static int Word(const uint8_t *ram, int at) { return ram[at] | ram[at + 1] << 8; }

static bool Watch(MilMachine *m, uint32_t at) {
  if (at != kTakeHp && at != kGiveHp && at != kTriple && at != kDouble && at != kTaken) return false;
  const struct Interp816 *cpu = MilMachine_Cpu(m);
  if (at == kTaken && Word(MilMachine_Ram(m), kTarget) >= kPeopleEnd) s.code[cpu->x >> 1 & (kCodes - 1)]++;
  if (at == kTakeHp && cpu->a) {
    if (cpu->y + kRecords < kFirstEnemy) s.returned = true;
    else if (s.blows < kMostBlows) s.blow[s.blows++] = s.critical ? 0 : MilDifficulty_Damage(MilMachine_Ram(m), Word(MilMachine_Ram(m), kUser), cpu->y, cpu->a);
    s.critical = false;
  }
  if (at == kTriple || at == kDouble) s.critical = true;
  if (at == kGiveHp && cpu->y + kRecords >= kFirstEnemy) s.healed = true;
  return false;
}

static bool IsUp(const uint8_t *record) { return record[kFlags + 1] & kThere && !(Word(record, kState) & kDead) && Word(record, kHp); }

static void Throw(Slot *slot) {
  const uint8_t *ram = MilMachine_Ram(s.machine);
  const MilTrial trial = {slot->key.actor, slot->key.order, slot->key.id, slot->key.group};
  memset(s.code, 0, sizeof(s.code));
  s.blows = 0, s.critical = s.healed = s.returned = false;
  if (!MilTrial_Run(s.machine, g_ram, &trial, Watch, &s.dice)) {
    slot->failed = true;
    return;
  }
  bool any = s.blows > 0;
  int causes = 0;
  for (int i = 0; i < kEnemies; i++) {
    const uint8_t *before = &g_ram[kFirstEnemy + i * kRecord], *after = &ram[kFirstEnemy + i * kRecord];
    if (!IsUp(before)) continue;
    if (!IsUp(after)) slot->fallen++, any = true;
    causes |= Word(after, kState) & ~Word(before, kState);
  }
  for (int bit = 0; bit < kConditions - 1; bit++) slot->caused[bit] += causes >> bit & 1;
  if (causes) any = true;
  slot->throws++, slot->struck += any, slot->healed += s.healed, slot->returned += s.returned;
  for (int i = 0; i < kCodes; i++) slot->code[i] += s.code[i];
  for (int i = 0; i < s.blows; i++) {
    if (!s.blow[i]) continue;
    if (!slot->least || s.blow[i] < slot->least) slot->least = s.blow[i];
    if (s.blow[i] > slot->most) slot->most = s.blow[i];
  }
  if (!s.blows) return;
  if (!slot->blows_least || s.blows < slot->blows_least) slot->blows_least = s.blows;
  if (s.blows > slot->blows_most) slot->blows_most = s.blows;
}

/* Everybody's records, active wards, moon phase, group headers and what the settings make of a blow. */
static uint32_t Fight(void) {
  enum { kMoon = 0x030F, kBattleHead = 0x079F, kBattleHeadEnd = 0x07AC, kWards = 0x08E8, kWardsEnd = 0x08EC };
  uint32_t hash = 2166136261u;
  for (int i = kRecords; i < kAllRecords; i++) {
    const int field = (i - kRecords) % kRecord;
    if (field != 8 && field != 9 && field != kSkill && field != kItem && field != kItem + 1)
      hash = (hash ^ g_ram[i]) * 16777619u;
  }
  for (int i = kWards; i < kWardsEnd; i++) hash = (hash ^ g_ram[i]) * 16777619u;
  for (int i = kBattleHead; i < kBattleHeadEnd; i++) hash = (hash ^ g_ram[i]) * 16777619u;
  hash = (hash ^ g_ram[kMoon]) * 16777619u;
  hash = (hash ^ (uint32_t)(g_mil_config.bugfixes != 0)) * 16777619u;
  hash = (hash ^ (uint32_t)(g_mil_config.difficulty << 8 | g_mil_config.damage_dealt)) * 16777619u;
  return hash;
}

static Slot *Find(const Key *key) {
  Slot *oldest = s.slot;
  for (int i = 0; i < kSlots; i++) {
    Slot *slot = &s.slot[i];
    if (slot->used && !memcmp(&slot->key, key, sizeof(*key))) return slot;
    if (!slot->used || slot->last_asked < oldest->last_asked) oldest = slot;
    if (!oldest->used) break;
  }
  memset(oldest, 0, sizeof(*oldest));
  oldest->key = *key, oldest->used = true;
  return oldest;
}

MilForecastState MilForecast_Attack(int actor, MilOrder order, int id, int group, MilForecast *out) {
  if (order == kMilOrder_None) return kMilForecast_None;
  if (!s.machine && !(s.machine = MilTrial_New())) return kMilForecast_None;
  Key key;
  memset(&key, 0, sizeof(key));
  key.actor = actor, key.order = order, key.id = order >= kMilOrder_Extra ? id : 0, key.group = group, key.fight = Fight();
  Slot *slot = Find(&key);
  slot->last_asked = ++s.clock;
  if (!slot->throws) s.dice = 0x9E3779B9u; /* the same for the same question */
  for (int i = 0; i < kThrowsAtOnce && slot->throws < kThrows && !slot->failed; i++) Throw(slot);
  if (slot->failed) return kMilForecast_None;
  if (slot->throws < kThrows) return kMilForecast_Working;
  memset(out, 0, sizeof(*out));
  const int half = kThrows / 2;
  out->hit_percent = (slot->struck * 100 + half) / kThrows;
  out->heals_percent = (slot->healed * 100 + half) / kThrows;
  out->hurts_us_percent = (slot->returned * 100 + half) / kThrows;
  out->least = slot->least, out->most = slot->most;
  out->blows_least = slot->blows_least, out->blows_most = slot->blows_most;
  out->fells_tenths = (slot->fallen * 10 + half) / kThrows;
  for (int bit = 0; bit < kConditions; bit++) {
    const int percent = (slot->caused[bit] * 100 + half) / kThrows;
    if (percent > out->condition_percent) out->condition_percent = percent, out->condition = 1 << bit;
  }
  int code = kPlain;
  for (int i = 0; i < kCodes; i++) if (slot->code[i] > slot->code[code]) code = i;
  out->takes = MilDemon_CodeTakes(code);
  return kMilForecast_Ready;
}
