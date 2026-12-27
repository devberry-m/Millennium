#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "patches/world_memory.h"

/* The three worlds outdoors, which share one map of 256 by 256 squares, and the ways from there into the places. */

typedef struct MilEntrance {
  int x, y;           /* where on the map */
  int inside_x, inside_y;
  const char *name;   /* of the place behind it, in English, or NULL */
  const char *shown;  /* the same as the wide screen writes it */
  bool visited;       /* the party has been behind it */
} MilEntrance;

enum { kMilEntrancesMax = 96 };

/* The world that a square belongs to, in English. */
const char *MilOutdoors_World(int x, int y);
bool MilOutdoors_SameWorld(int x, int y, int other_x, int other_y);
/* What of the map belongs to a world, 0 to 2, and its name. */
enum { kMilWorlds = 3 };
int MilOutdoors_WorldOf(int x, int y);
void MilOutdoors_Bounds(int world, int *left, int *top, int *right, int *bottom);
/* All ways in. Returns how many. */
int MilOutdoors_Entrances(MilEntrance *out, int max);
/* Whether a visited one before `i` has the same name and is close to it: one name is enough for both. */
bool MilOutdoors_NamedNearby(const MilEntrance *entrance, int i);

/* What the party has seen, with what lies around the places it has been in: a game may be older than the record. */
void MilOutdoors_Seen(MilWorldSeen *seen);
bool MilOutdoors_HasSeen(const MilWorldSeen *seen, int x, int y);

/* The eight directions outdoors, from north to the right. */
extern const int kMilOutdoorsStep[8][2];
/* The shortest way over squares the party has seen, past doors, and past squares where something may happen unless
 * there is no other. Its first `max` directions go into `way`.
 * Returns its length, or -1 if there is none. */
int MilOutdoors_Route(int x, int y, int to_x, int to_y, uint8_t *way, int max);
