#ifndef BOF2_MUSIC_H
#define BOF2_MUSIC_H
/* Music packs: MSU-1 tracks in place of the sound chip's songs (src/bof2_music.c, docs/MUSIC.md). */
#include "mod_hook.h"

void Bof2MusicOnMachineReady(void);
void Bof2MusicBeforeFrame(void);
void Bof2MusicAfterFrame(void);
void Bof2MusicOnStateLoaded(void);
void Bof2MusicApply(void);          /* an option changed: takes effect at the next frame */
int Bof2MusicFound(void);           /* tracks in the pack folder, 0-47 */
int Bof2MusicHooksArmed(void);      /* the command hook is needed (fast-forward shares it) */

/* mod_hook callbacks declared in recomp/bankc0.cfg. */
uint32 Bof2MusicStart(CpuState *cpu, uint32 pc24);
uint32 Bof2MusicCommand(CpuState *cpu, uint32 pc24);
/* How far into its file the pack's track is (for the log). */
double Bof2MusicSeconds(void);

#endif
