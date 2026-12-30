#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "gfx/layers.h"
#include "ui/names.h"
#include "ui/script.h"

/* What the game shows on its screen, as things rather than as pixels: its windows line by line, its buttons, the
 * message, the party's cards and the cursor. It is read from the game's own tiles, so it covers every menu the game
 * has without knowing any of them. */

typedef enum MilScreen {
  kMilScreen_None,  /* dark */
  kMilScreen_View,  /* a scene above and the party below, with windows over them */
  kMilScreen_List,  /* a list that covers the whole screen */
  kMilScreen_World, /* the map outdoors */
  kMilScreen_Other, /* pages of their own: figures, files, title */
} MilScreen;

/* Something written on one line. */
typedef struct MilWords {
  int first, last;       /* columns of the game's grid of 32 */
  const uint16_t *cells; /* the line in the game's own characters, all 32 */
  const char *text;      /* in letters, or NULL when it can only be drawn from the cells */
  const char *brief;     /* a shorter form, or NULL */
  bool figures;          /* they belong to the right of their column */
  MilThing thing;        /* what it names, if anything */
  int number;
  uint32_t color;        /* the game's colour for it */
  uint32_t faint;        /* a bit for each column that the game has dimmed, if others are not: who cannot wear a thing */
  char latin[kMilColumns + 1];
} MilWords;

enum { kMilWordsInLine = 12, kMilLines = 24, kMilButtons = 5, kMilMembers = 6 };

typedef struct MilLine {
  int row, y; /* row of the game's map, and its scanline */
  int count;
  MilWords piece[kMilWordsInLine];
} MilLine;

/* One of the cards below the view, as far as it is written there. */
typedef struct MilMember {
  bool shown;
  MilWords name;
  int hp, mp; /* -1 where the game shows dots */
} MilMember;

/* A card above those of the party: a demon in the computer, or a place in the new order. */
enum { kMilUppers = 12, kMilNobody = -1 };
typedef struct MilUpper {
  int record; /* where it begins, or kMilNobody */
  int cost;   /* Macca to summon it, 0 if the game names none */
} MilUpper;

typedef struct MilPage {
  MilScreen screen;
  /* The message box. */
  bool box;
  bool known;                 /* the words are below; else they have to be shown as the game draws them */
  char message[3 * kMilMaxEnglish];
  int shown;                  /* how much of it has been typed */
  int box_left, box_top, box_bottom; /* inside, on the game's screen */
  bool waiting;               /* for a button to go on */
  bool asks;                  /* YES or NO */
  int answer;                 /* 0 yes, 1 no */
  /* The window with a list, which lies over the party. */
  bool window;
  int left, right;            /* columns inside it */
  int lines;
  MilLine line[kMilLines];
  bool more_above, more_below;
  /* The buttons at the foot of the view. */
  int buttons, chosen;        /* chosen is -1 if none is marked */
  const char *button[kMilButtons];
  /* Little figures at the top of the view, one for each enemy: on the game's screen. */
  int foes_left, foes_right;
  char sign[kMilColumns];     /* what the door in front of the party says, as the game writes it, or empty */
  bool party;                 /* the cards are there to be read */
  bool bare;                  /* the scene is all there is: the game has made everything around it black */
  MilMember member[kMilMembers];
  int uppers;                 /* cards above those, in rows of three; only on the pages that have them */
  MilUpper upper[kMilUppers];
  bool ordering;              /* they are places for the party's new order, and the next to get one is... */
  int next;                   /* ...this one of `member`, or -1 */
  /* The cursor's frame: which line, and which columns. */
  int cursor_line;            /* in `line`, or -1 */
  int cursor_member;          /* in `member`, or -1 */
  int cursor_upper;           /* in `upper`, or -1 */
  int cursor_first, cursor_last;
} MilPage;

/* Reads the page of the current frame. Valid until the next call. */
const MilPage *MilPage_Read(const MilLayers *layers, bool english);
/* Copies that page so that it outlasts the next call. `names` gets the rows that its words point into. */
void MilPage_Copy(MilPage *to, MilNames *names, const MilPage *page);
/* The bar that glows faster the likelier each step here leads to a fight. False if it is not there. */
bool MilPage_DangerBar(const MilLayers *layers, bool outdoors, MilArea *bar);
/* Whether the game shows nothing but a picture now, as in the ending. */
bool MilPage_IsBare(void);
/* The lines on one of the backgrounds, whatever is there. Returns how many; they are valid until the next call. */
int MilPage_Lines(int layer, bool english, const MilLine **lines);
/* One line of a character of the game's font, a bit for each pixel with the left one on top. */
int MilPage_FontLine(int tile, int line);
