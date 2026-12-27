#pragma once
#include "ui/script.h"

/* The words on the pages with somebody's figures. They are part of a picture in the ROM rather than strings, so they
 * are known by their place. Returns how many labels it added. */
int MilStatusWords(int layer, const MilTextRow *rows, int count, MilLabel *labels, int max);
