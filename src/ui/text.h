#pragma once
#include "ui/canvas.h"

/* Shows the game's text in English over the picture. The canvas holds the game
 * picture enlarged by `scale`. */
void MilText_Draw(MilCanvas *c, int scale);
/* Only what is on the frame: names, commands and lists, without the windows in front of them. */
void MilText_DrawFrame(MilCanvas *c, int scale);
