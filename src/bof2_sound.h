#ifndef BOF2_SOUND_H
#define BOF2_SOUND_H
/* The sound options (docs/MUSIC.md, docs/OPTIONS.md): config.ini [Sound] and the Esc menu's SOUND page. */
#include "desktop/config.h"

enum { SND_ORIGINAL, SND_PACK_VOLUME, SND_AFTER_BATTLE, SND_FAST_FORWARD, SND_READ, SND_SPEED, SND_VOICE_VOLUME,
       SND_CAPTIONS, SND_COUNT };

extern uint8 g_bof2_sound[SND_COUNT];   /* an index into the row's choices */
extern char g_bof2_voice[128];          /* the voice's name in Windows, or "" for the default one */

int Bof2SoundBindings(SnesConfigBinding *out);   /* returns how many */
void Bof2SoundOnMachineReady(void);
int Bof2SoundPackVolume(void);                   /* per cent */
int Bof2SoundVoiceVolume(void);
int Bof2SoundTest(const char *args);             /* test builds: "ReadAloud=1", as Bof2OptionsTest */
#endif
