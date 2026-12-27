#pragma once
#include <stdbool.h>

/* A Nuzlocke run, after the rules that players made up for another game: one demon may join in the fights of each area,
 * and a demon that falls is gone for good. People can be brought back as usual, for the story needs them, and after a
 * lost fight the player goes on from the last save, where those who fell are missing. Demons from fusion and from the
 * story are free. What the run remembers is in patches/run.h. */

/* Before each frame: arms the hooks of a run and sees to those who have fallen. */
void MilNuzlocke_Update(void);
/* The run already has its demon of this area: whoever would join in this fight leaves instead. */
bool MilNuzlocke_NobodyJoins(void);
