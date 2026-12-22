#ifndef BOF2_SAVESLOTS_H
#define BOF2_SAVESLOTS_H
#include "bof2_fieldguide.h"

void Bof2SaveSlotsApply(void);   /* after a change of the Field Guide, the stats or the timer */
uint32 Bof2SlotRead(CpuState *cpu, uint32 pc24);      /* mod_hook callbacks, recomp/bankc0.cfg */
uint32 Bof2SlotWritten(CpuState *cpu, uint32 pc24);

#endif
