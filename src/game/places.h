#pragma once
#include <stdbool.h>
#include <stdint.h>

/* What is where: the squares of every town and dungeon. Nothing here changes the game's memory.
 *
 * All of them share one grid of 128 by 64 squares. An area is one floor of one place on it, given for every four by
 * four squares. Directions are 0 north, 1 east, 2 south, 3 west, as in the game. Much of this is hidden from the
 * player in the original: show it only for squares that MilPlaces_Visited() knows. */

enum { kMilMapWidth = 128, kMilMapHeight = 64, kMilNoArea = -1 };

typedef enum MilWall { kMilWall_Open, kMilWall_Wall, kMilWall_OneWay, kMilWall_Door } MilWall;

/* False for the filling between the floors. */
bool MilPlaces_Used(int x, int y);
/* The game's own record of where the party has been. */
bool MilPlaces_Visited(int x, int y);
/* Unlit: the player sees nothing but black here. */
bool MilPlaces_Dark(int x, int y);
MilWall MilPlaces_Side(int x, int y, int direction);
/* A side as the player knows it: a way through that nobody has used looks like a wall. */
MilWall MilPlaces_SideKnown(int x, int y, int direction);
/* The area of a square: its place in the low seven bits and its floor in the high byte. */
int MilPlaces_Area(int x, int y);
/* Places that go on under another number are one, as long as they have one name and one floor. */
bool MilPlaces_SameFloor(int area, int other);
/* Which of the game's names for places it has, or -1. A place with more than one number has one name. */
int MilPlaces_NameNumber(int area);
/* The place's name in English, or NULL. */
const char *MilPlaces_Name(int area);
/* The same for the wide screen: without the setting for English as the game writes it. */
const char *MilPlaces_Shown(int area);
/* The floor as the game writes it: "B1", "2F", "45F". */
void MilPlaces_FloorLabel(int area, char *out, int size);
/* Floors count from 1 above the ground and from -1 below it. */
int MilPlaces_Floor(int area);
/* The smallest box around all squares of a floor, both ends included. */
bool MilPlaces_Bounds(int area, int *left, int *top, int *right, int *bottom);
/* Every floor the party has been on, place by place in the order of the names' table and from the top down. */
int MilPlaces_Known(int *areas, int max);
/* Whether the party has been on every square of a larger place, on all of its floors. Holes and warps don't count. */
bool MilPlaces_WalkedAll(void);

typedef enum MilPlaceKind {
  kMilPlace_None,
  /* Behind the doors that have a sign, in the order of the game's signs. */
  kMilPlace_Fusion, kMilPlace_Terminal, kMilPlace_Messian, kMilPlace_Gaian, kMilPlace_Garage, kMilPlace_Healer,
  kMilPlace_StairsUp, kMilPlace_StairsDown, kMilPlace_Lift, kMilPlace_Exit, kMilPlace_Valhalla, kMilPlace_Arcadia,
  kMilPlace_Town, kMilPlace_Factory, kMilPlace_Center, kMilPlace_Weapons, kMilPlace_Armor, kMilPlace_Junk, kMilPlace_Bar,
  kMilPlace_Casino, kMilPlace_Virtual, kMilPlace_Fortune, kMilPlace_Appraiser, kMilPlace_Rags, kMilPlace_Training,
  kMilPlace_BioLab, kMilPlace_Arsenal, kMilPlace_Control, kMilPlace_Disco, kMilPlace_Gym, kMilPlace_Cashier,
  kMilPlace_Keno, kMilPlace_Baccarat, kMilPlace_Slots, kMilPlace_CodeBreaker, kMilPlace_BigSmall, kMilPlace_Drugs,
  /* Floors that do something. */
  kMilPlace_Turner, kMilPlace_Hole, kMilPlace_Warp, kMilPlace_Hurts, kMilPlace_Belt,
  kMilPlace_Count
} MilPlaceKind;

/* What is on a square, as far as the party knows: a sign it has passed, or a floor it has stepped on. `faded` says
 * that it has only seen the door. `toward` is where a belt goes. */
MilPlaceKind MilPlaces_At(int x, int y, bool *faded, int *toward);
/* The sign on the door in that direction, or none. */
MilPlaceKind MilPlaces_Sign(int x, int y, int direction);
/* The shortest way over squares the party knows, as directions. It keeps off those that do something, unless there is
 * no other way; the goal may be anything. Returns its length, of which at most `max` are written, or -1. */
int MilPlaces_Route(int from_x, int from_y, int to_x, int to_y, uint8_t *directions, int max);
