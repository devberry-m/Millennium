#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/demons.h"
#include "game/fusion.h"
#include "game/places.h"
#include "remaster/book.h"
#include "remaster/pages.h"
#include "sdl_compat.h"
#include "ui/controls.h"
#include "ui/cells.h"
#include "ui/script.h"

/* The pages about demons: all that are known, and what those at hand can make. */

enum { kWords = 112 }; /* the column of the headings under a demon */

static const char *NameOf(int demon) {
  const char *name = MilScript_Shown(kMilThing_Demon, demon);
  return name ? name : "?";
}

/* ---- Every demon ---- */

static int s_demon = -1;
static bool s_resort;

void MilDemonPage_NextOrder(void) {
  MilConfig_Set("DemonOrder", (g_mil_config.demon_order + 1) % kMilOrderCount);
  MilConfig_Save();
  s_resort = true;
}

/* By the alphabet, or by the order of the kana, for which a voicing mark makes no difference. */
static int CompareNames(const char *a, const char *b) {
  for (; MilCell_At(a) && MilCell_At(b); a += kMilCell_Bytes, b += kMilCell_Bytes) {
    const int by = MilCell_Tile(MilCell_At(a)) - MilCell_Tile(MilCell_At(b));
    if (by) return by;
  }
  return SDL_strcasecmp(a, b);
}

/* In the order that is set. What is the same there goes by level, then by number. */
static int ByOrder(const void *a, const void *b) {
  const int m = *(const int *)a, n = *(const int *)b, order = g_mil_config.demon_order;
  MilDemon x, y;
  MilDemon_Read(m, &x), MilDemon_Read(n, &y);
  if (order == kMilOrder_Name) {
    const int by = CompareNames(NameOf(m), NameOf(n));
    if (by) return by;
  } else if (order == kMilOrder_Race && x.race != y.race) {
    return x.race - y.race;
  }
  return x.level != y.level ? x.level - y.level : m - n;
}

static float Homes(MilPaint *p, int demon, float x, float y, float w) {
  enum { kMost = 4 };
  MilHome home[kMost];
  const int count = MilDemon_Homes(demon, home, kMost);
  char text[320] = "";
  int n = 0;
  for (int i = 0; i < count && n < (int)sizeof(text); i++) {
    const char *place = home[i].area == kMilOutside ? "Outside" : MilPlaces_Shown(home[i].area);
    n += snprintf(text + n, sizeof(text) - (size_t)n, "%s%s %d%%", n ? ", " : "", place, home[i].chance);
  }
  if (!count) return y;
  MilPaint_TextFit(p, kMilFace_Strong, 24, x, y, kWords - 10, kMilAlign_Left, MilTheme_Gold(), "Appears in");
  return y + MilPaint_Paragraph(p, kMilFace_Text, 24, x + kWords, y, w - kWords, MilTheme_Text(), text, -1, true);
}

static int AtHand(const MilPair *pair) {
  return 2 * (MilDemon_Owned(pair->a) + MilDemon_Owned(pair->b)) + MilDemon_Known(pair->a)
      + MilDemon_Known(pair->b);
}

static int ByReach(const void *a, const void *b) {
  const MilPair *x = a, *y = b;
  const int near = AtHand(y) - AtHand(x);
  return near ? near : x->levels - y->levels;
}

/* The party, its levels and what it has met only change while the book is closed. */
static bool s_recipes_old, s_skills_old;
void MilDemonPages_Open(void) { s_recipes_old = s_skills_old = true; }

/* What makes it, first what the party has. */
static void Recipes(MilPaint *p, int demon, float x, float y, float w, float bottom) {
  enum { kMost = 2048, kRow = 31 };
  static MilPair pair[kMost];
  static int made_of = -1, done, count;
  if (y + kRow > bottom) return;
  if (s_recipes_old || made_of != demon || done < 100) {
    s_recipes_old = false, made_of = demon, count = MilFusion_Recipes(demon, pair, kMost, &done);
    qsort(pair, (size_t)count, sizeof(*pair), ByReach);
  }
  char text[64];
  MilPaint_TextFit(p, kMilFace_Strong, 24, x, y, kWords - 10, kMilAlign_Left, MilTheme_Gold(), "Fused from");
  if (done < 100 || !count) {
    snprintf(text, sizeof(text), done < 100 ? "working it out, %d%%" : "no pair of demons", done);
    MilPaint_Text(p, kMilFace_Text, 24, x + kWords, y, kMilAlign_Left, MilTheme_Dim(), text);
    return;
  }
  for (int i = 0; i < count && y + kRow <= bottom; i++, y += kRow) {
    const int part[2] = {pair[i].a, pair[i].b};
    float at = x + kWords;
    if (i + 1 < count && y + 2 * kRow > bottom) {
      snprintf(text, sizeof(text), "and %d more", count - i);
      MilPaint_Text(p, kMilFace_Text, 24, at, y, kMilAlign_Left, MilTheme_Dim(), text);
      return;
    }
    for (int k = 0; k < 2; k++) {
      const uint32_t ink = MilDemon_Owned(part[k]) ? MilTheme_Gold() : MilDemon_Known(part[k]) ? MilTheme_Text()
          : MilTheme_Dim();
      if (k) at += MilPaint_Text(p, kMilFace_Text, 24, at, y, kMilAlign_Left, MilTheme_Dim(), "  +  ");
      at += MilPaint_TextFit(p, kMilFace_Text, 24, at, y, x + w - at, kMilAlign_Left, ink, NameOf(part[k]));
    }
  }
}

void MilDemonPage_Draw(MilFrame *f, float x, float y, float w, float h) {
  enum { kHeading = 46 };
  static const char *const kOrders[kMilOrderCount] = {"race", "name", "level"};
  static int list[kMilDemons];
  MilPaint *p = &f->paint;
  int count = 0;
  for (int i = 0; i < kMilDemons; i++)
    if (MilDemon_Exists(i) && (g_mil_config.enemy_info == kMilTell_All || MilDemon_Known(i)))
      list[count++] = i;
  qsort(list, (size_t)count, sizeof(*list), ByOrder);
  int *row = MilPages_Row(kMilTab_Demons);
  for (int i = 0; s_resort && i < count; i++) if (list[i] == s_demon) *row = i;
  s_resort = false;
  const float left = w * 0.36f, rx = x + left + 16, rw = w - left - 16;
  MilUi_Box(p, kMilBox_Inset, x, y, left, h, MilTheme_Edge());
  MilUi_Box(p, kMilBox_Inset, rx, y, rw, h, MilTheme_Edge());
  if (!count) {
    MilPages_Empty(p, x, y, left, "Demons appear here once they join your party or you defeat them.");
    return;
  }
  const int room = (int)((h - 40 - kHeading) / kMilPageRow), first = MilPages_Scroll(kMilTab_Demons, count, room);
  const int chosen = *row, order = g_mil_config.demon_order;
  float line = y + 20 + kHeading;
  char text[128];
  snprintf(text, sizeof(text), "Sorted by %s", kOrders[order]);
  MilPaint_Text(p, kMilFace_Strong, 24, x + kMilPagePad, y + 18, kMilAlign_Left, MilTheme_Gold(), text);
  snprintf(text, sizeof(text), "%s: sort by %s", MilControls_OnPage(kMilAction_Confirm),
           kOrders[(order + 1) % kMilOrderCount]);
  MilPaint_Text(p, kMilFace_Text, 22, x + left - kMilPagePad, y + 20, kMilAlign_Right, MilTheme_Dim(), text);
  for (int i = first; i < count && i < first + room; i++, line += kMilPageRow) {
    MilDemon d;
    MilDemon_Read(list[i], &d);
    const char *race = MilScript_Shown(kMilThing_Race, d.race);
    const bool owned = MilDemon_Owned(list[i]);
    if (i == chosen) {
      MilPages_Bar(p, x + kMilPagePad, line, left - 2 * kMilPagePad, kMilPageRow - 4);
      MilPages_Tell("%s, %s, level %d%s. Sorted by %s", NameOf(list[i]), race ? race : "", d.level,
                    owned ? ", in your party" : "", kOrders[order]);
    }
    MilPaint_TextFit(p, kMilFace_Text, 24, x + kMilPagePad, line + 6, left * 0.3f, kMilAlign_Left,
                     MilTheme_RowInk(i == chosen, MilTheme_Dim()), race ? race : "");
    MilPaint_TextFit(p, kMilFace_Strong, 29, x + kMilPagePad + left * 0.32f, line + 2, left * 0.44f, kMilAlign_Left,
                     owned ? MilTheme_Gold() : MilTheme_Text(), NameOf(list[i]));
    snprintf(text, sizeof(text), "%d", d.level);
    MilPaint_Text(p, kMilFace_Text, 26, x + left - kMilPagePad, line + 5, kMilAlign_Right,
                  MilTheme_RowInk(i == chosen, MilTheme_Dim()), text);
  }
  s_demon = list[chosen];
  const float inner = rw - 2 * kMilPagePad;
  float at = y + 20 + MilUi_DemonPage(p, s_demon, NULL, true, rx + kMilPagePad, y + 20, inner) + 14;
  at = Homes(p, s_demon, rx + kMilPagePad, at, inner);
  Recipes(p, s_demon, rx + kMilPagePad, at + 6, inner, y + h - 20);
}

/* ---- What those at hand can make ---- */

void MilFusionPage_Draw(MilFrame *f, float x, float y, float w, float h) {
  MilPaint *p = &f->paint;
  const MilPlan *plan;
  const int count = MilFusion_Plan(&plan);
  const float left = w * 0.5f, rx = x + left + 16, rw = w - left - 16;
  MilUi_Box(p, kMilBox_Inset, x, y, left, h, MilTheme_Edge());
  MilUi_Box(p, kMilBox_Inset, rx, y, rw, h, MilTheme_Edge());
  if (!count) {
    MilPages_Empty(p, x, y, left, "You need two demons for a fusion. What yours can make will be listed here.");
    return;
  }
  const int room = (int)((h - 40) / kMilPageRow), first = MilPages_Scroll(kMilTab_Fusions, count, room);
  const int chosen = *MilPages_Row(kMilTab_Fusions);
  float line = y + 20;
  char text[200];
  for (int i = first; i < count && i < first + room; i++, line += kMilPageRow) {
    const MilPlan *n = &plan[i];
    MilDemon d;
    MilDemon_Read(n->result.demon, &d);
    if (i == chosen) MilPages_Bar(p, x + kMilPagePad, line, left - 2 * kMilPagePad, kMilPageRow - 4);
    snprintf(text, sizeof(text), "%d", d.level);
    MilPaint_Text(p, kMilFace_Text, 26, x + kMilPagePad + 34, line + 5, kMilAlign_Right,
                  MilTheme_RowInk(i == chosen, MilTheme_Dim()), text);
    const bool allowed = !n->result.too_strong && !n->result.twin;
    MilPaint_TextFit(p, kMilFace_Strong, 29, x + kMilPagePad + 52, line + 2, left * 0.34f, kMilAlign_Left,
                     allowed ? MilTheme_Text() : MilTheme_RowInk(i == chosen, MilTheme_Dim()), NameOf(d.number));
    int used = 0;
    for (int k = 0; k < 3 && n->demons[k] >= 0 && used < (int)sizeof(text); k++)
      used += snprintf(text + used, sizeof(text) - (size_t)used, "%s%s", k ? " + " : "", NameOf(n->demons[k]));
    if (i == chosen) MilPages_Tell("%s, level %d, from %s%s", NameOf(d.number), d.level, text,
                                   n->result.too_strong ? ". Your level is too low" : n->result.twin
                                   ? ". You already have one" : "");
    MilPaint_TextFit(p, kMilFace_Text, 24, x + kMilPagePad + 70 + left * 0.34f, line + 6,
                     left * 0.66f - 2 * kMilPagePad - 72, kMilAlign_Left,
                     MilTheme_RowInk(i == chosen, MilTheme_Dim()), text);
  }
  const MilPlan *n = &plan[chosen];
  static int shown[3];
  static MilFusion made;
  if (s_skills_old || memcmp(shown, n->demons, sizeof(shown))) {
    MilFusion_Make(n->demons[0], n->demons[1], n->demons[2], &made);
    memcpy(shown, n->demons, sizeof(shown)), s_skills_old = false;
  }
  float at = y + 20 + MilUi_DemonPage(p, n->result.demon, made.skills, g_mil_config.fusion_results == kMilTell_All ||
                                               MilUi_MayTell(kMilTell_Known, n->result.demon), rx + kMilPagePad, y + 20, rw - 2 * kMilPagePad) + 16;
  const char *note = n->result.too_strong ? "Your level is too low." : n->result.twin
      ? "You already have one." : NULL;
  if (note) MilPaint_Text(p, kMilFace_Strong, 27, rx + kMilPagePad, at, kMilAlign_Left, MilTheme_Bad(), note), at += 40;
  if (n->ways < 2) return;
  snprintf(text, sizeof(text), "%d ways with your demons. This one uses the lowest levels.", n->ways);
  MilPaint_TextFit(p, kMilFace_Text, 24, rx + kMilPagePad, at, rw - 2 * kMilPagePad, kMilAlign_Left, MilTheme_Dim(), text);
}
