#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "frame_views.h"

/* The second screen as a window beside the usual one (second_window.c), or the lower one of an Android handheld
 * (android.c): hooks for the host. */
struct SDL_Window;
union SDL_Event;

void MilSecond_Attach(struct SDL_Window *window);
int MilSecond_View(const uint8_t *field, int width, int height, unsigned index, int drawable_width,
                      int drawable_height, SnesSecondaryView *out);
/* Whether there is anything to draw it on. */
bool MilSecond_IsThere(void);
/* Whether there are buttons on the screen that say what they do. */
bool MilSecond_ShowsButtons(void);
bool MilSecond_HandleEvent(const union SDL_Event *event);
