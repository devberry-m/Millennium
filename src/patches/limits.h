#pragma once

/* Two rules for those who want fewer means: how many items a party uses in one fight, and how many of its demons it can
 * have with it. */

enum { kMilNoLimit = 99 };

/* What the settings allow, or kMilNoLimit. */
int MilLimits_Items(void);
/* The game itself takes four demons, and five while the hero is alone. */
int MilLimits_Demons(void);

/* When a setting has changed, and before each frame. */
void MilLimits_Apply(void);
void MilLimits_Update(void);
