#include "ui/second_window.h"

#include "config/runtime_config.h"
#include "remaster/lower.h"
#include "desktop/sdl_compat.h"
#include "ui/window_icon.h"

static SDL_Window *s_main;

/* The window follows the setting. */
bool MilSecond_IsThere(void) { return true; }
bool MilSecond_ShowsButtons(void) { return false; }

void MilSecond_Attach(struct SDL_Window *window) { s_main = window; }

/* The host asks first whether there is to be a window, and then for the picture in its size. */
int MilSecond_View(const uint8_t *field, int width, int height, unsigned index, int drawable_width,
                      int drawable_height, SnesSecondaryView *out) {
  enum { kWidth = 827, kHeight = 720, kClosed = 30 };
  static int unseen;
  (void)field, (void)width, (void)height;
  if (index) return 0;
  if (!MilConfig_IsWide() || !g_mil_config.second_screen) return unseen = 0;
  if (drawable_width <= 0 || drawable_height <= 0) {
    /* It stops at the first question once the player has closed the window. */
    if (++unseen > kClosed) {
      g_mil_config.second_screen = 0;
      MilConfig_Save();
      return unseen = 0;
    }
    out->title = "Millennium: second screen", out->initial_width = kWidth, out->initial_height = kHeight;
    return 1;
  }
  unseen = 0;
  const uint32_t *pixels = MilLower_Picture(drawable_width, drawable_height);
  if (!pixels) return 0;
  const SnesViewRect all = {0, 0, drawable_width, drawable_height};
  out->view = (SnesSurfaceView){{pixels, (size_t)drawable_width * sizeof(*pixels), drawable_width, drawable_height},
                                all, all};
  return 1;
}

bool MilSecond_HandleEvent(const union SDL_Event *event) {
#if SNESRECOMP_SDL3
  /* With two windows SDL no longer takes the end of one for the end of the program. */
  if (event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && s_main && event->window.windowID == SDL_GetWindowID(s_main)) {
    SDL_Event quit = {.type = SDL_QUIT};
    SDL_PushEvent(&quit);
    return true;
  }
  if (event->type == SDL_EVENT_WINDOW_SHOWN && s_main && event->window.windowID != SDL_GetWindowID(s_main))
    MilWindowIcon_Set(SDL_GetWindowFromID(event->window.windowID));
#endif
  if (event->type != SDL_MOUSEBUTTONDOWN && event->type != SDL_MOUSEBUTTONUP) return false;
  SDL_Window *window = SDL_GetWindowFromID(event->button.windowID);
  int w = 0, h = 0;
  if (!s_main || !window || window == s_main) return false;
  SDL_GetWindowSize(window, &w, &h);
  if (event->type == SDL_MOUSEBUTTONDOWN && event->button.button == SDL_BUTTON_LEFT && w > 0 && h > 0)
    MilLower_Tap((float)event->button.x / (float)w, (float)event->button.y / (float)h);
  return true;
}
