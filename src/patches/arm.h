#pragma once
#include <stdbool.h>

#include "common_rtl.h"

/* Switches hooks and operands from recomp/bank*.cfg on and off, by their addresses in the first release of the ROM. In
 * gameplay.c. */
void MilArm_Hooks(bool on, const uint32 *pcs, int count);
void MilArm_Operand(bool on, uint32 pc, uint16 value);

#define ARM(on, ...) \
  MilArm_Hooks(on, (const uint32[]){__VA_ARGS__}, sizeof((uint32[]){__VA_ARGS__}) / sizeof(uint32))
