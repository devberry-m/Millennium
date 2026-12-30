#include "ui/app_files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void MilAppFiles_Path(char *out, size_t size, const char *folder, const char *title, const char *ending) {
  char name[96];
  size_t n = 0;
  for (const char *c = title ? title : ""; *c && n + 1 < sizeof(name); c++) {
    const char low = *c >= 'A' && *c <= 'Z' ? (char)(*c - 'A' + 'a') : *c;
    if ((low >= 'a' && low <= 'z') || (low >= '0' && low <= '9')) name[n++] = low;
    else if (n && name[n - 1] != '-') name[n++] = '-';
  }
  while (n && name[n - 1] == '-') n--;
  name[n] = 0;
  snprintf(out, size, "%s/chosen/%s%s", folder, n ? name : "file", ending);
}

static bool s_soon;
void MilAppFiles_SaveSoon(void) { s_soon = true; }

void MilAppFiles_KeepSaves(const uint8_t *now, size_t size, int (*write)(void)) {
  enum { kOften = 30, kAgain = 300 };
  static uint8_t *written; /* what the file has in it */
  static size_t written_size;
  static int wait;
  if (!now || !size) return;
  if (!written || written_size != size) { /* the game has just read the file */
    free(written);
    written = malloc(size);
    written_size = written ? size : 0;
    if (written) memcpy(written, now, size);
    wait = kOften;
    return;
  }
  if (--wait > 0 && !s_soon) return;
  s_soon = false;
  wait = kOften;
  if (!memcmp(written, now, size)) return;
  if (write()) memcpy(written, now, size);
  else wait = kAgain;
}
