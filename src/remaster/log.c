#include "remaster/log.h"

#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "ui/cells.h"
#include "ui/script.h"

enum { kLines = 240, kLength = 512 };

static char s_lines[kLines][kLength];
static char s_before[sizeof(((MilPage *)0)->message)];
static int s_count, s_next, s_language = -1;

void MilLog_Forget(bool clear_all) {
  s_before[0] = 0;
  s_language = -1;
  if (clear_all) s_count = s_next = 0;
}

int MilLog_Count(void) { return s_count; }

const char *MilLog_Line(int index) {
  return index < 0 || index >= s_count ? "" : s_lines[(s_next - 1 - index + 2 * kLines) % kLines];
}

static void Add(const char *text, size_t length) {
  enum { kBlank = kMilLetters, kPointer = kMilLetters + 0xA5 }; /* the same two as characters of the game */
  while (length && (*text == ' ' || *text == '>')) text++, length--;
  while (length >= kMilCell_Bytes && (MilCell_At(text) == kBlank || MilCell_At(text) == kPointer))
    text += kMilCell_Bytes, length -= kMilCell_Bytes;
  if (!length) return;
  if (length >= kLength)
    for (length = kLength - 1; length && ((unsigned char)text[length] & 0xC0) == 0x80;) length--;
  snprintf(s_lines[s_next], kLength, "%.*s", (int)length, text);
  s_next = (s_next + 1) % kLines;
  if (s_count < kLines) s_count++;
}

/* The box keeps what stood in it while more comes in below, so only what it did not hold the last time counts. */
void MilLog_Note(const MilPage *page) {
  const int language = (int)MilScript_Version() << 1 | (g_mil_config.english != 0);
  const bool switched = s_language >= 0 && s_language != language;
  s_language = language;
  if (!page->box || !page->known || !*page->message || page->window) {
    *s_before = 0;
    return;
  }
  const char *text = page->message;
  const size_t old = strlen(s_before);
  if (switched && old) { /* the same once more, in other words */
    if (page->shown >= (int)strlen(text)) memcpy(s_before, page->message, sizeof(s_before));
    return;
  }
  if (!strcmp(text, s_before) || page->shown < (int)strlen(text)) return;
  if (old && !strncmp(text, s_before, old) && text[old]) text += old + (text[old] == ' ' || text[old] == '\n');
  char line[sizeof(s_before)];
  snprintf(line, sizeof(line), "%s", text);
  for (char *c = line; *c; c++) if (*c == '\n') *c = ' ';
  Add(line, strlen(line));
  memcpy(s_before, page->message, sizeof(s_before));
}
