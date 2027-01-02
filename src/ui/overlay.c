#include "patches/roster.h"
#include "ui/controls.h"
#include "ui/menu_pad.h"
#include "ui/capture.h"
#include "ui/overlay.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "gfx/hd_sprites.h"
#include "gfx/layers.h"
#include "gfx/soften.h"
#include "keybinds.h"
#include "patches/game_state.h"
#include "patches/save_file.h"
#include "remaster/options.h"
#include "remaster/classic.h"
#include "remaster/original.h"
#include "remaster/page.h"
#include "patches/auto_walk.h"
#include "remaster/book.h"
#include "remaster/remaster.h"
#include "remaster/ui.h"
#include "sdl_compat.h"
#include "snes/ppu.h"
#include "ui/achievements.h"
#include "ui/canvas.h"
#include "ui/narrate.h"
#include "ui/panels.h"
#include "ui/script_choice.h"
#include "ui/second_window.h"
#include "ui/settings_menu.h"
#include "ui/sign_in.h"
#include "ui/speed.h"
#include "ui/text.h"

/* The game's 256-wide field is enlarged by a whole number so its pixels stay
 * square-edged while overlay text is drawn at the full resolution. */
enum { kScale = 4, kMaxHeight = 240 };

uint32_t MilPanel_Back(void) { return g_mil_config.high_contrast ? 0xFF000000 : 0xC0101018; }
uint32_t MilPanel_Text(void) { return g_mil_config.high_contrast ? 0xFFFFFFFF : 0xFFF2F2F2; }
uint32_t MilPanel_Dim(void) { return g_mil_config.high_contrast ? 0xFFFFFFFF : 0xFFA8B0C0; }

static uint32_t s_pixels[256 * kScale * kMaxHeight * kScale];

/* Text at x, or further right when what is already there reaches that far. */
static int Column(MilCanvas *c, int end, int x, int y, int size, uint32_t color, const char *text) {
  enum { kGap = 20 };
  if (end + kGap > x) x = end + kGap;
  return MilCanvas_Text(c, x, y, size, color, text);
}

/* The strip at the bottom of a picture that is `scale` times as high as the original one is here. */
static void DrawStatus(MilCanvas *c, const MilGameState *s, float scale) {
  static const char *const kFacing[] = {"N", "E", "S", "W"};
  char moon[24], text[96];
  if (s->moon == 0) snprintf(moon, sizeof(moon), "New");
  else if (s->moon == 8) snprintf(moon, sizeof(moon), "Full");
  else snprintf(moon, sizeof(moon), "%d/8 %s", s->moon < 8 ? s->moon : 16 - s->moon,
                s->moon < 8 ? "waxing" : "waning");
  const float across = (float)c->width / (256 * kScale);
  const int size = (int)lroundf(26 * scale), height = (int)lroundf(36 * scale), top = c->height - height,
      line = top + (int)lroundf(5 * scale);
  MilCanvas_Fill(c, 0, top, c->width, height, MilPanel_Back());
  if (s->outdoors) snprintf(text, sizeof(text), "X %d  Y %d", s->out_x, s->out_y);
  else snprintf(text, sizeof(text), "X %d  Y %d  %s", s->x, s->y, kFacing[s->facing]);
  int end = MilCanvas_Text(c, (int)(16 * across), line, size, MilPanel_Text(), text);
  snprintf(text, sizeof(text), "Moon %s", moon);
  end = Column(c, end, (int)(230 * across), line, size, MilPanel_Dim(), text);
  snprintf(text, sizeof(text), "Money %u", (unsigned)s->money);
  end = Column(c, end, (int)(450 * across), line, size, MilPanel_Text(), text);
  snprintf(text, sizeof(text), "MAG %u", (unsigned)s->magnetite);
  Column(c, end, (int)(660 * across), line, size, MilPanel_Text(), text);
}

/* The picture to show with "Less flashing". */
static const uint32_t *SoftenFlashes(const uint32_t *field, int width, int height) {
  static uint32_t softened[256 * kMaxHeight];
  if (g_mil_config.less_flashing) memcpy(softened, field, (size_t)width * height * sizeof(*field));
  MilSoften_Apply(kMilSoften_Game, softened, width, height, width);
  return g_mil_config.less_flashing ? softened : field;
}

/* The opening types its text in a mode with twice the columns. The PPU then keeps
 * the left half of every pixel apart. NULL on ordinary lines. */
static const uint32_t *LeftHalves(int y) {
  if (!g_ppu->hiresBuffer || !PpuHiresLine(g_ppu, y + 1)) return NULL;
  return (const uint32_t *)(g_ppu->hiresBuffer + (size_t)y * g_ppu->hiresPitch);
}

/* The game's picture enlarged, with the English text and the larger sprites in it. `field` is
 * the original one and `source` the one to show. */
static bool Compose(const uint32_t *field, const uint32_t *source, int width, int height, bool in_game,
                    MilCanvas *canvas) {
  const MilRuntimeConfig *config = &g_mil_config;
  if (width != 256 || height <= 0 || height > kMaxHeight) return false;
  *canvas = (MilCanvas){s_pixels, width * kScale, height * kScale};
  for (int y = 0; y < canvas->height; y++) {
    const uint32_t *row = source + y / kScale * width, *left = LeftHalves(y / kScale);
    /* A softened picture has no left halves: use its own columns whole. */
    if (!left || source != field) left = row;
    for (int x = 0; x < canvas->width; x++)
      s_pixels[y * canvas->width + x] = (x % kScale < kScale / 2 ? left : row)[x / kScale] | 0xFF000000u;
  }
  if (config->hd_sprites && in_game) MilHdSprites_Draw(s_pixels, source, width, height, kScale);
  if (config->english) MilText_Draw(canvas, kScale);
  return true;
}

static void ChooseFont(void) {
  static bool warned;
  const bool readable = g_mil_config.readable_font && MilFont_Use("fonts/AtkinsonHyperlegible-Bold.ttf");
  if (!readable) MilFont_UseMenus();
  if (g_mil_config.readable_font && !readable && !warned) {
    warned = true;
    fprintf(stderr, "[millennium] fonts/AtkinsonHyperlegible-Bold.ttf is missing\n");
  }
}

const uint32_t *MilOverlay_Compose(const uint32_t *field, int *width, int *height) {
  MilCanvas canvas;
  MilGameState state;
  MilGameState_Read(&state);
  ChooseFont();
  MilScriptChoice_Apply();
  if (!Compose(field, SoftenFlashes(field, 256, 224), 256, 224, state.in_game, &canvas)) return NULL;
  *width = canvas.width, *height = canvas.height;
  return s_pixels;
}

static bool s_menu_fills;

/* Whether the last picture fills the window, instead of lying in the middle of it. */
static bool Fills(void) { return MilRemaster_FillsWindow() || MilClassic_FillsWindow(); }

/* The look of 1994 on a wide window: the same picture, map and strip, put together anew. */
static bool PresentClassic(const uint32_t *field, const MilCanvas *whole, const MilGameState *state, int drawable_width,
                           int drawable_height, SnesDesktopPresentSurface *out) {
  static uint32_t *added;
  static size_t room;
  MilCorner corner;
  if (!MilClassic_Present(field, whole, drawable_width, drawable_height, &corner, out)) return false;
  if (!state->in_game || MilPage_IsBare() || !(g_mil_config.hud || g_mil_config.area_map || g_mil_config.stat_preview)) return true;
  /* On a copy: the picture is shown again while the game changes its page. */
  const size_t size = (size_t)out->width * (size_t)out->height;
  if (size > room) {
    uint32_t *grown = realloc(added, size * sizeof(*added));
    if (!grown) return true;
    added = grown, room = size;
  }
  memcpy(added, out->pixels, size * sizeof(*added));
  MilCanvas canvas = {added, out->width, out->height};
  if (g_mil_config.hud) DrawStatus(&canvas, state, fminf((float)out->height / (kMilFieldHeight * kScale), (float)out->width / (256 * kScale)));
  MilOriginal_Draw(added, out->width, out->height, state, &corner);
  out->pixels = added;
  return true;
}

/* The game's picture with whatever this port adds. False if nothing is added. */
static bool PresentGame(const uint8_t *field, int field_width, int field_height, int drawable_width,
                        int drawable_height, SnesDesktopPresentSurface *out) {
  const MilRuntimeConfig *config = &g_mil_config;
  MilRemaster_Reset(); /* the player may just have switched to the original look */
  MilClassic_Reset();
  if (MilConfig_IsWide() && field_width == 256 && field_height >= kMilFieldHeight &&
      MilRemaster_Present((const uint32_t *)field, drawable_width, drawable_height, out)) return true;
  const bool classic = MilConfig_IsClassic() && field_width == 256 && field_height >= kMilFieldHeight;
  if (!classic && !config->hud && !config->hd_sprites && !config->english && !config->less_flashing && !config->area_map &&
      !config->stat_preview) return false;
  if (field_width != 256 || field_height <= 0 || field_height > kMaxHeight) return false;
  MilGameState state;
  MilGameState_Read(&state);
  if (!classic && !state.in_game && !config->english && !config->less_flashing) return false;
  ChooseFont();
  MilCanvas canvas;
  Compose((const uint32_t *)field, SoftenFlashes((const uint32_t *)field, field_width, field_height), field_width,
          field_height,
          state.in_game, &canvas);
  if (classic && PresentClassic((const uint32_t *)field, &canvas, &state, drawable_width, drawable_height, out)) return true;
  if (config->hud && state.in_game && !MilPage_IsBare()) DrawStatus(&canvas, &state, 1);
  MilOriginal_Draw(canvas.pixels, canvas.width, canvas.height, &state, NULL);
  out->pixels = s_pixels;
  out->width = canvas.width;
  out->height = canvas.height;
  out->pitch = (size_t)canvas.width * sizeof(uint32_t);
  return true;
}

/* A small picture of the game with the settings as they are. It is made anew now and then: the game stands still. */
static MilPreview Preview(const uint8_t *field, int field_width, int field_height, int drawable_width,
                             int drawable_height, float scale) {
  enum { kEvery = 12, kMostScale = 2, kMostPixels = kMilPreviewWidth * kMilPreviewHeight * kMostScale
        * kMostScale };
  static uint32_t pixels[kMostPixels];
  static MilPreview preview;
  static MilRuntimeConfig shown;
  static float made_for;
  static int age;
  MilGameState state;
  MilGameState_Read(&state);
  if (!state.in_game) return preview = (MilPreview){0};
  if (preview.pixels && ++age < kEvery && made_for == scale && !memcmp(&shown, &g_mil_config, sizeof(shown)))
    return preview;
  SnesDesktopPresentSurface game = {0};
  if (!PresentGame(field, field_width, field_height, drawable_width, drawable_height, &game))
    game.pixels = (void *)field, game.width = field_width, game.height = field_height,
        game.pitch = (size_t)field_width * sizeof(uint32_t);
  const float shape = Fills() ? (float)game.width / (float)game.height : 4.0f / 3;
  float w = kMilPreviewWidth, h = w / shape;
  if (h > kMilPreviewHeight) h = kMilPreviewHeight, w = h * shape;
  scale = fminf(scale, kMostScale);
  preview = (MilPreview){pixels, (int)(w * scale), (int)(h * scale)};
  MilPaint_Resize((const uint32_t *)game.pixels, (int)(game.pitch / sizeof(uint32_t)), game.width, game.height,
                     pixels, preview.width, preview.height);
  shown = g_mil_config, made_for = scale, age = 0;
  return preview;
}

/* The settings take up the window in both layouts. */
static bool PresentMenu(const uint8_t *field, int field_width, int field_height, int drawable_width,
                        int drawable_height, SnesDesktopPresentSurface *out) {
  enum { kLeast = 480, kMost = 1440, kMostWide = 7680 };
  static MilPaint paint;
  if (drawable_width <= 0 || drawable_height <= 0) return false;
  const int height = drawable_height < kLeast ? kLeast : drawable_height > kMost ? kMost : drawable_height;
  int width = (int)lroundf((float)drawable_width * (float)height / (float)drawable_height);
  if (width < 1) width = 1;
  if (width > kMostWide) width = kMostWide;
  MilMenuView view;
  MilMenu_View(&view);
  if (!MilUi_BeginOptions(&paint, width, height)) return false;
  const float scale = paint.scale;
  MilPreview preview = {0};
  if (!view.presets) preview = Preview(field, field_width, field_height, drawable_width, drawable_height, scale);
  if (!MilUi_BeginOptions(&paint, width, height)) return false; /* the game was painted on the same canvas */
  MilPaint_UseReadable(g_mil_config.readable_font);
  MilUi_Options(&paint, &preview);
  MilMenu_Speak();
  out->pixels = paint.pixels;
  out->width = width, out->height = height;
  out->pitch = (size_t)width * sizeof(uint32_t);
  return true;
}

/* On a copy: the picture can be one that is kept and shown again. */
static void AddToast(SnesDesktopPresentSurface *picture, const MilToast *toast, float over) {
  static uint32_t *shown;
  static size_t room;
  const size_t width = (size_t)picture->width, size = width * (size_t)picture->height;
  if (size > room) {
    uint32_t *more = realloc(shown, size * sizeof(*more));
    if (!more) return;
    shown = more, room = size;
  }
  for (size_t y = 0; y < (size_t)picture->height; y++)
    memcpy(shown + y * width, (const uint8_t *)picture->pixels + y * picture->pitch, width * sizeof(*shown));
  picture->pixels = (void *)shown, picture->pitch = width * sizeof(*shown);
  MilPaint paint;
  MilPaint_On(&paint, shown, picture->width, picture->height);
  MilPaint_UseReadable(g_mil_config.readable_font);
  MilUi_Toast(&paint, toast, over);
}

/* For the first seconds, or the logos would be over before anybody has read it. */
static void TellSaveTrouble(void) {
  enum { kPictures = 900 };
  static int told;
  const char *trouble = MilSaveFile_Trouble();
  if (trouble && told < kPictures) told++, MilUi_NotifyWhile(trouble, MilTheme_Bad());
}

int MilOverlay_Present(const uint8_t *field, int field_width, int field_height,
                          int drawable_width, int drawable_height,
                          SnesDesktopPresentSurface *out) {
  const bool menu = MilMenu_IsOpen();
  TellSaveTrouble();
  MilScriptChoice_Apply();
  if (!menu && !MilBook_IsOpen()) MilNarrate_Update(); /* the book speaks for itself */
  /* The menu can switch to the wide layout while the game stands still. */
  static bool wanted;
  if (wanted != (menu || g_mil_config.remaster || g_mil_config.speech || MilOriginal_NeedsLayers()))
    MilLayers_Want(wanted = !wanted);
  s_menu_fills = menu && PresentMenu(field, field_width, field_height, drawable_width, drawable_height, out);
  bool drawn = s_menu_fills || PresentGame(field, field_width, field_height, drawable_width, drawable_height, out);
  float over = 0;
  const MilToast *toast = menu || MilBook_IsOpen() ? NULL : MilAchievements_Toast(&over);
  if (!MilCapture_Busy() && !toast) return drawn;
  if (!drawn) { /* the host would show the game's picture by itself */
    MilCanvas canvas;
    drawn = Compose((const uint32_t *)field, (const uint32_t *)field, field_width, field_height, false, &canvas);
    if (drawn) *out = (SnesDesktopPresentSurface){.pixels = s_pixels, .width = canvas.width, .height = canvas.height,
                                                  .pitch = (size_t)canvas.width * sizeof(uint32_t)};
  }
  if (drawn && toast) AddToast(out, toast, over);
  if (drawn && MilCapture_Busy())
    MilCapture_Picture(out, s_menu_fills || Fills(), toast ? MilUi_ToastEnd() : 0, drawable_width, drawable_height);
  return drawn;
}

void MilOverlay_ComputeViewport(int width, int height, int drawable_width, int drawable_height,
                                   SnesDisplayViewport *view) {
  (void)width, (void)height;
  if (!s_menu_fills && !Fills()) return;
  *view = (SnesDisplayViewport){0, 0, drawable_width, drawable_height};
}

extern void SnesHostCommand(int command, bool pressed);

void MilOverlay_EndFastForward(void) {
  SnesHostCommand(MilControls_HostCommand(kMilAction_FastForward), false);
}

bool MilOverlay_Do(MilAction action) {
  const bool playing = !MilMenu_IsOpen() && !MilBook_IsOpen(), wide = MilRemaster_FillsWindow();
  MilRuntimeConfig *config = &g_mil_config;
  switch (action) {
    case kMilAction_Screenshot: case kMilAction_HostScreenshot: /* the host's own works with one display only */
      MilCapture_Shot();
      return true;
    case kMilAction_Video: MilCapture_Video(); return true;
    case kMilAction_Settings: return MilMenu_Open();
    default: break;
  }
  if (!playing) return false;
  switch (action) {
    case kMilAction_Toggle15: case kMilAction_Toggle2: case kMilAction_Toggle3: return MilSpeed_Toggle(action);
    case kMilAction_Hold15: case kMilAction_Hold2: case kMilAction_Hold3: return true; /* see ui/speed.c */
    case kMilAction_Database: return MilBook_Show();
    case kMilAction_Map:
      if (MilBook_ShowMap()) return true;
      return !wide && MilOriginal_ToggleMap();
    case kMilAction_Heal: return MilRemaster_Heal();
    case kMilAction_Walk: return wide && config->auto_walk && MilWalk_Resume();
    case kMilAction_Minimap:
      if (!config->area_map) return false;
      config->area_map = config->area_map == kMilAreaMap_Corner ? kMilAreaMap_Page : kMilAreaMap_Corner;
      break;
    case kMilAction_StatusBar:
      if (wide) return false; /* the wide screen has no status strip */
      config->hud = !config->hud;
      break;
    case kMilAction_Language: config->english = !config->english; break;
    default:
      if (MilControls_HostCommand(action)) SnesHostCommand(MilControls_HostCommand(action), true);
      return true;
  }
  MilConfig_Save();
  return true;
}

/* The settings want to know which key. Ctrl, Alt and Shift can begin a combination, so they count once let go of. */
static bool Answer(const union SDL_Event *event) {
  static int alone;
  if (!MilControls_Asks() || (event->type != SDL_KEYDOWN && event->type != SDL_KEYUP)) return false;
  const int key = MilControls_KeyOf(event);
  if (event->type == SDL_KEYUP) {
    if (key && key == alone) MilMenu_TakeKey(key);
    alone = 0;
    return false; /* the game still has to hear about keys let go of */
  }
  if (event->key.repeat) return true;
  alone = MilControls_IsModifier(key) ? key : 0;
  if (!alone) MilMenu_TakeKey(key);
  return true;
}

int MilOverlay_HandleEvent(const union SDL_Event *event) {
  if (Answer(event) || MilSignIn_HandleEvent(event)) return 1;
  if (MilSecond_HandleEvent(event)) return 1;
  const bool pages = MilMenu_IsOpen() || MilBook_IsOpen(), down = event->type == SDL_KEYDOWN;
  const MilAction action = down ? MilControls_ForKey(MilControls_KeyOf(event), pages) : kMilAction_None;
  if (action == kMilAction_Screenshot || action == kMilAction_HostScreenshot || action == kMilAction_Video)
    return event->key.repeat || MilOverlay_Do(action);
  if (action == kMilAction_Fullscreen) return 0;
  if ((MilBook_IsOpen() && MilBook_HandleEvent(event)) || MilMenu_HandleEvent(event)) return 1;
  if (down && !pages && action == kMilAction_None) {
    /* The keys for the tabs turn the status page as well, where they have no other use. */
    const MilAction turn = MilControls_ForKey(MilControls_KeyOf(event), true);
    return (turn == kMilAction_Previous || turn == kMilAction_Next) && !event->key.repeat &&
           MilRoster_Turn(turn == kMilAction_Next);
  }
  if (!down || action == kMilAction_None || MilControls_IsGame(action) || MilControls_HostCommand(action))
    return 0;
  return event->key.repeat || MilOverlay_Do(action);
}
