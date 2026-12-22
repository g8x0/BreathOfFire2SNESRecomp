#ifndef BOF2_AP_H
#define BOF2_AP_H
/* Archipelago in the game (src/bof2_ap.c, docs/ARCHIPELAGO.md). */
#include "mod_hook.h"

int Bof2ApOn(void);                   /* chosen in the launcher: the randomizer stands back */
void Bof2ApOnMachineReady(void);      /* after the options and the language, before the randomizer */
void Bof2ApBeforeFrame(void);
void Bof2ApOnStateLoaded(void);
void Bof2ApOnShutdown(void);

/* mod_hook callbacks, declared in recomp/bankc0.cfg and bankc3.cfg. */
uint32 Bof2ApChest(CpuState *cpu, uint32 pc24);
uint32 Bof2ApDresser(CpuState *cpu, uint32 pc24);
uint32 Bof2ApAsk(CpuState *cpu, uint32 pc24);
uint32 Bof2ApTake(CpuState *cpu, uint32 pc24);
uint32 Bof2ApFishName(CpuState *cpu, uint32 pc24);
uint32 Bof2ApFishLetter(CpuState *cpu, uint32 pc24);
uint32 Bof2ApFishRoom(CpuState *cpu, uint32 pc24);
uint32 Bof2ApFishTake(CpuState *cpu, uint32 pc24);
uint32 Bof2ApKeyGive(CpuState *cpu, uint32 pc24);

#endif
