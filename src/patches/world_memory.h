#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Which parts of the maps outdoors the party has seen: the game keeps no record of that. Like the one of the demons
 * (patches/demon_memory.h) it is stored in bytes that the save files leave empty, and in save states. */

enum { kMilWorldPart = 8 /* squares a side */, kMilWorldPartsAcross = 16, kMilWorldPartsDown = 32 };

typedef struct MilWorldSeen { uint8_t part[kMilWorldPartsDown][kMilWorldPartsAcross / 8]; } MilWorldSeen;

/* The record as it is now. */
void MilWorldMemory_Read(MilWorldSeen *seen);
bool MilWorldMemory_Has(const MilWorldSeen *seen, int part_x, int part_y);
/* Adds what is on the screen when the party stands on a square. */
void MilWorldMemory_Look(MilWorldSeen *seen, int x, int y);

/* Once a frame. */
void MilWorldMemory_Update(void);

/* For patches/demon_memory.c: into a save file, and out of one. NULL if there is none. */
void MilWorldMemory_Save(uint8_t *file);
void MilWorldMemory_Load(const uint8_t *file);

/* For patches/state_tail.c. */
const void *MilWorldMemory_State(size_t *size);
void MilWorldMemory_Loaded(const void *data, size_t size);
