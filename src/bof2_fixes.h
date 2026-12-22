#ifndef BOF2_FIXES_H
#define BOF2_FIXES_H
/* Fixes for bugs in the original game (src/bof2_fixes.c, docs/FIXES.md). */
#include "mod_hook.h"

void Bof2FixesOnMachineReady(void);   /* arms the hooks and adds the in-game rows */

uint32 Bof2FixTradeIn(CpuState *cpu, uint32 pc24);

#endif
