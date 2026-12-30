#include "ui/box.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/describe.h"
#include "gfx/layers.h"
#include "patches/game_state.h"
#include "patches/messages.h"
#include "script/pages.h"
#include "ui/script.h"

static bool IsFigure(char c) { return c >= '0' && c <= '9'; }

/* ---- Pages, which only other translations need ---- */

enum { kStale = 8, kDirections = 0x0F00 }; /* frames after which a text counts as gone; D-pad bits do not turn pages */
static struct {
  int seen, self_since, self_seen;
  uint16_t before;
  bool more, held_back;
} s_box, s_box_saved;

void MilBox_Forget(void) { memset(&s_box, 0, sizeof(s_box)); }
void MilBox_SaveRollback(void) { s_box_saved = s_box; }
void MilBox_LoadRollback(void) { s_box = s_box_saved; }

bool MilBox_HasMore(void) {
  return s_box.more && snes_frame_counter >= s_box.seen && snes_frame_counter - s_box.seen <= kStale;
}

uint16_t MilBox_Buttons(uint16_t pressed) {
  const uint16_t actions = pressed & (uint16_t)~kDirections;
  const uint16_t fresh = actions & (uint16_t)~s_box.before;
  const bool more = MilBox_HasMore();
  s_box.before = actions;
  if (!actions) s_box.held_back = false;
  if (more && fresh) MilMessages_TurnPage(), s_box.held_back = true, s_box.more = false;
  return more || s_box.held_back ? 0 : pressed;
}

/* In a scene that goes on by itself nobody asks for a button, so the pages turn themselves. */
static void TurnBySelf(void) {
  enum { kStands = 42 }; /* frames; such a scene leaves a text for 128, and no text of theirs has more than 3 pages */
  const MilWait wait = MilGameState_Wait();
  const int now = snes_frame_counter;
  const bool by_self = s_box.more && (wait == kMilWait_Typing || wait == kMilWait_Other);
  if (!by_self || now - s_box.self_seen > kStale || now < s_box.self_seen) s_box.self_since = now;
  s_box.self_seen = now;
  if (by_self && now - s_box.self_since >= kStands) MilMessages_TurnPage(), s_box.self_since = now;
}

/* What parts a text from the one before it: a new page if the two do not fit the box together. */
static char Parting(const char *before, const char *text, bool same_line) {
  static char both[2 * kMilMaxEnglish];
  const char parting = same_line ? ' ' : '\n', *page = strrchr(before, '\f');
  if (MilScript_Now() == kMilScript_Own || !*before) return parting;
  page = page ? page + 1 : before;
  snprintf(both, sizeof(both), "%s%c%.*s", page, parting, (int)strcspn(text, "\f"), text);
  return MilPages_Fits(both) ? parting : '\f';
}

/* Leaves only the page that is on, and the part of it that has been typed. One that is `leaving` is not turned any more. */
static void TakePage(char *whole, int *shown, bool leaving) {
  const size_t length = strlen(whole);
  const bool typed = *shown >= (int)length;
  char *page = whole, *end;
  if (!g_mil_config.english) { /* then it is only spoken */
    for (char *s = whole; *s; s++) *s = *s == '\f' ? ' ' : *s;
    return;
  }
  for (int left = MilMessages_Page(); left && (end = strchr(page, '\f')) != NULL; left--) page = end + 1;
  if ((end = strchr(page, '\f')) != NULL) *end = 0;
  if (!leaving) {
    s_box.more = end && typed;
    s_box.seen = snes_frame_counter;
    TurnBySelf();
  }
  const int size = (int)strlen(page), before = (int)(page - whole);
  *shown = *shown < before ? 0 : *shown - before > size ? size : *shown - before;
  memmove(whole, page, (size_t)size + 1);
}

/* ---- What the box holds ---- */

/* A page of facts about an item or a skill. */
static bool IsPage(const MilSaying *saying, int count, char *whole, size_t size) {
  int numbers[8];
  for (int i = 0; i < count && i < 8; i++) numbers[i] = saying[i].number;
  return MilDescribe_Page(numbers, count < 8 ? count : 8, whole, size);
}

static bool Say(const MilSaying *saying, int count, bool leaving, char *whole, size_t size, int *shown) {
  size_t n = 0;
  if (IsPage(saying, count, whole, size)) {
    *shown = (int)strlen(whole);
    return true;
  }
  *shown = 0;
  *whole = 0;
  for (int i = 0; i < count; i++) {
    MilSaying all = saying[i];
    int length;
    all.shown = 0xFFFF;
    if (n && n + 1 < size) {
      static char text[kMilMaxEnglish];
      if (!MilScript_Say(&all, text, sizeof(text), NULL)) return false;
      if (!*text) continue;
      whole[n] = Parting(whole, text, saying[i].same_line);
      whole[++n] = 0;
    }
    if (!MilScript_Say(&saying[i], whole + n, size - n, &length)) return false;
    const int typed = (int)strlen(whole + n);
    if (typed || i + 1 < count) *shown = (int)n + typed;
    MilScript_Say(&all, whole + n, size - n, NULL);
    /* The game puts some numbers together from two messages. */
    if (saying[i].same_line && n > 1 && IsFigure(whole[n - 2]) && IsFigure(whole[n])) {
      memmove(whole + n - 1, whole + n, strlen(whole + n) + 1);
      n--;
      if (*shown > (int)n) --*shown;
    }
    n += strlen(whole + n);
  }
  TakePage(whole, shown, leaving);
  return n != 0;
}

bool MilBox_Text(char *whole, size_t size, int *shown) {
  const MilSaying *saying;
  const int count = MilMessages_Now(&saying);
  return Say(saying, count, false, whole, size, shown);
}

bool MilBox_Leaving(char *whole, size_t size, int *shown, int *gone) {
  const MilSaying *saying;
  const int count = MilMessages_Leaving(&saying, gone);
  return count && Say(saying, count, true, whole, size, shown);
}

bool MilBox_Original(char *whole, size_t size, int *shown) {
  const MilSaying *saying;
  const int count = MilMessages_Now(&saying);
  size_t n = 0;
  int pen = 0;
  *shown = 0;
  if (IsPage(saying, count, whole, size)) return false; /* the game puts its words at places of their own */
  *whole = 0;
  for (int i = 0; i < count; i++) {
    int typed;
    if (n && !saying[i].same_line && whole[n - 1] != '\n' && n + 1 < size) whole[n++] = '\n', whole[n] = 0, pen = 0;
    if (!MilScript_Original(&saying[i], &pen, whole + n, size - n, &typed)) return false;
    if (typed || i + 1 < count) *shown = (int)n + typed;
    n += strlen(whole + n);
  }
  return n != 0;
}

bool MilBox_Find(const MilTextLayer *l, int height, int *left, int *top, int *right, int *bottom) {
  int columns = 0;
  enum { kLetterDepth = 2 }; /* bits for each pixel; the map outdoors has 4, and tiles with the same numbers */
  *left = *right = 0, *top = *bottom = -1;
  if (!l->shown || l->depth != kLetterDepth) return false;
  for (int row = 0; row < MilTextLayer_Rows(l); row++)
    for (int x = 0; x < 32; x++) {
      const int tile = (MilTextLayer_Cell(l, row, x) & 0x3FF) - kBoxTile;
      if (tile < 0 || tile >= kBoxColumns * kBoxRows) continue;
      const int y = MilTextLayer_RowTop(l, row, height);
      if (y < 0) break;
      /* One line of the box is as long as its tiles go on in order. */
      if (!columns)
        while (x + columns < 32 && (MilTextLayer_Cell(l, row, x + columns) & 0x3FF) - kBoxTile == tile + columns) columns++;
      if (*top < 0) *left = (x - tile % columns) * 8 - l->scroll_x, *top = y - tile / columns * 8;
      *bottom = y + 8;
      break;
    }
  if (*top < 0) return false;
  if (*left < 0) *left += l->wide ? 512 : 256; /* the background goes round */
  *right = *left + columns * 8;
  /* While the box is being written its tiles can be there in part, which says nothing of where it is. */
  return *bottom > *top && *left >= 0 && *right <= kMilFieldWidth;
}
