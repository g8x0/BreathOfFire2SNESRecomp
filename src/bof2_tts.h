#ifndef BOF2_TTS_H
#define BOF2_TTS_H
/* Text read aloud with a Windows voice, and captions (src/bof2_tts.c). Off by default. */
#include "mod_hook.h"

void Bof2TtsOnMachineReady(void);
void Bof2TtsApply(void);
void Bof2TtsAfterFrame(void);
void Bof2TtsOnShutdown(void);
const char *Bof2TtsSaid(unsigned *pages);         /* the last page read and how many there were; test tools only */
int Bof2TtsVoices(const char *const **choices);   /* the Esc menu's VOICE row: DEFAULT and the voices found */
int Bof2TtsVoiceGet(void *ud);
void Bof2TtsVoiceSet(void *ud, int v);

/* mod_hook callbacks declared in recomp/bankc0.cfg. */
uint32 Bof2TtsGlyph(CpuState *cpu, uint32 pc24);
uint32 Bof2TtsCode(CpuState *cpu, uint32 pc24);
#endif
