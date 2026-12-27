#pragma once

struct SDL_Window;

void MilWindowIcon_Set(struct SDL_Window *window);
/* The picture for the launcher's window. */
const char *MilWindowIcon_LauncherPath(void);
