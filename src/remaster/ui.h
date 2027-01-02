#pragma once
#include "patches/game_state.h"
#include "patches/tap.h"
#include "remaster/icons.h"
#include "remaster/page.h"
#include "remaster/paint.h"

/* The parts of the wide layout and of the settings. */

/* skin.c: the look. Colors follow the high contrast setting. */
/* The frame is of another color on the pages about a person and in the house of fusion, as in the original. Holds until the
 * next call. */
typedef enum MilTone { kMilTone_Walk, kMilTone_Person, kMilTone_Fusion } MilTone;
void MilUi_SetTone(MilTone tone);
uint32_t MilTheme_Edge(void);
uint32_t MilTheme_Text(void);
uint32_t MilTheme_Dim(void);
/* For a row of a list: small print has to stand out from the bar under the cursor. */
uint32_t MilTheme_RowInk(bool chosen, uint32_t color);
uint32_t MilTheme_Gold(void);
uint32_t MilTheme_Good(void);
uint32_t MilTheme_Bad(void);
uint32_t MilTheme_Law(void);
uint32_t MilTheme_Neutral(void);
uint32_t MilTheme_Chaos(void);
uint32_t MilTheme_Alignment(MilAlignment alignment);
/* A skill's own color, by what it takes: MP or HP. */
uint32_t MilTheme_Skill(bool in_hp);

/* What a box is for, which decides how it looks: a window that says something, one with a list, a plate over the picture, the
 * card of somebody, a part of a page, a button without and with the cursor, a command of the game with it, a small label. */
typedef enum MilBox { kMilBox_Window, kMilBox_List, kMilBox_Plate, kMilBox_Card, kMilBox_Inset, kMilBox_Button, kMilBox_Chosen,
                         kMilBox_ChosenCommand, kMilBox_Tag } MilBox;
/* An edge other than MilTheme_Edge marks the box; a label can go without one. */
void MilUi_Box(MilPaint *p, MilBox kind, float x, float y, float w, float h, uint32_t edge);
/* While it is on, what a page stands on can be seen through its parts. */
void MilUi_SeeThrough(bool on);
/* The ground of a small map: green toward the bottom. */
void MilUi_MapScreen(MilPaint *p, float x, float y, float w, float h);
/* What is under the cursor. */
void MilUi_Cursor(MilPaint *p, float x, float y, float w, float h);
/* `part` of it filled, on a dark track. */
void MilUi_Gauge(MilPaint *p, float x, float y, float w, float h, float part, uint32_t from, uint32_t to);
/* The same for one of the six abilities. */
void MilUi_AbilityGauge(MilPaint *p, float x, float y, float w, float h, float part);
void MilUi_AlignmentScale(MilPaint *p, float x, float y, float w, float h, float neutral, float chaos);
void MilUi_Ground(MilPaint *p, float x, float y, float w, float h);
/* The same for a page that takes up everything, with the bars at its edges. */
void MilUi_Page(MilPaint *p);
void MilUi_Header(MilPaint *p, float h);
/* The line between the game's picture and what is beside or below it. */
void MilUi_Sill(MilPaint *p, float x, float y, float w, float h);

/* scenery.c: the original's own pictures. Sizes of a dot are rounded to whole pixels. */
/* The time in the game's pictures, 60 a second. It stands still for those who want less flashing. */
uint32_t MilUi_Time(void);
/* Around its middle. 0 is the new moon, 8 the full one. */
void MilUi_Moon(MilPaint *p, float x, float y, float size, int phase, bool turns);
void MilUi_Imp(MilPaint *p, float x, float y, float dot); /* the small demon of the cards */
/* The sign of a place for equipment. */
void MilUi_GearIcon(MilPaint *p, int slot, float x, float middle, float dot);
void MilUi_VirtualSpace(MilPaint *p, float x, float y, float w, float h, float dot); /* for a portrait */
void MilUi_Face(MilPaint *p, float x, float y, float dot); /* faint, around its middle */
void MilUi_Terminal(MilPaint *p); /* the room, as the ground of a page */
/* Where the view has that face, its stone goes on to the edges, also while the scene opens like a door. For every
 * picture; `view` is as large as the field. */
void MilUi_WidenFace(uint32_t *view);

/* ---- The wide layout ---- Each part draws one thing from what the game shows and holds in memory. */

typedef struct MilFrame {
  MilPaint paint;
  const MilPage *page;
  const MilLayers *layers;
  const uint32_t *field;                /* the game's own picture */
  MilGameState state;
  /* Where things go, in units. */
  float margin;
  float pixel_aspect;                   /* of the game's pixels, by the display setting */
  float view_x, view_y, view_w, view_h; /* the game's view */
  float bar_y, cards_y;                 /* the end of it, and the party, with the danger bar between them */
  float strip_y, strip_h;               /* money and the like at the very bottom */
  bool plain;                           /* the scene with the game's own windows over it, not a page of its own */
} MilFrame;

/* A piece in letters, or in the game's own characters if it has none. Returns its width. */
float MilUi_Piece(MilPaint *p, const MilWords *piece, MilFace face, float size, float x, float y, float most,
                  MilAlign align, uint32_t color);
void MilUi_Party(MilFrame *f);    /* cards.c */
/* On the pages that have cards above the party's as well. */
void MilUi_Uppers(MilFrame *f);
/* The one of them under the cursor, in words. False if it is elsewhere. */
bool MilUi_UpperText(const MilPage *page, char *out, size_t size);
/* All six below each other. */
void MilUi_PartyColumn(MilFrame *f, float x, float y, float w, float h);
void MilUi_PartyHealed(void);     /* the figures on the game's own list are out of date now */
void MilUi_Strip(MilFrame *f);    /* hud.c, as are the next eight */
/* The game's bar that glows with the danger of a fight, in the middle of `w`. Returns the height it takes, there or not. */
float MilUi_DangerBar(MilFrame *f, bool outdoors, float x, float y, float w);
enum { kMilUi_CardWidth = 390 }; /* of the cards at the top left, which stand below each other */
float MilUi_Place(MilFrame *f, float x, float y, float w); /* returns the height */
float MilUi_PlaceBand(MilFrame *f, float x, float y, float w); /* the same, low and wide */
/* Words of the game's own, in the language that is on. */
const char *MilUi_HumanName(void);
const char *MilUi_SideName(MilAlignment side);
/* `text` with the names of the sides as they are shown. Holds for the next few calls. */
const char *MilUi_WithSides(const char *text);
void MilUi_MoonText(int phase, char *text, size_t size);
float MilUi_Buttons(MilFrame *f); /* returns where they end */
/* Where the buttons begin that reach down to `y`; past the right edge if none does. */
float MilUi_ButtonsLeft(const MilFrame *f, float y);
void MilUi_Foes(MilFrame *f);
void MilUi_FoesInfo(MilFrame *f, float y); /* fight.c, as are the next two */
/* Below the buttons that end at `y`: what a weapon would do, or whether there is any use in talking. */
void MilUi_Command(MilFrame *f, float y);
/* The same on a page of their own, as wide as asked for. Return the height; draw nothing if `paint` is false. */
float MilUi_FoesPage(MilFrame *f, float x, float y, float w, bool brief, bool paint);
float MilUi_CommandBox(MilFrame *f, float x, float y, float w, bool paint);
/* What the chosen attack would do to those who can be hit. Returns the height it takes, 0 for nothing. */
float MilUi_Forecast(MilPaint *p, float x, float y, float w, bool paint);
void MilUi_Sign(MilFrame *f);
void MilUi_Windows(MilFrame *f);  /* windows.c, as are the next two */
/* What somebody says, in a wide window that ends at `bottom`, with the answers above it. */
void MilUi_Message(MilFrame *f, float bottom);
/* The list that is open, or the answers to a question, for a screen of its own. The first call measures it for the
 * others. Drawing fills in what can be tapped and returns how much that is. */
typedef struct MilTapArea {
  float x, y, w, h;
  MilTap tap;
  bool at_once; /* the first tap makes the choice */
} MilTapArea;
bool MilUi_OpenList(MilFrame *f, float *w, float *h);
int MilUi_DrawOpenList(MilFrame *f, float x, float bottom, MilTapArea *areas, int most);
/* About the row under the cursor. Returns the height; draws nothing if `paint` is false. */
float MilUi_OpenListDetails(MilFrame *f, float x, float y, float w, bool paint);
/* What there is to tell of an item or a skill. Returns the height it takes, 0 for nothing. */
float MilUi_Details(MilPaint *p, MilThing thing, int number, float x, float y, float w, bool paint);
/* wear.c: what a weapon or a piece of armor would do for the people. Returns the height it takes, 0 for nothing. */
/* The name under the cursor of a list, for which there may be more to tell, or NULL. */
const MilWords *MilUi_Chosen(const MilPage *page);
float MilUi_Wear(MilPaint *p, int item, float x, float y, float w, bool paint);
/* fuse.c: the lists of the house of fusion, with what comes of each row. False if none is open, or without the English
 * text or the setting for it. */
bool MilUi_Fusion(MilFrame *f);
void MilUi_Minimap(MilFrame *f);  /* map.c */
void MilUi_Outdoors(MilFrame *f); /* outdoors.c: the whole screen while the party walks there */
/* toast.c: news of an achievement at the top of the picture. `over` is the part of its time that has passed. */
struct MilToast;
void MilUi_Toast(MilPaint *p, const struct MilToast *toast, float over);
int MilUi_ToastEnd(void);
bool MilUi_Files(MilFrame *f);    /* files.c: the page of the saved games. False if it is not there */
bool MilUi_Naming(MilFrame *f);   /* naming.c: giving somebody a name. False if the game does not ask for one */
/* The name so far and the letter under the cursor, in words. */
bool MilUi_NamingText(char *page, size_t page_size, char *choice, size_t size);
bool MilUi_Status(MilFrame *f);   /* status.c: somebody's page. False if the game shows none */
/* What is chosen on such a page, in words, while there is something to choose. The page itself is left alone if there is
 * nothing shorter to say of it. */
bool MilUi_StatusText(const MilLayers *l, char *page, size_t page_size, char *choice, size_t size);
/* demon.c. The color of a skill's name. */
uint32_t MilUi_SkillInk(int skill);
/* Whether the player may be told about a demon by a setting that says Nothing, Known or All. */
bool MilUi_MayTell(int setting, int number);
/* A demon with its figures, skills, which are its own if there are none given, and with `takes` what hurts it. Those it
 * takes over from others are marked in front of `x`. Returns its height. */
float MilUi_DemonSheet(MilPaint *p, int number, const int *skills, bool takes, float x, float y, float w);
/* What hurts it and what does not, in lines behind a column of labels, or right behind each if that is 0. `brief`
 * leaves out what is only resisted. */
float MilUi_Takes(MilPaint *p, int number, bool brief, float size, float label, float x, float y, float w, bool paint);
/* The same for one of the two people, by what they wear. */
float MilUi_PersonTakes(MilPaint *p, int person, float size, float label, float x, float y, float w, bool paint);
/* portrait.c: somebody in a box of their own. False if there is no picture of them. */
bool MilUi_DemonPortrait(MilPaint *p, int demon, float x, float y, float w, float h);
bool MilUi_PersonPortrait(MilPaint *p, int person, float x, float y, float w, float h);
/* MilUi_DemonSheet with the portrait in its upper right corner. */
float MilUi_DemonPage(MilPaint *p, int demon, const int *skills, bool takes, float x, float y, float w);
/* hints.c: the hero's alignment, 0 to 255, on a scale from Law to Chaos. */
void MilUi_AlignmentGauge(MilPaint *p, float x, float y, float w, float h, int value);
/* Tells the player when it has moved. */
void MilUi_WatchAlignment(const MilFrame *f);
/* The worst of somebody's conditions, by the bits of their record, or NULL. */
const char *MilUi_Condition(int bits);
/* Follows which attack is being chosen. Call it on every frame of a fight. */
void MilUi_WatchAttack(const MilPage *page);
/* It is being chosen from the buttons or a list, which have a card beside them. */
bool MilUi_AttackHasCard(const MilPage *page);
/* What it would do to a group of enemies. False if there is nothing to say, or not yet. */
bool MilUi_AttackText(int group, int number, char *text, size_t size, uint32_t *color);
/* Where an answer to the question on the screen leads. False if there is nothing to say of it. */
bool MilUi_AnswerText(int answer, char *text, size_t size, uint32_t *color);
/* A label that says an answer to the question on the screen leads, up to `right`. Returns its width, 0 for none. */
float MilUi_AnswerChip(MilPaint *p, int answer, float right, float y);
/* Whether the demon could be won over. False if the player does not want to know. */
bool MilUi_JoinText(int number, char *text, size_t size, uint32_t *color);
/* notice.c: a line at the top of the picture for a while, or for as long as it is asked for. */
void MilUi_Notify(const char *text, uint32_t color);
/* What is kept from one picture to the next. */
void MilUi_ForgetNotices(void);
void MilUi_ForgetAlignment(void);
void MilUi_ForgetMessages(void);
void MilUi_ForgetParty(void);
void MilUi_ForgetFusion(void);
void MilUi_NotifyWhile(const char *text, uint32_t color);
void MilUi_Notices(MilFrame *f);
