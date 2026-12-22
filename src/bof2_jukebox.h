#ifndef BOF2_JUKEBOX_H
#define BOF2_JUKEBOX_H

/* Jukebox (src/bof2_jukebox.c, docs/JUKEBOX.md): the game's own sound driver, loaded from the player's ROM into a
 * private second SPC700 + S-DSP, plays any song without running the game. Used by the Esc menu's Jukebox page, the
 * launcher's --jukebox stream and the --render-ui-sounds WAVs. Nothing ROM-derived is stored in the repository. */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Bof2Jb Bof2Jb;

/* Boots the driver, the sound effects and the shared samples from the ROM (copier header allowed).
 * NULL on failure, with the reason in err. */
Bof2Jb *Bof2JbCreate(const uint8_t *rom, size_t size, char *err, size_t errcap);
void Bof2JbFree(Bof2Jb *jb);
/* Upload and start song $11-$3F (the game's own $C0:A3A8 path). 0 on success. */
int Bof2JbPlaySong(Bof2Jb *jb, int song);
/* One driver command as the game's NMI sends it ($C0:15AA): sound effects $01-$EF, $F0-$FF. */
int Bof2JbCommand(Bof2Jb *jb, uint8_t cmd, uint8_t param);
/* Render `frames` native S-DSP samples (~32 kHz stereo s16, interleaved). */
void Bof2JbRender(Bof2Jb *jb, int16_t *out, int frames);
/* Times the playing song has jumped back to its loop point (0 before the first loop). */
int Bof2JbLoops(const Bof2Jb *jb);
/* Native samples rendered since the song started. */
uint64_t Bof2JbPosition(const Bof2Jb *jb);
/* Every voice is silent (envelopes at zero): a jingle or a sound effect has finished. */
int Bof2JbSilent(const Bof2Jb *jb);

/* Song facts. */
int Bof2JbIsJingle(int song);            /* plays once and ends on silence (jingles and songs with an end) */
/* The song's title (NULL outside $11-$3F) and where the game plays it. */
const char *Bof2JbSongName(int song);
const char *Bof2JbSongPlace(int song);

/* Host: keep the ROM (on_rom_loaded), add the Esc menu's Jukebox page (on_machine_ready),
 * settings_menu_audio (nonzero while a song plays in the menu). */
void Bof2JukeboxOnRomLoaded(const uint8_t *rom, size_t size);
int Bof2JukeboxOnMachineReady(void);   /* returns the rows it wants to add */
int Bof2JukeboxMenuAudio(void);

/* Command-line modes, before the host starts: --jukebox, --render-ui-sounds. Returns -1 when argv asks for neither,
 * otherwise the process exit code. */
int Bof2JukeboxMain(int argc, char **argv);

#ifdef __cplusplus
}
#endif

#endif
