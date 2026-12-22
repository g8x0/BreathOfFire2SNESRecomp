#ifndef BOF2_FFAUDIO_H
#define BOF2_FFAUDIO_H
/* Fast-forward sound (src/bof2_ffaudio.c): music at normal tempo while Turbo is held, the sped-up sound, or silence. */
#include "mod_hook.h"

void Bof2FfAudioOnMachineReady(void);
void Bof2FfAudioApply(void);
void Bof2FfAudioTurboChanged(int on);
void Bof2FfAudioAfterFrame(void);
void Bof2FfAudioOnShutdown(void);
int Bof2FfAudioHooksArmed(void);

/* From Bof2MusicCommand ($C0:15D5): the command the NMI is handing the sound chip, with its parameter. */
void Bof2FfAudioCommand(unsigned cmd, unsigned param);

/* mod_hook callback declared in recomp/bankc0.cfg: an upload to the sound chip has finished. */
uint32 Bof2FfUploadDone(CpuState *cpu, uint32 pc24);
#endif
