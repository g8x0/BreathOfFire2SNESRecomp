/* Touch controls, the game's half (Android). The buttons themselves are launcher/android/java/TouchOverlay.java.
 *
 * In: the overlay sends one word of SNES buttons (the engine's android_host.c takes it, and it joins the pad and
 * keyboard on the game thread), and presses of commands. The host's own (menu, fast forward, rewind, save states) are
 * sent as the key the player's own config.ini has for them, so rebinding a key never breaks its touch button. The two
 * of this port (Field Guide, Change party) join the title actions (src/main.c, Bof2TitleInputs).
 *
 * Out: what the player is doing, so the overlay shows only the buttons that do something there. Read from work RAM
 * once a frame, published as one atomic word: $0C80 is 2 on the field, 4 with a text box, 6 in the menu, 8 in battle
 * (as src/bof2_mouse.c uses it), and map $26C is the title. Anything else is kUnknown: the overlay shows every button.
 *
 * Android may kill the app at any time after it leaves the screen, without another word. The save RAM is therefore
 * written when the app goes to the background (SDL_EVENT_WILL_ENTER_BACKGROUND), as at a normal exit. */
#ifdef __ANDROID__
#include "bof2_touch.h"

#include <jni.h>
#include <stdatomic.h>
#include <stdio.h>

#include "bof2_fieldguide.h"
#include "bof2_lang.h"
#include "bof2_options.h"
#include "bof2_system.h"
#include "common_rtl.h"
#include "config.h"
#include "host_main.h"
#include "snes_rewind.h"
#include "snes_savestate_menu.h"
#include "snes_settings_menu.h"
#include "desktop/android_host.h"
#include "desktop/sdl_compat.h"
#include "desktop/host_api.h"

enum { kUnknown = 0, kField = 1, kDialogue = 2, kMenu = 3, kBattle = 4, kPanel = 5, kGuide = 6 };
enum { kStateMask = 0xFF, kController = 0x100, kReady = 0x200, kRunShift = 10 };   /* 2 bits: the Run setting, for B's label */
enum { kCmdSettings = 0, kCmdTurbo, kCmdRewind, kCmdStates, kCmdCount, kCmdGuide = kCmdCount, kCmdParty, kCmdLast };
enum { MODE = 0x0C80, MAP = 0x0C99, TITLE = 0x26C, ACTION1 = 0x1000, ACTION2 = 0x2000 };

static _Atomic uint32_t s_state, s_actions;
static _Atomic int s_key[kCmdCount];   /* SDL keycode, 0 = the player unbound it */

/* The unmodified key config.ini binds to a command. FindCmdForSdlKey is the host's own lookup. */
static int key_for(int cmd)
{
    for (int k = 1; k < 127; k++) if (FindCmdForSdlKey((SDL_Keycode)k, 0) == cmd) return k;
    for (int sc = 1; sc < 256; sc++) {
        const SDL_Keycode k = (SDL_Keycode)(sc | SDLK_SCANCODE_MASK);
        if (FindCmdForSdlKey(k, 0) == cmd) return (int)k;
    }
    return 0;
}

static bool on_app_event(void *ud, SDL_Event *e)
{
    (void)ud;
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND || e->type == SDL_EVENT_TERMINATING) {
        snesrecomp_android_input(0);
        if (atomic_load(&s_state) & kReady) RtlWriteSram();
    }
    return true;
}

void Bof2TouchOnMachineReady(void)
{
    static const int cmds[kCmdCount] = { kKeys_SettingsMenu, kKeys_Turbo, kKeys_Rewind, kKeys_SaveStateMenu };
    for (int i = 0; i < kCmdCount; i++) atomic_store(&s_key[i], key_for(cmds[i]));
    SDL_AddEventWatch(on_app_event, NULL);
    atomic_store(&s_state, kReady);
}

void Bof2TouchAfterFrame(void)
{
    static const uint8_t kOf[] = { [2] = kField, [4] = kDialogue, [6] = kMenu, [8] = kBattle };
    const unsigned mode = g_ram[MODE], map = g_ram[MAP] | g_ram[MAP + 1] << 8;
    uint32_t s = mode < sizeof kOf && map != TITLE ? kOf[mode] : kUnknown;
    if (SDL_HasGamepad()) s |= kController;
    /* A translation with its own dash always uses "hold B". */
    s |= (Bof2LangOptionWorks("Run") ? (uint32_t)g_bof2_opt[OPT_RUN] & 3 : 1) << kRunShift;
    atomic_store(&s_state, s | kReady);
    /* The engine buffers the log; Android ends an app without warning, so write it out once a second. */
    static unsigned frames;
    if (++frames % 60 == 0) { fflush(stdout); fflush(stderr); }
}

uint32_t Bof2TouchActions(void) { return atomic_load(&s_actions); }

static int s_window_w, s_window_h;      /* only on Android's own thread, in nativeLook */

#define JAVA(ret, name) JNIEXPORT ret JNICALL Java_org_breathoffire2_companion_GameActivity_##name

JAVA(void, nativeButtons)(JNIEnv *env, jclass cls, jint buttons)
{
    (void)env; (void)cls;
    snesrecomp_android_input((uint32_t)buttons);
}

JAVA(void, nativeCommand)(JNIEnv *env, jclass cls, jint which, jboolean down)
{
    (void)env; (void)cls;
    if (which < 0 || which >= kCmdLast) return;
    if (which >= kCmdCount) {
        const uint32_t bit = which == kCmdGuide ? ACTION1 : ACTION2;
        if (down) atomic_fetch_or(&s_actions, bit); else atomic_fetch_and(&s_actions, ~bit);
        return;
    }
    const int key = atomic_load(&s_key[which]);
    if (!key || !g_window) return;
    SDL_Event e;
    SDL_zero(e);
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.timestamp = SDL_GetTicksNS();
    e.key.windowID = SDL_GetWindowID(g_window);
    e.key.key = (SDL_Keycode)key;
    e.key.scancode = SDL_GetScancodeFromKey((SDL_Keycode)key, NULL);
    e.key.down = down;
    SDL_PushEvent(&e);
}

/* While one of the panels is open the game thread is inside its loop and publishes nothing, so ask here. */
JAVA(jint, nativeState)(JNIEnv *env, jclass cls)
{
    (void)env; (void)cls;
    uint32_t s = atomic_load(&s_state);
    if (!(s & kReady)) return (jint)s;
    const int panel = snes_settings_menu_is_open() || snes_savestate_menu_is_open() || snes_rewind_is_open() || Bof2SignInIsOpen() ? kPanel : FgUiIsOpen() ? kGuide : 0;
    return (jint)(panel ? (s & ~(uint32_t)kStateMask) | (uint32_t)panel : s);
}

/* The CRT look (CrtLook.java): what is chosen, the picture's lines, and where the picture is in the game's surface, in
 * 1/65536 of its width and height: left, top, right, bottom. The host has no call for the last, but it tells which spots
 * are on the picture, so the edges are searched for from the middle. */
static int picture_edge(int horizontal, float from, float to)
{
    for (int i = 0; i < 14; i++) {
        const float at = (from + to) / 2;
        if (snesrecomp_desktop_pointer_to_field(horizontal ? at : (float)s_window_w / 2, horizontal ? (float)s_window_h / 2 : at, NULL, NULL)) from = at; else to = at;
    }
    return (int)(to / (float)(horizontal ? s_window_w : s_window_h) * 65536.0f + 0.5f);
}

JAVA(jintArray, nativeLook)(JNIEnv *env, jclass cls)
{
    (void)cls;
    jint v[6] = { g_bof2_opt[OPT_SCREEN_LOOK] };
    if (v[0] && g_window && (atomic_load(&s_state) & kReady) && SDL_GetWindowSize(g_window, &s_window_w, &s_window_h) && s_window_w > 0 && s_window_h > 0) {
        v[1] = snesrecomp_desktop_frame_height();
        v[2] = picture_edge(1, (float)s_window_w / 2, -1); v[3] = picture_edge(0, (float)s_window_h / 2, -1);
        v[4] = picture_edge(1, (float)s_window_w / 2, (float)s_window_w + 1); v[5] = picture_edge(0, (float)s_window_h / 2, (float)s_window_h + 1);
    }
    jintArray out = (*env)->NewIntArray(env, 6);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, 6, v);
    return out;
}

/* The layout editor freezes the game while buttons are being moved. */
JAVA(void, nativePause)(JNIEnv *env, jclass cls, jboolean paused)
{
    (void)env; (void)cls;
    snesrecomp_android_pause(paused);
}

JAVA(void, nativeStop)(JNIEnv *env, jclass cls)
{
    (void)env; (void)cls;
    snesrecomp_android_quit();
}
#endif
