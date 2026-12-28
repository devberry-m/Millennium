#pragma once
#include <stddef.h>

/* What Millennium itself keeps in a save state, after the framework's part. Each kind of thing is a part with a tag of
 * its own, and a footer tells how long it all is: states from versions that kept more, less or nothing still load. */

struct SaveLoadInfo;
void MilStateTail_Save(struct SaveLoadInfo *sli);
void MilStateTail_Load(struct SaveLoadInfo *sli);
/* How much of the end of a state is ours. */
size_t MilStateTail_Size(const void *state, size_t size);
/* The release of the ROM it was made with. */
int MilStateTail_Release(const void *state, size_t size);
