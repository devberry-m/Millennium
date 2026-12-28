#include "game/describe.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "patches/bugfixes.h"
#include "rom/release.h"
#include "ui/script.h"

/* ROM: records of what is worn, of what is used and of skills, and the messages the game explains them with. */
enum {
  kGear = 0x03A5DE, kGearSize = 8, kUsable = 0x03AC5E, kUsableSize = 4, kSkills = 0x04C1B6, kSkillSize = 6,
  kItemTypes = 0x03AD1A, kSkillTypes = 0x04C576, /* four bits each, the first in the high ones, counted from 1 */
  kTypeNames = 0x2AA195, kUsableWords = 0x2A9EB4, kSkillWords = 0x2AA0B5, kFirstExplained = 0x1D, kLastExplained = 0x3F,
  kTargets = 0x2A9DB1, kAilments = 0x2A9E32, kGuards = 0x2A9E72, kWhen = 0x2A9F99,
  kFirstArmor = 0x80, kArmorTypes = 11, kUsableTypes = 15, kSkillTypeNames = 19,
};
/* Of a piece of gear. */
enum { kWearer, kAttack, kAccuracy, kHits, kStats, kEffect = 7 };
enum { kMen = 0x80, kWomen = 0x40, kLaw = 1, kNeutral = 2, kChaos = 4, kAnybody = 7 };
/* Of a skill. */
enum { kPower = 1, kTarget, kCost, kCauses };
/* WRAM: what is being explained, and the page of it. */
enum { kItem = 0x0566, kSkill = 0x057E, kPageNumber = 0x0612 };
/* Messages. */
enum { kType = 0x3005, kAppraisal = 0x3009, kSpellType = 0x3017, kFirstStat = 0x300C, kLastStat = 0x3011, kNoAilment = 0x301A,
       kParty = 0x3053, kWholeParty = 0x3052, kPlayers = 0x3056, kEnemies = 0x3057, kNothing = 0x0079 };

static const char *const kStat[6] = {"Strength", "Wisdom", "Magic", "Vitality", "Speed", "Luck"};
static const char *const kShortStat[6] = {"Str", "Wis", "Mag", "Vit", "Spd", "Luck"};

static int Rom(uint32_t at) { return *MilRom(at); }
static int RomWord(uint32_t at) { return Rom(at) | Rom(at + 1) << 8; }
static int Nibble(uint32_t table, int index) { return (Rom(table + (uint32_t)index / 2) >> (index & 1 ? 0 : 4) & 15) - 1; }

static int Gear(int item, int field) { return Rom(kGear + kGearSize * (uint32_t)item + (uint32_t)field); }
static int Usable(int item, int field) { return Rom(kUsable + kUsableSize * (uint32_t)(item - kMilFirstUsable) + (uint32_t)field); }
static int Skill(int skill, int field) { return Rom(kSkills + kSkillSize * (uint32_t)skill + (uint32_t)field); }

/* The English of a message, or "". */
static const char *Words(int number) {
  static char text[4][256];
  static int turn;
  char *out = text[turn = (turn + 1) % 4];
  const MilSaying saying = {.number = (uint16_t)number, .shown = 0xFFFF};
  if (!MilScript_Say(&saying, out, sizeof(text[0]), NULL)) *out = 0;
  for (char *s = out; *s; s++) *s = *s == '\f' ? ' ' : *s;
  return out;
}

typedef struct Text {
  char *out;
  size_t size, length;
  bool full;
} Text;

static void Add(Text *t, const char *between, const char *format, ...) {
  char fact[96];
  va_list args;
  va_start(args, format);
  vsnprintf(fact, sizeof(fact), format, args);
  va_end(args);
  const size_t need = strlen(fact) + (t->length ? strlen(between) : 0);
  if (!*fact || t->full || t->length + need >= t->size) {
    t->full |= *fact != 0;
    return;
  }
  t->length += (size_t)snprintf(t->out + t->length, t->size - t->length, "%s%s", t->length ? between : "", fact);
}
#define FACT(...) Add(&t, " \xC2\xB7 ", __VA_ARGS__)

static int ItemType(int item) {
  const int type = Nibble(kItemTypes, item);
  return type < 0 ? -1 : type + (item < kFirstArmor ? 0 : item < kMilFirstUsable ? kArmorTypes : kUsableTypes);
}

static const char *TypeName(int type) { return type < 0 ? "" : Words(RomWord(kTypeNames + 2 * (uint32_t)type)); }

/* How many are hit, by the low bits of the byte. */
static const char *Count(int target) { return Words(RomWord(kTargets + 2 * (uint32_t)(target & 15))); }

/* The same as it turns out, or NULL for a single one: the game strikes before it looks at the number, so that 0 is as
 * good as 1 ($3B:C3A5). */
static const char *Blows(int target) {
  enum { kOne = 0, kNoneOrOne = 2, kSeldomNone = 3, kOneOrTwo = 4, kUpToTwo = 6, kUpToSeven = 14 };
  switch (target & 15) {
    case kOne: case kNoneOrOne: case kSeldomNone: return NULL;
    case kUpToTwo: return Count(kOneOrTwo);
    case kUpToSeven: return "1-7";
    default: return Count(target);
  }
}

/* Six numbers of four bits. */
static int StatOf(int item, int stat) { return Gear(item, kStats + stat / 2) >> (stat & 1 ? 0 : 4) & 15; }

/* ---- Descriptions ---- */

int MilDescribe_Cost(int skill, int most_hp, bool *in_hp) {
  enum { kFirstBlow = 0x68 }; /* as at $00:D729 */
  *in_hp = skill >= kFirstBlow;
  if (skill < 0 || skill >= kMilSkills) return 0;
  return *in_hp && most_hp ? most_hp * Skill(skill, kCost) / 100 : Skill(skill, kCost);
}

/* Own sentences, for what the game tells little or nothing of: translations/en/descriptions.txt. */
enum { kDescribed = 0x12C /* items; those from kMilItems on only have a sentence */, kSentence = 128 };
static char s_items[kDescribed][kSentence], s_skills[kMilSkills][kSentence];
static char s_fixed_items[kDescribed][kSentence], s_fixed_skills[kMilSkills][kSentence]; /* once mended */

static void AddLine(char *line) {
  static const struct { const char *key; char (*table)[kSentence]; int count; } kTables[] = {
    {"item.", s_items, kDescribed}, {"skill.", s_skills, kMilSkills}, {"fixed.item.", s_fixed_items, kDescribed},
    {"fixed.skill.", s_fixed_skills, kMilSkills}};
  for (size_t i = 0; i < sizeof(kTables) / sizeof(*kTables); i++) {
    const size_t key = strlen(kTables[i].key);
    if (strncmp(line, kTables[i].key, key)) continue;
    char *end;
    const long index = strtol(line + key, &end, 16);
    if (end == line + key || *end != ' ' || index < 0 || index >= kTables[i].count) return;
    end += strspn(end, " ");
    end[strcspn(end, "\r\n")] = 0;
    snprintf(kTables[i].table[index], kSentence, "%s", end);
  }
}

/* What has to be mended for the other sentence to be true. */
static MilFault FaultOf(bool skill, int index) {
  if (!skill) return kMilFault_Armor;
  switch (index) {
    case 0x1F: case 0x26: return kMilFault_Accuracy;
    case 0x21: return kMilFault_Dekaja;
    case 0x22: return kMilFault_Rikaja;
    case 0x57: case 0x58: return kMilFault_Breath;
    case 0x59: case 0x5A: return kMilFault_Walls;
    default: return kMilFault_Judgment;
  }
}

static bool Sentence(char (*table)[kSentence], int index, char *out, size_t size) {
  static bool loaded;
  if (!loaded) {
    loaded = true;
    FILE *f = fopen("translations/en/descriptions.txt", "r");
    char line[512];
    while (f && fgets(line, sizeof(line), f)) AddLine(line);
    if (f) fclose(f);
  }
  char (*fixed)[kSentence] = table == s_items ? s_fixed_items : s_fixed_skills;
  if (*fixed[index] && MilBugfixes_IsMended(FaultOf(table == s_skills, index))) table = fixed;
  snprintf(out, size, "%s", table[index]);
  return *out != 0;
}

bool MilDescribe_Item(int item, char *out, size_t size) {
  *out = 0;
  if (item < 0 || item >= kDescribed || item == kMilItems - 1) return false;
  if (Sentence(s_items, item, out, size)) return true;
  if (item < kMilFirstUsable || item >= kMilItems) return false;
  const uint32_t at = kUsableWords + 4 * (uint32_t)(item - kMilFirstUsable);
  const int more = RomWord(at + 2);
  const char *words = Words(RomWord(at));
  snprintf(out, size, "%s%s%s", words, more != kNothing ? " " : "", more != kNothing ? Words(more) : "");
  return *out != 0;
}

bool MilDescribe_Skill(int skill, char *out, size_t size) {
  *out = 0;
  if (skill < 0 || skill >= kMilSkills) return false;
  if (Sentence(s_skills, skill, out, size)) return true;
  if (skill < kFirstExplained || skill > kLastExplained) return false;
  snprintf(out, size, "%s", Words(RomWord(kSkillWords + 2 * (uint32_t)(skill - kFirstExplained))));
  return *out != 0;
}

static void Wearers(Text *out, int who) {
  Text t = *out;
  static const char *const kSides[8] = {"", "Law", "Neutral", "Law or Neutral", "Chaos", "Law or Chaos", "Neutral or Chaos"};
  const int sides = who & kAnybody;
  if (!(who & kWomen)) FACT("men only");
  if (!(who & kMen)) FACT("women only");
  if (sides && sides != kAnybody) FACT("%s only", kSides[sides]);
  *out = t;
}

void MilDescribe_ItemFacts(int item, char *out, size_t size) {
  Text t = {out, size};
  *out = 0;
  if (item < 0 || item >= kMilItems - 1) return;
  FACT("%s", TypeName(ItemType(item)));
  if (item < kMilFirstUsable) {
    const bool armor = item >= kFirstArmor;
    const int effect = Gear(item, kEffect);
    FACT(armor ? "Defense %d" : "Attack %d", Gear(item, kAttack));
    if (Gear(item, kAccuracy)) FACT(armor ? "Evasion %d" : "Accuracy %d", Gear(item, kAccuracy));
    if (armor && Gear(item, kHits)) FACT("%s", Words(RomWord(kGuards + 2 * (uint32_t)(Gear(item, kHits) & 15))));
    if (!armor && Blows(Gear(item, kHits))) FACT("Hits %s", Blows(Gear(item, kHits)));
    for (int i = 0; i < 6; i++)
      if (StatOf(item, i)) FACT("%s +%d", kStat[i], StatOf(item, i));
    if (!armor && effect & 15) FACT("causes %s", Words(RomWord(kAilments + 2 * (uint32_t)(effect & 15))));
    if (effect >> 4) FACT("cursed");
    Wearers(&t, Gear(item, kWearer));
  } else {
    FACT("%s", Words(RomWord(kWhen + 2 * (uint32_t)(Usable(item, 0) >> 4))));
  }
}

const char *MilDescribe_KindName(int kind) {
  static const char *const kKinds[16] = {"Sword", "Gun", "Fire", "Ice", "Electric", "Force", "Nerve", "Expel", "Death",
                                         "Mind", "Bind", "Charge", "Dex", "Kick", "Special", NULL};
  return kKinds[kind & 15];
}

const char *MilDescribe_Kind(int skill) {
  return skill < 0 || skill >= kMilSkills ? NULL : MilDescribe_KindName(Skill(skill, 0) & 15);
}

enum { kOwnSide = 0x80 };
bool MilDescribe_IsAttack(int skill) {
  return skill >= 0 && skill < kMilSkills && !(Skill(skill, kTarget) & kOwnSide);
}

/* The conditions a skill brings or takes away, from the first bit on. */
static int Conditions(int skill) { return Skill(skill, kCauses) | Skill(skill, kCauses + 1) << 8; }

void MilDescribe_SkillFacts(int skill, char *out, size_t size) {
  enum { kAll = 0xFF, kAllFoes = 15, kInBattle = 2 };
  Text t = {out, size};
  *out = 0;
  if (skill < 0 || skill >= kMilSkills) return;
  const int target = Skill(skill, kTarget), power = Skill(skill, kPower);
  const char *kind = MilDescribe_Kind(skill);
  if (skill <= kLastExplained) kind = TypeName(Nibble(kSkillTypes, skill) + kSkillTypeNames);
  if (kind) FACT("%s", kind);
  bool in_hp;
  const int cost = MilDescribe_Cost(skill, 0, &in_hp);
  if (cost) FACT(in_hp ? "%d%% of max HP" : "%d MP", cost);
  if (power) FACT("Power %d", power);
  if (skill < kFirstExplained || skill > kLastExplained) {
    if (target & kOwnSide) FACT(target == kAll ? "the whole party" : "1 ally");
    else if (target == kAllFoes) FACT("all enemies");
    else FACT(Blows(target) ? "%s enemies" : "1 enemy", Blows(target));
    for (int bit = 15; bit >= 0; bit--)
      if (Conditions(skill) >> bit & 1 && !(target & kOwnSide))
        FACT("causes %s", Words(RomWord(kAilments + 2 * (uint32_t)(15 - bit))));
  }
}

/* ---- The game's own pages ---- */

/* Three lines of 24 letters. */
static void Table(char *out, size_t size, const char *format, ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(out, size, format, args);
  va_end(args);
}

static void StatPage(int item, char *out, size_t size) {
  Table(out, size, "When equipped:\n%s +%d   %s +%d   %s +%d\n%s +%d   %s +%d   %s +%d", kShortStat[0], StatOf(item, 0),
        kShortStat[1], StatOf(item, 1), kShortStat[2], StatOf(item, 2), kShortStat[3], StatOf(item, 3), kShortStat[4],
        StatOf(item, 4), kShortStat[5], StatOf(item, 5));
}

static void ItemPage(int item, int page, char *out, size_t size) {
  if (item < 0 || item >= kMilItems - 1) {
    *out = 0;
    return;
  }
  const char *name = MilScript_NameOf(kMilThing_Item, item), *type = TypeName(ItemType(item));
  if (!name) name = "";
  if (item >= kMilFirstUsable) {
    const uint32_t words = kUsableWords + 4 * (uint32_t)(item - kMilFirstUsable);
    if (page == 0) Table(out, size, "%s (%s)\n%s", name, type, Words(RomWord(words)));
    else if (page == 2) Table(out, size, "%s", Words(RomWord(words + 2)));
    else {
      static const uint8_t kOnFoes[] = {0xD0, 0xD1, 0xD2, 0xD7, 0xD8, 0xD9, 0xF5, 0xF8};
      enum { kPlayerOnly = 0xE3, kAll = 0xFF };
      const int target = Usable(item, 3);
      const int who = !target || memchr(kOnFoes, item, sizeof(kOnFoes)) ? kEnemies
          : target != kAll ? kParty + (target & 3) : item == kPlayerOnly ? kPlayers : kWholeParty;
      Table(out, size, "%s\nUsable: %s\nTarget: %s", name, Words(RomWord(kWhen + 2 * (uint32_t)(Usable(item, 0) >> 4))),
            Words(who));
    }
    return;
  }
  const int effect = Gear(item, kEffect);
  if (page == 2) StatPage(item, out, size);
  else if (item >= kFirstArmor && page == 0) {
    Table(out, size, "%s (%s)\nDefense %d   Evasion %d", name, type, Gear(item, kAttack), Gear(item, kAccuracy));
  } else if (item >= kFirstArmor) {
    Table(out, size, "%s\n%s\nEquipped: %s", name, Words(RomWord(kGuards + 2 * (uint32_t)(Gear(item, kHits) & 15))),
          effect >> 4 ? "CURSE" : "no change");
  } else if (page == 0) {
    Table(out, size, "%s (%s)\nAttack %d   Accuracy %d\nHits %s", name, type, Gear(item, kAttack), Gear(item, kAccuracy),
          Count(Gear(item, kHits)));
  } else {
    Table(out, size, "%s\nAdded damage: %s\nEquipped: %s", name,
          Words(effect & 15 ? RomWord(kAilments + 2 * (uint32_t)(effect & 15)) : kNoAilment),
          effect >> 4 ? "CURSE" : "no change");
  }
}

static void SkillPage(int skill, char *out, size_t size) {
  if (skill < 0 || skill >= kMilSkills) {
    *out = 0;
    return;
  }
  const char *name = MilScript_NameOf(kMilThing_Skill, skill);
  const char *type = TypeName(Nibble(kSkillTypes, skill) + kSkillTypeNames);
  bool in_hp = false;
  const int cost = MilDescribe_Cost(skill, 0, &in_hp);
  char cost_text[24];
  snprintf(cost_text, sizeof(cost_text), in_hp ? "HP cost %d%%" : "MP cost %d", cost);
  if (!name) name = "";
  if (skill < kFirstExplained) Table(out, size, "%s (%s)\n%s\nPower %d   Hits %s", name, type, cost_text,
                                     Skill(skill, kPower), Count(Skill(skill, kTarget)));
  else Table(out, size, "%s (%s)   %s\n%s", name, type, cost_text,
             skill <= kLastExplained ? Words(RomWord(kSkillWords + 2 * (uint32_t)(skill - kFirstExplained))) : "");
}

bool MilDescribe_Page(const int *messages, int count, char *out, size_t size) {
  for (int i = 0; i < count; i++) {
    if (messages[i] == kSpellType) SkillPage(g_ram[kSkill] & 0x7F, out, size);
    else if (messages[i] == kType || messages[i] == kAppraisal || (messages[i] >= kFirstStat && messages[i] <= kLastStat)) ItemPage(g_ram[kItem], g_ram[kPageNumber], out, size);
    else continue;
    return true;
  }
  return false;
}
