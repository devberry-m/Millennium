#include "ui/script.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "rom/release.h"
#include "script/patch_file.h"
#include "script/patch_text.h"
#include "ui/cells.h"

static const struct Table {
  const char *name;
  uint32_t pointers; /* 16-bit, into their own bank; in the first release of the ROM */
  int count;
} kTables[] = {
  {"", 0, 0}, {"demon", 0x04B842, 311}, {"race", 0x04B6E4, 43}, {"item", 0x00ED71, 300}, {"skill", 0x00E85B, 160},
  {"terminal", 0x00F8D8, 16}, {"choice", 0x00E341, 132},
};
enum { kTableCount = sizeof(kTables) / sizeof(kTables[0]) };

typedef struct Name {
  MilThing thing;
  int number;           /* in its table, or where the string is in the first release */
  int length;
  uint16_t cells[24];
  uint8_t code[24];     /* as stored, up to $FF */
  const char *english[kMilScriptCount], *brief; /* the brief one is our own */
  char signs[24 * 3 + 1]; /* for MilScript_Shown, once it was asked for */
} Name;

typedef struct Piece {
  uint16_t number;
  uint8_t piece;
  const char *english[kMilScriptCount]; /* another translation may need several pages, with \f between them */
} Piece;

static Name *s_names;
static Piece *s_pieces;
static int s_name_count, s_piece_count;
static bool s_has[kMilScriptCount] = {true};
static MilScript s_script;
static unsigned s_version;

static uint8_t Rom(uint32_t address) { return *RomPtr(address); }

static const char *English(const char *const *by_script) {
  return by_script[s_script] ? by_script[s_script] : by_script[kMilScript_Own];
}

/* A character code as the tile and mark the game draws for it. */
static uint16_t Cell(uint8_t code) {
  enum { kVoiced = 0x9B00, kHalfVoiced = 0x9C00, kUnmarked = 0x03B826, kUnmarkedHalf = 0x03B84E, kU = 0x5E };
  if (!code) return kMilBlank;
  if (code < 0x9B || code >= kMilBlank + 0x0F) return code;
  if (code == 0xCD) return kU | kVoiced;
  return code < 0xC3 ? *MilRom(kUnmarked + code - 0x9B) | kVoiced : *MilRom(kUnmarkedHalf + code - 0xC3) | kHalfVoiced;
}

/* ---- Loading ---- */

static char *Copy(const char *text) {
  const size_t size = strlen(text) + 1;
  char *copy = malloc(size);
  return copy ? memcpy(copy, text, size) : NULL;
}

/* A name may have a shorter form after a bar. */
static void AddName(MilThing thing, int number, uint32_t at, const char *english) {
  Name *name = &s_names[s_name_count];
  *name = (Name){.thing = thing, .number = number};
  while (name->length < 23 && Rom(at) != 0xFF) {
    name->code[name->length] = Rom(at++);
    name->cells[name->length] = Cell(name->code[name->length]);
    name->length++;
  }
  name->code[name->length] = 0xFF;
  int first = 0;
  while (first < name->length && name->cells[first] == kMilBlank) first++;
  while (name->length > first && name->cells[name->length - 1] == kMilBlank) name->length--;
  name->length -= first;
  memmove(name->cells, name->cells + first, sizeof(name->cells) - (size_t)first * sizeof(name->cells[0]));
  if (!name->length) return;
  char *text = Copy(english), *bar = text ? strchr(text, '|') : NULL;
  if (bar) *bar = 0;
  name->english[kMilScript_Own] = text;
  name->brief = bar ? bar + 1 : NULL;
  s_name_count++;
}

static void AddPiece(unsigned number, unsigned piece, const char *english) {
  char *text = Copy(english);
  for (char *s = text; s && *s; s++)
    if (*s == '|') *s = '\n';
  s_pieces[s_piece_count++] = (Piece){.number = (uint16_t)number, .piece = (uint8_t)piece,
                                      .english = {text}};
}

enum { kMaxNames = 1400, kMaxPieces = 7000 };

static void AddLine(char *line) {
  line[strcspn(line, "\r\n")] = 0;
  char *english = strchr(line, ' ');
  if (line[0] == '#' || !english) return;
  *english++ = 0;
  unsigned number, piece;
  int used = 0;
  if (sscanf(line, "%4x.%u%n", &number, &piece, &used) == 2 && !line[used] && used >= 6) {
    if (s_piece_count < kMaxPieces && number < 0x7000 && piece < kMilMessagePieces) AddPiece(number, piece, english);
    return;
  }
  if (s_name_count >= kMaxNames) return;
  if (sscanf(line, "text.%6x", &number) == 1) {
    AddName(kMilThing_Text, (int)number, MilRelease_At(number), english);
    return;
  }
  for (int i = 1; i < kTableCount; i++) {
    const size_t size = strlen(kTables[i].name);
    if (strncmp(line, kTables[i].name, size) || line[size] != '.') continue;
    const int entry = (int)strtol(line + size + 1, NULL, 16);
    if (entry < 0 || entry >= kTables[i].count) continue;
    const uint32_t at = MilRelease_At(kTables[i].pointers + 2 * (uint32_t)entry);
    AddName((MilThing)i, entry, (at & 0xFF0000) | Rom(at) | (uint32_t)Rom(at + 1) << 8, english);
  }
}

static int ComparePieces(const void *a, const void *b) {
  const Piece *x = a, *y = b;
  return x->number != y->number ? x->number - y->number : x->piece - y->piece;
}

/* Takes over the English of a patch file of the player's. */
static void ReadPatch(MilPatch patch, MilScript script) {
  const uint8_t *image = MilPatch_Image(patch);
  if (!image) return;
  MilPatchText_Begin(image);
  for (int i = 0; i < s_piece_count;) {
    const int number = s_pieces[i].number;
    const MilMessage *m = MilMessage_First(number);
    char *english[kMilMessagePieces];
    const bool found = m && MilPatchText_Message(image, m, english);
    for (; i < s_piece_count && s_pieces[i].number == number; i++)
      if (found) s_pieces[i].english[script] = english[s_pieces[i].piece];
  }
  for (int i = 0; i < s_name_count; i++) {
    Name *name = &s_names[i];
    name->english[script] =
        name->thing == kMilThing_Text ? MilPatchText_At(image, (uint32_t)name->number)
                                      : MilPatchText_Listed(image, kTables[name->thing].pointers, name->number);
  }
  s_has[script] = true;
}

bool MilScript_Load(void) {
  static const char *const kFiles[] = {"names", "table0", "table1", "table2", "table3", "table4", "table5", "table6"};
  if (s_names) return s_name_count || s_piece_count; /* the text and the speech both ask */
  s_names = calloc(kMaxNames, sizeof(*s_names));
  s_pieces = calloc(kMaxPieces, sizeof(*s_pieces));
  if (!s_names || !s_pieces) return false;
  for (size_t i = 0; i < sizeof(kFiles) / sizeof(kFiles[0]); i++) {
    char path[64], line[2 * kMilMaxEnglish];
    snprintf(path, sizeof(path), "translations/en/%s.txt", kFiles[i]);
    FILE *f = fopen(path, "r");
    if (!f) {
      fprintf(stderr, "[millennium] %s is missing\n", path);
      continue;
    }
    while (fgets(line, sizeof(line), f)) AddLine(line);
    fclose(f);
  }
  qsort(s_pieces, (size_t)s_piece_count, sizeof(*s_pieces), ComparePieces);
  ReadPatch(kMilPatch_AeonGenesis, kMilScript_AeonGenesis);
  ReadPatch(kMilPatch_Irin, kMilScript_Irin);
  return s_name_count || s_piece_count;
}

bool MilScript_Has(MilScript script) {
  return script > 0 && script < kMilScriptCount && MilScript_Load() && s_has[script];
}

void MilScript_Use(MilScript script) {
  if (!MilScript_Has(script)) script = kMilScript_Own;
  if (script == s_script) return;
  s_script = script;
  s_version++;
}

MilScript MilScript_Now(void) { return s_script; }

MilScript MilScript_ForSetting(int setting) {
  if (setting > 0 && setting < kMilScriptCount && MilScript_Has((MilScript)setting)) return (MilScript)setting;
  for (int i = kMilScriptCount - 1; i > 0 && setting != kMilScriptCount; i--)
    if (MilScript_Has((MilScript)i)) return (MilScript)i;
  return kMilScript_Own;
}

unsigned MilScript_Version(void) { return s_version; }

/* ---- Names ---- */

const char *MilScript_NameOf(MilThing thing, int number) {
  if (!MilScript_Load()) return NULL;
  for (int i = 0; i < s_name_count; i++)
    if (s_names[i].thing == thing && s_names[i].number == number) return English(s_names[i].english);
  return NULL;
}

/* Text for MilPaint_Text, three bytes a sign. */
static void Signs(const uint16_t *cells, int count, char *out, size_t size) {
  size_t n = 0;
  for (int i = 0; i < count && n + 3 < size; i++) {
    const int mark = cells[i] >> 8, sign = kMilSigns | (cells[i] & 0xFF) | (mark == kMilVoiced) << 8 | (mark == kMilHalfVoiced) << 9;
    out[n++] = (char)(0xE0 | sign >> 12), out[n++] = (char)(0x80 | (sign >> 6 & 0x3F)), out[n++] = (char)(0x80 | (sign & 0x3F));
  }
  if (size) out[n] = 0;
}

const char *MilScript_Shown(MilThing thing, int number) {
  if (g_mil_config.english || !MilScript_Load()) return MilScript_NameOf(thing, number);
  for (int i = 0; i < s_name_count; i++) {
    Name *name = &s_names[i];
    if (name->thing != thing || name->number != number) continue;
    if (!*name->signs) Signs(name->cells, name->length, name->signs, sizeof(name->signs));
    return name->signs;
  }
  return NULL;
}

/* The player types names in kana; English shows them in letters. */
static void Spell(const uint8_t *name, char *out, size_t room) {
  static const char *const kSounds[] = { /* from character $25 */
    "a", "i", "u", "e", "o", "ka", "ki", "ku", "ke", "ko", "sa", "shi", "su", "se", "so",
    "ta", "chi", "tsu", "te", "to", "na", "ni", "nu", "ne", "no", "ha", "hi", "fu", "he", "ho",
    "ma", "mi", "mu", "me", "mo", "ya", "yu", "yo", "ra", "ri", "ru", "re", "ro", "wa", "o", "n",
    "a", "i", "u", "e", "o", "tsu", "ya", "yu", "yo",
    "a", "i", "u", "e", "o", "ka", "ki", "ku", "ke", "ko", "sa", "shi", "su", "se", "so",
    "ta", "chi", "tsu", "te", "to", "na", "ni", "nu", "ne", "no", "ha", "hi", "fu", "he", "ho",
    "ma", "mi", "mu", "me", "mo", "ya", "yu", "yo", "ra", "ri", "ru", "re", "ro", "wa", "o", "n",
    "a", "i", "u", "e", "o", "tsu", "ya", "yu", "yo"};
  static const char *const kVoiced[] = { /* from character $9B: both kana, then those with the other mark */
    "ga", "gi", "gu", "ge", "go", "za", "ji", "zu", "ze", "zo", "da", "ji", "zu", "de", "do",
    "ba", "bi", "bu", "be", "bo"};
  static const char *const kHalf[] = {"pa", "pi", "pu", "pe", "po"};
  enum { kLast = 0x25 + sizeof(kSounds) / sizeof(kSounds[0]) - 1, kLong = 0x93 };
  char text[64] = "";
  size_t n = 0;
  bool doubled = false;
  for (int i = 0; i < 8 && name[i] != 0xFF && n < sizeof(text) - 4; i++) {
    const uint8_t c = name[i];
    if (c >= 0x01 && c <= 0x0A) { text[n++] = (char)('0' + c - 1); continue; }
    if (c >= 0x0B && c <= 0x24) { text[n++] = (char)('A' + c - 0x0B); continue; }
    const int small = c >= 0x53 && c <= 0x5B ? c - 0x53 : c >= 0x8A && c <= 0x92 ? c - 0x8A : -1;
    if (small == 5) { doubled = true; continue; }
    const char *sound = c >= 0x25 && c <= kLast ? kSounds[c - 0x25] : c >= 0x9B && c < 0xC3 ? kVoiced[(c - 0x9B) % 20]
                      : c >= 0xC3 && c < 0xCD ? kHalf[(c - 0xC3) % 5] : c == 0xCD ? "vu" : "";
    if (!*sound) continue; /* the long sound among them */
    if (small > 5 && n && text[n - 1] == 'i') {
      n--;
      if (n && (text[n - 1] == 'h' || text[n - 1] == 'j')) sound++; /* sha, ja */
    } else if (small >= 0 && small < 5 && n) {
      n--; /* fa, ti */
    }
    if (doubled && n) text[n++] = *sound;
    doubled = false;
    while (*sound) text[n++] = *sound++;
  }
  if (!n) text[n++] = '-'; /* only marks that need a sound beside them */
  text[n] = 0;
  if (text[0] >= 'a') text[0] = (char)(text[0] - 'a' + 'A');
  snprintf(out, room, "%s", text);
}

void MilScript_Name(const uint8_t *name, char *out, size_t size) {
  static const uint8_t kHawk[] = {0x79, 0x93, 0x63, 0xFF}; /* the one the game proposes */
  if (!memcmp(name, kHawk, sizeof(kHawk))) {
    snprintf(out, size, "Hawk");
    return;
  }
  MilScript_Load();
  int length = 0;
  while (length < 8 && name[length] != 0xFF) length++;
  for (int i = 0; i < s_name_count; i++) {
    if (s_names[i].thing != kMilThing_Text) continue;
    const uint8_t *code = s_names[i].code;
    while (!*code) code++; /* the people's names have blanks before them */
    if (!memcmp(code, name, (size_t)length) && code[length] == 0xFF) {
      snprintf(out, size, "%s", English(s_names[i].english));
      return;
    }
  }
  Spell(name, out, size);
}

void MilScript_Signs(const uint8_t *name, int count, char *out, size_t size) {
  uint16_t cells[8];
  if (count > 8) count = 8;
  for (int i = 0; i < count; i++) cells[i] = Cell(name[i]);
  Signs(cells, count, out, size);
}

void MilScript_ShownName(const uint8_t *name, char *out, size_t size) {
  int count = 0;
  while (count < 8 && name[count] != 0xFF) count++;
  if (g_mil_config.english) MilScript_Name(name, out, size);
  else MilScript_Signs(name, count, out, size);
}

/* One of the people's names as it is stored, or NULL for a demon, whose number is left. */
static const uint8_t *PersonName(uint32_t *who) {
  enum { kNames = 0x0310, kPeople = 16 };
  *who &= kMilPerson | 0x1FF;
  /* A few demons are people under another number ($2A:A4F8). */
  static const struct { uint16_t demon; uint8_t person; } kSame[] = {
    {0x106, 4}, {0x108, 5}, {0x109, 4}, {0x10C, 4}, {0x10E, 3}};
  for (size_t i = 0; i < sizeof(kSame) / sizeof(kSame[0]); i++)
    if (kSame[i].demon == *who) *who = kMilPerson | kSame[i].person;
  return *who & kMilPerson ? &g_ram[kNames + 8 * (*who % kPeople)] : NULL;
}

void MilScript_Who(uint32_t who, char *out, size_t size) {
  const uint8_t *person = PersonName(&who);
  if (person) {
    MilScript_Name(person, out, size);
    return;
  }
  const char *name = MilScript_NameOf(kMilThing_Demon, (int)who);
  snprintf(out, size, "%s", name ? name : "?");
}

/* The race of a demon, as $04:AD67 finds it from its number. */
int MilScript_RaceOf(uint32_t demon) {
  enum { kFirsts = 0x04ADCD, kOthers = 0x04AD96, kRaces = 43 };
  int race = 0;
  if (demon >= 0x100) return *MilRom(kOthers + (demon & 0xFF));
  while (race < kRaces - 1 && demon != 0xFF && demon >= *MilRom(kFirsts + (uint32_t)race)) race++;
  return race;
}

/* ---- Messages ---- */

/* The English is kept by the numbers of the first release. */
static const Piece *FindPiece(int number, int piece) {
  MilMessage_FirstPiece(&number, &piece);
  const Piece key = {.number = (uint16_t)number, .piece = (uint8_t)piece};
  return bsearch(&key, s_pieces, (size_t)s_piece_count, sizeof(*s_pieces), ComparePieces);
}

/* The race of a demon is a message of its own. */
static int RaceMessage(uint32_t demon) {
  enum { kRaceMessages = 0x03D530 };
  const uint32_t at = MilRelease_At(kRaceMessages + 2 * (uint32_t)MilScript_RaceOf(demon));
  return Rom(at) | Rom(at + 1) << 8;
}

static void Insert(const MilSaying *saying, MilInsert insert, char *out, size_t size) {
  static const char *const kStats[] = {"Strength", "Wisdom", "Magic", "Vitality", "Speed", "Luck"};
  const uint32_t value = saying->value[insert];
  const char *name = NULL;
  *out = 0;
  switch (insert) {
    case kMilInsert_Demon: case kMilInsert_Demon2:
      MilScript_Who(value & 0x1FF, out, size);
      return;
    case kMilInsert_Race: case kMilInsert_Race2: {
      const Piece *race = FindPiece(RaceMessage(value), 0);
      name = race ? English(race->english) : NULL;
      break;
    }
    case kMilInsert_Item: name = MilScript_NameOf(kMilThing_Item, (int)value); break;
    case kMilInsert_Skill: name = MilScript_NameOf(kMilThing_Skill, (int)value); break;
    case kMilInsert_Stat: name = value < 6 ? kStats[value] : NULL; break;
    case kMilInsert_Terminal: name = MilScript_NameOf(kMilThing_Terminal, (int)value); break;
    case kMilInsert_Number: case kMilInsert_Number2: case kMilInsert_Coins:
      snprintf(out, size, "%u", (unsigned)value);
      return;
    case kMilInsert_About: return;
    default:
      MilScript_Who(value, out, size);
      return;
  }
  snprintf(out, size, "%s", name ? name : "?");
}

static MilInsert InsertNamed(const char *name, size_t length) {
  static const char *const kNames[kMilInsertCount] = {
    "hero", "heroine", "beth", "gimmel", "daleth", "zayin", "leader", "who", "demon", "demon2", "race", "race2",
    "item", "skill", "stat", "terminal", "number", "number2", "coins", "about"};
  for (int i = 0; i < kMilInsertCount; i++)
    if (strlen(kNames[i]) == length && !strncmp(kNames[i], name, length)) return (MilInsert)i;
  return kMilInsert_None;
}

/* Commands $7C ($03:DA73, one second) and $68 in talks ($2A:C574) hold a message in the middle. Line those pauses up with
 * the stops in the English, and never cut inside a word while faster messages are on. */
static bool IsVisibleCode(int number, uint16_t code) {
  return !(code & kMilCommand) ? (code & 0x3FF) != 0 : MilMessage_InsertFor(number, code) != kMilInsert_None;
}

static bool IsWordChar(char c) { return isalnum((unsigned char)c) || c == '\'' || c == '-'; }

static int StopsInEnglish(const char *text, size_t length, size_t start, size_t *out, int max) {
  int count = 0;
  for (size_t i = start; i < length && count < max;) {
    const char c = text[i];
    if (c == '\n') {
      out[count++] = ++i;
    } else if (c && strchr(".!?,:;", c)) {
      size_t j = i;
      while (j < length && text[j] && strchr(".!?", text[j])) j++;
      if (j == i) j++;
      while (j < length && text[j] && strchr("\"')", text[j])) j++;
      if (j < length && ((text[j] && strchr(" \n", text[j])) || (c == '.' && j - i >= 2))) out[count++] = j;
      i = j;
    } else {
      i++;
    }
  }
  return count;
}

static size_t TypedEnglish(const MilMessage *m, int piece_index, int shown, const char *text, size_t length) {
  enum { kPauseCommand = kMilCommand | 0x7C, kColon = 0x96, kMaxPauses = 24 };
  const MilPiece part = m->piece[piece_index];
  const uint16_t *codes = m->code + part.first;
  if (shown >= part.count) return length;
  const bool talk = (m->number >> 12) == 4 || (m->number >> 12) == 5;
  size_t jp[kMaxPauses], en[kMaxPauses], stops[3 * kMaxPauses];
  int pauses = 0, colon = -1;
  for (int i = 0; !talk && i < part.count && pauses < kMaxPauses; i++) {
    if (codes[i] == kColon && colon < 0) colon = i;
    if (codes[i] != kPauseCommand || (i + 1 < part.count && codes[i + 1] == kPauseCommand)) continue;
    bool more = false;
    for (int k = i + 1; k < part.count && !more; k++) more = IsVisibleCode(m->number, codes[k]);
    if (more) jp[pauses++] = (size_t)i + 1;
  }
  size_t en_start = 0;
  if (pauses && colon >= 0 && jp[0] > (size_t)colon + 3) {
    const char *speaker = strstr(text, ": ");
    if (speaker && (size_t)(speaker - text) < 32 && (size_t)(speaker + 2 - text) < length)
      en_start = (size_t)(speaker + 2 - text);
  }
  bool aligned = pauses > 0;
  const int stop_count = pauses ? StopsInEnglish(text, length, en_start, stops, 3 * kMaxPauses) : 0;
  size_t prev = en_start;
  for (int i = 0; aligned && i < pauses; i++) {
    const size_t target = (length * jp[i] + (size_t)part.count / 2) / (size_t)part.count;
    size_t best = 0, best_dist = SIZE_MAX;
    for (int k = 0; k < stop_count; k++) {
      if (stops[k] <= prev) continue;
      const size_t dist = stops[k] > target ? stops[k] - target : target - stops[k];
      if (dist < best_dist) best_dist = dist, best = stops[k];
    }
    if (!best) aligned = false;
    else en[i] = prev = best;
  }
  size_t start = 0, begin = 0, end = (size_t)part.count, stop = length;
  if (aligned)
    for (int i = 0; i < pauses; i++) {
      if ((size_t)shown < jp[i]) {
        end = jp[i], stop = en[i];
        break;
      }
      start = jp[i], begin = en[i];
    }
  size_t n = end > start ? begin + ((stop - begin) * ((size_t)shown - start) + (end - start) / 2) / (end - start) : begin;
  if (g_mil_config.message_speed && n < length && n > begin && IsWordChar(text[n]) && IsWordChar(text[n - 1]))
    while (n > begin && IsWordChar(text[n - 1])) n--;
  return n;
}

bool MilScript_Say(const MilSaying *saying, char *out, size_t size, int *whole) {
  if (!MilScript_Load()) return false;
  const Piece *piece = FindPiece(saying->number, saying->piece);
  const MilMessage *m = MilMessage_Get(saying->number);
  const char *from = piece ? English(piece->english) : NULL;
  size_t n = 0;
  if (!from || !m || saying->piece >= m->pieces) return false;
  while (*from && n + 1 < size) {
    const char *end = *from == '{' ? strchr(from, '}') : NULL;
    const MilInsert insert = end ? InsertNamed(from + 1, (size_t)(end - from - 1)) : kMilInsert_None;
    if (insert == kMilInsert_None) {
      out[n++] = *from++;
      continue;
    }
    Insert(saying, insert, out + n, size - n);
    n += strlen(out + n);
    from = end + 1;
  }
  out[n] = 0;
  if (whole) *whole = (int)n;
  const int codes = m->piece[saying->piece].count;
  const size_t page = strcspn(out, "\f"); /* the first one is typed, the others are turned to */
  if (saying->shown < codes) out[TypedEnglish(m, saying->piece, saying->shown, out, page)] = 0;
  return true;
}

/* ---- Messages as the game writes them ---- */

/* What is written, and where the pen stands in its line. */
typedef struct Writing {
  char *out;
  size_t used, size;
  int pen;
} Writing;

enum { kSmallMark = 0x9B, kWideMark = 0x9C, kHalfMark = 0x9D, kFirstWide = 0x37, kVoicedBit = 0x2000, kHalfVoicedBit = 0x1000,
       kLetterGap = 3, kDigits = 1 /* the character for 0 */ };

int MilScript_LetterWidth(int code) { return *MilRom(0x0FF55F + (uint32_t)code) & 15; }

void MilScript_LetterPicture(int code, uint16_t *lines) {
  for (uint32_t i = 0, at = MilRelease_At(0x0F955F + 24 * (uint32_t)code); i < kMilLetterHeight; i++)
    lines[i] = (uint16_t)(Rom(at + 2 * i) | Rom(at + 2 * i + 1) << 8);
}

static void Put(Writing *w, int codepoint) {
  if (w->used + kMilCell_Bytes >= w->size) return;
  w->out[w->used++] = (char)(0xE0 | codepoint >> 12);
  w->out[w->used++] = (char)(0x80 | (codepoint >> 6 & 0x3F));
  w->out[w->used++] = (char)(0x80 | (codepoint & 0x3F));
  w->out[w->used] = 0;
}

static void Break(Writing *w) {
  if (w->used + 1 < w->size) w->out[w->used++] = '\n', w->out[w->used] = 0;
  w->pen = 0;
}

/* $03:B274: a line that is full goes on in the next. */
static void PutLetter(Writing *w, int code) {
  enum { kRight = 0x050C, kMarkRoom = 4 };
  const int letter = code & 0x3FF, marks = code & (kVoicedBit | kHalfVoicedBit);
  const int right = g_ram[kRight] | g_ram[kRight + 1] << 8;
  if (right && w->pen + MilScript_LetterWidth(letter) + (marks ? kMarkRoom : 0) >= right) Break(w);
  Put(w, kMilLetters | letter);
  w->pen += MilScript_LetterWidth(letter) + kLetterGap;
  if (!marks) return;
  const int mark = marks & kHalfVoicedBit ? kHalfMark : letter < kFirstWide ? kSmallMark : kWideMark;
  Put(w, kMilLetterMarks | mark);
  w->pen += MilScript_LetterWidth(mark);
}

/* A name as it is stored, up to $FF. */
static void PutName(Writing *w, const uint8_t *name, int most) {
  for (int i = 0; i < most && name[i] != 0xFF; i++) {
    const uint16_t cell = Cell(name[i]);
    const int mark = cell >> 8;
    PutLetter(w, !name[i] ? 0 : (cell & 0xFF) | (mark == kMilVoiced ? kVoicedBit : mark == kMilHalfVoiced ? kHalfVoicedBit : 0));
  }
}

static bool PutNameOf(Writing *w, MilThing thing, int number) {
  for (int i = 0; i < s_name_count; i++) {
    if (s_names[i].thing != thing || s_names[i].number != number) continue;
    PutName(w, s_names[i].code, s_names[i].length);
    return true;
  }
  return false;
}

static bool PutWho(Writing *w, uint32_t who) {
  const uint8_t *person = PersonName(&who);
  if (person) PutName(w, person, 8);
  return person || PutNameOf(w, kMilThing_Demon, (int)who);
}

static bool PutCodes(Writing *w, const MilSaying *saying, int number, int piece, int *typed);

static bool PutInsert(Writing *w, const MilSaying *saying, MilInsert insert) {
  const uint32_t value = saying->value[insert];
  switch (insert) {
    case kMilInsert_Race: case kMilInsert_Race2: return PutCodes(w, saying, RaceMessage(value), 0, NULL);
    case kMilInsert_Stat: {
      const uint32_t at = MilRelease_At(0x03DEBE + 2 * value);
      return value < 6 && PutCodes(w, saying, Rom(at) | Rom(at + 1) << 8, 0, NULL);
    }
    case kMilInsert_Item: return PutNameOf(w, kMilThing_Item, (int)value);
    case kMilInsert_Skill: return PutNameOf(w, kMilThing_Skill, (int)value);
    case kMilInsert_Terminal: return PutNameOf(w, kMilThing_Terminal, (int)value);
    case kMilInsert_Number: case kMilInsert_Number2: case kMilInsert_Coins: {
      char figures[16];
      snprintf(figures, sizeof(figures), "%u", (unsigned)value);
      for (const char *c = figures; *c; c++) PutLetter(w, *c - '0' + kDigits);
      return true;
    }
    case kMilInsert_About: return false; /* pages the game puts together from tables */
    case kMilInsert_Demon: case kMilInsert_Demon2: return PutWho(w, value & 0x1FF);
    case kMilInsert_Leader: /* and the others ($03:D781) */
      if (!PutWho(w, value)) return false;
      PutName(w, MilRom(0x03D792), 8);
      return true;
    default: return PutWho(w, value);
  }
}

/* `typed`: how much of it is written after the codes that were typed. NULL for a word inside another message. */
static bool PutCodes(Writing *w, const MilSaying *saying, int number, int piece, int *typed) {
  enum { kNewLine = kMilCommand | 0x03, kNewLineInTalk = kMilCommand | 0x65 };
  const MilMessage *m = MilMessage_Get(number);
  if (!m || piece >= m->pieces) return false;
  const MilPiece part = m->piece[piece];
  const bool talk = number >> 12 == 4 || number >> 12 == 5;
  uint16_t codes[kMilMessageCodes];
  memcpy(codes, m->code + part.first, (size_t)part.count * sizeof(*codes)); /* the inserts ask for other messages */
  bool known = true;
  for (int i = 0; i < part.count && known; i++) {
    if (typed && i == saying->shown) *typed = (int)w->used;
    const int code = codes[i];
    const MilInsert insert = MilMessage_InsertFor(number, code);
    if (!(code & kMilCommand)) PutLetter(w, code);
    else if (insert != kMilInsert_None) known = typed && PutInsert(w, saying, insert);
    else if (code == (talk ? kNewLineInTalk : kNewLine)) Break(w);
  }
  if (typed && saying->shown >= part.count) *typed = (int)w->used;
  return known;
}

bool MilScript_Original(const MilSaying *saying, int *pen, char *out, size_t size, int *typed) {
  Writing w = {.out = out, .size = size, .pen = *pen};
  *typed = 0;
  if (!size || !MilScript_Load()) return false;
  *out = 0;
  const bool known = PutCodes(&w, saying, saying->number, saying->piece, typed);
  *pen = w.pen;
  return known;
}

void MilScript_WhoOriginal(uint32_t who, char *out, size_t size) {
  Writing w = {.out = out, .size = size};
  *out = 0;
  if (MilScript_Load()) PutWho(&w, who);
}

/* ---- Names on the screen ---- */

static bool Same(const uint16_t *a, const uint16_t *b, int length) {
  return !memcmp(a, b, (size_t)length * sizeof(*a));
}

/* One of the people's names, or one of those in the two save files. */
static int MatchPerson(const uint16_t *cells, int room, char *out, size_t size) {
  enum { kNames = 0x0310, kPeople = 6 };
  int best = 0;
  for (int i = 0; i < kPeople; i++) {
    const uint8_t *name = &g_ram[kNames + 8 * i];
    int n = 0;
    while (n < 8 && n < room && name[n] != 0xFF && name[n] && cells[n] == Cell(name[n])) n++;
    if (n <= best || (n < 8 && name[n] != 0xFF)) continue;
    if (n < room && cells[n] != kMilBlank) continue;
    best = n;
    MilScript_Name(name, out, size);
  }
  return best;
}

/* The game cuts names to eight characters in some lists. */
static const Name *FindName(const uint16_t *cells, int room, int *length) {
  enum { kCut = 8 };
  const Name *best = NULL;
  *length = 0;
  for (int i = 0; i < s_name_count; i++) {
    const Name *name = &s_names[i];
    if (name->length <= *length || name->length > room || !Same(name->cells, cells, name->length)) continue;
    if (name->length < room && cells[name->length] != kMilBlank && name->length != kCut) continue;
    best = name, *length = name->length;
  }
  if (best) return best;
  for (int i = 0; i < s_name_count && room >= kCut; i++) {
    const Name *name = &s_names[i];
    if (name->length <= kCut || !Same(name->cells, cells, kCut)) continue;
    if (room > kCut && cells[kCut] != kMilBlank) continue;
    *length = kCut;
    return name;
  }
  return NULL;
}

static bool HasKana(const uint16_t *cells, int length) {
  for (int i = 0; i < length; i++)
    if ((cells[i] & 0xFF) >= 0x25 && (cells[i] & 0xFF) <= 0x93) return true;
  return false;
}

int MilScript_Translate(const MilTextRow *rows, int count, MilLabel *labels, int max) {
  enum { kColon = 0x95 /* between a demon's race and its name */, kPicked = 0xAC /* before what is to be fused */ };
  int found = 0;
  if (!MilScript_Load()) return 0;
  for (int r = 0; r < count; r++)
    for (int x = 0; x < kMilColumns && found < max; x++) {
      const uint16_t *cells = rows[r].cells + x;
      if (*cells == kMilBlank || (x && cells[-1] != kMilBlank && cells[-1] != kColon && cells[-1] != kPicked)) continue;
      int length;
      MilLabel *label = &labels[found];
      const Name *name = FindName(cells, kMilColumns - x, &length);
      const int person = MatchPerson(cells, kMilColumns - x, label->own, sizeof(label->own));
      if (person >= length && person) {
        *label = (MilLabel){.row = r, .first = x, .last = x + person - 1, .thing = kMilThing_Person};
        MatchPerson(cells, kMilColumns - x, label->own, sizeof(label->own));
        label->english = label->own;
        length = person;
      } else if (name && HasKana(cells, length)) {
        *label = (MilLabel){.row = r, .first = x, .last = x + length - 1, .thing = name->thing, .number = name->number,
                            .english = English(name->english)};
        label->brief = label->english == name->english[kMilScript_Own] ? name->brief : NULL;
      } else {
        continue;
      }
      x += length - 1;
      found++;
    }
  return found;
}
