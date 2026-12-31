#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/journal.h"
#include "game/outdoors.h"
#include "game/places.h"
#include "remaster/icons.h"
#include "remaster/pages.h"

typedef enum Goal { kGoal_Open, kGoal_Side, kGoal_Done } Goal;

static void GoalMark(MilPaint *p, Goal goal, float x, float y) {
  MilIcon_Draw(p, goal == kGoal_Done ? kMilIcon_Done : goal == kGoal_Side ? kMilIcon_SideQuest
                  : kMilIcon_Quest, x, y, 22, goal == kGoal_Done ? MilTheme_Good() : goal == kGoal_Side
                  ? MilTheme_Law() : MilTheme_Gold());
}

/* What the marks before the goals mean. */
static void GoalKey(MilPaint *p, float x, float y, float w) {
  static const char *const kWords[] = {"In progress", "Optional", "Done"};
  MilPaint_Fill(p, x, y, w, 1.5f, MilTheme_Edge());
  for (int i = kGoal_Open; i <= kGoal_Done; i++) {
    const float at = x + w * (float)i / 3;
    GoalMark(p, (Goal)i, at + 10, y + 32);
    MilPaint_Text(p, kMilFace_Text, 25, at + 30, y + 16, kMilAlign_Left, MilTheme_Dim(), kWords[i]);
  }
}

void MilGoalPage_Draw(MilFrame *f, float x, float y, float w, float h) {
  static MilJournalEntry entry[kMilJournalMax];
  MilPaint *p = &f->paint;
  int order[kMilJournalMax], n = 0;
  const int count = MilJournal_Read(entry, kMilJournalMax, false);
  const float left = w * 0.44f, rx = x + left + 16, rw = w - left - 16;
  MilUi_Box(p, kMilBox_Inset, x, y, left, h, MilTheme_Edge());
  MilUi_Box(p, kMilBox_Inset, rx, y, rw, h, MilTheme_Edge());
  MilUi_Face(p, rx + rw / 2, y + h - 321, 6);
  /* What is open first, then what is done, the latest first. */
  for (int i = 0; i < count; i++) if (!entry[i].done && entry[i].current) order[n++] = i;
  for (int i = 0; i < count; i++) if (!entry[i].done && !entry[i].current) order[n++] = i;
  for (int i = count - 1; i >= 0; i--) if (entry[i].done) order[n++] = i;
  if (!n) {
    MilPages_Empty(p, x, y, left, "No quests yet.");
    return;
  }
  enum { kKey = 58 };
  GoalKey(p, x + kMilPagePad, y + h - kKey, left - 2 * kMilPagePad);
  const int room = (int)((h - 40 - kKey) / kMilPageRow), first = MilPages_Scroll(kMilTab_Goals, n, room), chosen = *MilPages_Row(kMilTab_Goals);
  float line = y + 20;
  for (int i = first; i < n && i < first + room; i++, line += kMilPageRow) {
    const MilJournalEntry *e = &entry[order[i]];
    if (i == chosen) MilPages_Bar(p, x + kMilPagePad, line, left - 2 * kMilPagePad, kMilPageRow - 4);
    GoalMark(p, e->done ? kGoal_Done : e->side ? kGoal_Side : kGoal_Open, x + kMilPagePad + 10, line + 21);
    MilPaint_TextFit(p, kMilFace_Text, 30, x + kMilPagePad + 34, line + 2, left - 2 * kMilPagePad - 34, kMilAlign_Left,
                        e->done ? MilTheme_RowInk(i == chosen, MilTheme_Dim()) : MilTheme_Text(), MilUi_WithSides(e->title));
  }
  const MilJournalEntry *e = &entry[order[chosen]];
  MilPaint_TextFit(p, kMilFace_Strong, 40, rx + kMilPagePad, y + 20, rw - 2 * kMilPagePad, kMilAlign_Left,
                      MilTheme_Gold(),
                      MilUi_WithSides(e->title));
  char text[96];
  snprintf(text, sizeof(text), "%s%s", e->chapter ? e->chapter : "", e->done ? "  \xC2\xB7  done" : e->side
           ? "  \xC2\xB7  optional" : "");
  MilPaint_Text(p, kMilFace_Text, 25, rx + kMilPagePad, y + 74, kMilAlign_Left, MilTheme_Dim(), text);
  static MilJournalEntry told[kMilJournalMax]; /* the voice is English */
  if (g_mil_config.speech) {
    MilJournal_Read(told, kMilJournalMax, true);
    MilPages_Tell("%s%s. %s", told[order[chosen]].title, e->done ? ", done" : e->side ? ", optional" : "", told[order[chosen]].text);
  }
  float at = y + 124;
  at += MilPaint_Paragraph(p, kMilFace_Text, 31, rx + kMilPagePad, at, rw - 2 * kMilPagePad, MilTheme_Text(), MilUi_WithSides(e->text), -1,
                              true) + 24;
  if (e->place_count) {
    MilPaint_Text(p, kMilFace_Strong, 27, rx + kMilPagePad, at, kMilAlign_Left, MilTheme_Gold(),
                     e->done ? "Where it was" : "Where to go");
    at += 44;
  }
  bool inside = false; /* the way to a place inside is marked on the map outdoors, but needs no line of its own */
  for (int i = 0; i < e->place_count; i++) inside |= !e->places[i].outdoors;
  char before[sizeof(text)] = "";
  for (int i = 0; i < e->place_count; i++) {
    const MilJournalPlace *g = &e->places[i];
    if (g->outdoors && inside) continue;
    const int area = MilPlaces_Area(g->x, g->y);
    const char *name = g->outdoors ? MilOutdoors_World(g->x, g->y) : MilPlaces_Shown(area);
    if (!name || !*name) continue;
    char floor_text[16] = "";
    MilPlaces_FloorLabel(area, floor_text, sizeof(floor_text));
    snprintf(text, sizeof(text), "%s%s%s", name, g->outdoors || !*floor_text ? "" : ", ", g->outdoors ? ", outdoors" : floor_text);
    if (!strcmp(text, before)) continue;
    snprintf(before, sizeof(before), "%s", text);
    GoalMark(p, e->done ? kGoal_Done : e->side ? kGoal_Side : kGoal_Open, rx + kMilPagePad + 11, at + 20);
    MilPaint_Text(p, kMilFace_Text, 27, rx + kMilPagePad + 30, at, kMilAlign_Left, MilTheme_Dim(), text);
    at += 40;
  }
}
