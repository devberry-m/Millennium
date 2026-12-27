#pragma once
#include <stdbool.h>
#include <stdint.h>

/* What the player taps on a second screen, done with the game's own buttons: the cursor goes there step by step, and
 * then the choice is confirmed. Any button of the player ends it. */

struct MilPage;

typedef enum MilTapKind {
  kMilTap_Nothing,
  kMilTap_Own,    /* nothing of the game's: `index` means something to who drew it */
  kMilTap_Press,  /* a button of the console, its bit in `index` */
  kMilTap_Button, /* a button on the page */
  kMilTap_Row,    /* a line of the open list */
  kMilTap_Answer, /* YES or NO */
} MilTapKind;

typedef struct MilTap {
  MilTapKind kind;
  int index;
  int first, last; /* of a line, these columns, or -1 */
} MilTap;

enum { kMilPress_A = 0x0080, kMilPress_B = 0x8000 };

/* With `confirm` the choice is also made, not only looked at. */
void MilTap_Start(MilTap tap, bool confirm);
bool MilTap_Active(void);
/* Whether the game's cursor is there already. */
bool MilTap_IsChosen(MilTap tap);
/* Where the cursor is. To be called with every page that is read. */
void MilTap_See(const struct MilPage *page);
/* The buttons the game is to see, from those of the player. To be called once a frame. */
uint16_t MilTap_Buttons(uint16_t pressed);
void MilTap_Forget(void);
void MilTap_SaveRollback(void);
void MilTap_LoadRollback(void);
