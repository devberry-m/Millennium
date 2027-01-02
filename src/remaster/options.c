#include "remaster/options.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "remaster/icons.h"
#include "remaster/ui.h"
#include "ui/controls.h"
#include "ui/menu_pad.h"
#include "ui/second_window.h"
#include "ui/sign_in.h"

/* The pages are laid out on 1920 by 1080 units, which go to the middle of windows of another shape. */
enum { kWidth = 1920, kHeight = 1080, kHead = 112, kText = 30, kRow = 56 };
static float s_left, s_top;

/* ---- What can be clicked ---- */

enum { kMostSpots = 96 };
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
  MilUi_Page(p);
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
  const char *turning = settings ? MilControls_Turning() : "";
  snprintf(out, size, "%s: Navigate    %s: Select%s%s%s%s%s%s", MilMenuPad_IsThere() ? "D-pad" : "Arrows",
           MilControls_OnPage(kMilAction_Confirm), *turning ? "    " : "", turning, *turning ? ": Group" : "",
           back ? "    " : "", back ? MilControls_OnPage(kMilAction_Cancel) : "", back ? ": Back" : "");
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
    [kMilGroup_Achievements] =
        "RecompLauncher's own achievements for Millennium need no account here. If you start the game from there, it shows "
        "them itself.",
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

static void OptionRow(MilPaint *p, const MilMenuView *v, int i, float x, float line, float w, float step) {
  const MilOption *o = MilOptions_At(v->group, i);
  const MilMenuTarget row = {kMilMenuPlace_Rows, i, 0, false};
  const bool here = v->place == kMilMenuPlace_Rows && i == v->row, blocked = MilOption_Blocked(o) != NULL;
  const uint32_t faint = (MilTheme_Dim() & 0xFFFFFF) | 0xA0000000;
  const uint32_t ink = here ? MilTheme_Text() : blocked ? faint : MilOption_IsOff(o) ? MilTheme_Dim()
      : MilTheme_Good();
  const float into = (step - 38) / 2;
  if (here) MilUi_Cursor(p, x + 12, line, w - 24, step);
  if (MilOption_Changed(o)) MilPaint_Fill(p, x + 26, line + into + 14, 11, 11, MilTheme_Gold());
  Spot(x + 12, line, w - 24, step, row);
  MilPaint_TextFit(p, kMilFace_Text, kText, x + 52, line + into, w * 0.46f, kMilAlign_Left,
                   blocked && !here ? faint : MilTheme_Text(), MilOption_Label(o));
  Value(p, o, here && v->question, x + w - 24, line + into, w * 0.4f, here, ink, row);
}

static void Rows(MilPaint *p, const MilMenuView *v, float x, float y, float w, float h) {
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  const int count = MilOptions_Count(v->group);
  const float step = fminf(kRow, (h - 24) / (float)(count ? count : 1));
  float line = y + 12;
  for (int i = 0; i < count; i++, line += step) OptionRow(p, v, i, x, line, w, step);
  GroupNotes(p, v->group, x + 26, line + 20, w - 52);
}

/* ---- Longer lists: what has a key and a button, and the achievements ---- */

enum { kCell = 236, kKeysAt = 440, kButtonsAt = 684, kLines = 12, kMostLines = 512 };

static void HeadingRow(MilPaint *p, MilGroup group, const char *text, float x, float line, float w) {
  MilPaint_Fill(p, x + 26, line + kRow - 4, w - 66, MilPaint_Dot(p, 1), MilTheme_Edge());
  MilPaint_Text(p, kMilFace_Strong, 28, x + 26, line + 12, kMilAlign_Left, MilTheme_Gold(), text);
  if (group != kMilGroup_Controls) return;
  MilPaint_Text(p, kMilFace_Text, 24, x + kKeysAt + kCell / 2.0f, line + 16, kMilAlign_Center,
                   MilTheme_Dim(), "Keyboard");
  MilPaint_Text(p, kMilFace_Text, 24, x + kButtonsAt + kCell / 2.0f, line + 16, kMilAlign_Center,
                   MilTheme_Dim(), "Controller");
}

static void ActionRow(MilPaint *p, const MilMenuView *v, int i, float x, float line, float w) {
  const MilAction action = MilMenu_ActionAt(v->group, i);
  const bool here = v->place == kMilMenuPlace_Rows && i == v->row;
  if (here) MilPaint_Fill(p, x + 12, line, w - 40, kRow, (MilTheme_Text() & 0xFFFFFF) | 0x18000000);
  Spot(x + 12, line, w - 40, kRow, (MilMenuTarget){kMilMenuPlace_Rows, i, 0, false});
  MilPaint_TextFit(p, kMilFace_Text, kText, x + 52, line + 9, kKeysAt - 64, kMilAlign_Left, MilTheme_Text(),
                      MilControls_Label(action));
  for (int d = 0; d < kMilDeviceCount; d++) {
    const float cell = x + (d == kMilDevice_Controller ? kButtonsAt : kKeysAt);
    const bool chosen = here && d == (int)v->device, asks = chosen && MilControls_Asks();
    const int value = MilControls_Get(action, (MilDevice)d);
    if (chosen) MilUi_Cursor(p, cell, line + 2, kCell, kRow - 4);
    if (MilControls_IsChanged(action, (MilDevice)d))
      MilPaint_Fill(p, cell + 8, line + 23, 11, 11, MilTheme_Gold());
    MilPaint_TextFit(p, kMilFace_Text, kText, cell + kCell / 2.0f, line + 9, kCell - (asks ? 24 : 48), kMilAlign_Center,
                        chosen ? MilTheme_Text() : value ? MilTheme_Good() : MilTheme_Dim(),
                        asks ? d == kMilDevice_Controller ? "Press a button" : "Press a key"
                        : value ? MilControls_NameOf((MilDevice)d, value) : "-");
    Spot(cell, line, kCell, kRow, (MilMenuTarget){kMilMenuPlace_Rows, i, d + 1, false});
  }
}

static void AchievementRow(MilPaint *p, const MilMenuView *v, int i, float x, float line, float w) {
  const MilAchievement *a = MilMenu_AchievementAt(v->group, i);
  const bool here = v->place == kMilMenuPlace_Rows && i == v->row;
  const uint32_t ink = here ? MilTheme_Text() : MilTheme_Dim();
  char points[16];
  if (here) MilUi_Cursor(p, x + 12, line, w - 40, kRow);
  Spot(x + 12, line, w - 40, kRow, (MilMenuTarget){kMilMenuPlace_Rows, i, 0, false});
  MilIcon_Draw(p, kMilIcon_Trophy, x + 42, line + kRow / 2, 36, a->unlocked ? MilTheme_Gold() : (MilTheme_Dim() & 0xFFFFFF) | 0x70000000);
  MilPaint_TextFit(p, kMilFace_Text, kText, x + 76, line + 9, w - 330, kMilAlign_Left,
                      a->unlocked || here ? MilTheme_Text() : MilTheme_Dim(), a->title);
  snprintf(points, sizeof(points), "%d", a->points);
  MilPaint_Text(p, kMilFace_Strong, kText, x + w - 48, line + 9, kMilAlign_Right,
                   a->unlocked ? MilTheme_Gold() : ink, points);
  if (*a->progress) MilPaint_Text(p, kMilFace_Text, 26, x + w - 130, line + 12, kMilAlign_Right, ink,
                                     a->progress);
}

/* What the row belongs to, or NULL for an option. */
static const char *HeadingOf(MilGroup group, int row) {
  const MilAchievement *a = MilMenu_AchievementAt(group, row);
  const MilAction action = MilMenu_ActionAt(group, row);
  return a ? a->group : action == kMilAction_None ? NULL : MilControls_Heading(action);
}

/* The heading of the first row that is shown stays at the top. */
static void LongList(MilPaint *p, const MilMenuView *v, float x, float y, float w, float h) {
  static int first;
  struct { int row; const char *heading; } lines[kMostLines];
  const char *heading = NULL;
  int count = 0, cursor = 0;
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  for (int i = 0; i < MilMenu_Rows(v->group) && count + 1 < kMostLines; i++) {
    const char *next = HeadingOf(v->group, i);
    if (next && (!heading || strcmp(next, heading))) heading = next, lines[count].row = -1, lines[count++].heading = heading;
    if (i == v->row) cursor = count;
    lines[count].row = i, lines[count++].heading = heading;
  }
  if (first > cursor - 1) first = cursor - 1;
  if (first < cursor - kLines + 1) first = cursor - kLines + 1;
  if (first > count - kLines) first = count - kLines;
  if (first < 0) first = 0;
  for (int i = first; i < first + kLines && i < count; i++) {
    const float line = y + 12 + (float)(i - first) * kRow;
    const bool option = lines[i].row >= 0 && MilOptions_At(v->group, lines[i].row);
    if (lines[i].row < 0 || (i == first && !option)) HeadingRow(p, v->group, lines[i].heading, x, line, w);
    else if (!option && v->group == kMilGroup_Achievements) AchievementRow(p, v, lines[i].row, x, line, w);
    else if (!option) ActionRow(p, v, lines[i].row, x, line, w);
    else OptionRow(p, v, lines[i].row, x, line, w - 16, kRow);
  }
  /* The bar at the right; a click on it goes there. */
  const float track = kLines * kRow, bar = track * kLines / (float)count, part = track / kLines;
  MilPaint_Fill(p, x + w - 22, y + 12, 8, track, (MilTheme_Dim() & 0xFFFFFF) | 0x40000000);
  MilPaint_Fill(p, x + w - 22, y + 12 + track * (float)first / (float)count, 8, bar, MilTheme_Gold());
  for (int i = 0; i < kLines; i++)
    Spot(x + w - 28, y + 12 + (float)i * part, 28, part,
         (MilMenuTarget){kMilMenuPlace_Rows, i * (MilMenu_Rows(v->group) - 1) / (kLines - 1), 0, false});
}

/* What the player can do about the key or button under the cursor, or did. */
static void AboutAction(MilPaint *p, const MilMenuView *v, float x, float y, float w) {
  const bool button = v->device == kMilDevice_Controller, asks = MilControls_Asks();
  char text[200];
  if (MilControls_Note()) y += MilPaint_Paragraph(p, kMilFace_Text, 28, x, y, w, MilTheme_Gold(),
                                                        MilControls_Note(), -1, true) + 12;
  if (asks && button && !MilMenuPad_IsThere())
    snprintf(text, sizeof(text), "Connect a controller first. Any key cancels.");
  else if (asks && button) snprintf(text, sizeof(text), "Press the button you want%s. Any key cancels.",
                               MilControls_IsGame(v->action) ? "" : ", or hold Select and press one");
  else if (asks) snprintf(text, sizeof(text), "Press the key you want%s.%s", MilControls_IsGame(v->action) ? ""
                          : ", or hold Ctrl, Alt or Shift and press one", v->action == kMilAction_Settings ? ""
                          : " Esc cancels.");
  else {
    const bool pad = MilMenuPad_IsThere();
    const int first = MilControls_First(v->action, v->device);
    snprintf(text, sizeof(text), "%s: Change", MilControls_OnPage(kMilAction_Confirm));
    if (MilControls_Get(v->action, v->device) && v->action != kMilAction_Settings)
      snprintf(text + strlen(text), sizeof(text) - strlen(text), "    %s: Remove",
               pad ? MilControls_Say(kMilAction_X) : "Delete");
    if (MilControls_IsChanged(v->action, v->device))
      snprintf(text + strlen(text), sizeof(text) - strlen(text), "    Default: %s",
               first ? MilControls_NameOf(v->device, first) : "none");
  }
  MilPaint_Paragraph(p, kMilFace_Text, asks ? 28 : 26, x, y, w, asks ? MilTheme_Text() : MilTheme_Dim(),
                        text, -1, true);
}

/* What the button under the cursor does, instead of an option. */
static void AboutButton(MilPaint *p, const MilMenuView *v, float x, float y, float w, float h) {
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  MilPaint_Text(p, kMilFace_Strong, 32, x + 26, y + 16, kMilAlign_Left, MilTheme_Gold(),
                   v->names[v->button]);
  MilPaint_Paragraph(p, kMilFace_Text, 28, x + 26, y + 64, w - 52, MilTheme_Text(), v->about, -1, true);
}

/* ---- Achievements ---- */

static float Field(MilPaint *p, const char *label, const char *text, bool here, float x, float y, float w) {
  MilPaint_Text(p, kMilFace_Text, 26, x, y, kMilAlign_Left, MilTheme_Dim(), label);
  MilUi_Box(p, here ? kMilBox_Chosen : kMilBox_Button, x, y + 36, w, 56, MilTheme_Edge());
  const float end = MilPaint_TextFit(p, kMilFace_Text, kText, x + 18, y + 46, w - 48, kMilAlign_Left,
                                        MilTheme_Text(), text);
  if (here) MilPaint_Fill(p, x + 22 + end, y + 46, 3, 36, MilTheme_Text());
  return 108;
}

static void SignIn(MilPaint *p, float x, float y, float w) {
  enum { kMostDots = 40 };
  const bool password = MilSignIn_Field() == kMilSignIn_Password;
  const int length = MilSignIn_PasswordLength();
  char dots[kMostDots + 1] = "";
  for (int i = 0; i < length && i < kMostDots; i++) dots[i] = '*', dots[i + 1] = 0;
  y += Field(p, "RetroAchievements user name", MilSignIn_Name(), !password, x, y, w);
  y += Field(p, "Password", dots, password, x, y, w);
  MilPaint_Paragraph(p, kMilFace_Text, 26, x, y + 4, w, MilTheme_Dim(), password
                        ? "Enter: Sign in    Esc: Cancel" : "Enter: Next    Esc: Cancel", -1, true);
}

static void AboutAchievement(MilPaint *p, const MilAchievement *a, float x, float y, float w) {
  char text[96];
  y += MilPaint_Paragraph(p, kMilFace_Strong, 32, x, y, w, MilTheme_Gold(), a->title, -1, true) + 6;
  y += MilPaint_Paragraph(p, kMilFace_Text, 28, x, y, w, MilTheme_Text(), a->about, -1, true) + 12;
  snprintf(text, sizeof(text), "%d points    %s%s%s", a->points, a->unlocked ? "Unlocked" : "Locked",
           *a->progress ? "    " : "", a->progress);
  MilPaint_Text(p, kMilFace_Text, 28, x, y, kMilAlign_Left, a->unlocked ? MilTheme_Good()
                   : MilTheme_Dim(), text);
}

static void Credit(MilPaint *p, float x, float bottom, float w) {
  MilPaint_TextFit(p, kMilFace_Text, 24, x, bottom - 44, w, kMilAlign_Left, MilTheme_Dim(),
                      "RetroAchievements support powered by RetroAchievements (retroachievements.org)");
}

static void Details(MilPaint *p, const MilMenuView *v, const MilPreview *preview, float x, float y, float w,
                    float h) {
  /* From the tabs or the buttons nothing in the list is chosen yet, or it is the row that was left. */
  const MilAction action = MilMenu_ActionAt(v->group, v->row);
  const MilOption *o = action == kMilAction_None ? MilOptions_At(v->group, v->row) : NULL;
  const MilAchievement *achievement = MilMenu_AchievementAt(v->group, v->row);
  const char *blocked = o ? MilOption_Blocked(o) : NULL;
  const float top = y;
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  if (preview->pixels && v->group != kMilGroup_Achievements) { /* nothing there changes the picture */
    const float pw = (float)preview->width / p->scale, ph = (float)preview->height / p->scale;
    MilPaint_Sprite(p, preview->pixels, preview->width, preview->width, preview->height, x + (w - pw) / 2,
                       y + 12 + (kMilPreviewHeight - ph) / 2, pw, ph, 1);
    y += kMilPreviewHeight + 12;
  }
  y += 16;
  if (v->group == kMilGroup_Achievements) Credit(p, x + 26, top + h, w - 52);
  if (achievement) {
    AboutAchievement(p, achievement, x + 26, y, w - 52);
    return;
  }
  MilPaint_Text(p, kMilFace_Strong, 32, x + 26, y, kMilAlign_Left, MilTheme_Gold(),
                   o ? MilOption_Label(o) : MilControls_Label(action));
  if (blocked) MilPaint_Text(p, kMilFace_Text, 28, x + w - 26, y + 3, kMilAlign_Right, MilTheme_Bad(),
                                blocked);
  y += 48;
  if (MilSignIn_Field()) {
    SignIn(p, x + 26, y, w - 52);
    return;
  }
  if (!MilControls_Asks()) /* what to press now takes its place */
    y += MilPaint_Paragraph(p, kMilFace_Text, 28, x + 26, y, w - 52, MilTheme_Text(), v->question ? v->question
                               : o ? MilOption_Help(o) : MilControls_Help(action), -1, true) + 12;
  if (v->action != kMilAction_None) AboutAction(p, v, x + 26, y, w - 52);
  if (v->group == kMilGroup_Achievements && !v->question)
    MilPaint_Paragraph(p, kMilFace_Text, 28, x + 26, y, w - 52, MilTheme_Gold(), MilAchievements_Status(),
                          -1, true);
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
  enum { kTab = (kWidth - 72) / kMilGroupCount };
  for (int i = 0; i < kMilGroupCount; i++) {
    const float x = s_left + 40 + (float)i * kTab;
    const bool here = i == (int)v->group;
    Button(p, x, s_top + 142, kTab - 8, here, here && v->place == kMilMenuPlace_Groups,
           MilOptions_GroupName((MilGroup)i));
    Spot(x, s_top + 142, kTab - 8, 60, (MilMenuTarget){kMilMenuPlace_Groups, i, 0, false});
  }
  if (MilMenu_Rows(v->group) > MilOptions_Count(v->group)) LongList(p, v, s_left + 40, s_top + 232, 960, 706);
  else Rows(p, v, s_left + 40, s_top + 232, 960, 706);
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
           : MilControls_Say(kMilAction_Settings));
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
                     MilTheme_RowInk(here, MilTheme_Dim()),
                     MilControls_Fill("Press {Language} to switch at any time"));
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
