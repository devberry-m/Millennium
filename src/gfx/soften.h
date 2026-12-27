/* Limits how fast what is shown may change color, for "Less flashing". */
#ifndef MIL_GFX_SOFTEN_H
#define MIL_GFX_SOFTEN_H

#include <stdint.h>

/* Each picture is compared with the one shown before it in the same place. */
typedef enum {
  kMilSoften_Game, /* the original picture */
  kMilSoften_View, /* the part of it that the wide screen enlarges */
  kMilSoften_Wide, /* the finished wide screen */
  kMilSoften_Count,
} MilSoften;

/* Softens `pixels` in place; rows are `pitch` pixels apart. Does nothing while the setting is off. */
void MilSoften_Apply(MilSoften place, uint32_t *pixels, int width, int height, int pitch);
void MilSoften_Forget(void);

#endif
