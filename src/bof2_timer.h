#ifndef BOF2_TIMER_H
#define BOF2_TIMER_H
/* Speedrun timer: real time, game time, splits, best segments (bof2_timer.c, docs/STATS.md). */
#include <stddef.h>
void Bof2TimerApply(void);              /* the Timer option changed */
void Bof2TimerOnMachineReady(void);     /* its line in the menu and the box on the picture */
void Bof2TimerAfterFrame(void);
void Bof2TimerOnShutdown(void);
void Bof2TimerTest(char *out, size_t cap);   /* test builds: "state frames splits practice" */
#endif
