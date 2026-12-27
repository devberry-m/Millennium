#include "patches/tap.h"

#include <string.h>

#include "remaster/page.h"

enum { kUp = 0x0800, kDown = 0x0400, kLeft = 0x0200, kRight = 0x0100 };
enum { kHold = 3, kLeastRest = 3, kLongestRest = 24, kMostFailures = 2, kMostPresses = 60 };

typedef struct Cursor { int buttons, chosen, line, first, last, answer; } Cursor; /* -1 for none */
#define NOWHERE {0, -1, -1, 0, 0, -1}

static Cursor s_seen = NOWHERE;
typedef struct Tap {
  bool on, confirm, last; /* last: the button that is down is the one that confirms */
  MilTap goal;
  Cursor before;          /* the button was pressed */
  uint16_t button;
  int held, rest, failures, presses;
} Tap;
static Tap s_tap;

void MilTap_See(const MilPage *page) {
  s_seen = (Cursor){page->buttons, page->chosen, page->cursor_line, page->cursor_first, page->cursor_last,
                    page->asks ? page->answer : -1};
}

static bool InColumns(const MilTap *t) {
  return t->first < 0 || (t->first <= s_seen.last && t->last >= s_seen.first);
}

bool MilTap_IsChosen(MilTap tap) {
  if (tap.kind == kMilTap_Button) return s_seen.chosen == tap.index;
  if (tap.kind == kMilTap_Answer) return s_seen.answer == tap.index;
  return tap.kind == kMilTap_Row && s_seen.line == tap.index && InColumns(&tap);
}

bool MilTap_Active(void) { return s_tap.on; }

void MilTap_Start(MilTap tap, bool confirm) {
  s_tap.on = tap.kind > kMilTap_Own;
  s_tap.confirm = confirm, s_tap.last = false, s_tap.goal = tap, s_tap.before = s_seen;
  s_tap.held = s_tap.rest = s_tap.failures = s_tap.presses = 0;
}

static bool Moved(void) {
  return s_seen.chosen != s_tap.before.chosen || s_seen.line != s_tap.before.line ||
      s_seen.first != s_tap.before.first || s_seen.buttons != s_tap.before.buttons || s_seen.answer != s_tap.before.answer;
}

/* What brings the cursor closer, or 0 if it is there or cannot get any closer. */
static uint16_t Next(void) {
  const MilTap *t = &s_tap.goal;
  const int at = t->kind == kMilTap_Button ? s_seen.chosen : t->kind == kMilTap_Answer ? s_seen.answer : s_seen.line;
  if (at != t->index) return at < t->index ? kDown : kUp;
  if (t->kind != kMilTap_Row || InColumns(t) || s_tap.failures) return 0;
  return t->first > s_seen.last ? kRight : kLeft;
}

static uint16_t Press(uint16_t button, bool last) {
  s_tap.button = button, s_tap.last = last, s_tap.before = s_seen;
  s_tap.held = 1, s_tap.rest = 0;
  s_tap.on = ++s_tap.presses < kMostPresses;
  return button;
}

uint16_t MilTap_Buttons(uint16_t pressed) {
  if (!s_tap.on) return pressed;
  if (pressed) return s_tap.on = false, pressed;
  if (s_tap.held && s_tap.held < kHold) return s_tap.held++, s_tap.button;
  if (s_tap.held && s_tap.last) return s_tap.on = false, 0;
  if (s_tap.held) {
    if (++s_tap.rest < kLeastRest || (!Moved() && s_tap.rest < kLongestRest)) return 0;
    s_tap.failures = Moved() ? 0 : s_tap.failures + 1;
  }
  if (s_tap.goal.kind == kMilTap_Press) {
    /* In the middle of a step the game does not open its menu: that is tried again. */
    const bool again = s_tap.goal.index == kMilPress_A;
    if (s_tap.presses && (Moved() || s_tap.failures > kMostFailures)) return s_tap.on = false, 0;
    return Press((uint16_t)s_tap.goal.index, !again);
  }
  /* The menu has gone, or the cursor does not go there. */
  const bool there = s_tap.goal.kind == kMilTap_Button ? s_tap.goal.index < s_seen.buttons && s_seen.chosen >= 0
      : s_tap.goal.kind == kMilTap_Answer ? s_seen.answer >= 0 : s_seen.line >= 0;
  const uint16_t next = there ? Next() : 0;
  if (!there || (next && s_tap.failures >= kMostFailures)) return s_tap.on = false, 0;
  if (next) return Press(next, false);
  if (s_tap.confirm) return Press(kMilPress_A, true);
  return s_tap.on = false, 0;
}

void MilTap_Forget(void) {
  s_seen = (Cursor)NOWHERE;
  memset(&s_tap, 0, sizeof(s_tap));
}

static struct { Cursor seen; Tap tap; } s_kept;
void MilTap_SaveRollback(void) { s_kept.seen = s_seen, s_kept.tap = s_tap; }
void MilTap_LoadRollback(void) { s_seen = s_kept.seen, s_tap = s_kept.tap; }
