/* Music packs: MSU-1 audio tracks in place of the sound chip's songs. docs/MUSIC.md is the player's description.
 *
 * The game has no MSU-1 support. Every song $11-$3F starts through $C0:A3A8, which puts the song in $7E:FFFE, uploads
 * the instruments it needs and then the song itself, telling the chip's driver to start it ($FA). Asked for the song
 * that is already loaded, it only queues "start again" ($FB). A few scenes load a song without starting it
 * ($C0:A287, which clears $7E:FFFE) and start it later with $FB.
 *
 *   $C0:A3DA  Bof2MusicStart    the song's upload is next. With a track for it, $FB is queued instead ($C0:A3E2),
 *                               so nothing is uploaded; without one the upload runs and any track stops.
 *   $C0:15D5  Bof2MusicCommand  the NMI hands the chip one queued command (Y, parameter in A). $FB starts the song:
 *                               with a track, the song in the chip's memory is muted first, so the chip "plays"
 *                               eight empty parts and its sound effects go on as always. $F0/$F2 stop, $F3/$F4
 *                               pause and go on. Fades ($F5/$F6) need nothing here: the
 *                               track follows the level the driver works out for its own music (dp $D4, $D7).
 *
 * Track N is song $10+N: the numbers of Cubear's MSU-1 patch for this game, so packs made for it fit as they are.
 *
 * Muted means: all eight part addresses at $0E00 point at $0E10, which holds the end mark ($17). $0E11 then holds the
 * song and $0E12 what it is doing. That lives in the chip's own memory, so save states and rewind carry it, and after
 * any load Reconcile() can tell what should be heard, whether the state came from a session with a pack or without
 * one. Turning the pack off puts the song's own data back from the ROM and starts it; the instruments are always
 * loaded, so nothing else is missing. With no pack, or the original music chosen, no hook is armed. */
#include "bof2_music.h"

#include "bof2_ffaudio.h"
#include "bof2_jukebox.h"
#include "bof2_options.h"
#include "bof2_sound.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "host_paths.h"
#include "snes/apu.h"
#include "snes/cart.h"
#include "snes/msu1.h"
#include "snes/snes.h"
#include "mod_audio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    kStartHook = 0xC0A3DA, kCommandHook = 0xC015D5,
    kFirstSong = 0x11, kLastSong = 0x3F,
    kSongNow = 0xFFFE, kCounter = 0xFFFC,        /* $7E */
    kQueue = 0x0AC0, kQueueWrite = 0xC2,         /* two bytes an entry: command, parameter */
    kMode = 0x0C80,
    kHeader = 0x0E00, kMark = 0x0E10, kMarkSong = 0x0E11, kMarkState = 0x0E12,
    kFadeWay = 0xD4, kFadeLevel = 0xD7,          /* in the chip's memory; the way: 0 none, 1 out, $FF in */
};
enum { kStopped, kPlaying, kPaused };

static uint8_t s_present[kLastSong + 1];
static int s_found, s_armed, s_log;
static int s_check;                 /* Reconcile() at the next frame */
static int s_last_key = -1;
/* The field song a battle interrupted, and where it was. */
static struct { int song, battle; uint8_t image[MSU1_PLAYBACK_STATE_SIZE]; } s_mark;

#define MLOG(...) do { if (s_log && !RtlSpeculativeFrame()) { fprintf(stderr, "[music] f=%d ", snes_frame_counter); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static int has_track(int song) { return song >= kFirstSong && song <= kLastSong && s_present[song] && !g_bof2_sound[SND_ORIGINAL]; }
int Bof2MusicFound(void) { return s_found; }
int Bof2MusicHooksArmed(void) { return s_armed; }

/* ---- the chip's copy of the song ------------------------------------------------------------------------------- */

static uint8_t *chip_ram(void) { return g_snes->apu->ram; }

static int muted(void)
{
    const uint8_t *r = chip_ram();
    for (int i = 0; i < 16; i += 2) if (r[kHeader + i] != 0x0E || r[kHeader + i + 1] != 0x10) return 0;
    return r[kMark] == 0x17;
}

static void mute(int song)
{
    uint8_t *r = chip_ram();
    RtlApuLock();
    for (int i = 0; i < 16; i += 2) { r[kHeader + i] = 0x0E; r[kHeader + i + 1] = 0x10; }
    r[kMark] = 0x17; r[kMarkSong] = (uint8_t)song; r[kMarkState] = kPlaying;
    RtlApuUnlock();
}

/* A song's data in the ROM: upload table $C9:0000, one block for $0E00. */
static const uint8_t *song_data(int song, int *len)
{
    const uint8_t *rom = g_snes->cart->rom;
    const uint8_t *t = rom + 0x090000 + 3 * song;
    const uint8_t *d = rom + (((0xC9u + t[2]) & 0x3F) << 16 | t[1] << 8 | t[0]);
    *len = d[0] | d[1] << 8;
    return d + 4;
}

static void unmute(int song)
{
    int len;
    const uint8_t *d = song_data(song, &len);
    RtlApuLock();
    memcpy(chip_ram() + kHeader, d, (size_t)len);
    RtlApuUnlock();
}

/* The song in the chip's memory: the mark's when muted, else the game's own number, else (loaded but not yet started)
 * the one whose data is there. */
static int song_loaded(void)
{
    if (muted()) return chip_ram()[kMarkSong];
    if (g_ram[kSongNow]) return g_ram[kSongNow];
    for (int s = kFirstSong; s <= kLastSong; s++) {
        int len;
        const uint8_t *d = song_data(s, &len);
        if (!memcmp(chip_ram() + kHeader, d, (size_t)len)) return s;
    }
    return 0;
}

static int chip_playing(void)       /* a part's read address is set while the part plays */
{
    for (int i = 8; i < 16; i++) if (chip_ram()[i]) return 1;
    return 0;
}

static void queue_start(void)
{
    const uint8_t at = g_ram[kQueueWrite] & 0x7E;
    g_ram[kQueue + at] = 0xFB;
    g_ram[kQueue + 1 + at] = 0;
    g_ram[kQueueWrite] = (at + 2) & 0x7E;
}

/* ---- the track -------------------------------------------------------------------------------------------------- */

/* The driver's fade level times the player's pack volume. */
static void put_volume(void)
{
    static int last = -1;
    const uint8_t *r = chip_ram();
    const int level = r[kFadeLevel] | r[kFadeLevel + 1] << 8, way = r[kFadeWay];
    const int fade = !(way & 1) ? 0xFFFF : way & 0x80 ? level : 0xFFFF - level;
    const int volume = (int)(255.0 * fade / 0xFFFF * Bof2SoundPackVolume() / 100 + 0.5);
    if (s_log && volume != last && (!volume || volume == 255 || !last || last == 255)) MLOG("track volume %d", volume);
    msu1_write(0x2006, (uint8_t)(last = volume));
}

/* What the MSU-1 is doing: the song playing, or 0. */
static int track_now(int *playing)
{
    uint8_t image[MSU1_PLAYBACK_STATE_SIZE];
    msu1_capture_playback(image);
    *playing = msu1_playback_state_valid(image) && (image[5] & 1) && (image[5] & 2);
    return msu1_playback_state_valid(image) && (image[5] & 1) ? 0x10 + (image[8] | image[9] << 8) : 0;
}

double Bof2MusicSeconds(void)
{
    uint8_t image[MSU1_PLAYBACK_STATE_SIZE];
    uint64_t at = 0;
    msu1_capture_playback(image);
    if (msu1_playback_state_valid(image)) memcpy(&at, image + 16, 8);
    return at / 44100.0;
}

/* The songs battles use ($C0:C0F0, one for each place and boss) and the one after a won battle. They start before the
 * game says it is in a battle, so the song tells. */
static int battle_song(int song)
{
    static const uint8_t k[] = { 0x17, 0x18, 0x26, 0x33, 0x34, 0x35, 0x3C, 0x3D, 0x2A };
    return song && memchr(k, song, sizeof k) != NULL;
}

/* A song starts, on either chip: keeps the mark through a battle, and drops it at the next field song. */
static void drop_mark(int song)
{
    if (battle_song(song)) s_mark.battle = 1;
    else s_mark.song = s_mark.battle = 0;
}

static void remember(void)
{
    int playing;
    const int song = track_now(&playing);
    if (!playing || battle_song(song) || s_mark.battle) return;
    s_mark.song = song;
    msu1_capture_playback(s_mark.image);
}

static void stop_track(void)
{
    remember();
    msu1_write(0x2007, 0);
}

static void start_track(int song)
{
    remember();
    int resumed = 0;
    if (!battle_song(song) && s_mark.battle && s_mark.song == song && !g_bof2_sound[SND_AFTER_BATTLE])
        resumed = msu1_restore_playback(s_mark.image);
    drop_mark(song);
    if (!resumed) {
        msu1_write(0x2004, (uint8_t)(song - 0x10));
        msu1_write(0x2005, 0);
        msu1_write(0x2007, Bof2JbIsJingle(song) ? 1 : 3);
    }
    put_volume();
    uint64_t at = 0;
    if (resumed) memcpy(&at, s_mark.image + 16, 8);
    MLOG("song $%02X: track %d (%s) from %.1f s", song, song - 0x10, Bof2JbSongName(song), (double)at / 44100);
}

/* ---- hooks ----------------------------------------------------------------------------------------------------- */

uint32 Bof2MusicStart(CpuState *cpu, uint32 pc24)
{
    const int song = cpu->A & 0xFF;
    if (s_log && !RtlSpeculativeFrame())
        fprintf(stderr, "[sound] f=%d song $%02X map %03X mode %02X\n", snes_frame_counter, song, g_ram[0x0C99] | g_ram[0x0C9A] << 8, g_ram[kMode]);
    if (has_track(song)) {
        if (!muted()) mute(0);           /* the song in there is not this one: never start it by mistake */
        chip_ram()[kMarkSong] = (uint8_t)song;
        cpu->A = (uint16)((cpu->A & 0xFF00) | 0xFB);
        return (pc24 & 0xFF0000u) | 0xA3E2u;
    }
    if (!RtlSpeculativeFrame() && s_found) { stop_track(); drop_mark(song); }
    return 0;
}

uint32 Bof2MusicCommand(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const unsigned cmd = cpu->Y & 0xFF, param = cpu->A & 0xFF, slot = cpu->X & 0xFF;
    const int live = !RtlSpeculativeFrame();
    /* The STY to the port runs through the interpreter, which can call the hook twice. */
    const int key = snes_frame_counter << 8 | (int)slot;
    if (live) {
        if (key == s_last_key) return 0;
        s_last_key = key;
        if (s_log) fprintf(stderr, "[sound] f=%d command $%02X %02X\n", snes_frame_counter, cmd, param);
    }
    if (cmd == 0xFB && s_found) {
        const int song = song_loaded();
        if (has_track(song)) {
            mute(song);
            if (live) start_track(song);
        } else {
            if (muted() && song) unmute(song);
            if (live) { stop_track(); drop_mark(song); }
        }
    }
    if (live) Bof2FfAudioCommand(cmd, param);
    if (cmd < 0xF0 || !s_found || !muted()) return 0;
    uint8_t *state = chip_ram() + kMarkState;
    switch (cmd) {
    case 0xF0: case 0xF2:
        *state = kStopped;
        if (live) stop_track();
        break;
    case 0xF3:
        if (*state == kPlaying) *state = kPaused;
        if (live) msu1_write(0x2007, 0);                      /* the position is kept */
        break;
    case 0xF4:
        if (*state != kPaused) break;
        *state = kPlaying;
        if (live) msu1_write(0x2007, Bof2JbIsJingle(chip_ram()[kMarkSong]) ? 1 : 3);
        break;
    default:
        break;
    }
    return 0;
}

/* ---- once a frame ---------------------------------------------------------------------------------------------- */

/* What is heard and what the chip's memory says must agree: after a state load, a rewind, or a changed option. */
static void Reconcile(void)
{
    const int is_muted = muted();
    const int song = song_loaded(), state = is_muted ? chip_ram()[kMarkState] : chip_playing() ? kPlaying : kStopped;
    int playing = 0;
    const int track = msu1_enabled() ? track_now(&playing) : 0;
    s_mark.song = 0; s_mark.battle = 0;
    if (!song || state == kStopped) {
        if (playing) msu1_write(0x2007, 0);
        if (is_muted && song && !has_track(song)) unmute(song);
    } else if (has_track(song)) {
        if (is_muted && track == song && (playing || state == kPaused)) ;   /* the state brought its place in the track */
        else if (is_muted) { start_track(song); if (state == kPaused) msu1_write(0x2007, 0); }
        else queue_start();                                    /* the chip plays it: starts again as the track */
    } else {
        if (msu1_enabled()) msu1_write(0x2007, 0);
        if (is_muted) { unmute(song); queue_start(); }
    }
    MLOG("checked: song $%02X, %s, %s, track %s", song, is_muted ? "muted" : "on the chip",
         state == kPlaying ? "playing" : state == kPaused ? "paused" : "stopped", playing ? "playing" : "stopped");
}

static void arm(int on)
{
    Bof2Arm(kStartHook, on);
    if (on || !Bof2FfAudioHooksArmed()) Bof2Arm(kCommandHook, on);
    s_armed = on;
}

void Bof2MusicApply(void) { s_check = 1; }
void Bof2MusicOnStateLoaded(void) { s_check = 1; }

void Bof2MusicBeforeFrame(void)
{
    static uint32_t generation;
    if (RtlSpeculativeFrame()) return;
    if (generation != snes_mod_audio_reset_generation()) { generation = snes_mod_audio_reset_generation(); s_check = 1; }
    /* The driver answers with the command count while it is idle; in the middle of an upload it does not. */
    if (!s_check || !g_snes || !g_snes->apu || g_snes->apu->outPorts[2] != g_ram[kCounter] || !g_ram[0xFFFB]) return;
    s_check = 0;
    const int want = s_log || (s_found && !g_bof2_sound[SND_ORIGINAL]);
    if (want && !s_armed) arm(1);
    Reconcile();
    if (!want && s_armed) arm(0);
    if (s_found) put_volume();
}

void Bof2MusicAfterFrame(void)
{
    if (RtlSpeculativeFrame() || !s_found) return;
    put_volume();
}

void Bof2MusicOnMachineReady(void)
{
    s_log = getenv("BOF2_SOUND_LOG") != NULL;
    const char *env = getenv("SNESRECOMP_MSU1");
    char dir[1024] = "";
    if (!env || !*env) {
        if (!snesrecomp_exe_dir_path("music", dir, sizeof dir)) snprintf(dir, sizeof dir, "music");
#ifdef _WIN32
        _putenv_s("SNESRECOMP_MSU1", dir);
#else
        setenv("SNESRECOMP_MSU1", dir, 1);
#endif
    }
    msu1_init();
    s_found = 0;
    memset(s_present, 0, sizeof s_present);
    if (msu1_enabled()) {
        for (int song = kFirstSong; song <= kLastSong; ++song) {
            msu1_write(0x2004, (uint8_t)(song - 0x10));
            msu1_write(0x2005, 0);
            s_present[song] = (msu1_read(0x2000) & 0x08) == 0;   /* no error: the file opened */
            s_found += s_present[song];
        }
        msu1_write(0x2007, 0);
        /* Without a pack the chip must not be there: it answers reads of $2000-$2007, which are open bus on the
         * game's own cartridge, and the game reads there (the tiles of map 1F4 came out different). */
        if (!s_found && (!env || !*env)) {
#ifdef _WIN32
            _putenv_s("SNESRECOMP_MSU1", "");
#else
            unsetenv("SNESRECOMP_MSU1");
#endif
        }
        msu1_init();                                              /* back to a clean chip, or to none */
    }
    fprintf(stderr, "[music] %d of 47 tracks%s\n", s_found, s_found && g_bof2_sound[SND_ORIGINAL] ? ", original music chosen" : "");
    const int want = s_log || (s_found && !g_bof2_sound[SND_ORIGINAL]);
    if (want) arm(1);
}
