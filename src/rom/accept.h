#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Which ROMs this program runs. Compiled code comes from one release of the game and runs only that. The setup program and
 * a build without compiled code take all three. */

struct SnesDesktopHostGame;
/* Tells the host which they are, and what to say about the others. */
void MilAccept_Tell(struct SnesDesktopHostGame *host);
/* Also asked by the framework, see cmake/patch_framework.cmake. */
bool MilAccept_Digest(const char *sha256);
/* The ROM is there: settles which release runs, or ends the program if it is the wrong one. */
void MilAccept_Loaded(const uint8_t *rom, size_t size);
