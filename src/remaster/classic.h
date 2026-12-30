#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "remaster/original.h"
#include "ui/canvas.h"

struct SnesDesktopPresentSurface;

/* The windows, lettering and cards of 1994 on a wide window. Either the frame of that picture is made wider, with the
 * scene in its middle, or the scene is as wide as the window and the rest lies over it. Nothing is stretched. */

/* `whole` is the original picture enlarged, with all that this port adds to it. It is shown as it is on pages of their
 * own. False when the ordinary picture has to do. `corner` is where a small map has room. */
bool MilClassic_Present(const uint32_t *field, const MilCanvas *whole, int drawable_width, int drawable_height,
                        MilCorner *corner, struct SnesDesktopPresentSurface *out);
void MilClassic_Reset(void);
void MilClassic_Forget(void);
/* Whether the last picture shown was one of these, which fill the window by themselves. */
bool MilClassic_FillsWindow(void);
