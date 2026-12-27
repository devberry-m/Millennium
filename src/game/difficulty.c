#include "game/difficulty.h"

#include "common_rtl.h"
#include "config/runtime_config.h"

enum { kRecords = 0x1000, kRecordSize = 0x60, kId = 0x04, kLevel = 0x0A, kEnemies = 0x540, kEnemiesEnd = 0x840, kFirstBoss = 0x100 };

/* Percent for enemies of level 1, kMiddle and kHighest, and in between in proportion. */
typedef struct Curve { int low, middle, high; } Curve;
enum { kMiddle = 45, kHighest = 90 };

typedef struct Rules {
  Curve taken, dealt;           /* ordinary enemies */
  Curve boss_taken, boss_dealt;
  int guard;                    /* turns for which a boss cannot be held again */
  Curve second_turn;            /* percent of its health below which a boss gets one */
  Curve cunning;                /* percent of its turns in which an enemy thinks */
  int boss_cunning;
} Rules;

/* Found with many simulated fights in the game's own code. */
static const Rules kRules[kMilDifficultyCount] = {
  [kMilDifficulty_Easy] = {
    .taken = {65, 65, 65}, .dealt = {130, 130, 130}, .boss_taken = {65, 65, 65}, .boss_dealt = {130, 130, 130},
  },
  [kMilDifficulty_Normal] = {
    .taken = {100, 100, 100}, .dealt = {100, 100, 100}, .boss_taken = {100, 100, 100}, .boss_dealt = {100, 100, 100},
  },
  [kMilDifficulty_Hard] = {
    .taken = {115, 125, 130}, .dealt = {95, 90, 85}, .boss_taken = {115, 125, 115}, .boss_dealt = {95, 90, 92},
    .guard = 1, .cunning = {10, 30, 30}, .boss_cunning = 100,
  },
  [kMilDifficulty_Merciless] = {
    .taken = {125, 135, 140}, .dealt = {90, 85, 80}, .boss_taken = {125, 135, 125}, .boss_dealt = {90, 85, 88},
    .guard = 2, .second_turn = {25, 35, 40}, .cunning = {15, 40, 40}, .boss_cunning = 100,
  },
};

static const Rules *Now(void) {
  const int chosen = g_mil_config.difficulty;
  return &kRules[chosen < 0 || chosen >= kMilDifficultyCount ? kMilDifficulty_Normal : chosen];
}

static int At(Curve c, int level) {
  if (level < 1) level = 1;
  if (level > kHighest) level = kHighest;
  return level < kMiddle ? c.low + (c.middle - c.low) * (level - 1) / (kMiddle - 1)
                         : c.middle + (c.high - c.middle) * (level - kMiddle) / (kHighest - kMiddle);
}

int MilDifficulty_TakenPercent(int level, bool boss) { return At(boss ? Now()->boss_taken : Now()->taken, level); }
int MilDifficulty_DealtPercent(int level, bool boss) { return At(boss ? Now()->boss_dealt : Now()->dealt, level); }

/* Bosses of the same level are far from equally strong. These are hard enough already, and so are the last ones, which is
 * why the curves for bosses come down again: how much less they hit on Hard and Merciless, in percent. */
static int Milder(int demon) {
  static const struct { unsigned short demon; unsigned char percent; } kMilder[] = {
    {0x113, 25} /* Hecate */, {0x114, 20} /* Atavaka */, {0x11D, 10} /* Sandila */, {0x11E, 30} /* Indara */,
    {0x120, 25} /* Makura */, {0x128, 10} /* Kuzuryu */, {0x129, 25} /* Tzabaoth */, {0x12A, 20} /* Shaddai */,
    {0x133, 15} /* Hell's Angel */, {0x134, 30} /* Matador */,
  };
  for (size_t i = 0; g_mil_config.difficulty > kMilDifficulty_Normal && i < sizeof(kMilder) / sizeof(*kMilder); i++)
    if (kMilder[i].demon == demon) return 100 - kMilder[i].percent;
  return 100;
}

int MilDifficulty_Damage(const uint8_t *ram, int attacker, int target, int damage) {
  enum { kMost = 0x7FFF, kWhole = 100 * 100 };
  const bool enemy = attacker >= kEnemies;
  if (damage <= 0 || enemy == (target >= kEnemies) || attacker < 0 || attacker >= kEnemiesEnd || target >= kEnemiesEnd ||
      attacker % kRecordSize || target % kRecordSize) return damage;
  const uint8_t *foe = &ram[kRecords + (enemy ? attacker : target)];
  const int level = foe[kLevel];
  const int number = foe[kId] | foe[kId + 1] << 8;
  const bool boss = number >= kFirstBoss;
  const int percent = enemy ? MilDifficulty_TakenPercent(level, boss) * Milder(number) / 100 * g_mil_config.damage_taken
                            : MilDifficulty_DealtPercent(level, boss) * g_mil_config.damage_dealt;
  if (percent == kWhole) return damage;
  const int64_t scaled = ((int64_t)damage * percent + kWhole / 2) / kWhole;
  return scaled < 1 ? 1 : scaled > kMost ? kMost : (int)scaled;
}

int MilDifficulty_BossGuard(void) { return Now()->guard; }

bool MilDifficulty_BossActsTwice(int level, int hp, int max_hp) {
  return hp > 0 && hp * 100 < max_hp * At(Now()->second_turn, level);
}

int MilDifficulty_Cunning(int level, bool boss) { return boss ? Now()->boss_cunning : At(Now()->cunning, level); }

/* From the levels of the bosses that come next, and some room above them. translations/en/journal.txt tells the story in
 * its order. */
int MilDifficulty_LevelCap(void) {
  enum { kFlags = 0x0E00, kNoLimit = 99 };
  /* What has happened, and how far one can go from there. All that hold count, for much can be done in any order. */
  static const struct { unsigned char flag, level; } kSteps[] = {
    {0x09 /* the final of Valhalla */, 20}, {0x0F /* the Center */, 27}, {0x16 /* Holy Town is saved */, 30},
    {0x1E /* the false Messiah */, 35}, {0x28 /* the underground world */, 45}, {0x37 /* the rock door */, 55},
    {0x46 /* the watchtower */, 60}, {0x49 /* Petersen */, 60}, {0x5C /* the demon world */, 72},
    {0x74 /* Tiferet */, 78}, {0x93 /* Chokmah */, 88},
    {0x96, kNoLimit}, {0xCC, kNoLimit}, {0x7D, kNoLimit}, {0x65, kNoLimit}, /* Keter Castle, on each side */
  };
  int limit = 14;
  for (unsigned i = 0; i < sizeof(kSteps) / sizeof(*kSteps); i++)
    if (g_ram[kFlags + kSteps[i].flag / 8] >> kSteps[i].flag % 8 & 1 && kSteps[i].level > limit)
      limit = kSteps[i].level;
  return limit;
}

/* By the game's numbers for bosses and skills: see demon.1XX and skill.XX in translations/en/names.txt. Each fits who the
 * boss is, and is of a kind it has not got: an ailment where there was only damage, a blow at everybody where there was
 * none, something against those who raise their defense. */
int MilDifficulty_BossMove(int demon) {
  enum { kMoves = 0x35 };
  static const unsigned char kMove[kMoves] = {
    [0x00] = 0x5F /* Red Bear: Howl */,             [0x01] = 0x0E /* Mercurius: Mazan */,
    [0x02] = 0x41 /* Basilisk: Petra Eye */,        [0x03] = 0x4F /* King Frost: Icebound */,
    [0x04] = 0x5F /* Deminandi: Howl */,            [0x05] = 0x0B /* Betelgeuse: Mazionga */,
    [0x06] = 0x0E /* Messiah: Mazan */,             [0x07] = 0x10 /* Janus: Tentarafoo */,
    [0x08] = 0x5B /* Messiah: Shock Wave */,        [0x09] = 0x0E /* Messiah: Mazan */,
    [0x0A] = 0x1A /* Baphomet: Mudoon */,           [0x0B] = 0x76 /* Sarutahiko: Wild Dance */,
    [0x0C] = 0x0F /* Messiah: Mazanma */,           [0x0D] = 0x50 /* Belphegor: Poison Mist */,
    [0x0E] = 0x0B /* Messiah: Mazionga */,          [0x0F] = 0x1C /* Uriel: Mahama */,
    [0x10] = 0x0F /* Raphael: Mazanma */,           [0x11] = 0x51 /* Michael: Holy Light */,
    [0x12] = 0x10 /* Lucifuge: Tentarafoo */,       [0x13] = 0x07 /* Hecate: Mabufula */,
    [0x14] = 0x5C /* Atavaka: Divine Wrath */,      [0x15] = 0x03 /* Master Therion: Maragion */,
    [0x16] = 0x4D /* Abaddon: Poison Breath */,     [0x17] = 0x1A /* Astaroth: Mudoon */,
    [0x18] = 0x07 /* Kumbhira: Mabufula */,         [0x19] = 0x76 /* Vajra: Wild Dance */,
    [0x1A] = 0x7E /* Mihira: Rampage */,            [0x1B] = 0x8D /* Andira: Hades Wave */,
    [0x1C] = 0x0B /* Majira: Mazionga */,           [0x1D] = 0x5B /* Sandila: Shock Wave */,
    [0x1E] = 0x0F /* Indara: Mazanma */,            [0x1F] = 0x5F /* Pajira: Howl */,
    [0x20] = 0x5B /* Makura: Shock Wave */,         [0x21] = 0x50 /* Sindura: Poison Mist */,
    [0x22] = 0x7E /* Catura: Rampage */,            [0x23] = 0x07 /* Vikarala: Mabufula */,
    [0x24] = 0x0B /* Tiamat: Mazionga */,           [0x25] = 0x76 /* Virocana: Wild Dance */,
    [0x26] = 0x8D /* Mara: Hades Wave */,           [0x27] = 0x12 /* Lucifer: Megidolaon */,
    [0x28] = 0x50 /* Kuzuryu: Poison Mist */,       [0x29] = 0x51 /* Tzabaoth: Holy Light */,
    [0x2A] = 0x5C /* Shaddai: Divine Wrath */,      [0x2B] = 0x51 /* Elohim: Holy Light */,
    [0x2C] = 0x52 /* Satan: Evil Gleam */,          [0x2D] = 0x5C /* YHVH: Divine Wrath */,
    [0x2E] = 0x5C /* YHVH: Divine Wrath */,         [0x2F] = 0x12 /* Beelzebub: Megidolaon */,
    [0x30] = 0x10 /* Alice: Tentarafoo */,          [0x31] = 0x50 /* Ghost Q: Poison Mist */,
    [0x32] = 0x50 /* Old Man of Time: Poison Mist */, [0x33] = 0x0B /* Hell's Angel: Mazionga */,
    [0x34] = 0x76 /* Matador: Wild Dance */,
  };
  const int boss = demon - kFirstBoss;
  return g_mil_config.difficulty == kMilDifficulty_Merciless && boss >= 0 && boss < kMoves ? kMove[boss] : -1;
}
