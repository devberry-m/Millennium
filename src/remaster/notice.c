#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "remaster/ui.h"
#include "snes_osd.h"
#include "ui/speed.h"

/* Short notices at the top of the picture. */

enum { kNoticeFrames = 240, kFade = 20 };

static struct { char text[96]; uint32_t color; int start; bool on; } s_notice;

void MilUi_Notify(const char *text, uint32_t color) {
  if (!MilConfig_IsWide()) snes_osd_push(text, kNoticeFrames * 1000 / 60); /* the framework's own line */
  snprintf(s_notice.text, sizeof(s_notice.text), "%s", text);
  s_notice.color = color, s_notice.start = snes_frame_counter, s_notice.on = true;
}

void MilUi_ForgetNotices(void) { s_notice.on = false; }

void MilUi_NotifyWhile(const char *text, uint32_t color) {
  const bool same = !strcmp(s_notice.text, text);
  if (s_notice.on && !same) return;
  const int start = s_notice.start;
  const bool on = s_notice.on;
  MilUi_Notify(text, color);
  if (on) s_notice.start = snes_frame_counter - start > kFade ? snes_frame_counter - kFade : start;
}

/* For as long as the game runs faster. */
static void SpeedSign(MilPaint *p) {
  const float fade = p->fade, middle = p->width * 0.72f; /* between the enemies and the map */
  const char *sign = MilSpeed_Sign();
  if (!sign) return;
  const float half = MilPaint_TextWidth(p, kMilFace_Strong, 27, sign) / 2 + 18;
  p->fade = 1;
  MilUi_Box(p, kMilBox_Tag, middle - half, 5, 2 * half, 38, MilTheme_Gold());
  MilPaint_Text(p, kMilFace_Strong, 27, middle, 8, kMilAlign_Center, MilTheme_Text(), sign);
  p->fade = fade;
}

void MilUi_Notices(MilFrame *f) {
  MilPaint *p = &f->paint;
  SpeedSign(p);
  MilUi_WatchAlignment(f);
  const int age = snes_frame_counter - s_notice.start;
  if (age < 0 || age > kNoticeFrames) s_notice.on = false;
  if (!s_notice.on) return;
  const float fade = p->fade, shown = fminf(1, fminf((float)(age + 1) / kFade, (float)(kNoticeFrames - age) / kFade));
  p->fade = fade * shown;
  const float w = MilPaint_TextWidth(p, kMilFace_Strong, 32, s_notice.text) + 96, x = (p->width - w) / 2;
  const float y = f->margin + 96 - 18 * (1 - shown);
  MilUi_Box(p, kMilBox_Window, x, y, w, 58, s_notice.color);
  MilIcon_Draw(p, kMilIcon_Bead, x + 34, y + 29, 33, s_notice.color);
  MilPaint_Text(p, kMilFace_Strong, 32, x + 64, y + 9, kMilAlign_Left, MilTheme_Text(), s_notice.text);
  p->fade = fade;
}
