#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "patches/game_state.h"

/* The area map and the equipment preview over the original 4:3 picture. The wide screen has places of its own for them. */

/* Whether MilOriginal_Draw needs the layers of the picture, which MilLayers_Want asks for. */
bool MilOriginal_NeedsLayers(void);
/* A square for the small map, in pixels; without one it goes where the 4:3 picture has room. */
typedef struct MilCorner { int left, top, side; } MilCorner;
void MilOriginal_Draw(uint32_t *pixels, int width, int height, const MilGameState *state, const MilCorner *corner);
/* Opens or closes the large map. False if there is none to open. */
bool MilOriginal_ToggleMap(void);
