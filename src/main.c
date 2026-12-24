/*
 * Breath of Fire II — desktop host shim.
 *
 * Identity and hooks, nothing else. The host itself is the framework's
 * (snesrecomp/runner/src/desktop/host_main.h): the pre-boot launcher, ROM
 * resolution and digest checks, config.ini and keybinds.ini, the window and
 * the SDL / OpenGL presenters, audio, gamepads, the in-game save-state
 * browser and rewind filmstrip, the OSD, the pacing clock, crash handlers and
 * the post-mortem report, mod packages, Generate & rebuild, and the netplay
 * barrier when the project is built with it. A fix there reaches this
 * project on a submodule pull; nothing in this file needs to change for it.
 *
 * This file used to BE the host -- a ~700-line copy made at scaffold time --
 * so every project scaffolded before a fix kept the bug. Two ports of the
 * same game, a week apart, had different hosts.
 *
 * Nothing here ever ships a ROM. The player supplies one; the host makes
 * that easy (launcher, then positional argument, then a copy beside the
 * executable, then the rom.cfg cache, then a file picker) and checks what it
 * is handed against the digests in rom_identity.txt.
 *
 * Grow this file only with what is specific to THIS title: a custom
 * presenter (prepare_frame / draw_frame), an SPC player, a pacing rule
 * (keep_pacing_debt), a Mods provider. See SnesDesktopHostGame for the
 * complete list of hooks and what each is for.
 */

#include <stdio.h>
#include <string.h>

#include "host_main.h"
#include "game_rtl.h"
#include "bof2_ap.h"
#include "bof2_lang.h"
#include "bof2_options.h"
#include "bof2_battlespeed.h"
#include "bof2_rando.h"
#include "bof2_report.h"
#include "bof2_notes.h"
#include "bof2_gba.h"
#include "bof2_party.h"
#include "bof2_playtest.h"
#include "bof2_fieldguide.h"
#include "bof2_romedit.h"
#include "bof2_icons.h"
#include "bof2_oldstates.h"
#include "bof2_testtools.h"
#include "bof2_lifetime.h"
#include "bof2_jukebox.h"
#include "bof2_sound.h"
#include "bof2_music.h"
#include "bof2_ffaudio.h"
#include "bof2_tts.h"
#include "bof2_system.h"
#include "bof2_toast.h"
#include "bof2_widescreen.h"
#include "bof2_mouse.h"
#include "bof2_motion.h"
#include "bof2_palette.h"
#include "bof2_stats.h"
#include "bof2_timer.h"
#include "bof2_touch.h"
#include "snesrecomp_rom_identity.h"  /* generated from rom_identity.txt */

#ifndef __ANDROID__
#define SDL_MAIN_HANDLED 1
#endif
#include "desktop/sdl_compat.h"
#ifdef __ANDROID__
#include <sys/stat.h>
#include <unistd.h>
/* SDLActivity loads libmain.so and dlsyms its SDL_main. */
#define main SDL_main
#endif

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

static int Bof2PrepareRom(uint8_t **rom, size_t *size, const char *path)
{
    const int ok = Bof2SystemPrepareRom(rom, size, path);   /* first: the jukebox plays the original's songs */
    Bof2LangPrepareRom(rom, size);   /* the player's translation, in memory */
    return ok;
}

static void Bof2OnMachineReady(void)
{
    Bof2GuideOnMachineReady();
    Bof2LangOnMachineReady();     /* first: which game this is, and its save folder */
    Bof2OptionsOnMachineReady();
    Bof2NotesStart();
    Bof2GbaStart();
    Bof2ApOnMachineReady();       /* first of the two: with it on, the randomizer stands back */
    Bof2RandoOnMachineReady();    /* after the options' own data edits: the tables it shuffles are its own */
    Bof2OldStatesConvert();       /* before the host resumes or loads one */
    Bof2RomEditStart();           /* the data edits of all of the above */
    Bof2ToastStart();
    Bof2WideOnMachineReady();
    Bof2StatsOnMachineReady();
    Bof2PaletteOnMachineReady();
    Bof2TestToolsOnMachineReady();
    Bof2SoundOnMachineReady();
    Bof2PlaytestStart();
    Bof2TouchOnMachineReady();
    Bof2SystemOnMachineReady();   /* its Esc-menu rows come last, above the host's achievements lines */
}

static void Bof2AfterRunFrame(const SnesDesktopHostFrameStats *stats)
{
    (void)stats;
    Bof2OptionsAfterFrame();
    Bof2StatsAfterFrame();
    Bof2TimerAfterFrame();
    Bof2RunAfterFrame();
    Bof2BagAfterFrame();
    Bof2GuideAfterFrame();
    Bof2SystemAfterFrame();
    Bof2MusicAfterFrame();
    Bof2FfAudioAfterFrame();
    Bof2TtsAfterFrame();
    Bof2TouchAfterFrame();
}

/* Always "no picture of my own". Its being here is what counts: the host then leaves the half-pixel (pseudo hi-res)
 * surface unbound. The game switches that mode on in one place, the lit and dark areas ($C1:1D80), where the main screen
 * already is the finished blend of map and light. With the surface bound those lines go to the engine's compatibility
 * renderer, which knows nothing of the widescreen sides (raw VRAM there: a black strip that moved with the camera), and
 * the light layer comes out unblended in every other half pixel (vertical lines). docs/WIDESCREEN.md, "Lit areas". */
static int NoOwnFrame(uint8_t *dst, size_t pitch, const uint8_t *field, int w, int h, double alpha)
{
    (void)dst; (void)pitch; (void)field; (void)w; (void)h; (void)alpha;
    return 0;
}

static void Bof2BeforeRunFrame(void)
{
    Bof2RomEditBeforeFrame();   /* first: others read the tables a switch may have changed */
    Bof2IconsBeforeFrame();
    Bof2DefinitiveBeforeFrame();
    Bof2StatsBeforeFrame();
    Bof2ApBeforeFrame();
    Bof2MusicBeforeFrame();
    Bof2BattleSpeedBeforeFrame();
    Bof2PlaytestBeforeFrame();
}

/* Host actions the player can bind to any key or button; never seen by the game. */
static const char *const kTitleActions[] = { "Field guide", "Change party" };

static uint32_t Bof2TitleInputs(uint32_t human)
{
    const uint32_t actions = human | Bof2TouchActions();   /* the touch panel's Field guide and Change party */
    Bof2PartyInputs(actions);
    const uint32_t extra = Bof2GuideTitleInputs(actions);
    return extra | Bof2MouseInputs(human);
}

static void Bof2AfterConfig(void)
{
    Bof2WideAfterConfig();
    Bof2PartyAfterConfig();
    Bof2GuideAfterConfig();
}

static void Bof2OnStateLoaded(int source)
{
    Bof2SystemOnStateLoaded(source);
    Bof2ApOnStateLoaded();
    Bof2MusicOnStateLoaded();
    Bof2StatsOnStateLoaded();
    Bof2BagOnStateLoaded();
    Bof2GuideOnStateLoaded();
}

static void Bof2OnShutdown(void)
{
    Bof2ApOnShutdown();
    Bof2TtsOnShutdown();
    Bof2FfAudioOnShutdown();
    Bof2StatsOnShutdown();
    Bof2TimerOnShutdown();
}

static void PrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h)
{
    Bof2WidePrepareFrame(drawable_w, drawable_h, frame_w, frame_h);
    Bof2GuideFrameWidth(*frame_w);
}

/* The playtest keys (off for players), then the Field Guide: its key opens it. */
static int HandleEvent(const SDL_Event *event)
{
    return Bof2PlaytestEvent(event) || Bof2GuideHandleEvent(event) || Bof2MouseEvent(event);
}

static void Bof2OnReset(void) { Bof2StatsOnReset(); }

/* Asked on every pump of the open settings menu. */
static int SettingsMenuPump(void)
{
    Bof2PlaytestPanelPump("settings menu");
    return Bof2JukeboxMenuAudio();
}

static const SnesDesktopHostGame kGameHost = {
    .display_name        = "Breath of Fire II",
    .window_title        = "Breath of Fire II",
    .region              = SNESRECOMP_ROM_REGION,
    .rom_file            = SNESRECOMP_ROM_FILE,
    .expected_sha256_hex = SNESRECOMP_ROM_EXPECTED_SHA256,
    .expected_crc32_hex  = SNESRECOMP_ROM_EXPECTED_CRC32,
    .game_id             = SNESRECOMP_ROM_GAME_ID,
    .build_version       = SNES_GAME_VERSION,
    .game_info           = &kGameInfo,
    .num_players         = 1,
    /* Battery-backed SRAM shows the launcher's SAVES panel. Leave NULL for a
     * title without one. The path is exe-relative. */
    .sram_path           = "saves/save.srm",
    .prepare_rom         = Bof2PrepareRom,
    .settings_menu_audio = SettingsMenuPump,
    .on_machine_ready    = Bof2OnMachineReady,
    .before_run_frame    = Bof2BeforeRunFrame,
    .after_run_frame     = Bof2AfterRunFrame,
    .on_state_loaded     = Bof2OnStateLoaded,
    .on_reset            = Bof2OnReset,
    .on_shutdown         = Bof2OnShutdown,
    .handle_event        = HandleEvent,
    .turbo_changed       = Bof2FfAudioTurboChanged,
    /* Smooth motion (src/bof2_motion.c). */
    .presentation_hz     = Bof2MotionPresentationHz,
    .presentation_vsync  = Bof2MotionPresentationVsync,
    .motion_record       = Bof2MotionRecord,
    .motion_game_bytes   = BOF2_MOTION_GAME_BYTES,
    .motion_capture      = Bof2MotionCapture,
    .present_scale       = Bof2MotionPresentScale,
    .draw_frame_scaled   = Bof2MotionDrawFrameScaled,
    /* [Rewind] in config.ini counts only with this; its rows are in src/bof2_system.c and the launcher. */
    .rewind_settings     = 1,
    /* The in-game settings (Esc, or Select+L on a pad) and the host's own rows in it. */
    .settings_menu       = 1,
    .settings_preview    = 1,
    .display_aspect_supported = 1,
    .blur_borders_supported = 1,
    .smoothing_supported = 1,
    .shader_supported    = 1,
    .color_filter_supported = 1,
    /* Widescreen (src/bof2_widescreen.c). */
    .after_config        = Bof2AfterConfig,
    .title_inputs        = Bof2TitleInputs,
    .input_action_labels = kTitleActions,
    .input_action_count  = 2,
    .native_widescreen   = 1,
    .widescreen_mod      = Bof2WideMod,
    .prepare_frame       = PrepareFrame,
    .draw_frame          = NoOwnFrame,
    /* "Report a problem" (src/bof2_report.c). */
    .problem_report      = &kBof2Report,
    /* The Field Guide (src/bof2_fieldguide.c). */
    .secondary_view      = Bof2GuideSecondaryView,
};

#ifndef __ANDROID__
#undef main   /* desktop: keep plain main() even if SDL_main.h remapped it */
#endif
#ifdef __ANDROID__
/* What the game prints goes nowhere on Android, so it goes to a file for the Companion's problem report. This run's only. */
static void AndroidLog(void)
{
    const char *folder = getenv("SNESRECOMP_DATA_DIR");
    char path[1024];
    if (!folder || snprintf(path, sizeof path, "%s/logs", folder) >= (int)sizeof path - 16) return;
    mkdir(path, 0700);
    strcat(path, "/last-game.log");
    if (!freopen(path, "w", stdout)) return;
    dup2(fileno(stdout), fileno(stderr));
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stderr, NULL, _IOLBF, 0);
}
#endif

int main(int argc, char **argv)
{
#ifdef __ANDROID__
    AndroidLog();
#endif
    /* --version: the number in VERSION, for scripts/package_release.sh and bug reports. */
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        puts("Breath of Fire II Recomp " SNES_GAME_VERSION);
        return 0;
    }
    /* --jukebox and --render-ui-sounds: the launcher's; no window, no game. */
    const int jukebox = Bof2JukeboxMain(argc, argv);
    if (jukebox >= 0) return jukebox;
    Bof2OptionsBeforeConfig();
    return snesrecomp_desktop_main(&kGameHost, argc, argv);
}
