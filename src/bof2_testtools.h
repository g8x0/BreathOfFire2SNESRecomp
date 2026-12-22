#ifndef BOF2_TESTTOOLS_H
#define BOF2_TESTTOOLS_H
/* Developer test tools (src/bof2_testtools.c). They exist only in a build made with -DBOF2_TEST_TOOLS=ON;
 * a player build has empty functions here and no key, variable, file or menu row that could reach them. */
#include "mod_hook.h"

void Bof2TestToolsOnMachineReady(void);
void Bof2TestToolsBeforeFrame(void);
void Bof2TestToolsAfterFrame(void);
void Bof2TestToolsAfterDraw(void);

/* mod_hook callback, declared in recomp/bank00.cfg. */
uint32 Bof2TestFormation(CpuState *cpu, uint32 pc24);

#endif
