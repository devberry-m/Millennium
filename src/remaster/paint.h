#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Drawing for the remaster layout: shapes in coarse dots, the lettering of the game's own menus and the
 * enlarged game picture on a canvas of the window's own size. Places and sizes are in units of a 1080th of the
 * canvas height, so a layout looks the same in every window. Colours are ARGB. */

typedef enum MilFace { kMilFace_Text, kMilFace_Strong, kMilFaceCount } MilFace;
typedef enum MilAlign { kMilAlign_Left, kMilAlign_Center, kMilAlign_Right } MilAlign;
typedef struct MilPoint { float x, y; } MilPoint;

typedef struct MilPaint {
  uint32_t *pixels;
  int pixel_width, pixel_height;
  float scale;          /* pixels per unit */
  float width, height;  /* in units */
  float fade;           /* 0 to 1; everything but the game picture is drawn this strongly */
  bool smooth;          /* shapes with soft edges instead of dots, for very small pictures */
} MilPaint;

/* False if the canvas cannot be had. */
bool MilPaint_Begin(MilPaint *p, int pixel_width, int pixel_height);
/* The same over a picture that is there already. */
void MilPaint_On(MilPaint *p, uint32_t *pixels, int pixel_width, int pixel_height);
/* Parts of a text that have a color of their own, until the next call. The pointers are into that very text. */
typedef struct MilTint { const char *from, *to; uint32_t color; } MilTint;
void MilPaint_Tint(const MilTint *tints, int count);
/* Letters that are larger and hard to mistake for each other, in place of the usual ones. */
void MilPaint_UseReadable(bool readable);
/* `count` dots of a frame, in units: a whole number of pixels. */
float MilPaint_Dot(const MilPaint *p, float count);

void MilPaint_Fill(MilPaint *p, float x, float y, float w, float h, uint32_t argb);
/* The same as the ground of a page: it goes dark with the game instead of showing what was there before. */
void MilPaint_Ground(MilPaint *p, float x, float y, float w, float h, uint32_t argb);
/* Any shape without holes, given by its corners. */
void MilPaint_Shape(MilPaint *p, const MilPoint *corners, int count, uint32_t argb);
void MilPaint_Disc(MilPaint *p, float x, float y, float radius, uint32_t argb);
/* A small disc for a mark that is there many times: the same everywhere. */
void MilPaint_Spot(MilPaint *p, float x, float y, float radius, uint32_t argb);
void MilPaint_Ring(MilPaint *p, float x, float y, float radius, float thickness, uint32_t argb);

/* One line of UTF-8 text with the top of its line at y. Returns its width. */
float MilPaint_Text(MilPaint *p, MilFace face, float size, float x, float y, MilAlign align, uint32_t argb,
                       const char *text);
float MilPaint_TextWidth(MilPaint *p, MilFace face, float size, const char *text);
/* The same, made smaller when it is wider than `most`. */
float MilPaint_TextFit(MilPaint *p, MilFace face, float size, float x, float y, float most, MilAlign align,
                          uint32_t argb, const char *text);
/* Text broken into lines no wider than `w`; also at '\n'. Only the first `shown` bytes are
 * drawn (-1: all), without moving the rest. Returns the height of all lines; p->pixels may
 * be left alone with `draw` false, to measure. */
float MilPaint_Paragraph(MilPaint *p, MilFace face, float size, float x, float y, float w, uint32_t argb,
                            const char *text, int shown, bool draw);

/* Enlarges a part of a picture with sharp, evenly wide pixels. The target is in units. */
void MilPaint_Picture(MilPaint *p, const uint32_t *source, int stride, int sx, int sy, int sw, int sh, float x,
                         float y, float w, float h);
/* The same with alpha, for pictures of any size over what is there. */
void MilPaint_Sprite(MilPaint *p, const uint32_t *source, int stride, int sw, int sh, float x, float y, float w,
                        float h, float strength);
/* The same for a part of a picture of one color per pixel or none, with pixels as even as MilPaint_Picture's. */
void MilPaint_Cutout(MilPaint *p, const uint32_t *source, int stride, int sx, int sy, int sw, int sh, float x,
                        float y, float w, float h, float strength);
/* Averages a picture down, or repeats its pixels, to fill `tw` by `th` pixels of `out`. */
void MilPaint_Resize(const uint32_t *source, int stride, int sw, int sh, uint32_t *out, int tw, int th);
