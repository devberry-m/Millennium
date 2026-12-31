#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/describe.h"
#include "game/gear.h"
#include "remaster/ui.h"
#include "ui/script.h"

/* Below the description of a weapon or a piece of armor: what it would do for each of the two people. */

enum { kRecords = 0x1000, kRecordSize = 0x60, kPersonAt = 4, kNames = 0x0310, kNameLength = 8 };

static struct {
  int item;
  uint8_t records[kMilPeople * kRecordSize];
  struct { MilWear wear; int count; MilGearChange change[kMilGearChanges]; } person[kMilPeople];
} s_last = {.item = -1};

/* The game's own code works it out, so only when something is different. */
static void Update(int item) {
  if (s_last.item == item && !memcmp(s_last.records, g_ram + kRecords, sizeof(s_last.records))) return;
  s_last.item = item;
  memcpy(s_last.records, g_ram + kRecords, sizeof(s_last.records));
  for (int i = 0; i < kMilPeople; i++)
    s_last.person[i].wear = MilGear_Try(i, item, s_last.person[i].change, &s_last.person[i].count);
}

static void Figures(const MilGearChange *c, char *out, size_t size) {
  snprintf(out, size, "%d > %d (%+d)", c->now, c->then, c->then - c->now);
}

/* Two changes stand side by side if each of them fits into half of the line. */
static int Across(MilPaint *p, const MilGearChange *change, int count, float size, float most) {
  char figures[48];
  for (int i = 0; i < count; i++) {
    Figures(&change[i], figures, sizeof(figures));
    if (MilPaint_TextWidth(p, kMilFace_Text, size, change[i].name) + 10 +
        MilPaint_TextWidth(p, kMilFace_Strong, size, figures) > most) return 1;
  }
  return 2;
}

float MilUi_Wear(MilPaint *p, int item, float x, float y, float w, bool paint) {
  enum { kHeading = 26, kSize = 24, kRow = 32, kGap = 28 };
  if (!g_mil_config.stat_preview || item < 0 || item >= kMilFirstUsable) return 0;
  Update(item);
  const float top = y;
  for (int i = 0; i < kMilPeople; i++) {
    const MilWear wear = s_last.person[i].wear;
    const int count = s_last.person[i].count;
    if (wear == kMilWear_Nothing) continue;
    y += 12;
    if (paint) {
      char name[64], note[64] = "";
      MilScript_ShownName(&g_ram[kNames + kNameLength * (g_ram[kRecords + i * kRecordSize + kPersonAt] & 15)], name, sizeof(name));
      const char *lacks = MilGear_Lacks(i, item);
      if (wear == kMilWear_Cannot) snprintf(note, sizeof(note), "cannot use this");
      else if (wear == kMilWear_Worn) snprintf(note, sizeof(note), "is using this");
      else if (!count && lacks) snprintf(note, sizeof(note), "needs %s", lacks);
      else if (!count) snprintf(note, sizeof(note), "no change");
      MilPaint_Text(p, kMilFace_Strong, kHeading, x, y, kMilAlign_Left, wear == kMilWear_Can ? MilTheme_Text() : MilTheme_Dim(), name);
      MilPaint_Text(p, kMilFace_Text, kSize, x + w, y + 1, kMilAlign_Right, MilTheme_Dim(), note);
    }
    y += kRow + 2;
    if (wear != kMilWear_Can) continue;
    if (paint) {
      const int worn = MilGear_Worn(i, item);
      const char *what = worn < 0 ? "Nothing" : MilScript_Shown(kMilThing_Item, worn);
      const float used = MilPaint_Text(p, kMilFace_Text, kSize, x, y, kMilAlign_Left, MilTheme_Dim(), "Currently equipped") + 12;
      MilPaint_TextFit(p, kMilFace_Text, kSize, x + used, y, w - used, kMilAlign_Left, MilTheme_Text(), what ? what : "?");
    }
    y += kRow;
    const int across = Across(p, s_last.person[i].change, count, kSize, (w - kGap) / 2);
    const float column = across > 1 ? (w - kGap) / 2 : w;
    for (int n = 0; n < count && paint; n++) {
      const MilGearChange *c = &s_last.person[i].change[n];
      const float left = x + (float)(n % across) * (column + kGap), at = y + (float)(n / across) * kRow;
      char figures[48];
      Figures(c, figures, sizeof(figures));
      MilPaint_Text(p, kMilFace_Text, kSize, left, at, kMilAlign_Left, MilTheme_Dim(), c->name);
      MilPaint_Text(p, kMilFace_Strong, kSize, left + column, at, kMilAlign_Right,
                    c->then > c->now ? MilTheme_Good() : MilTheme_Bad(), figures);
    }
    y += (float)((count + across - 1) / across) * kRow;
  }
  return y - top;
}
