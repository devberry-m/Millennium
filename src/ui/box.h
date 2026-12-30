#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ui/text_layer.h"

/* The box that messages are typed in. It is on the first background. */

enum {
  kBoxTile = 0x170, kBoxColumns = 24, kBoxRows = 6, /* its tiles, row by row */
  kBoxWidth = kBoxColumns * 8,
};

/* Where the inside of the box is on the screen, by its tiles. Some are not as wide as they could be. */
bool MilBox_Find(const MilTextLayer *l, int height, int *left, int *top, int *right, int *bottom);
/* All that the box holds in English, and how much of it has been typed. False if there is no English for some of it. */
bool MilBox_Text(char *whole, size_t size, int *shown);
/* What is moving up and out of the box while the game empties it, and by how many pixels it has. False if there is nothing. */
bool MilBox_Leaving(char *whole, size_t size, int *shown, int *gone);
/* The same as the game writes it, in its own characters. False if some of it is not known. */
bool MilBox_Original(char *whole, size_t size, int *shown);
/* Whether the English that is in the box now goes on, on another page. */
bool MilBox_HasMore(void);
/* Takes the buttons that are down, and gives those the game may see: while there is more to read, a press turns the page. */
uint16_t MilBox_Buttons(uint16_t pressed);
void MilBox_Forget(void);
void MilBox_SaveRollback(void);
void MilBox_LoadRollback(void);
