#include "remaster/remaster.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config.h"
#include "config/runtime_config.h"
#include "display_aspect.h"
#include "gfx/layers.h"
#include "gfx/soften.h"
#include "patches/auto_walk.h"
#include "patches/game_state.h"
#include "patches/quick_heal.h"
#include "remaster/book.h"
#include "remaster/log.h"
#include "remaster/lower.h"
#include "remaster/ui.h"
#include "ui/controls.h"
#include "ui/overlay.h"

/* The part of the game's picture that its frame leaves open for the view. */
enum { kOpenLeft = 16, kOpenTop = 11, kOpenWidth = 224, kOpenHeight = 104 };

static bool s_fills;
static bool s_ready; /* a game is on, and not one of its own pages */

void MilRemaster_Reset(void) { s_fills = false; }
bool MilRemaster_FillsWindow(void) { return s_fills; }

void MilRemaster_Forget(bool session_reset) {
  s_fills = s_ready = false;
  MilUi_ForgetNotices();
  MilUi_ForgetAlignment();
  MilUi_ForgetMessages();
  MilUi_ForgetParty();
  if (session_reset) MilBook_Close();
}

bool MilRemaster_Heal(void) {
  MilHealing done;
  char text[96];
  size_t used = 0;
  if (!g_mil_config.quick_heal || !s_fills || !MilGameState_Idle()) return false;
  if (!MilQuickHeal(&done)) {
    MilUi_Notify(done.hurt ? "No one can heal this right now" : done.dead ? "Quick healing cannot revive the fallen"
                 : "Everyone is healthy", MilTheme_Dim());
    return true;
  }
  MilUi_PartyHealed();
  if (done.healed) used += (size_t)snprintf(text, sizeof(text), "%d HP healed", done.healed);
  if (done.cured)
    used += (size_t)snprintf(text + used, sizeof(text) - used, "%s%d cured", used ? ", " : "", done.cured);
  snprintf(text + used, sizeof(text) - used, " for %d MP%s", done.cost,
           done.hurt ? "  \xC2\xB7  no one can heal more" : "");
  MilUi_Notify(text, done.hurt ? MilTheme_Dim() : MilTheme_Good());
  return true;
}

/* ---- Writing in the game's own characters ---- */

static float Cells(MilPaint *p, const MilWords *piece, float size, float x, float y, MilAlign align, uint32_t color) {
  enum { kLines = 8 };
  const uint32_t faint = (color & 0xFFFFFF) | 0x48000000;
  /* In whole pixels beside the other letters in dots. */
  const float dot = fmaxf(roundf(size * 0.8f / kLines * p->scale), 1) / p->scale,
      width = (float)(piece->last + 1 - piece->first) * kLines * dot;
  if (align == kMilAlign_Center) x -= width / 2;
  if (align == kMilAlign_Right) x -= width;
  y += size * 0.2f;
  for (int i = piece->first; i <= piece->last; i++, x += kLines * dot)
    for (int mark = 0; mark < 2; mark++) {
      const int tile = mark ? piece->cells[i] >> 8 : piece->cells[i] & 0xFF;
      if (!tile || tile == kMilBlank) continue;
      for (int line = 0; line < kLines; line++) {
        const int bits = MilPage_FontLine(tile, line);
        for (int k = 0; k < kLines; k++)
          if (bits >> (7 - k) & 1)
            MilPaint_Fill(p, x + (float)k * dot, y + (float)(line - (mark ? kLines : 0)) * dot, dot, dot,
                         piece->faint >> i & 1 ? faint : color);
      }
    }
  return width;
}

float MilUi_Piece(MilPaint *p, const MilWords *piece, MilFace face, float size, float x, float y, float most,
                  MilAlign align, uint32_t color) {
  if (!piece->text) return piece->cells ? Cells(p, piece, size, x, y, align, color) : 0;
  const char *text = piece->text;
  if (piece->brief && MilPaint_TextWidth(p, face, size, text) > most * 1.25f) text = piece->brief;
  return MilPaint_TextFit(p, face, size, x, y, most, align, color, text);
}

/* ---- Screens ---- */

static float PixelAspect(void) {
  int across, down;
  SnesDisplayAspect_GetPixelAspect(SnesDisplayAspect_Clamp(g_config.display_aspect), &across, &down);
  return (float)across / (float)down;
}

static void PlaceParts(MilFrame *f) {
  enum { kLeastBar = 274, kStrip = 46, kLedge = 36 };
  const MilPaint *p = &f->paint;
  const float shape = (float)kOpenWidth * PixelAspect() / kOpenHeight;
  f->margin = 24;
  f->pixel_aspect = PixelAspect();
  f->view_w = p->width, f->view_h = p->width / shape;
  if (f->view_h > p->height - kLeastBar) f->view_h = p->height - kLeastBar, f->view_w = f->view_h * shape;
  f->view_x = (p->width - f->view_w) / 2, f->view_y = 0;
  f->strip_h = kStrip, f->strip_y = p->height - kStrip;
  f->bar_y = f->view_h, f->cards_y = f->bar_y + kLedge;
}

static bool IsEmpty(const uint32_t *view) {
  const uint32_t first = view[kOpenTop * kMilFieldWidth + kOpenLeft];
  for (int y = kOpenTop; y < kOpenTop + kOpenHeight; y++)
    for (int x = kOpenLeft; x < kOpenLeft + kOpenWidth; x++)
      if (view[y * kMilFieldWidth + x] != first) return false;
  return true;
}

/* The scene. A list that covers the whole screen overwrites it, so the last one seen stays behind that, darker. */
static void DrawView(MilFrame *f) {
  static uint32_t view[kMilFieldWidth * kMilFieldHeight], seen[kMilFieldWidth * kMilFieldHeight];
  MilPaint *p = &f->paint;
  if (f->page->screen == kMilScreen_View) {
    /* Pictures that turn and grow are on one background, with nothing over them. */
    if (MilLayers_Scanlines()[kMilFieldHeight / 4].mode > 1) memcpy(view, f->field, sizeof(view));
    else MilLayers_ComposeView(f->layers, f->field, view);
    MilUi_WidenFace(view);
    if (!IsEmpty(view) && f->layers->brightness == 15) memcpy(seen, view, sizeof(seen));
    MilSoften_Apply(kMilSoften_View, view + kOpenTop * kMilFieldWidth + kOpenLeft, kOpenWidth, kOpenHeight,
                    kMilFieldWidth);
  }
  if (f->page->bare) MilPaint_Fill(p, 0, 0, p->width, p->height, 0xFF000000);
  else MilUi_Ground(p, 0, f->bar_y, p->width, p->height - f->bar_y);
  if (f->view_x > 0 && !f->page->bare) {
    MilUi_Ground(p, 0, 0, f->view_x + 1, f->view_h);
    MilUi_Ground(p, f->view_x + f->view_w - 1, 0, p->width, f->view_h);
  }
  const float fade = p->fade;
  p->fade = 1;
  MilPaint_Picture(p, f->page->screen == kMilScreen_View ? view : seen, kMilFieldWidth, kOpenLeft, kOpenTop, kOpenWidth,
                   kOpenHeight, f->view_x, f->view_y, f->view_w, f->view_h);
  if (f->page->screen != kMilScreen_View) MilPaint_Fill(p, f->view_x, f->view_y, f->view_w, f->view_h, 0xA0000000);
  p->fade = fade;
  if (f->page->bare) return;
  enum { kAbove = 12 };
  MilUi_Sill(p, 0, f->bar_y, p->width, 2);
  MilUi_DangerBar(f, false, 0, f->bar_y + kAbove, p->width);
}

/* Other pages keep the game's picture, whole and in the middle. */
static bool DrawWhole(MilFrame *f) {
  MilPaint *p = &f->paint;
  int width, height;
  const uint32_t *picture = MilOverlay_Compose(f->field, &width, &height);
  if (!picture) return false;
  const float shape = (float)kMilFieldWidth * PixelAspect() / kMilFieldHeight;
  float w = p->height * shape, h = p->height;
  if (w > p->width) w = p->width, h = w / shape;
  p->fade = 1;
  MilPaint_Fill(p, 0, 0, p->width, p->height, 0xFF000000);
  MilPaint_Picture(p, picture, width, 0, 0, width, height, (p->width - w) / 2, (p->height - h) / 2, w, h);
  return true;
}

static void Walk(void) {
  static const char *const kEnds[] = {NULL, "You have arrived", NULL, "Stopped", "No known route from here"};
  const MilWalkEnd end = MilWalk_TakeEnd();
  const char *key = end == kMilWalkEnd_Interrupted ? MilControls_Name(kMilAction_Walk) : NULL;
  char stopped[96];
  snprintf(stopped, sizeof(stopped), "Stopped  \xC2\xB7  %s: go on", key ? key : "");
  if (kEnds[end]) MilUi_Notify(key ? stopped : kEnds[end], end == kMilWalkEnd_Arrived ? MilTheme_Good() : MilTheme_Gold());
  if (MilWalk_Active()) MilUi_NotifyWhile("On the way  \xC2\xB7  any button stops", MilTheme_Dim());
}

bool MilRemaster_Ready(void) { return s_ready; }

bool MilRemaster_Present(const uint32_t *field, int drawable_width, int drawable_height,
                         SnesDesktopPresentSurface *out) {
  enum { kLeast = 540, kMost = 1440, kMostWide = 7680 };
  static MilFrame frame;
  MilFrame *f = &frame;
  s_fills = false;
  if (drawable_width <= 0 || drawable_height <= 0) return false;
  f->layers = MilLayers_Get();
  if (!f->layers) return false; /* the first frame after switching on */
  MilUi_SetTone(kMilTone_Walk);
  const int height = drawable_height < kLeast ? kLeast : drawable_height > kMost ? kMost : drawable_height;
  int width = (int)lroundf((float)drawable_width * (float)height / (float)drawable_height);
  if (width > kMostWide) width = kMostWide;
  if (width < height) {
    MilBook_Close();
    return false;
  }
  if (!MilPaint_Begin(&f->paint, width, height)) return false;
  MilPaint_UseReadable(g_mil_config.readable_font);
  PlaceParts(f);
  f->field = field;
  MilGameState_Read(&f->state);
  f->page = MilPage_Read(f->layers, g_mil_config.english);
  f->paint.fade = (float)f->layers->brightness / 15;
  if (!f->state.in_game) MilWalk_Forget();
  const bool scene = f->page->screen == kMilScreen_View || f->page->screen == kMilScreen_List;
  s_ready = f->state.in_game && (scene || f->page->screen == kMilScreen_World);
  MilLog_Note(f->page);
  f->plain = f->page->screen == kMilScreen_World;
  if (MilUi_Naming(f) || MilUi_Fusion(f)) {
    f->plain = false; /* they hide the whole of the scene */
  } else if (f->page->screen == kMilScreen_World) {
    MilUi_Outdoors(f);
  } else if (f->page->bare) {
    f->view_y = (float)(f->paint.height - (int)f->view_h) / 2;
    DrawView(f);
    MilUi_Windows(f);
  } else if (scene) {
    f->plain = true;
    DrawView(f);
    MilUi_Party(f);
    MilUi_Strip(f);
    const bool lower = MilLower_IsOn(); /* it has all of these */
    const float below = f->margin + (lower ? 0 : MilUi_Place(f, f->margin, f->margin, kMilUi_CardWidth) + 12);
    MilUi_Foes(f);
    MilUi_FoesInfo(f, below);
    MilUi_Sign(f);
    if (lower) ;
    else if (f->page->buttons) MilUi_Command(f, MilUi_Buttons(f));
    else MilUi_Minimap(f);
    MilUi_Windows(f);
  } else if (f->page->uppers) {
    DrawView(f);
    MilUi_Party(f);
    MilUi_Strip(f);
    MilUi_Uppers(f);
  } else if (!MilUi_Status(f) && !MilUi_Files(f) && !DrawWhole(f)) {
    return false;
  }
  Walk();
  MilUi_Notices(f);
  MilUi_SetTone(kMilTone_Walk);
  MilLower_Update(f, f->state.in_game, MilGameState_Idle());
  f->paint.fade = 1;
  MilBook_Draw(f);
  MilSoften_Apply(kMilSoften_Wide, f->paint.pixels, width, height, width);
  out->pixels = f->paint.pixels;
  out->width = width, out->height = height;
  out->pitch = (size_t)width * sizeof(uint32_t);
  return s_fills = true;
}
