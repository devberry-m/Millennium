#include "ui/narrate.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/describe.h"
#include "game/outdoors.h"
#include "game/places.h"
#include "patches/game_state.h"
#include "remaster/page.h"
#include "remaster/ui.h"
#include "ui/box.h"
#include "ui/speech.h"

enum { kColumn = 0x0612, kParty = 0x0400, kPeople = 0x1000, kNobody = 0x1000, kLevel = 0x0A, kHealth = 0x10, kMostHealth = 0x12 };
enum { kChoosingButton = 0x00AE6D, kChoosingFile = 0x2A9329, kChoosingTab = 0x2A93BE, kTab = 0x0614, kHalf = kMilColumns / 2 };

static int Word(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

static void Append(char *out, size_t size, const char *text) {
  const size_t used = strlen(out);
  if (text && *text) snprintf(out + used, size - used, "%s%s", used && out[used - 1] != '\n' && *text != '.' ? " " : "", text);
}

/* Dots and lines stand where there is nothing to write. */
static bool SaysNothing(const char *text) { return !text || !text[strspn(text, "._/ ")]; }

/* Adds the lines of `text` that `before` does not have. */
static void AppendNewLines(char *out, size_t size, const char *text, const char *before) {
  while (*text) {
    char line[512];
    const size_t length = strcspn(text, "\n");
    snprintf(line, sizeof(line), "%.*s", (int)length, text);
    if (!strstr(before, line)) Append(out, size, line);
    text += length + (text[length] != 0);
  }
}

/* The name under the cursor and the figures that belong to it, then what the settings say may be told of it. */
static void ReadRow(const MilPage *page, char *out, size_t size) {
  const MilLine *line = &page->line[page->cursor_line];
  const MilWords *name = NULL;
  for (int i = 0; i < line->count; i++) {
    const MilWords *piece = &line->piece[i];
    if (!name) {
      if (piece->last < page->cursor_first || piece->first > page->cursor_last) continue;
      name = piece;
    } else if (!piece->figures && !(piece->text && !strcmp(piece->text, "Macca"))) {
      break;
    }
    Append(out, size, piece->text);
  }
  if (!name || !g_mil_config.descriptions) return;
  char words[512] = "";
  if (name->thing == kMilThing_Item) MilDescribe_Item(name->number, words, sizeof(words));
  if (name->thing == kMilThing_Skill) MilDescribe_Skill(name->number, words, sizeof(words));
  if (*words) Append(out, size, "."), Append(out, size, words);
}

static void ReadMember(const MilPage *page, char *out, size_t size) {
  if (page->cursor_member >= kMilMembers) return;
  const int record = Word(kParty + 2 * page->cursor_member);
  if (record >= kNobody) {
    Append(out, size, "Empty place");
    return;
  }
  char text[96];
  Append(out, size, page->member[page->cursor_member].name.text);
  snprintf(text, sizeof(text), "HP %d of %d", Word(kPeople + record + kHealth), Word(kPeople + record + kMostHealth));
  Append(out, size, text);
}

static void ReadChoice(const MilPage *page, char *out, size_t size) {
  if (page->asks) {
    char hint[64];
    uint32_t color;
    snprintf(out, size, "%s", page->answer ? "No" : "Yes");
    if (MilUi_AnswerText(page->answer, hint, sizeof(hint), &color)) Append(out, size, "."), Append(out, size, hint);
  } else if (page->window && page->cursor_line >= 0) {
    ReadRow(page, out, size);
  } else if (page->cursor_member >= 0) {
    ReadMember(page, out, size);
  } else if (page->buttons && page->chosen >= 0 && MilGameState_WaitsAt() == kChoosingButton) {
    Append(out, size, page->button[page->chosen]);
  }
}

/* Everything in some columns of a page that has no window: a person's figures, or a file. */
static void ReadPage(int first, int last, char *out, size_t size) {
  for (int layer = 1; layer <= 2; layer++) {
    const MilLine *line;
    const int count = MilPage_Lines(layer, true, &line);
    for (int i = 0; i < count; i++) {
      bool any = false;
      for (int k = 0; k < line[i].count; k++) {
        const MilWords *piece = &line[i].piece[k];
        if (piece->first < first || piece->first > last || SaysNothing(piece->text)) continue;
        Append(out, size, piece->text), any = true;
      }
      if (any && strlen(out) + 1 < size) strcat(out, "\n");
    }
  }
}

/* The pages with the files have a question as well, and the tabs are pictures. */
static void ReadFiles(char *message, size_t size, char *choice, size_t choice_size) {
  static const char *const kTabs[] = {"New game", "Load", "Save"};
  MilTextLayer box;
  int left, top, right, bottom, shown;
  MilTextLayer_Read(&box, 0, kMilFieldHeight);
  if (MilBox_Find(&box, kMilFieldHeight, &left, &top, &right, &bottom) && !MilBox_Text(message, size, &shown)) *message = 0;
  if (MilGameState_WaitsAt() == kChoosingTab) {
    snprintf(choice, choice_size, "%s", g_ram[kTab] < 3 ? kTabs[g_ram[kTab]] : "");
    return;
  }
  const int file = g_ram[kColumn] & 1;
  snprintf(choice, choice_size, "File %d.", file + 1);
  ReadPage(file ? kHalf : 0, file ? kMilColumns - 1 : kHalf - 1, choice, choice_size);
}

enum { kSaid = 3 * kMilMaxEnglish, kChoice = 640 }; /* as long as a page's message */
static struct {
  int place_last, place_area, out_last, settled;
  const char *out_world;
  char message[kSaid], choice[kChoice], said_message[kSaid], said_choice[kChoice];
} s_nar = {.place_last = -1, .place_area = -1, .out_last = -1};

void MilNarrate_Forget(void) {
  memset(&s_nar, 0, sizeof(s_nar));
  s_nar.place_last = s_nar.place_area = s_nar.out_last = -1;
}

static void DescribePlace(const MilGameState *s) {
  static const char *const kFacing[] = {"North", "East", "South", "West"};
  const int place = s->y << 12 | s->x << 4 | s->facing, area = MilPlaces_Area(s->x, s->y);
  if (place == s_nar.place_last) return;
  s_nar.place_last = place;
  char text[256] = "", part[64];
  if (area != s_nar.place_area) {
    MilPlaces_FloorLabel(area, part, sizeof(part));
    Append(text, sizeof(text), MilPlaces_Name(area)), Append(text, sizeof(text), part), Append(text, sizeof(text), ".");
  }
  s_nar.place_area = area;
  const char *ahead = "passage"; /* a hidden one is a wall to everybody who has not been through it */
  switch (MilPlaces_SideKnown(s->x, s->y, s->facing)) {
    case kMilWall_Wall: ahead = "wall"; break;
    case kMilWall_Open: ahead = "open"; break;
    case kMilWall_Door: ahead = "door"; break;
    default: break;
  }
  snprintf(part, sizeof(part), "%s, %s, %d %d", kFacing[s->facing], ahead, s->x, s->y);
  Append(text, sizeof(text), part);
  MilSpeech_Say(text);
}

/* The worlds outdoors: where the party is, and what is next to it that it has been in. */
static void DescribeOutdoors(const MilGameState *s) {
  static const char *const kSides[] = {"north", "east", "south", "west"};
  const int x = s->out_x & 127, place = s->out_y << 8 | x;
  if (place == s_nar.out_last) return;
  s_nar.out_last = place;
  char text[256] = "", part[80];
  const char *world = MilOutdoors_World(x, s->out_y);
  if (world != s_nar.out_world) Append(text, sizeof(text), world), Append(text, sizeof(text), ".");
  s_nar.out_world = world;
  snprintf(part, sizeof(part), "%d %d", x, s->out_y);
  Append(text, sizeof(text), part);
  MilEntrance entrance[kMilEntrancesMax];
  const int count = MilOutdoors_Entrances(entrance, kMilEntrancesMax);
  for (int i = 0; i < count; i++)
    for (int side = 0; side < 4; side++) {
      if (entrance[i].x != x + (side == 1) - (side == 3) || entrance[i].y != s->out_y + (side == 2) - (side == 0)) continue;
      snprintf(part, sizeof(part), ", %s %s", entrance[i].visited && entrance[i].name ? entrance[i].name : "a door", kSides[side]);
      strncat(text, part, sizeof(text) - strlen(text) - 1);
    }
  MilSpeech_Say(text);
}

void MilNarrate_Update(void) {
  if (!g_mil_config.speech) {
    MilSpeech_Say("");
    return;
  }
  const MilLayers *layers = MilLayers_Get();
  if (!layers) return; /* the first frame after switching on */
  MilGameState state;
  MilGameState_Read(&state);
  if (state.in_game && MilGameState_Idle()) {
    *s_nar.said_message = *s_nar.said_choice = 0;
    if (state.outdoors) DescribeOutdoors(&state);
    else DescribePlace(&state);
    return;
  }
  char new_message[kSaid] = "", new_choice[kChoice] = "";
  const MilPage *page = MilPage_Read(layers, true);
  if (page->screen == kMilScreen_Other) {
    const uint32_t at = MilGameState_WaitsAt();
    if (at == kChoosingFile || at == kChoosingTab) ReadFiles(new_message, sizeof(new_message), new_choice, sizeof(new_choice));
    else if (page->uppers) {
      snprintf(new_message, sizeof(new_message), "%s", page->message);
      if (!MilUi_UpperText(page, new_choice, sizeof(new_choice))) ReadChoice(page, new_choice, sizeof(new_choice));
    } else if (state.in_game) ReadPage(0, kMilColumns - 1, new_message, sizeof(new_message));
    if (state.in_game) MilUi_StatusText(layers, new_message, sizeof(new_message), new_choice, sizeof(new_choice));
    if (state.in_game && page->box && !page->uppers) Append(new_message, sizeof(new_message), page->message), ReadChoice(page, new_choice, sizeof(new_choice));
  } else if (page->screen != kMilScreen_None) {
    if (page->box) snprintf(new_message, sizeof(new_message), "%s", page->message);
    if (!MilUi_NamingText(new_message, sizeof(new_message), new_choice, sizeof(new_choice)))
      ReadChoice(page, new_choice, sizeof(new_choice));
  }
  /* Text appears a letter at a time, and menus slide in: wait until it stands still. */
  enum { kChoiceStands = 8, kTextStands = 20 };
  const bool typing = MilGameState_Wait() == kMilWait_Typing;
  const int enough = *new_choice ? kChoiceStands : kTextStands;
  if (typing || strcmp(s_nar.message, new_message) || strcmp(s_nar.choice, new_choice)) {
    memcpy(s_nar.message, new_message, sizeof(s_nar.message));
    memcpy(s_nar.choice, new_choice, sizeof(s_nar.choice));
    s_nar.settled = 0;
  }
  if (s_nar.settled <= enough) s_nar.settled++;
  if (s_nar.settled != enough) return;
  char text[1700] = "";
  AppendNewLines(text, sizeof(text), s_nar.message, s_nar.said_message);
  if (*text || strcmp(s_nar.choice, s_nar.said_choice)) Append(text, sizeof(text), s_nar.choice);
  memcpy(s_nar.said_message, s_nar.message, sizeof(s_nar.said_message));
  memcpy(s_nar.said_choice, s_nar.choice, sizeof(s_nar.said_choice));
  if (!*text) return;
  MilSpeech_Say(""); /* the game may well say the same thing twice */
  MilSpeech_Say(text);
}
