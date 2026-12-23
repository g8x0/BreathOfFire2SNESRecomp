#pragma once
/* Playtest diagnostics (src/bof2_playtest.c): off unless diagnostics/on.txt is beside the exe, which no release has. */
#include "desktop/sdl_compat.h"

void Bof2PlaytestStart(void);
int Bof2PlaytestEvent(const SDL_Event *event);   /* B, N and comma; 1: taken */
void Bof2PlaytestBeforeFrame(void);              /* real frames */
void Bof2PlaytestAfterDraw(void);
void Bof2PlaytestPanelPump(const char *panel);    /* B while a menu or panel freezes the game; every pump */
