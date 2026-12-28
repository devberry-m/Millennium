#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "script/message.h"

/* Reads the English out of a cartridge image with Aeon Genesis's translation in it.
 *
 * The messages kept their numbers and their commands. Their tables are where they were, but hold addresses in the added
 * half megabyte, and the text there is plain bytes: a character of the game's font, or $FF and a command. What is
 * between two waits for a button often takes several boxes there, so the two texts are laid side by side. */

/* Before the first message of an image. */
void MilPatchText_Begin(const uint8_t *image);
/* The English for every piece of the message, as in translations/en but with \n for a new line and \f between pages.
 * An empty one means that nothing is said there. False if the image does not have the message; its pieces are then
 * NULL. Each is to be freed. */
bool MilPatchText_Message(const uint8_t *image, const MilMessage *message, char *english[kMilMessagePieces]);

/* A string at an address of the image, or NULL if there is no name. To be freed. */
char *MilPatchText_String(const uint8_t *image, uint32_t address);
/* The name whose Japanese the list at this address of the ROM points to. Both take addresses in its first release. */
char *MilPatchText_Listed(const uint8_t *image, uint32_t list, int index);
/* The name of the string at this address of the ROM. */
char *MilPatchText_At(const uint8_t *image, uint32_t address);
