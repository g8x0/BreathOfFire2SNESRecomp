#ifndef BOF2_WIDESCREEN_H
#define BOF2_WIDESCREEN_H

/* Widescreen for the field, the world map and battles (src/bof2_widescreen.c, docs/WIDESCREEN.md). */
#include "mod_hook.h"
#include "display_aspect.h"

struct SnesWidescreenMod;
struct SnesConfigBinding;

void Bof2WidePrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h);
const struct SnesWidescreenMod *Bof2WideMod(void);
/* config.ini [Widescreen], for ConfigSetBindings before the host starts. Room for four; returns how many. */
int Bof2WideBindings(struct SnesConfigBinding *out);
void Bof2WideAfterConfig(void);
void Bof2WideOnMachineReady(void);
void Bof2WideDrawPpuFrame(void);
/* One line about the last picture, for the checks: "field 80 80 0 0" and so on (see the .c). */
void Bof2WideReport(char *out, size_t cap);

/* mod_hook callbacks, declared in recomp/bankc0.cfg. */
uint32 Bof2WideCull(CpuState *cpu, uint32 pc24);
uint32 Bof2WidePiece(CpuState *cpu, uint32 pc24);

#endif
