#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/journal.h"
#include "game/outdoors.h"
#include "game/places.h"
#include "patches/run.h"
#include "remaster/book.h"
#include "remaster/lower.h"
#include "remaster/map.h"
#include "rom/release.h"
#include "sdl_compat.h"
#include "ui/controls.h"
#include "ui/second_window.h"

void MilUi_MoonText(int phase, char *text, size_t size) {
  const int eighths = phase <= 8 ? phase : 16 - phase;
  static const char *const kNamed[] = {[0] = "New moon", [4] = "Half moon", [8] = "Full moon"};
  if (kNamed[eighths]) snprintf(text, size, "%s", kNamed[eighths]);
  else snprintf(text, size, "Moon %d/8", eighths);
}

/* The name of the place, or NULL, and the floor with the way the party looks. */
static const char *Where(const MilFrame *f, char *text, size_t size) {
  static const char *const kFacing[] = {"North", "East", "South", "West"};
  char floor_text[16];
  if (f->state.outdoors) return *text = 0, MilOutdoors_World(f->state.out_x, f->state.out_y);
  const int area = MilPlaces_Area(f->state.x, f->state.y);
  MilPlaces_FloorLabel(area, floor_text, sizeof(floor_text));
  snprintf(text, size, "%s  %s", floor_text, kFacing[f->state.facing]);
  return MilPlaces_Shown(area);
}

/* The goal of the moment, where it is of use. */
static const MilJournalEntry *Goal(const MilFrame *f) {
  return g_mil_config.journal && f->state.exploring ? MilJournal_Current() : NULL;
}

/* Where the party is, and the moon. */
float MilUi_Place(MilFrame *f, float x, float y, float w) {
  const bool gauge = g_mil_config.alignment_hints && f->state.in_game;
  const float h = gauge ? 138 : 96;
  MilPaint *p = &f->paint;
  char text[96];
  const char *name = Where(f, text, sizeof(text));
  MilUi_Box(p, kMilBox_Plate, x, y, w, h, MilTheme_Edge());
  MilUi_Moon(p, x + 50, y + 48, 57, f->state.moon, true);
  MilPaint_TextFit(p, kMilFace_Strong, 32, x + 98, y + 14, w - 118, kMilAlign_Left, MilTheme_Gold(), name ? name : text);
  float at = x + 98;
  if (name && *text) at += MilPaint_Text(p, kMilFace_Strong, 25, at, y + 53, kMilAlign_Left, MilTheme_Text(), text) + 16;
  MilUi_MoonText(f->state.moon, text, sizeof(text));
  MilPaint_Text(p, kMilFace_Text, 24, at, y + 54, kMilAlign_Left, MilTheme_Dim(), text);
  if (gauge) MilUi_AlignmentGauge(p, x + 24, y + 111, w - 48, 8, f->state.alignment >> 8);
  const MilJournalEntry *goal = Goal(f);
  if (!goal) return h;
  const float inner = w - 62, tall = MilPaint_Paragraph(p, kMilFace_Text, 24, 0, 0, inner, 0, MilUi_WithSides(goal->goal), -1, false);
  MilUi_Box(p, kMilBox_Plate, x, y + h + 10, w, tall + 22, MilTheme_Edge());
  MilIcon_Draw(p, kMilIcon_Quest, x + 25, y + h + 10 + 25, 22, MilTheme_Gold());
  MilPaint_Paragraph(p, kMilFace_Text, 24, x + 46, y + h + 20, inner, MilTheme_Text(), MilUi_WithSides(goal->goal), -1, true);
  return h + 32 + tall;
}

float MilUi_PlaceBand(MilFrame *f, float x, float y, float w) {
  enum { kInset = 80, kRight = 18 };
  MilPaint *p = &f->paint;
  char text[96], moon[24];
  const char *name = Where(f, text, sizeof(text));
  const MilJournalEntry *goal = Goal(f);
  const bool gauge = g_mil_config.alignment_hints && f->state.in_game;
  const float h = 78 + (goal ? 34 : 0) + (gauge ? 26 : 0);
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  MilUi_Moon(p, x + 40, y + 39, 50, f->state.moon, true);
  MilUi_MoonText(f->state.moon, moon, sizeof(moon));
  float right = MilPaint_Text(p, kMilFace_Text, 25, x + w - kRight, y + 40, kMilAlign_Right, MilTheme_Dim(), moon);
  if (name && *text)
    right = fmaxf(right, MilPaint_Text(p, kMilFace_Strong, 27, x + w - kRight, y + 9, kMilAlign_Right, MilTheme_Text(), text));
  MilPaint_TextFit(p, kMilFace_Strong, 36, x + kInset, y + 18, w - kInset - right - 2 * kRight, kMilAlign_Left, MilTheme_Gold(),
                   name ? name : text);
  if (goal) {
    MilIcon_Draw(p, kMilIcon_Quest, x + 40, y + 90, 22, MilTheme_Gold());
    MilPaint_TextFit(p, kMilFace_Text, 25, x + kInset, y + 74, w - kInset - kRight, kMilAlign_Left, MilTheme_Text(),
                     MilUi_WithSides(goal->goal));
  }
  if (gauge) MilUi_AlignmentGauge(p, x + 24, y + h - 20, w - 48, 8, f->state.alignment >> 8);
  return h;
}

/* What the demons in the party use up for each step, in tenths, by the game's own sum ($02:9268). */
static int Upkeep(void) {
  enum { kParty = 0x0400, kPeople = 0x1000, kDemons = 0x19D552, kDemonSize = 32, kFood = 0x1B, kBosses = 0x100 };
  int sum = 0;
  for (int i = 0; i < kMilMembers; i++) {
    const int at = g_ram[kParty + 2 * i] | g_ram[kParty + 2 * i + 1] << 8;
    if (at >= 0x1000) continue;
    const int who = g_ram[kPeople + at + 4] | g_ram[kPeople + at + 5] << 8;
    if (who < kBosses) sum += *MilRom(kDemons + kDemonSize * (uint32_t)who + kFood);
  }
  return sum * g_mil_config.magnetite_use / 100;
}

/* The keys of this mode, or the buttons of a controller if one is there. */
static void KeyHints(MilFrame *f, float x, float y, float right) {
  static const char *const kWhat[] = {"Database", "Map", "Heal", "Settings"};
  static const MilAction kActions[] = {kMilAction_Database, kMilAction_Map, kMilAction_Heal,
                                         kMilAction_Settings};
  const bool offered[] = {true, g_mil_config.area_map != 0, g_mil_config.quick_heal != 0, true};
  MilPaint *p = &f->paint;
  if (MilSecond_ShowsButtons()) return;
  for (int i = 0; i < 4; i++) {
    const char *key = MilControls_Name(kActions[i]);
    if (!offered[i] || !key) continue;
    const float w = MilPaint_TextWidth(p, kMilFace_Strong, 22, key) + 8
        + MilPaint_TextWidth(p, kMilFace_Text, 22, kWhat[i]);
    if (x + w > right) return;
    x += MilPaint_Text(p, kMilFace_Strong, 22, x, y, kMilAlign_Left, MilTheme_Text(), key) + 8;
    x += MilPaint_Text(p, kMilFace_Text, 22, x, y, kMilAlign_Left, MilTheme_Dim(), kWhat[i]) + 28;
  }
}

/* What the party has to spend, at the very bottom. */
float MilUi_DangerBar(MilFrame *f, bool outdoors, float x, float y, float w) {
  enum { kLines = 6 };
  MilPaint *p = &f->paint;
  MilArea bar;
  const float dot = MilPaint_Dot(p, 1);
  if (MilPage_DangerBar(f->layers, outdoors, &bar)) {
    const int across = bar.right - bar.left, down = bar.bottom - bar.top;
    const float wide = (float)across * dot, fade = p->fade;
    p->fade = 1; /* the game has darkened its colors itself */
    MilPaint_Picture(p, f->layers->pixels[kMilInterface][0], kMilFieldWidth, bar.left, bar.top, across, down,
                     x + (w - wide) / 2, y, wide, (float)down * dot);
    p->fade = fade;
  }
  return kLines * dot;
}

void MilUi_Strip(MilFrame *f) {
  MilPaint *p = &f->paint;
  const float y = f->strip_y + 6;
  const struct { const char *what; uint32_t much; } kShown[] = {{"MAG", f->state.magnetite}, {"Macca", f->state.money}};
  enum { kFewSteps = 500 };
  char text[48];
  float x = p->width - f->margin;
  const int upkeep = f->state.exploring ? Upkeep() : 0;
  if (upkeep > 0) {
    const int steps = (int)(f->state.magnetite * 10 / (unsigned)upkeep);
    if (steps < kFewSteps) snprintf(text, sizeof(text), "%d steps left", steps);
    else snprintf(text, sizeof(text), "%d.%d per step", upkeep / 10, upkeep % 10);
    x -= MilPaint_Text(p, kMilFace_Text, 22, x, y + 5, kMilAlign_Right, steps < kFewSteps ? MilTheme_Bad() : MilTheme_Dim(), text) + 12;
  }
  for (int i = 0; i < 2; i++) {
    snprintf(text, sizeof(text), "%u", (unsigned)kShown[i].much);
    x -= MilPaint_Text(p, kMilFace_Strong, 28, x, y, kMilAlign_Right, MilTheme_Text(), text) + 8;
    x -= MilPaint_Text(p, kMilFace_Text, 22, x, y + 5, kMilAlign_Right, MilTheme_Dim(), kShown[i].what) + 34;
  }
  const int area = MilRun_IsNuzlocke() && f->state.exploring ? MilRun_Area() : -1;
  if (area >= 0) {
    const bool used = MilRun_AreaUsed(area);
    x -= MilPaint_Text(p, kMilFace_Text, 22, x, y + 5, kMilAlign_Right, used ? MilTheme_Dim() : MilTheme_Good(),
                       used ? "recruit used" : "recruit available") + 8;
    x -= MilPaint_Text(p, kMilFace_Strong, 22, x, y + 5, kMilAlign_Right, MilTheme_Text(), "Nuzlocke") + 34;
  }
  if (g_mil_config.key_hints && f->state.exploring && !f->page->window && !f->page->buttons && !f->page->box) KeyHints(f, f->margin, y + 5, x);
}

enum { kButtonWidth = 206, kButtonHeight = 50, kButtonGap = 6 };

/* Once a list is open, only the button it belongs to is left. */
static bool OneButton(const MilFrame *f) { return f->page->window && f->page->chosen >= 0; }

float MilUi_ButtonsLeft(const MilFrame *f, float y) {
  const int shown = OneButton(f) ? 1 : f->page->buttons;
  if (!shown || MilLower_IsOn() || y > f->margin + (float)shown * (kButtonHeight + kButtonGap)) return f->paint.width + 100;
  return f->view_x + f->view_w - f->margin - kButtonWidth - 14;
}

float MilUi_Buttons(MilFrame *f) {
  MilPaint *p = &f->paint;
  const MilPage *page = f->page;
  const float d = MilPaint_Dot(p, 1), w = floorf(kButtonWidth / d) * d, h = floorf(kButtonHeight / d) * d;
  const float x = f->view_x + f->view_w - f->margin - w, lit = d * 1.1f; /* its edge is on the left */
  float y = f->margin;
  for (int i = 0; i < page->buttons; i++) {
    const bool chosen = i == page->chosen;
    if (OneButton(f) && !chosen) continue;
    MilUi_Box(p, chosen ? kMilBox_ChosenCommand : kMilBox_Button, x, y, w, h, MilTheme_Edge());
    MilPaint_TextFit(p, kMilFace_Strong, 31, x + w / 2 + lit, y + 9, w - 34, kMilAlign_Center, MilTheme_Text(), page->button[i]);
    y += h + 2 * d;
  }
  return y + 6;
}

/* The game counts the enemies with little figures at the top. */
void MilUi_Foes(MilFrame *f) {
  enum { kTop = 1 * 8 - 1, kHeight = 16, kAbove = 7, kBright = 100 };
  MilPaint *p = &f->paint;
  const MilPage *page = f->page;
  if (page->foes_right <= page->foes_left) return;
  const int left = page->foes_left * 8, columns = (page->foes_right - page->foes_left) * 8;
  const float dot = f->view_h / 104 * 0.6f, w = (float)columns * dot * f->pixel_aspect, h = kHeight * dot;
  const float x = f->view_x + (f->view_w - w) / 2, y = f->margin + kAbove;
  /* Without the panel that they stand on. */
  static uint32_t figures[kHeight * kMilFieldWidth];
  for (int i = 0; i < kHeight * columns; i++) {
    const uint32_t c = f->layers->pixels[kMilText][kTop + i / columns][left + i % columns];
    figures[i] = (c >> 8 & 255) > kBright || (c >> 16 & 255) > kBright ? c : 0;
  }
  MilPaint_Sprite(p, figures, columns, columns, kHeight, x, y, w, h, 1);
}

/* What the door in front leads to. */
void MilUi_Sign(MilFrame *f) {
  enum { kHeight = 58, kSize = 40, kIcon = 34, kPad = 24 };
  MilPaint *p = &f->paint;
  if (!*f->page->sign) return;
  const MilPlaceKind kind = MilPlaces_Sign(f->state.x, f->state.y, f->state.facing);
  const char *text = kind != kMilPlace_None ? MilMap_Legend(kind) : f->page->sign;
  const float icon = kind != kMilPlace_None ? kIcon + 14 : 0;
  const float w = MilPaint_TextWidth(p, kMilFace_Strong, kSize, text) + icon + 2 * kPad;
  const float x = f->view_x + (f->view_w - w) / 2, y = f->margin;
  MilUi_Box(p, kMilBox_Window, x, y, w, kHeight, MilTheme_Edge());
  if (icon > 0) MilMap_Mark(p, kind, x + kPad + kIcon / 2, y + kHeight / 2, kIcon, false, 0);
  MilPaint_Text(p, kMilFace_Strong, kSize, x + kPad + icon, y + 8, kMilAlign_Left, MilTheme_Text(), text);
}
