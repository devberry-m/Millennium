#pragma once
#include <stdbool.h>
#include <stdint.h>

/* The game's messages, read from the player's ROM. A number is `table << 12 | index`. */

/* What the game writes into a message as it prints it, in the order of the names in translations/en. */
typedef enum MilInsert {
  kMilInsert_None = -1,
  kMilInsert_Hero, kMilInsert_Heroine, kMilInsert_Beth, kMilInsert_Gimmel, kMilInsert_Daleth, kMilInsert_Zayin,
  kMilInsert_Leader, kMilInsert_Who, kMilInsert_Demon, kMilInsert_Demon2, kMilInsert_Race, kMilInsert_Race2,
  kMilInsert_Item, kMilInsert_Skill, kMilInsert_Stat, kMilInsert_Terminal, kMilInsert_Number, kMilInsert_Number2,
  kMilInsert_Coins, kMilInsert_About,
  kMilInsertCount
} MilInsert;

enum { kMilMessageCodes = 2048, kMilMessagePieces = 64, kMilCommand = 0x4000 };

/* What is in the box between two waits for a button. */
typedef struct MilPiece {
  int first, count; /* codes */
} MilPiece;

typedef struct MilMessage {
  int number, count, pieces;
  uint16_t code[kMilMessageCodes]; /* below kMilCommand a character of the font at $0F:955F */
  uint8_t piece_of[kMilMessageCodes]; /* 0xFF outside any */
  MilPiece piece[kMilMessagePieces];  /* those with something to see */
} MilMessage;

/* NULL if there is none. Stays valid until some other messages were asked for. */
const MilMessage *MilMessage_Get(int number);
/* The same by its number in the first release of the ROM. The later ones have some of its messages in several parts, which
 * are put together here. */
const MilMessage *MilMessage_First(int number);
/* From a message and piece of this ROM to those of the first release. */
void MilMessage_FirstPiece(int *number, int *piece);
MilInsert MilMessage_InsertFor(int number, int code);
/* The message that holds this place, and how many of its codes come before it. Half bytes are counted with `odd`. */
const MilMessage *MilMessage_Around(uint32_t address, bool odd, int *codes);
