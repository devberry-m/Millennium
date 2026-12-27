#pragma once
#include "remaster/page.h"

/* The last things said, for reading again. */
void MilLog_Note(const MilPage *page);
int MilLog_Count(void);
/* 0 is the newest. */
const char *MilLog_Line(int index);
void MilLog_Forget(bool clear_all);
