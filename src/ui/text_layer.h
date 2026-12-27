#pragma once
#include <stdbool.h>
#include <stdint.h>

/* One of the backgrounds of the last frame drawn, one pixel of it at a time. */
typedef struct MilTextLayer {
  int layer;           /* 0 to 3 */
  bool shown;
  uint32_t map;         /* word address of 32 by 32 cells, or of two or four of those */
  bool wide, high;
  uint32_t tiles;
  int depth;           /* bits of a pixel */
  int scroll_x;
  uint16_t source[256]; /* the line of the map that each scanline shows; 0xFFFF where it is off */
} MilTextLayer;

/* A cell of the map by its row and column: tile, colours and all. */
uint16_t MilTextLayer_Cell(const MilTextLayer *l, int row, int column);
int MilTextLayer_Rows(const MilTextLayer *l);
void MilTextLayer_Read(MilTextLayer *l, int layer, int height);
/* The colour number at a place on the screen, 0 where it is clear. */
int MilTextLayer_Pixel(const MilTextLayer *l, int x, int y);
/* The scanline where a row of the map starts, or -1 if none of it is on screen. */
int MilTextLayer_RowTop(const MilTextLayer *l, int row, int height);
