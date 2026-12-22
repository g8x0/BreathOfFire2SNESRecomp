#ifndef BOF2_FIXES_H
#define BOF2_FIXES_H
/* Fixes for bugs in the original game (src/bof2_fixes.c, docs/FIXES.md). */
#include "mod_hook.h"

void Bof2FixesOnMachineReady(void);   /* arms the hooks and adds the in-game rows */

int Bof2FixesTestSwitch(const char *key, int on);   /* for tests: switches one fix without saving it; 0 = no such key */

uint32 Bof2FixTradeIn(CpuState *cpu, uint32 pc24);
uint32 Bof2FixAgilityUp(CpuState *cpu, uint32 pc24);
uint32 Bof2FixShamanLuck(CpuState *cpu, uint32 pc24);
uint32 Bof2FixKuwadora(CpuState *cpu, uint32 pc24);
uint32 Bof2FixBabarukuHp(CpuState *cpu, uint32 pc24);
uint32 Bof2FixBabarukuAp(CpuState *cpu, uint32 pc24);
uint32 Bof2FixMagicLevel(CpuState *cpu, uint32 pc24);
uint32 Bof2FixGuardian(CpuState *cpu, uint32 pc24);
uint32 Bof2FixLowAp(CpuState *cpu, uint32 pc24);
uint32 Bof2FixOldMan(CpuState *cpu, uint32 pc24);

#endif
