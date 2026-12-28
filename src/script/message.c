#include "script/message.h"

#include <stdlib.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "rom/release.h"

enum {
  kTables = 7, kTableList = 0x03B13B,
  kTree = 0x20EB19, kTalkTree = 0x28F808, /* four bits a step; a word with the top bit is a code */
  kLeaf = 0x8000, kLeafOfNothing = 0x7FFF,
  kLow = 0x03FF,
  kNextByte = 0x0E, /* in talks: the text goes on at the next whole byte */
};

static int Byte(uint32_t at) { return *RomPtr(at); }
static int Word(uint32_t at) { return Byte(at) | Byte(at + 1) << 8; }

/* Talks with demons have commands and a tree of their own. */
static bool IsTalk(int number) { return number >> 12 == 4 || number >> 12 == 5; }

static uint32_t TableAt(int table) {
  const uint32_t at = MilRelease_At(kTableList + 3 * (uint32_t)table);
  return (uint32_t)(Word(at) | Byte(at + 2) << 16);
}

/* The bank comes first in these. */
static uint32_t Address(int table, int index) {
  const uint32_t at = TableAt(table) + 3 * (uint32_t)index;
  return (uint32_t)(Byte(at) << 16 | Word(at + 1));
}

static bool IsAddress(uint32_t at) { return at >= 0x208000 && at < 0x400000 && at & 0x8000; }

/* A table ends where its first message starts. */
static int Count(int table) {
  static int counts[kTables];
  if (counts[table]) return counts[table];
  const uint32_t top = TableAt(table);
  uint32_t end = (top | 0xFFFF) - 2;
  int n = 0;
  for (; top + 3 * (uint32_t)n < end; n++) {
    const uint32_t to = Address(table, n);
    if (!IsAddress(to)) break;
    if (to >> 16 == top >> 16 && to > top && to < end) end = to;
  }
  return counts[table] = n;
}

typedef struct Reader { uint32_t at; bool odd; } Reader;

static int Next(Reader *r, bool talk) {
  const uint32_t tree = talk ? kTalkTree : kTree;
  int node = 0;
  for (;;) {
    const int b = Byte(r->at), step = r->odd ? b & 15 : b >> 4;
    if (r->odd) r->at++;
    r->odd = !r->odd;
    node = Word(tree + (uint32_t)node + 2 * (uint32_t)step);
    if (node == kLeafOfNothing) return 0;
    if (!(node & kLeaf)) continue;
    node &= ~kLeaf;
    if (talk && node & kMilCommand && (node & kLow) == kNextByte && r->odd) r->at++, r->odd = false;
    return node;
  }
}

static bool Ends(int code, bool talk) {
  const int low = code & kLow;
  return code & kMilCommand && (!low || (talk && (low == 0x0F || low == 0x14 || low == 0x61)));
}

MilInsert MilMessage_InsertFor(int number, int code) {
  if (!(code & kMilCommand)) return kMilInsert_None;
  if (IsTalk(number)) switch (code & kLow) {
    case 0x62: return kMilInsert_Item;
    case 0x63: return kMilInsert_Demon;
    case 0x64: return kMilInsert_Race;
    case 0x69: return kMilInsert_Number;
    case 0x6B: return kMilInsert_Hero;
    case 0x6E: return kMilInsert_Who;
    case 0x6F: return kMilInsert_Demon2;
    default: return kMilInsert_None;
  }
  switch (code & kLow) {
    case 0x04: return kMilInsert_Hero;
    case 0x05: return kMilInsert_Heroine;
    case 0x18: return kMilInsert_Demon;
    case 0x19: return kMilInsert_Demon2;
    case 0x1B: return kMilInsert_Item;
    case 0x37: return kMilInsert_Beth;
    case 0x38: return kMilInsert_Gimmel;
    case 0x39: return kMilInsert_Daleth;
    case 0x3A: return kMilInsert_Zayin;
    case 0x57: return kMilInsert_About;
    case 0x67: return kMilInsert_Race;
    case 0x68: return kMilInsert_Race2;
    case 0x6F: return kMilInsert_Leader;
    case 0x70: return kMilInsert_Who;
    case 0x71: return kMilInsert_Number;
    case 0x76: return kMilInsert_Number2;
    case 0x7B: return kMilInsert_Skill;
    case 0x82: return kMilInsert_Stat;
    case 0x84: return kMilInsert_Terminal;
    case 0x88: return kMilInsert_Coins;
    default: return kMilInsert_None;
  }
}

/* Whether a button is awaited here, or the box emptied. */
static bool IsBreak(int code, bool talk) {
  const int low = code & kLow;
  return code & kMilCommand && (talk ? low == 0x61 || low == 0x66 || low == 0x67 : low == 0x01 || low == 0x02);
}

static void FindPieces(MilMessage *m) {
  const bool talk = IsTalk(m->number);
  int first = 0;
  bool any = false;
  memset(m->piece_of, 0xFF, sizeof(m->piece_of));
  for (int i = 0; i <= m->count; i++) {
    const int code = i < m->count ? m->code[i] : 0;
    if (i < m->count && !IsBreak(code, talk)) {
      any |= code & kMilCommand ? MilMessage_InsertFor(m->number, code) != kMilInsert_None : (code & kLow) != 0;
      continue;
    }
    if (any && m->pieces < kMilMessagePieces) {
      memset(m->piece_of + first, m->pieces, (size_t)(i - first));
      m->piece[m->pieces++] = (MilPiece){first, i - first};
    }
    first = i + 1, any = false;
  }
}

const MilMessage *MilMessage_Get(int number) {
  enum { kKept = 8 };
  static MilMessage *kept[kKept];
  static int next;
  const int table = number >> 12, index = number & 0xFFF;
  for (int i = 0; i < kKept; i++)
    if (kept[i] && kept[i]->number == number) return kept[i];
  if (number < 0 || table >= kTables || index >= Count(table)) return NULL;
  MilMessage *m = kept[next] ? kept[next] : malloc(sizeof(*m));
  if (!m) return NULL;
  kept[next] = m;
  next = (next + 1) % kKept;
  m->number = number, m->count = m->pieces = 0;
  Reader r = {Address(table, index), false};
  while (m->count < kMilMessageCodes) {
    const int code = Next(&r, IsTalk(number));
    m->code[m->count++] = (uint16_t)code;
    if (Ends(code, IsTalk(number))) break;
  }
  FindPieces(m);
  return m;
}

const MilMessage *MilMessage_Around(uint32_t address, bool odd, int *codes) {
  uint32_t best = 0;
  int number = -1;
  if (!IsAddress(address)) return NULL;
  for (int table = 0; table < kTables; table++)
    for (int i = 0; i < Count(table); i++) {
      const uint32_t at = Address(table, i);
      if (at <= address && at >> 16 == address >> 16 && at > best) best = at, number = table << 12 | i;
    }
  const MilMessage *m = MilMessage_Get(number);
  if (!m) return NULL;
  Reader r = {best, false};
  for (*codes = 0; *codes < m->count; ++*codes) {
    if (r.at > address || (r.at == address && r.odd >= odd)) break;
    Next(&r, IsTalk(number));
  }
  return r.at == address && r.odd == odd ? m : NULL;
}

const MilMessage *MilMessage_First(int number) {
  static MilMessage whole;
  int here;
  const int parts = MilRelease_MessageParts(number, &here);
  whole.number = number, whole.count = whole.pieces = 0;
  for (int i = 0; i < parts; i++) {
    const MilMessage *m = MilMessage_Get(here + i);
    if (!m) return NULL;
    /* Each part has an end of its own. */
    for (int k = 0; k < m->count - (i + 1 < parts) && whole.count < kMilMessageCodes; k++) whole.code[whole.count++] = m->code[k];
  }
  FindPieces(&whole);
  return &whole;
}

void MilMessage_FirstPiece(int *number, int *piece) {
  const int here = *number;
  int part;
  MilRelease_FirstMessage(number, &part);
  for (int i = 1; i <= part; i++) {
    const MilMessage *before = MilMessage_Get(here - i);
    if (before) *piece += before->pieces;
  }
}
