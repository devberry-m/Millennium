#include "remaster/options.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "remaster/book.h"
#include "remaster/ui.h"
#include "ui/second_window.h"

/* The pages are laid out on 1920 by 1080 units, which go to the middle of windows of another shape. */
enum { kWidth = 1920, kHeight = 1080, kHead = 112, kText = 30, kRow = 56 };
static float s_left, s_top;

/* ---- What can be clicked ---- */

enum { kMostSpots = 64 };
static struct {
  float width, height;
  int count;
  struct { float x, y, w, h; MilMenuTarget target; } spots[kMostSpots];
} s_page;

static void Spot(float x, float y, float w, float h, MilMenuTarget target) {
  if (s_page.count == kMostSpots) return;
  s_page.spots[s_page.count].x = x, s_page.spots[s_page.count].y = y;
  s_page.spots[s_page.count].w = w, s_page.spots[s_page.count].h = h;
  s_page.spots[s_page.count++].target = target;
}

bool MilUi_OptionsAt(float x, float y, MilMenuTarget *out) {
  x *= s_page.width, y *= s_page.height;
  for (int i = s_page.count - 1; i >= 0; i--) { /* the last one drawn is on top */
    if (x < s_page.spots[i].x || y < s_page.spots[i].y || x >= s_page.spots[i].x + s_page.spots[i].w ||
        y >= s_page.spots[i].y + s_page.spots[i].h) continue;
    *out = s_page.spots[i].target;
    return true;
  }
  return false;
}

/* ---- Parts ---- */

bool MilUi_BeginOptions(MilPaint *p, int pixel_width, int pixel_height) {
  if (!MilPaint_Begin(p, pixel_width, pixel_height)) return false;
  if (p->width < kWidth) {
    p->scale = (float)pixel_width / kWidth;
    p->width = kWidth, p->height = (float)pixel_height / p->scale;
  }
  return true;
}

static void Button(MilPaint *p, float x, float y, float w, bool on, bool cursor, const char *text) {
  enum { kTall = 60, kRing = 8 };
  if (cursor) MilPaint_Fill(p, x - kRing, y - kRing, w + 2 * kRing, kTall + 2 * kRing, 0xFF2194DE);
  MilUi_Box(p, on ? kMilBox_Chosen : kMilBox_Button, x, y, w, kTall, MilTheme_Edge());
  MilPaint_TextFit(p, kMilFace_Strong, kText, x + w / 2, y + 12, w - 24, kMilAlign_Center,
                      MilTheme_Text(), text);
}

static void Buttons(MilPaint *p, const MilMenuView *v, const float x[], const float w[], float y) {
  const MilMenuPlace place = v->presets ? kMilMenuPlace_CardButtons : kMilMenuPlace_Buttons;
  for (int i = 0; i < v->buttons; i++) {
    const bool here = v->place == place && v->button == i;
    Button(p, s_left + x[i], y, w[i], here, here, v->names[i]);
    Spot(s_left + x[i], y, w[i], 60, (MilMenuTarget){place, i, 0, false});
  }
}

static void Header(MilPaint *p, uint32_t color, const char *title, float *end) {
  MilUi_Ground(p, 0, 0, p->width, p->height);
  MilUi_Header(p, s_top + kHead);
  *end = s_left + 48 + MilPaint_Text(p, kMilFace_Strong, 50, s_left + 48, s_top + 24, kMilAlign_Left, color,
                                        title);
}

/* A value with an arrow at each side that leads somewhere. `right` is where the right arrow ends. */
static void Value(MilPaint *p, const MilOption *o, bool asks, float right, float y, float most, bool arrows,
                  uint32_t ink, MilMenuTarget row) {
  enum { kArrow = 34 };
  const char *blocked = MilOption_Blocked(o);
  const float used = MilPaint_TextFit(p, kMilFace_Text, kText, right - kArrow - 10, y, most, kMilAlign_Right,
                                         ink, asks ? "Confirm?" : blocked ? blocked : MilOption_Value(o));
  if (blocked) return;
  const float left = right - kArrow - 10 - used;
  MilMenuTarget target = row;
  target.by = 1, target.around = true;
  Spot(left - 6, y - 9, used + 12, kRow, target);
  if (!arrows) return;
  for (int side = -1; side <= 1; side += 2) {
    const float x = side < 0 ? left - 10 - kArrow : right - kArrow;
    MilPaint_Text(p, kMilFace_Strong, kText, x + kArrow / 2.0f, y, kMilAlign_Center,
                     MilOption_CanStep(o, side) ? ink : (ink & 0xFFFFFF) | 0x50000000, side < 0 ? "<" : ">");
    target.by = side, target.around = false;
    Spot(x, y - 9, kArrow, kRow, target);
  }
}

/* The way to say "Esc" and the like for the device in use. */
static const char *Keys(char *out, size_t size, bool settings, bool back) {
  if (MilBook_PadThere())
    snprintf(out, size, "D-pad: Navigate    %s: Select%s%s%s", MilBook_PadName(true), settings
             ? "    Shoulders: Group" : "", back ? "    " : "", back ? MilBook_PadName(false) : "");
  else snprintf(out, size, "Arrows: Navigate    Enter: Select%s%s", settings ? "    Q, E: Group" : "", back ? "    Esc"
                : "");
  if (back) snprintf(out + strlen(out), size - strlen(out), ": Back");
  return out;
}

/* ---- The settings ---- */

static float Note(MilPaint *p, float x, float y, float w, uint32_t color, const char *text) {
  return MilPaint_Paragraph(p, kMilFace_Text, 26, x, y, w, color, text, -1, true) + 6;
}

/* Below the rows, what holds for the whole group. */
static void GroupNotes(MilPaint *p, MilGroup group, float x, float y, float w) {
  static const char *const kNotes[kMilGroupCount] = {
    [kMilGroup_Challenge] =
        "Presets do not change these. You can change them at any time, except Nuzlocke run.",
    [kMilGroup_Rules] =
        "Enhanced and Experimental turn Bug fixes on. Every preset starts with the percentages at 100%.",
    [kMilGroup_Accessibility] = "Presets do not change these.",
    [kMilGroup_Language] = "Presets do not change this."};
  if (!kNotes[group] && group != kMilGroup_Intel) return;
  MilPaint_Fill(p, x, y, w, MilPaint_Dot(p, 1), MilTheme_Edge());
  y += 18;
  if (kNotes[group]) {
    y += Note(p, x, y, w, MilTheme_Dim(), kNotes[group]);
    if (group == kMilGroup_Challenge && MilOptions_Losses())
      Note(p, x, y, w, MilTheme_Text(), MilOptions_Losses());
    return;
  }
  y += Note(p, x, y, w, MilTheme_Gold(), "Intel shows what the original game kept hidden.");
  Note(p, x, y, w, MilTheme_Text(), "Known demons are those you have beaten or that have been in your party.");
}

static void Rows(MilPaint *p, const MilMenuView *v, float x, float y, float w, float h) {
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  float line = y + 12;
  const MilOption *o;
  int count = 0;
  while (MilOptions_At(v->group, count)) count++;
  const float step = fminf(kRow, (h - 24) / (float)(count ? count : 1)), into = (step - 38) / 2;
  for (int i = 0; (o = MilOptions_At(v->group, i)); i++, line += step) {
    const MilMenuTarget row = {kMilMenuPlace_Rows, i, 0, false};
    const bool here = v->place == kMilMenuPlace_Rows && i == v->row, blocked = MilOption_Blocked(o) != NULL;
    const uint32_t faint = (MilTheme_Dim() & 0xFFFFFF) | 0xA0000000;
    const uint32_t ink = here ? MilTheme_Text() : blocked ? faint : MilOption_IsOff(o) ? MilTheme_Dim()
        : MilTheme_Good();
    if (here) MilUi_Cursor(p, x + 12, line, w - 24, step);
    if (MilOption_Changed(o)) MilPaint_Fill(p, x + 26, line + into + 14, 11, 11, MilTheme_Gold());
    Spot(x + 12, line, w - 24, step, row);
    MilPaint_TextFit(p, kMilFace_Text, kText, x + 52, line + into, w * 0.46f, kMilAlign_Left,
                        blocked && !here ? faint : MilTheme_Text(), MilOption_Label(o));
    Value(p, o, here && v->question, x + w - 24, line + into, w * 0.4f, here, ink, row);
  }
  GroupNotes(p, v->group, x + 26, line + 20, w - 52);
}

/* What the button under the cursor does, instead of an option. */
static void AboutButton(MilPaint *p, const MilMenuView *v, float x, float y, float w, float h) {
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  MilPaint_Text(p, kMilFace_Strong, 32, x + 26, y + 16, kMilAlign_Left, MilTheme_Gold(),
                   v->names[v->button]);
  MilPaint_Paragraph(p, kMilFace_Text, 28, x + 26, y + 64, w - 52, MilTheme_Text(), v->about, -1, true);
}

static void Details(MilPaint *p, const MilMenuView *v, const MilPreview *preview, float x, float y, float w,
                    float h) {
  const MilOption *o = MilOptions_At(v->group, v->row);
  const char *blocked = MilOption_Blocked(o);
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  if (preview->pixels) {
    const float pw = (float)preview->width / p->scale, ph = (float)preview->height / p->scale;
    MilPaint_Sprite(p, preview->pixels, preview->width, preview->width, preview->height, x + (w - pw) / 2,
                       y + 12 + (kMilPreviewHeight - ph) / 2, pw, ph, 1);
    y += kMilPreviewHeight + 12;
  }
  y += 16;
  MilPaint_Text(p, kMilFace_Strong, 32, x + 26, y, kMilAlign_Left, MilTheme_Gold(), MilOption_Label(o));
  if (blocked) MilPaint_Text(p, kMilFace_Text, 28, x + w - 26, y + 3, kMilAlign_Right, MilTheme_Bad(),
                                blocked);
  y += 48;
  MilPaint_Paragraph(p, kMilFace_Text, 28, x + 26, y, w - 52, MilTheme_Text(),
                        v->question ? v->question : MilOption_Help(o), -1, true);
}

static void Settings(MilPaint *p, const MilMenuView *v, const MilPreview *preview) {
  char text[128];
  float title;
  Header(p, MilTheme_Gold(), v->sandbox ? "Settings: Demo Sandbox" : "Settings", &title);
  const MilPreset now = MilPreset_Now();
  const int changes = MilPreset_Changes();
  float right = s_left + kWidth - 48;
  if (now == kMilPreset_Custom) {
    if (changes) snprintf(text, sizeof(text), " (from %s, %d changed)", MilPreset_Name(MilPreset_Base()),
                          changes);
    else snprintf(text, sizeof(text), " (from %s)", MilPreset_Name(MilPreset_Base()));
    right -= MilPaint_Text(p, kMilFace_Text, kText, right, s_top + 38, kMilAlign_Right, MilTheme_Dim(),
                              text);
  }
  right -= MilPaint_Text(p, kMilFace_Text, kText, right, s_top + 38, kMilAlign_Right,
                            now == kMilPreset_Custom ? MilTheme_Gold() : MilTheme_Text(),
                            MilPreset_Name(now)) + 12;
  MilPaint_Text(p, kMilFace_Text, kText, right, s_top + 38, kMilAlign_Right, MilTheme_Dim(), "Preset:");
  for (int i = 0; i < kMilGroupCount; i++) {
    const float x = s_left + 40 + (float)i * 264;
    const bool here = i == (int)v->group;
    Button(p, x, s_top + 142, 256, here, here && v->place == kMilMenuPlace_Groups,
           MilOptions_GroupName((MilGroup)i));
    Spot(x, s_top + 142, 256, 60, (MilMenuTarget){kMilMenuPlace_Groups, i, 0, false});
  }
  Rows(p, v, s_left + 40, s_top + 232, 960, 706);
  if (v->about) AboutButton(p, v, s_left + 1036, s_top + 232, 844, 706);
  else Details(p, v, preview, s_left + 1036, s_top + 232, 844, 706);
  static const float kX[] = {40, 320, 600, 880}, kW[] = {250, 250, 250, 250};
  Buttons(p, v, kX, kW, s_top + 968);
  MilPaint_TextFit(p, kMilFace_Text, 24, s_left + kWidth - 48, s_top + 984, kWidth - 48 - 1140,
                      kMilAlign_Right, MilTheme_Dim(), Keys(text, sizeof(text), true, true));
}

/* ---- The presets ---- */

static void Card(MilPaint *p, const MilMenuView *v, MilPreset r, float x, float y) {
  enum { kWide = 432, kTall = 700, kBar = 68 };
  const bool here = r == v->card;
  MilUi_Box(p, here ? kMilBox_Window : kMilBox_Inset, x, y, kWide, kTall, MilTheme_Edge());
  if (here && v->place == kMilMenuPlace_Cards) MilUi_Cursor(p, x + 10, y + 10, kWide - 20, kBar);
  MilPaint_Text(p, kMilFace_Strong, 40, x + 26, y + 18, kMilAlign_Left, here ? MilTheme_Gold()
                   : MilTheme_Text(), MilPreset_Name(r));
  if (v->begun && r == MilPreset_Now())
    MilPaint_Text(p, kMilFace_Text, 24, x + kWide - 28, y + 30, kMilAlign_Right,
                     MilTheme_RowInk(here, MilTheme_Dim()), "now");
  MilPaint_Sprite(p, MilUi_CardPicture(r), kMilCardWidth, kMilCardWidth, kMilCardHeight, x + 20, y + 92,
                     2 * kMilCardWidth, 2 * kMilCardHeight, 1);
  float line = y + 330;
  line += MilPaint_Paragraph(p, kMilFace_Text, kText, x + 22, line, kWide - 40, MilTheme_Gold(),
                                MilPreset_About(r), -1, true) + 16;
  for (int i = 0; MilPreset_Point(r, i, v->chosen); i++) {
    const bool missing = r == kMilPreset_Original && i;
    MilPaint_Fill(p, x + 24, line + 15, 9, 9, missing ? MilTheme_Dim() : MilTheme_Good());
    line += MilPaint_Paragraph(p, kMilFace_Text, 28, x + 48, line, kWide - 64, MilTheme_Text(),
                                  MilPreset_Point(r, i, v->chosen), -1, true) + 6;
  }
  Spot(x, y, kWide, kTall, (MilMenuTarget){kMilMenuPlace_Cards, r, 0, false});
}

static void Presets(MilPaint *p, const MilMenuView *v) {
  char text[160];
  float title;
  Header(p, MilTheme_Text(), "How do you want to play?", &title);
  snprintf(text, sizeof(text), "You can change every setting at any time: %s opens the settings.",
           MilSecond_ShowsButtons() ? "the Settings button"
           : MilBook_PadThere() ? "a click of the right stick" : "Esc");
  const float right = s_left + kWidth - 48;
  MilPaint_TextFit(p, kMilFace_Text, 28, right, s_top + 40, right - title - 40, kMilAlign_Right,
                      MilTheme_Dim(), text);

  const MilOption *language = MilOptions_At(kMilGroup_Language, 0);
  const MilMenuTarget row = {kMilMenuPlace_Language, 0, 0, false};
  const float x = s_left + 60, y = s_top + 136;
  const bool here = v->place == kMilMenuPlace_Language;
  MilUi_Box(p, kMilBox_Inset, x, y, 1800, 62, MilTheme_Edge());
  if (here) MilUi_Cursor(p, x + 5, y + 5, 1790, 52);
  Spot(x, y, 1800, 62, row);
  const float label = MilPaint_Text(p, kMilFace_Text, kText, x + 26, y + 12, kMilAlign_Left,
                                       MilTheme_Text(), MilOption_Label(language));
  if (!MilSecond_ShowsButtons())
    MilPaint_Text(p, kMilFace_Text, 26, x + 26 + label + 40, y + 15, kMilAlign_Left,
                     MilTheme_RowInk(here, MilTheme_Dim()), "Press T to switch at any time");
  Value(p, language, false, x + 1780, y + 12, 600, true, here ? MilTheme_Text() : MilTheme_Good(), row);

  for (int i = 0; i < kMilPresetCount; i++)
    Card(p, v, (MilPreset)i, s_left + 60 + (float)i * 456, s_top + 228);

  const int changes = v->begun && v->card != kMilPreset_Custom ? MilPreset_Changes() : 0;
  if (changes == 1) snprintf(text, sizeof(text), "This replaces the setting you changed.");
  else if (changes) snprintf(text, sizeof(text), "This replaces the %d settings you changed.", changes);
  else snprintf(text, sizeof(text), "%s", v->begun
                ? "The first three keep encounters, prices and enemy strength as they were in 1994."
                : "Just looking around? The demo sandbox starts from a ready-made save.");
  MilPaint_TextFit(p, kMilFace_Text, 28, x, s_top + 966, v->begun ? 1030 : 920, kMilAlign_Left,
                      changes ? MilTheme_Gold() : MilTheme_Dim(), text);
  MilPaint_Text(p, kMilFace_Text, 24, x, s_top + 1018, kMilAlign_Left, MilTheme_Dim(),
                   Keys(text, sizeof(text), false, v->begun));
  static const float kTwo[] = {1130, 1490}, kTwoWide[] = {330, 370};
  static const float kThree[] = {1010, 1290, 1590}, kThreeWide[] = {250, 270, 270};
  if (v->buttons > 2) Buttons(p, v, kThree, kThreeWide, s_top + 972);
  else Buttons(p, v, kTwo, kTwoWide, s_top + 972);
}

void MilUi_Options(MilPaint *p, const MilPreview *preview) {
  MilMenuView v;
  MilMenu_View(&v);
  s_left = (p->width - kWidth) / 2, s_top = (p->height - kHeight) / 2;
  s_page.width = p->width, s_page.height = p->height, s_page.count = 0;
  if (v.presets) Presets(p, &v);
  else Settings(p, &v, preview);
}
