#include <math.h>

#include "game/pictures.h"
#include "remaster/ui.h"

/* Demons and people as battles and scenes show them, on the pages about them. */

enum { kEdge = 10 };

/* On the lower edge, every dot the same number of pixels and at most `most` units large. Giants that would be left with
 * single pixels are given parts of them. */
static float Dot(const MilPaint *p, const MilPicture *s, float w, float h, float most) {
  const float fits = fminf(fminf(w / (float)s->width, h / (float)s->height), most) * p->scale;
  return (fits < 2 ? fits : floorf(fits)) / p->scale;
}

static void Stand(MilPaint *p, const MilPicture *s, float x, float y, float w, float h, float dot) {
  const float wide = dot * (float)s->width, high = dot * (float)s->height;
  MilPaint_Sprite(p, s->dots, s->stride, s->width, s->height, x + (w - wide) / 2, y + h - high, wide, high, 1);
}

static void Portrait(MilPaint *p, const MilPicture *s, float x, float y, float w, float h, const char *note) {
  enum { kDot = 5 };
  const float iw = w - 2 * kEdge, ih = h - 2 * kEdge, dot = Dot(p, s, iw, ih, kDot);
  MilUi_VirtualSpace(p, x, y, w, h, fmaxf(dot, 1 / p->scale));
  Stand(p, s, x + kEdge, y + kEdge, iw, ih, dot);
  if (note) MilPaint_Text(p, kMilFace_Strong, 20, x + w - 20, y + 16, kMilAlign_Right, MilTheme_Dim(), note);
}

bool MilUi_DemonPortrait(MilPaint *p, int demon, float x, float y, float w, float h) {
  MilPicture picture;
  if (!MilPicture_Demon(demon, MilUi_Time(), &picture)) return false;
  Portrait(p, &picture, x, y, w, h, NULL);
  return true;
}

bool MilUi_PersonPortrait(MilPaint *p, int person, float x, float y, float w, float h) {
  MilPicture picture;
  if (!MilPicture_Person(person, &picture)) return false;
  Portrait(p, &picture, x, y, w, h, person ? NULL : "PLACEHOLDER");
  return true;
}

float MilUi_DemonPage(MilPaint *p, int demon, const int *skills, bool takes, float x, float y, float w) {
  enum { kGap = 14, kLeast = 560 /* narrower than this the words need all of it */ };
  const float side = fminf(w * 0.34f, 340), high = side + 2 * kEdge;
  const bool room = w >= kLeast && MilUi_DemonPortrait(p, demon, x + w - side + 6, y, side, high);
  const float sheet = MilUi_DemonSheet(p, demon, skills, takes, x, y, room ? w - side - kGap : w);
  return room ? fmaxf(sheet, high) : sheet;
}
