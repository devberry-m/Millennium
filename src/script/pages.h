#pragma once
#include <stdbool.h>
#include <stddef.h>

/* Lays out another translation's text for the game's box. */

enum { kMilPageText = 4096 };

/* Turns the line ends of a text made for lines of 24 letters into spaces, but for those after a speaker's name and
 * before the > of the narrator. Puts the word Macca after its number: the game's sign for it, here \1, comes first. */
void MilPages_Reflow(const char *text, char *out, size_t size);
/* The length of the name in front of what somebody says, or 0. */
int MilPages_SpeakerLength(const char *text);
/* Whether it can be read in the box without another page. */
bool MilPages_Fits(const char *text);
/* Joins the texts and divides them anew so that each page fits the box, with \f between two. A page never holds the
 * words of two speakers. To be freed. */
char *MilPages_Set(char *const *text, int count);
