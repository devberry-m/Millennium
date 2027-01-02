#include <math.h>
#include <stdio.h>

#include "remaster/icons.h"
#include "remaster/ui.h"
#include "ui/achievements.h"
#include "ui/second_window.h"

/* News of achievements: a box at the top of the picture for some seconds. */

enum { kTall = 104 };

/* The buttons of a touch screen lie over the picture. */
static int Top(void) { return MilSecond_ShowsButtons() ? 100 : 12; }
int MilUi_ToastEnd(void) { return Top() + kTall; }

void MilUi_Toast(MilPaint *p, const MilToast *t, float over) {
  enum { kText = 106 /* where it begins, right of the cup */ };
  const float kFade = 0.06f, shown = fminf(1, fminf(over, 1 - over) / kFade), fade = p->fade;
  char points[16] = "";
  if (t->points) snprintf(points, sizeof(points), "%d", t->points);
  const float number = *points ? MilPaint_TextWidth(p, kMilFace_Strong, 32, points) + 40 : 0;
  const float widest = fmaxf(MilPaint_TextWidth(p, kMilFace_Strong, 32, t->title),
                             MilPaint_TextWidth(p, kMilFace_Text, 26, t->text));
  const float w = fminf(widest + 1 + kText + 26 + number, p->width - 80), most = w - kText - 26 - number;
  const float x = (p->width - w) / 2, y = (float)Top() - 12 * (1 - shown); /* the party stays in sight */
  p->fade = fade * shown;
  MilUi_Box(p, kMilBox_Window, x, y, w, kTall, MilTheme_Gold());
  MilIcon_Draw(p, kMilIcon_Trophy, x + 55, y + kTall / 2, 60, MilTheme_Gold());
  MilPaint_TextFit(p, kMilFace_Strong, 32, x + kText, y + 16, most, kMilAlign_Left, MilTheme_Text(), t->title);
  MilPaint_TextFit(p, kMilFace_Text, 26, x + kText, y + 58, most, kMilAlign_Left, MilTheme_Dim(), t->text);
  if (*points) MilPaint_Text(p, kMilFace_Strong, 32, x + w - 26, y + 35, kMilAlign_Right, MilTheme_Gold(), points);
  p->fade = fade;
}
