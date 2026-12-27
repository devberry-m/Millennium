#pragma once
#include "remaster/paint.h"
#include "ui/settings_menu.h"

/* The settings menu and the page with the presets, which take up the whole window in both layouts. */

/* Room for a small picture of the game in the settings, in units of the page. */
enum { kMilPreviewWidth = 820, kMilPreviewHeight = 461 };
typedef struct MilPreview {
  const uint32_t *pixels; /* NULL for none */
  int width, height;
} MilPreview;

/* Begins a page on a canvas of that many pixels. The page is wide enough for its parts in any window. */
bool MilUi_BeginOptions(MilPaint *p, int pixel_width, int pixel_height);
void MilUi_Options(MilPaint *p, const MilPreview *preview);
/* What is at a place of the page drawn last, as parts of its width and height. */
bool MilUi_OptionsAt(float x, float y, MilMenuTarget *out);

/* The picture on the card of a preset, drawn here from nothing. */
enum { kMilCardWidth = 196, kMilCardHeight = 110 };
const uint32_t *MilUi_CardPicture(MilPreset preset);
