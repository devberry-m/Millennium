#include "ui/window_icon.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "sdl_compat.h"
#include "ui/window_icon_pixels.h"

#ifdef __ANDROID__ /* there the app has one, see android/res */
void MilWindowIcon_Set(struct SDL_Window *window) { (void)window; }
const char *MilWindowIcon_LauncherPath(void) { return NULL; }
#else

enum { kSize = 64, kCell = kSize / kCells, kRound = 14, kFine = 4 };

/* How much of a pixel the round corners leave, 0 to 255. */
static uint32_t Cover(int x, int y) {
  const int over_x = x < kRound ? kRound - 1 - x : x - (kSize - kRound);
  const int over_y = y < kRound ? kRound - 1 - y : y - (kSize - kRound);
  if (over_x < 0 || over_y < 0) return 255;
  int inside = 0;
  for (int i = 0; i < kFine * kFine; i++) {
    const int dx = 2 * (over_x * kFine + i % kFine) + 1, dy = 2 * (over_y * kFine + i / kFine) + 1;
    inside += dx * dx + dy * dy <= 4 * kRound * kRound * kFine * kFine;
  }
  return (uint32_t)(inside * 255 / (kFine * kFine));
}

void MilWindowIcon_Set(struct SDL_Window *window) {
  static uint32_t pixels[kSize * kSize];
  if (!window) return;
  for (int y = 0; y < kSize; y++) {
    for (int x = 0; x < kSize; x++) pixels[y * kSize + x] = Cover(x, y) << 24 | kScene[y / kCell][x / kCell];
  }
#if SNESRECOMP_SDL3
  SDL_Surface *icon = SDL_CreateSurfaceFrom(kSize, kSize, SDL_PIXELFORMAT_ARGB8888, pixels, kSize * 4);
#else
  SDL_Surface *icon = SDL_CreateRGBSurfaceWithFormatFrom(pixels, kSize, kSize, 32, kSize * 4, SDL_PIXELFORMAT_ARGB8888);
#endif
  if (!icon) return;
  SDL_SetWindowIcon(window, icon);
#if SNESRECOMP_SDL3
  SDL_DestroySurface(icon);
#else
  SDL_FreeSurface(icon);
#endif
}

const char *MilWindowIcon_LauncherPath(void) {
  static char path[1024];
  const char *base = SDL_GetBasePath();
  snprintf(path, sizeof(path), "%sassets/img/brand_game.tga", base ? base : "");
  return path;
}
#endif
