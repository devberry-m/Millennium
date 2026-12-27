#pragma once
#include <stdbool.h>

/* What a weapon or a piece of armor would do for one of the two people. The game works it out itself. */

typedef enum MilWear {
  kMilWear_Nothing, /* nobody there, or not a thing to wear */
  kMilWear_Cannot,
  kMilWear_Worn,
  kMilWear_Can,
} MilWear;

typedef struct MilGearChange {
  const char *name;
  int now, then;
} MilGearChange;
enum { kMilGearChanges = 16, kMilPeople = 2 };

/* Fills in `changes`, which holds kMilGearChanges, with the figures that would differ, and `count` with how many. */
MilWear MilGear_Try(int person, int item, MilGearChange *changes, int *count);
/* A gun does nothing without ammunition, nor the other way round: this names what is missing, or is NULL. */
const char *MilGear_Lacks(int person, int item);
/* What the person has on where `item` would go, or -1. */
int MilGear_Worn(int person, int item);
