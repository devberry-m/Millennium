#pragma once
#include "remaster/ui.h"

/* The pages of the player's own book, and what they share. Used by book.c and the files of the pages. */

typedef enum MilTab { kMilTab_Map, kMilTab_Goals, kMilTab_Demons, kMilTab_Fusions, kMilTab_Log, kMilTabCount } MilTab;
typedef enum MilKey { kMilKey_Up, kMilKey_Down, kMilKey_Left, kMilKey_Right, kMilKey_Previous, kMilKey_Next,
                      kMilKey_Close, kMilKey_Map, kMilKey_Book, kMilKey_Choose, kMilKeyCount } MilKey;
enum { kMilPagePad = 26, kMilPageRow = 46 };

/* The chosen row of a page. Each page keeps it within its list by MilPages_Scroll. */
int *MilPages_Row(MilTab tab);
/* Returns the first row to draw. */
int MilPages_Scroll(MilTab tab, int count, int room);
void MilPages_Bar(MilPaint *p, float x, float y, float w, float h);
void MilPages_Empty(MilPaint *p, float x, float y, float w, const char *text);
/* What the page has to say aloud about its row. */
void MilPages_Tell(const char *format, ...);

/* map_page.c */
void MilMapPage_Open(void);
void MilMapPage_Draw(MilFrame *f, float x, float y, float w, float h);
/* While the cursor is on the map the page takes the keys. True if it did. */
bool MilMapPage_Press(MilKey key);
/* The square that the cursor is on, or -1 while it is not on the map. */
int MilMapPage_Spot(void);
/* Puts the cursor on the map, if there is one. */
void MilMapPage_Point(void);

/* The cursor on a map, and what it can jump to. */
enum { kMilMapMarks = 128 };
typedef struct MilMapCursor {
  bool pointing, here; /* the page shows where the party is */
  int x, y, left, top, right, bottom; /* where it is, and how far it may go */
  int marks;
  struct { uint8_t x, y; } mark[kMilMapMarks];
  float draw_x, draw_y, draw_size; /* its square on the page */
  int length; /* of the way to it, or -1 */
} MilMapCursor;

/* world_page.c: the maps outdoors on the page of the maps. */
bool MilWorldPage_Known(int world);
/* Draws one into a rectangle, with the way to the cursor, and fills in the cursor. Returns what that is on, or NULL. */
const char *MilWorldPage_Draw(MilFrame *f, int world, float x, float y, float w, float h, MilMapCursor *cursor);

/* goal_page.c */
void MilGoalPage_Draw(MilFrame *f, float x, float y, float w, float h);

/* demon_pages.c */
void MilDemonPages_Open(void);
void MilDemonPage_Draw(MilFrame *f, float x, float y, float w, float h);
void MilDemonPage_NextOrder(void);
void MilFusionPage_Draw(MilFrame *f, float x, float y, float w, float h);
