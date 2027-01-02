#pragma once
#include <stddef.h>

/* What the player is doing, for others to see: where the party is, the hero's level and the moon. It never tells
 * which side the hero is on. */
typedef struct MilPresence { char place[64], more[64]; } MilPresence;
void MilPresence_Read(MilPresence *out);
