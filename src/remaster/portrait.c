#include <math.h>

#include "config/runtime_config.h"
#include "game/pictures.h"
#include "remaster/ui.h"
#include "sdl_compat.h"

/* Demons and people as battles and scenes show them, on the pages about them. */

enum { kEdge = 10 };

/* In the frame's pictures. They stand still for those who want less flashing. */
static uint32_t Time(void) {
  return g_mil_config.less_flashing ? 0 : (uint32_t)((uint64_t)SDL_GetTicks() * 60 / 1000);
}

/* On the lower edge, every dot the same number of pixels and at most `most` units large. Giants that would be left with
 * single pixels are given parts of them. */
static void Stand(MilPaint *p, const MilPicture *s, float x, float y, float w, float h, float most) {
  const float fits = fminf(fminf(w / (float)s->width, h / (float)s->height), most) * p->scale;
  const float dot = fits < 2 ? fits : floorf(fits);
  const float wide = dot * (float)s->width / p->scale, high = dot * (float)s->height / p->scale;
  MilPaint_Sprite(p, s->dots, s->stride, s->width, s->height, x + (w - wide) / 2, y + h - high, wide, high, 1);
}

static void Portrait(MilPaint *p, const MilPicture *s, float x, float y, float w, float h, const char *note) {
  enum { kDot = 5 };
  MilUi_Box(p, kMilBox_Inset, x, y, w, h, MilTheme_Edge());
  /* The box is black, and so are the outlines. */
  MilPaint_Fill(p, x + kEdge, y + kEdge, w - 2 * kEdge, h - 2 * kEdge, 0xFF1C2A3A);
  Stand(p, s, x + kEdge, y + kEdge, w - 2 * kEdge, h - 2 * kEdge, kDot);
  if (note) MilPaint_Text(p, kMilFace_Strong, 20, x + w - 20, y + 16, kMilAlign_Right, MilTheme_Dim(), note);
}

bool MilUi_DemonPortrait(MilPaint *p, int demon, float x, float y, float w, float h) {
  MilPicture picture;
  if (!MilPicture_Demon(demon, Time(), &picture)) return false;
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
