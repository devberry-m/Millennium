#pragma once
#include <stdbool.h>
#include <stdint.h>

/* The game's picture taken apart: every background and the sprites by themselves, as they
 * were on each line. The remaster layout uses it to show the view without the windows that
 * the game lays over it, and to find out what is written where. */

enum { kMilFieldWidth = 256, kMilFieldHeight = 224, kMilLayerCount = 6 };
enum {
  kMilFigures = 0,   /* background 1: pictures and marks in front of the view */
  kMilView = 1,      /* background 2: the first-person view, or the city */
  kMilText = 2,      /* background 3: the frame, windows and text */
  kMilParty = 3,     /* background 4: the list of the party */
  kMilSprites = 4,   /* people and demons */
  kMilInterface = 5, /* sprites of the menus: the blue panels and the cursor's bar */
};

typedef struct MilLayers {
  bool valid;                          /* false while the screen is off or in mode 7 */
  uint8_t shown;                       /* a bit for each layer seen on some line */
  uint8_t mode[kMilFieldHeight];    /* video mode of each line; 0xFF is a dark one */
  uint8_t brightness;                  /* 0 to 15, of the middle line */
  uint8_t row[4][kMilFieldHeight];  /* the row of pixels of each background's map on each line */
  int cursor[4];                       /* the cursor's bar: left, top, right, bottom; empty if there is none */
  uint32_t pixels[kMilLayerCount][kMilFieldHeight][kMilFieldWidth]; /* ARGB; alpha 0 is nothing */
} MilLayers;

/* A place on the game's own picture, in its pixels; the right and lower ends are not included. */
typedef struct MilArea { int left, top, right, bottom; } MilArea;

/* How the picture chip was set up while it drew a line. The game changes that in the middle of the picture. */
typedef struct MilScanline {
  uint8_t mode;     /* 0xFF for a dark line */
  uint8_t enabled;  /* a bit for each background, and 16 for the sprites */
  uint8_t wide, high;                    /* the same bits: maps of 64 columns, and of 64 rows */
  uint16_t map[4], tiles[4];             /* word addresses in video memory */
  uint16_t scroll_x[4], scroll_y[4];     /* scroll_y is the line of the background, before it wraps */
} MilScanline;

/* The last frame drawn, line by line, and the video memory it was drawn from. */
const MilScanline *MilLayers_Scanlines(void);
const uint16_t *MilLayers_Vram(void);

/* Draws the finished frame, keeping the layers if somebody asked for them. */
void MilLayers_DrawFrame(void);
/* Whether to keep the layers from the next frame on. */
void MilLayers_Want(bool wanted);
/* The last frame's layers, or NULL if they were not kept. */
const MilLayers *MilLayers_Get(void);
/* What a layer has inside an area. False, and an empty area, if there is nothing. */
bool MilLayers_Inside(const MilLayers *l, int layer, const MilArea *where, MilArea *found);
/* The view without windows: what the picture shows where nothing covers it, and elsewhere the
 * layers below put together again. `out` has room for the whole field. */
void MilLayers_ComposeView(const MilLayers *l, const uint32_t *field, uint32_t *out);
void MilLayers_Forget(void);
