#pragma once
#include <stdbool.h>

/* Player settings for this port's additions, kept in millennium.ini beside the
 * executable. The defaults are the stock game. options.h has the presets and the texts of the menu. */
enum { kMilAreaMap_Off, kMilAreaMap_Page, kMilAreaMap_Corner }; /* the last also has the page */

/* What the player is told about. */
enum { kMilOrder_Race, kMilOrder_Name, kMilOrder_Level, kMilOrderCount };
enum { kMilTell_Nothing, kMilTell_Known, kMilTell_All };
enum { kMilTalkHints_Off, kMilTalkHints_CanJoin, kMilTalkHints_Known, kMilTalkHints_All };

typedef struct MilRuntimeConfig {
  int hud;            /* status strip: place, facing, moon, money, alignment */
  int high_contrast;  /* solid black panels with white text */
  int hd_sprites;     /* 4x pictures from hd/sprites/ replace matching sprites */
  int english;        /* English in place of the Japanese */
  int script;         /* whose: see MilScript_ForSetting */
  int encounter_rate; /* percent of the stock chance, 0 to 200 */
  int fiends;         /* they come whenever the party steps on one of their squares */
  int magnetite_use;  /* percent of the stock cost of walking with demons */
  int difficulty;     /* kMilDifficulty_*, see game/difficulty.h */
  int damage_taken, damage_dealt; /* percent of what the difficulty makes of it, 0 to 200 */
  int experience;     /* percent of what a fight gives, 0 to 200 */
  int money;          /* the same */
  int level_cap;
  int battle_items, party_demons; /* see patches/limits.c */
  int nuzlocke;       /* for the next new game; what holds in a game is in patches/run.h */
  int randomizer;     /* kMilRandomizer_*, see patches/randomizer.h */
  int random_demons;
  int seed;           /* what a playthrough gets when it first needs one, or 0 for one of its own */
  int bugfixes;       /* the original's faults in fights are put right */
  int fast_steps;     /* shorter steps and turns in dungeons */
  int message_speed;  /* 0 stock, 1 fast, 2 fastest */
  int sort_items;     /* keep the bag ordered by kind */
  int stat_preview;   /* what equipping the item under the cursor would change */
  int pad_layout;     /* controllers: 0 the lower button confirms, 1 the right one, as on a Super Famicom */
  int title_after_save; /* "no" to "continue the game?" leads to the title screen */
  int less_flashing;  /* limits how fast the whole picture changes brightness */
  int readable_font;  /* overlay text in larger letters that are hard to mistake for each other */
  int speech;         /* menus, places and messages read aloud */
  int discord_status; /* place, level and moon for the Discord app on the same computer */
  int menu_sounds;    /* those of the game in our menus */
  int area_map;       /* kMilAreaMap_*: the squares already visited */
  int preset;        /* the MilPreset the values came from, never Custom */
  int own_rules;      /* the player chose Custom */
  int remaster;       /* kMilScreenMode_* */
  /* What only the wide layout has, or what is on its pages: */
  int second_screen;  /* map, menus and lists on a screen of their own */
  int descriptions;   /* what the item or skill under the cursor does */
  int alignment_hints; /* 0 none, 1 a gauge, 2 where an answer leads, 3 by how much */
  int key_hints;      /* the keys of the wide screen, at the bottom */
  int quick_heal;     /* a key that heals the party with its own spells */
  int compendium;     /* the pages about demons and their fusions */
  int demon_order;    /* kMilOrder_*, chosen on the page itself */
  int enemy_info;     /* kMilTell_*, as are the next two */
  int damage_forecast;
  int fusion_results;
  int talk_hints;     /* kMilTalkHints_* */
  int auto_walk;      /* the party walks to a place chosen on the map */
  int journal;        /* the goal of the moment, here and on maps */
} MilRuntimeConfig;

extern MilRuntimeConfig g_mil_config;

/* The original 4:3 picture, the wide layout that is drawn anew, and the look of 1994 on a wide window. */
enum { kMilScreenMode_Original, kMilScreenMode_Wide, kMilScreenMode_ClassicFrame, kMilScreenMode_ClassicScene,
       kMilScreenMode_Count };
/* Whether the layout is the one drawn anew. The classic ones play as the original does. */
static inline bool MilConfig_IsWide(void) { return g_mil_config.remaster == kMilScreenMode_Wide; }
static inline bool MilConfig_IsClassic(void) { return g_mil_config.remaster > kMilScreenMode_Wide; }

void MilConfig_Load(void);
/* Whether there was no file to load: the program runs for the first time. */
bool MilConfig_IsNew(void);
/* Puts in what the player chose in RecompLauncher before the first start, over a preset. */
void MilConfig_UseEarly(void);
void MilConfig_Save(void);
/* From true to false only the controls are saved, and then the other settings are again as they were at first. */
void MilConfig_Hold(bool on);
/* The setting stored under this name in millennium.ini, or NULL. */
int *MilConfig_Find(const char *key);
/* Stores a value, held to the setting's range; false if there is no such name. */
int MilConfig_Set(const char *key, int value);
/* The largest value, or 0. */
int MilConfig_Most(const char *key);
