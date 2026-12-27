#pragma once
#include "ui/script.h"
#include "ui/text_layer.h"

/* What is written on a background, row by row, and the names found in it. */
enum { kMilNameRows = 32, kMilNameLabels = 96 };
typedef struct MilNames {
  MilTextRow rows[kMilNameRows];
  MilLabel label[kMilNameLabels];
  int count, labels;
  unsigned version;
} MilNames;

/* Looks again only if what is written has changed. */
void MilNames_Read(MilNames *n, const MilTextLayer *l, int height);
