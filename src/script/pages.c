#include "script/pages.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/menufont.h"

enum { kWidth = 190, kLines = 4 }; /* what src/ui/text.c gets into the box in its usual letters */

typedef struct Text {
  size_t length;
  char text[kMilPageText];
} Text;

static void Add(Text *t, const char *text, size_t length) {
  if (t->length + length >= sizeof(t->text)) length = sizeof(t->text) - 1 - t->length;
  memcpy(t->text + t->length, text, length);
  t->length += length;
  t->text[t->length] = 0;
}

/* How wide it is, with likely words for what the game inserts. */
static int Width(const char *text, size_t length) {
  static const struct { const char *name, *sample; } kSamples[] = {
    {"hero", "Takahiro"}, {"heroine", "Takahiro"}, {"beth", "Takahiro"}, {"gimmel", "Takahiro"}, {"daleth", "Takahiro"},
    {"zayin", "Takahiro"}, {"leader", "Takahiro"}, {"who", "Hinokagutsuchi"}, {"demon", "Hinokagutsuchi"},
    {"demon2", "Hinokagutsuchi"}, {"race", "Divine Beast"}, {"race2", "Divine Beast"}, {"item", "Masakado's Armor"},
    {"skill", "Mediarahan"}, {"stat", "Strength"}, {"terminal", "Kongou Shinkai"}, {"number", "10000"},
    {"number2", "12"}, {"coins", "10000"}};
  int width = 0;
  for (size_t i = 0; i < length; i++) {
    const char *close = text[i] == '{' ? memchr(text + i, '}', length - i) : NULL;
    if (!close) {
      width += MilMenuFont_Glyph((unsigned char)text[i])->width + kMenuFontGap;
      continue;
    }
    const size_t size = (size_t)(close - text) - i - 1;
    for (size_t k = 0; k < sizeof(kSamples) / sizeof(kSamples[0]); k++)
      if (strlen(kSamples[k].name) == size && !memcmp(kSamples[k].name, text + i + 1, size))
        width += Width(kSamples[k].sample, strlen(kSamples[k].sample));
    i = (size_t)(close - text);
  }
  return width;
}

/* The end of the first line: src/ui/text.c breaks it at the same place. */
static const char *LineEnd(const char *text) {
  const char *fits = NULL;
  for (const char *s = text;; s++) {
    if (*s && *s != ' ' && *s != '\n') continue;
    if (fits && Width(text, (size_t)(s - text)) > kWidth) return fits;
    if (*s != ' ') return s;
    fits = s;
  }
}

bool MilPages_Fits(const char *text) {
  const char *end = LineEnd(text);
  for (int lines = 1; *end; lines++) {
    if (lines == kLines) return false;
    end = LineEnd(end + 1);
  }
  return true;
}

int MilPages_SpeakerLength(const char *text) {
  enum { kLongest = 24 };
  const int length = (int)strcspn(text, ":.!?\n\"");
  return length && length <= kLongest && text[length] == ':' && (text[length + 1] == ' ' || text[length + 1] == '\n')
      ? length : 0;
}

void MilPages_Reflow(const char *text, char *out, size_t size) {
  static const char kUnit[] = "Macca";
  enum { kSign = 1 };
  size_t n = 0;
  for (const char *s = text; *s && n + sizeof(kUnit) + 1 < size; s++) {
    if (*s == kSign) {
      const size_t number = !strncmp(s + 1, "{number}", 8) ? 8 : strspn(s + 1, "0123456789,");
      if (number && number + sizeof(kUnit) < size - n) {
        memcpy(out + n, s + 1, number);
        n += number;
        out[n++] = ' ';
        s += number;
      }
      memcpy(out + n, kUnit, sizeof(kUnit) - 1);
      n += sizeof(kUnit) - 1;
      continue;
    }
    if (*s != ' ' && *s != '\n') {
      if (*s == '.' && n && out[n - 1] == ':') out[n++] = ' '; /* so that it is known for a speaker's name */
      out[n++] = *s;
      continue;
    }
    /* A run of blanks, with or without the end of a line. */
    const char *next = s;
    bool ends = false;
    for (; *next == ' ' || *next == '\n'; next++) ends |= *next == '\n';
    const bool divided = ends && n > 1 && out[n - 1] == '-' && out[n - 2] != '-' && out[n - 2] != ' ';
    const bool says = ends && n && (out[n - 1] == ':' || *next == '>');
    if (n && *next && !divided) out[n++] = says ? '\n' : ' ';
    s = next - 1;
  }
  out[n] = 0;
}

/* Where to divide a text that is too long for the box: after a sentence, or else after a part of one, if either fills a
 * good part of the page. No few words are left over for the next one. */
static const char *PageEnd(const char *text) {
  enum { kFew = 24 };
  const char *end = LineEnd(text), *sentence = NULL, *part = NULL, *middle = NULL;
  for (int lines = 1; *end && lines < kLines; lines++) end = LineEnd(end + 1);
  const size_t length = strlen(text), page = (size_t)(end - text);
  for (const char *s = text + 1; s <= end; s++) {
    if (*s != ' ' && *s != '\n') continue;
    if (strchr(".!?\"", s[-1])) sentence = s;
    if (strchr(",;:-", s[-1])) part = s;
    if ((size_t)(s - text) <= length / 2 || !middle) middle = s;
  }
  if (sentence && (size_t)(sentence - text) * 2 > page) return sentence;
  if (part && (size_t)(part - text) * 2 > page) return part;
  return length - page < kFew && middle ? middle : end;
}

static void Divide(Text *out, const char *text) {
  while (!MilPages_Fits(text)) {
    const char *end = PageEnd(text);
    if (!*end) break; /* a word longer than the box */
    Add(out, text, (size_t)(end - text));
    Add(out, "\f", 1);
    text = end + 1;
  }
  Add(out, text, strlen(text));
}

char *MilPages_Set(char *const *text, int count) {
  Text all = {0}, speech = {0};
  char next[kMilPageText];
  for (int i = 0; i < count; i++) {
    MilPages_Reflow(text[i], next, sizeof(next));
    if (!*next) continue;
    if (speech.length && MilPages_SpeakerLength(next)) {
      Divide(&all, speech.text);
      Add(&all, "\f", 1);
      speech = (Text){0};
    }
    if (speech.length) Add(&speech, *next == '>' ? "\n" : " ", 1);
    Add(&speech, next, strlen(next));
  }
  Divide(&all, speech.text);
  char *copy = malloc(all.length + 1);
  return copy ? memcpy(copy, all.text, all.length + 1) : NULL;
}
