#include "script/patch_text.h"

#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "rom/release.h"
#include "script/pages.h"
#include "script/patch_file.h"

enum {
  kTableList = 0x03B13B, kTables = 7,
  kEscape = 0xFF,            /* a command follows */
  kLetters = 0x60,           /* the characters it uses */
  kMostCodes = 4096, kMostParts = 160, kMostSigns = 24,
  kNewLine = 0x03, kNewLineInTalk = 0x65,
};

static uint8_t Byte(const uint8_t *image, uint32_t at) { return MilPatch_Byte(image, at); }
static uint32_t Word(const uint8_t *image, uint32_t at) { return Byte(image, at) | (uint32_t)Byte(image, at + 1) << 8; }
static uint32_t Long(const uint8_t *image, uint32_t at) { return Word(image, at) | (uint32_t)Byte(image, at + 2) << 16; }

static bool IsAdded(uint32_t address) { return address >= 0x408000 && address < 0x500000 && address & 0x8000; }
static bool IsTalk(int number) { return number >> 12 == 4 || number >> 12 == 5; }

/* ---- Letters ---- */

/* The translation's characters, or NULL for a picture such as the heart. \1 stands for the sign of the money. */
static const char *Letter(uint8_t code) {
  static const char *const kSigns[] = { /* from $3F */
    ",", ".", "!", "?", ":", "..", "'", ">", "\"", "\"", "-", "\1", "%", "*", "/", "(", ")", "", " "};
  static char one[2];
  if (!code) return " ";
  if (code >= 0x3F) return code - 0x3F < (int)(sizeof(kSigns) / sizeof(kSigns[0])) ? kSigns[code - 0x3F] : NULL;
  one[0] = (char)(code <= 0x0A ? '0' + code - 1 : code <= 0x24 ? 'A' + code - 0x0B : 'a' + code - 0x25);
  return one;
}

typedef struct Text {
  size_t length;
  char text[kMilPageText];
} Text;

static void Add(Text *t, const char *text) {
  const size_t size = strlen(text);
  if (t->length + size >= sizeof(t->text)) return;
  memcpy(t->text + t->length, text, size + 1);
  t->length += size;
}

/* ---- Messages, in the codes of message.h ---- */

typedef struct Codes {
  int count;
  uint16_t code[kMostCodes];
} Codes;

static bool Ends(int code, bool talk) {
  const int low = code & 0x3FF;
  return code & kMilCommand && (!low || (talk && (low == 0x0F || low == 0x14 || low == 0x61)));
}

enum { kAddedStart = 0x408000, kAddedSize = 0x80000 };
static uint8_t s_starts[kAddedSize / 8]; /* a bit for every byte of the added part where a message begins */

static uint32_t Offset(uint32_t at) { return ((at - kAddedStart) >> 16) * 0x8000 + (at & 0x7FFF); }
static bool IsStart(uint32_t at) { return IsAdded(at) && s_starts[Offset(at) / 8] >> Offset(at) % 8 & 1; }

static uint32_t AddressOf(const uint8_t *image, int number) {
  return Long(image, Long(image, kTableList + 3 * (uint32_t)(number >> 12)) + 3 * (uint32_t)(number & 0xFFF));
}

void MilPatchText_Begin(const uint8_t *image) {
  memset(s_starts, 0, sizeof(s_starts));
  for (int table = 0; table < kTables; table++)
    for (int number = table << 12; MilMessage_First(number); number++) {
      const uint32_t at = AddressOf(image, number);
      if (IsAdded(at)) s_starts[Offset(at) / 8] |= (uint8_t)(1 << Offset(at) % 8);
    }
}

/* Some messages lack their end and run on into the next. Others share their second half with it, which the pause
 * before it or their length tells. */
static bool RunsOn(const Codes *codes, const MilMessage *m) {
  enum { kPause = 0x0E };
  int letters = 0, stock = 0, last = 0;
  for (int i = 0; i < codes->count; i++) {
    if (!(codes->code[i] & kMilCommand)) letters++;
    if (codes->code[i]) last = codes->code[i];
  }
  for (int i = 0; i < m->count; i++) stock += !(m->code[i] & kMilCommand);
  return codes->count && last != (kMilCommand | kPause) && letters * 10 >= stock * 9;
}

/* False if the message is not in the added part, or does not end. */
static bool Read(const uint8_t *image, const MilMessage *m, Codes *codes) {
  uint32_t at = AddressOf(image, m->number);
  codes->count = 0;
  if (!IsAdded(at)) return false;
  while (codes->count < kMostCodes && IsAdded(at)) {
    if (IsStart(at) && RunsOn(codes, m)) {
      codes->code[codes->count++] = m->code[m->count - 1];
      return true;
    }
    int code = Byte(image, at++);
    at |= 0x8000; /* on into the next bank */
    if (code == kEscape) {
      code = kMilCommand | Byte(image, at++);
      at |= 0x8000;
    } else if (code >= kLetters) {
      continue; /* another font */
    }
    codes->code[codes->count++] = (uint16_t)code;
    if (Ends(code, IsTalk(m->number))) return true;
  }
  return false;
}

/* ---- Side by side ---- */

/* What is between two waits. */
typedef struct Part {
  int first, count; /* codes */
  int length;       /* in letters */
  int close;        /* the command after it */
  int signs;        /* the commands in it that both languages should have */
  uint16_t sign[kMostSigns];
} Part;

static bool IsLine(int code, bool talk) { return code == (kMilCommand | (talk ? kNewLineInTalk : kNewLine)); }

static bool IsBreak(int code, bool talk) {
  const int low = code & 0x3FF;
  return code & kMilCommand && (talk ? low == 0x61 || low == 0x66 || low == 0x67 : low == 0x01 || low == 0x02);
}

static Part Measure(int number, const uint16_t *code, int first, int end, int close) {
  enum { kInserted = 6, kPauseInTalk = 0x68 }; /* how long a name is; the English has pauses of its own */
  const bool talk = IsTalk(number);
  Part p = {.first = first, .count = end - first, .close = close};
  for (int i = first; i < end; i++) {
    const bool insert = MilMessage_InsertFor(number, code[i]) != kMilInsert_None;
    if (!(code[i] & kMilCommand)) p.length++;
    else if (insert) p.length += kInserted;
    if (code[i] & kMilCommand && !IsLine(code[i], talk) && (code[i] & 0x3FF) != (talk ? kPauseInTalk : 0) &&
        p.signs < kMostSigns) p.sign[p.signs++] = code[i];
  }
  return p;
}

static bool HasText(int number, const uint16_t *code, int first, int end) {
  for (int i = first; i < end; i++)
    if (code[i] & kMilCommand ? MilMessage_InsertFor(number, code[i]) != kMilInsert_None : code[i] != 0) return true;
  return false;
}

/* The end of a sentence, with something after it. */
static bool IsSentenceEnd(const uint16_t *code, int at, int end, bool talk) {
  if (at + 1 >= end || (code[at + 1] && !IsLine(code[at + 1], talk))) return false;
  const char *letter = code[at] & kMilCommand ? NULL : Letter((uint8_t)code[at]);
  return letter && *letter && strchr(".!?\"", *letter);
}

static int FindParts(int number, const Codes *codes, bool sentences, Part *part) {
  const bool talk = IsTalk(number);
  int parts = 0, first = 0;
  for (int i = 0; i < codes->count && parts < kMostParts; i++) {
    const bool ends = IsBreak(codes->code[i], talk) || i + 1 == codes->count;
    const bool sentence = !ends && sentences && IsSentenceEnd(codes->code, i, codes->count, talk);
    if (!ends && !sentence) continue;
    const int end = i + sentence;
    if (HasText(number, codes->code, first, end))
      part[parts++] = Measure(number, codes->code, first, end, sentence ? 0 : codes->code[i]);
    first = i + 1;
  }
  return parts;
}

/* How badly a piece matches some of the parts that follow each other. */
static int Mismatch(const Part *piece, const Part *part, int parts, int japanese, int english) {
  enum { kSign = 30, kClose = 15 };
  int length = 0, cost = part[parts - 1].close != piece->close ? kClose : 0;
  bool used[kMostSigns] = {false};
  int left = piece->signs;
  for (int i = 0; i < parts; i++) {
    length += part[i].length;
    for (int k = 0; k < part[i].signs; k++) {
      int same = 0;
      while (same < piece->signs && (used[same] || piece->sign[same] != part[i].sign[k])) same++;
      if (same < piece->signs) used[same] = true, left--;
      else cost += kSign;
    }
  }
  return cost + left * kSign + abs(length - piece->length * english / japanese);
}

/* Deals the parts out to the pieces, in order and at least one each, so that they match best. With fewer parts than
 * pieces, some pieces repeat the part before. */
static bool Deal(const Part *piece, int pieces, const Part *part, int parts, int *first, int *count) {
  enum { kNever = 1 << 28, kRepeat = 60, kMostEach = 24 };
  int japanese = 1, english = 1;
  for (int i = 0; i < pieces; i++) japanese += piece[i].length;
  for (int i = 0; i < parts; i++) english += part[i].length;
  const int row = parts + 1;
  int *cost = malloc((size_t)(pieces + 1) * (size_t)row * 2 * sizeof(*cost)), *taken = cost + (pieces + 1) * row;
  if (!cost) return false;
  for (int u = 0; u <= pieces; u++)
    for (int p = 0; p <= parts; p++) {
      int best = u || p ? kNever : 0, take = 0;
      for (int n = 1; u && n <= p && n <= kMostEach; n++) {
        const int before = cost[(u - 1) * row + p - n];
        if (before >= kNever) continue;
        const int total = before + Mismatch(&piece[u - 1], &part[p - n], n, japanese, english);
        if (total < best) best = total, take = n;
      }
      if (u > 1 && p && parts < pieces && cost[(u - 1) * row + p] + kRepeat < best)
        best = cost[(u - 1) * row + p] + kRepeat, take = 0;
      cost[u * row + p] = best, taken[u * row + p] = take;
    }
  const bool found = cost[pieces * row + parts] < kNever;
  for (int u = pieces, p = parts; found && u; u--) {
    const int n = taken[u * row + p];
    first[u - 1] = n ? p - n : p - 1, count[u - 1] = n ? n : 1;
    p -= n;
  }
  free(cost);
  return found;
}

static const char *InsertName(MilInsert insert) {
  static const char *const kNames[kMilInsertCount] = {
    "{hero}", "{heroine}", "{beth}", "{gimmel}", "{daleth}", "{zayin}", "{leader}", "{who}", "{demon}", "{demon2}",
    "{race}", "{race2}", "{item}", "{skill}", "{stat}", "{terminal}", "{number}", "{number2}", "{coins}", "{about}"};
  return kNames[insert];
}

static char *Write(int number, const Codes *codes, const Part *part, int parts) {
  static Text t[kMostParts];
  char *text[kMostParts];
  for (int i = 0; i < parts; i++) {
    text[i] = t[i].text;
    t[i].length = 0, t[i].text[0] = 0;
    for (int k = part[i].first; k < part[i].first + part[i].count; k++) {
      const int code = codes->code[k];
      const MilInsert insert = MilMessage_InsertFor(number, code);
      if (insert != kMilInsert_None) Add(&t[i], InsertName(insert));
      else if (IsLine(code, IsTalk(number))) Add(&t[i], "\n");
      else if (!(code & kMilCommand)) Add(&t[i], Letter((uint8_t)code) ? Letter((uint8_t)code) : "");
    }
  }
  return MilPages_Set(text, parts);
}

bool MilPatchText_Message(const uint8_t *image, const MilMessage *m, char *english[kMilMessagePieces]) {
  static Codes codes;
  static Part part[kMostParts];
  Part piece[kMilMessagePieces];
  int first[kMilMessagePieces], count[kMilMessagePieces];
  memset(english, 0, kMilMessagePieces * sizeof(*english));
  if (!m->pieces || !Read(image, m, &codes)) return false;
  for (int i = 0; i < m->pieces; i++) {
    const int end = m->piece[i].first + m->piece[i].count;
    piece[i] = Measure(m->number, m->code, m->piece[i].first, end, end < m->count ? m->code[end] : 0);
  }
  int parts = FindParts(m->number, &codes, false, part);
  if (parts && parts < m->pieces) parts = FindParts(m->number, &codes, true, part);
  if (parts && !Deal(piece, m->pieces, part, parts, first, count)) return false;
  for (int i = 0; i < m->pieces; i++)
    english[i] = parts ? Write(m->number, &codes, &part[first[i]], count[i]) : calloc(1, 1);
  return true;
}

/* ---- Names ---- */

/* Lists of 16-bit addresses. They were moved together with what they point to. All of this is about the first release of
 * the ROM, for which the translations were made. */
static const struct List {
  uint32_t stock, moved;
  int count;
} kLists[] = {
  {0x00ED71, 0x40C000, 300}, {0x00E85B, 0x40C57C, 160}, {0x04B842, 0x40C30E, 311}, {0x04B6E4, 0x40C2B8, 43},
  {0x00F8D8, 0x40C258, 16}, {0x00E341, 0x00E341, 132}, {0x00F95A, 0x40C278, 9}, {0x00F9B7, 0x40C28A, 23},
  {0x2AD0E5, 0x40C6BC, 114}, {0x03E501, 0x40F000, 54}};
enum { kListCount = sizeof(kLists) / sizeof(kLists[0]) };

char *MilPatchText_String(const uint8_t *image, uint32_t address) {
  enum { kLongest = 24 };
  Text t = {0};
  bool any = false;
  for (int i = 0; i <= kLongest; i++) {
    const uint8_t code = Byte(image, address + (uint32_t)i);
    if (code == 0xFF) break;
    const char *letter = Letter(code);
    if (i == kLongest || !letter || *letter == 1) return NULL;
    if (t.length || code) Add(&t, letter);
    any |= *letter != ' ';
  }
  while (t.length && t.text[t.length - 1] == ' ') t.text[--t.length] = 0;
  char *copy = any ? malloc(t.length + 1) : NULL;
  return copy ? memcpy(copy, t.text, t.length + 1) : NULL;
}

char *MilPatchText_Listed(const uint8_t *image, uint32_t list, int index) {
  for (int i = 0; i < kListCount; i++)
    if (kLists[i].stock == list && index >= 0 && index < kLists[i].count)
      return MilPatchText_String(image, (kLists[i].moved & 0xFF0000) | Word(image, kLists[i].moved + 2 * (uint32_t)index));
  return NULL;
}

char *MilPatchText_At(const uint8_t *image, uint32_t address) {
  enum { kPeople = 0x03AF9A, kPeopleEnd = 0x03AFD2, kNameSize = 8 }; /* stayed where they were, with blanks before them */
  if (address >= kPeople && address < kPeopleEnd)
    return MilPatchText_String(image, kPeople + (address - kPeople + kNameSize - 1) / kNameSize * kNameSize);
  for (int i = 0; i < kListCount; i++)
    for (int k = 0; k < kLists[i].count && kLists[i].stock >> 16 == address >> 16; k++) {
      const uint8_t *at = MilRom(kLists[i].stock + 2 * (uint32_t)k);
      if (MilRelease_First((address & 0xFF0000) | at[0] | (uint32_t)at[1] << 8) == address) return MilPatchText_Listed(image, kLists[i].stock, k);
    }
  return NULL;
}
