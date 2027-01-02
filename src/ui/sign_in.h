#pragma once
#include <stdbool.h>

struct SDL_Window;
union SDL_Event;

/* Asks for the name and the password of the player's account at RetroAchievements, in the settings. Everything that is
 * typed goes here for as long as it lasts. */

typedef enum MilSignInField { kMilSignIn_None, kMilSignIn_Name, kMilSignIn_Password } MilSignInField;

void MilSignIn_Attach(struct SDL_Window *window);
void MilSignIn_Ask(void);
/* In every turn of the host's loop. */
void MilSignIn_Poll(void);
/* Leaves it, and forgets the password. */
void MilSignIn_Stop(void);
/* On to the password, or sends both. */
void MilSignIn_Enter(void);
MilSignInField MilSignIn_Field(void);
const char *MilSignIn_Name(void);
int MilSignIn_PasswordLength(void); /* in letters */
bool MilSignIn_HandleEvent(const union SDL_Event *event);
