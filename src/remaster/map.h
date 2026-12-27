#pragma once
#include "game/places.h"
#include "remaster/ui.h"

/* A piece of a floor on the screen. Centre and squares are in squares of the grid. */
typedef struct MilMapView {
  int area;
  float x, y, w, h, cell;
  float center_x, center_y;
  int here_x, here_y, facing; /* the party, or here_x -1 */
  const uint8_t *route, *route_y; /* squares to mark on the way */
  int route_length;
} MilMapView;
void MilMap_DrawFloor(MilPaint *p, const MilMapView *view);
/* The square under a point of the canvas; false beside the map. */
bool MilMap_SquareAt(const MilMapView *view, float x, float y, int *square_x, int *square_y);
/* The squares of a floor that the party has seen; false if there are none. */
bool MilMap_KnownBounds(int area, int *left, int *top, int *right, int *bottom);
/* Whether a way on from the squares the party knows is still to be taken, and the mark for it. */
bool MilMap_MoreToSee(int area);
void MilMap_UnexploredMark(MilPaint *p, float x, float y, float size);
/* The corners of a square, and the sign of a quest in it if there is nothing else to see. */
void MilMap_QuestMark(MilPaint *p, float x, float y, float size, bool sign);
/* All marks on the floor, one below the other, and what they stand for. */
void MilMap_DrawLegend(MilPaint *p, int area, float x, float y, float bottom);
/* What the mark for a MilPlaceKind stands for, or NULL if there is none. */
const char *MilMap_Legend(MilPlaceKind kind);
/* Draws that mark around a point. */
void MilMap_Mark(MilPaint *p, MilPlaceKind kind, float x, float y, float size, bool faded, int toward);
