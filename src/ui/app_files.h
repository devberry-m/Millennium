#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What the Android app does with files, apart from the system's own functions. */

/* Where the copy of a chosen file goes: folder/chosen/what-it-is-for.ips. `title` is what the player was asked for, so
 * a second file does not take the place of the first. */
void MilAppFiles_Path(char *out, size_t size, const char *folder, const char *title, const char *ending);

/* Writes the save memory when it has changed since it was last written. Call it with every picture; it looks at the
 * bytes now and then only. A write that failed is tried again, also if nothing changes any more. `write` returns 0 if
 * it could not. */
void MilAppFiles_KeepSaves(const uint8_t *now, size_t size, int (*write)(void));
/* The next call of it looks at the bytes at once: the app is about to go to the background. */
void MilAppFiles_SaveSoon(void);
