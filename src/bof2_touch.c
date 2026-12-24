/* Touch controls, the game's half (Android). The buttons themselves are launcher/android/java/TouchOverlay.java.
 *
 * In: the overlay sends one word of SNES buttons (the engine's android_host.c takes it, and it joins the pad and
 * keyboard on the game thread), and presses of commands. The host's own (menu, fast forward, rewind, save states) are
 * sent as the key the player's own config.ini has for them, so rebinding a key never breaks its touch button. The two
 * of this port (Field Guide, Change party) join the title actions (src/main.c, Bof2TitleInputs). A handheld's back
 * buttons use the same two ways in; GameActivity.java reads them, the Companion says what each one does.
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
#include <string.h>
#include <strings.h>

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
enum { kCmdSettings = 0, kCmdTurbo, kCmdRewind, kCmdStates, kCmdCount, kCmdGuide = kCmdCount, kCmdParty, kCmdSave, kCmdLoad, kCmdPad, kCmdLast = kCmdPad + 12 };   /* kCmdPad: the twelve SNES buttons, by bit */
enum { MODE = 0x0C80, MAP = 0x0C99, TITLE = 0x26C, ACTION1 = 0x1000, ACTION2 = 0x2000 };

static _Atomic uint32_t s_state, s_actions;
static _Atomic uint32_t s_touch, s_rear;   /* SNES buttons held on the screen, and with a back button */
static _Atomic int s_key[kCmdPad];     /* SDL keycode, 0 = the player unbound it */
static _Atomic int s_mod[kCmdPad];     /* and the modifier held with it (saving is Shift+F1) */

/* Back buttons of a handheld (KEYCODE_BUTTON_C and _Z), which SDL gives no gamepad name: config.ini [Controller]
 * ExtraButtonC / ExtraButtonZ, written by the Companion. A command index + 1; 0 = the button does nothing. */
static _Atomic int s_back[2];

static void read_back_buttons(void)
{
    static const char *const keys[2] = { "ExtraButtonC", "ExtraButtonZ" };
    static const char *const words[kCmdLast] = { "SettingsMenu", "Turbo", "Rewind", "SaveStateMenu", "FieldGuide", "ChangeParty", "Save", "Load",
        "b", "y", "select", "start", "up", "down", "left", "right", "a", "x", "l", "r" };
    static const int paddle[2] = { 18, 17 };   /* the pad codes of the first left and right paddle (host_pad_binding.h) */
    FILE *f = fopen(snesrecomp_desktop_config_path(), "r");
    char line[512], key[32], word[32];
    int here = 0;
    while (f && fgets(line, sizeof line, f)) {
        const char *p = line + strspn(line, " \t");
        if (*p == '[') { here = !strncasecmp(p, "[Controller]", 12); continue; }
        if (!here || sscanf(p, "%31[A-Za-z] = %31[A-Za-z]", key, word) != 2) continue;
        for (int b = 0; b < 2; b++) if (!strcasecmp(key, keys[b]))
            for (int c = 0; c < kCmdLast; c++) if (!strcasecmp(word, words[c])) atomic_store(&s_back[b], c + 1);
    }
    if (f) fclose(f);
    for (int b = 0; b < 2; b++) {
        if (!s_back[b] && g_config.input_action_pad[1] == paddle[b]) atomic_store(&s_back[b], kCmdParty + 1);
        if (!s_back[b] && g_config.input_action_pad[0] == paddle[b]) atomic_store(&s_back[b], kCmdGuide + 1);
    }
    if (s_back[0] || s_back[1])
        fprintf(stderr, "[bof2_touch] back buttons: C=%s Z=%s\n", s_back[0] ? words[s_back[0] - 1] : "none", s_back[1] ? words[s_back[1] - 1] : "none");
}

/* The key config.ini binds to a command, with this modifier. FindCmdForSdlKey is the host's own lookup. */
static int key_for(int cmd, SDL_Keymod mod)
{
    for (int k = 1; k < 127; k++) if (FindCmdForSdlKey((SDL_Keycode)k, mod) == cmd) return k;
    for (int sc = 1; sc < 256; sc++) {
        const SDL_Keycode k = (SDL_Keycode)(sc | SDLK_SCANCODE_MASK);
        if (FindCmdForSdlKey(k, mod) == cmd) return (int)k;
    }
    return 0;
}

static bool on_app_event(void *ud, SDL_Event *e)
{
    (void)ud;
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND || e->type == SDL_EVENT_TERMINATING) {
        atomic_store(&s_touch, 0); atomic_store(&s_rear, 0);
        snesrecomp_android_input(0);
        if (atomic_load(&s_state) & kReady) RtlWriteSram();
    }
    return true;
}

void Bof2TouchOnMachineReady(void)
{
    static const int cmds[kCmdPad] = { kKeys_SettingsMenu, kKeys_Turbo, kKeys_Rewind, kKeys_SaveStateMenu, [kCmdSave] = kKeys_Save, [kCmdLoad] = kKeys_Load };
    static const SDL_Keymod mods[] = { SDL_KMOD_NONE, SDL_KMOD_LSHIFT, SDL_KMOD_LCTRL, SDL_KMOD_LALT };
    for (int i = 0; i < kCmdPad; i++)
        for (size_t m = 0; cmds[i] && m < sizeof mods / sizeof mods[0] && !s_key[i]; m++) {
            atomic_store(&s_mod[i], (int)mods[m]);
            atomic_store(&s_key[i], key_for(cmds[i], mods[m]));
        }
    read_back_buttons();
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


#define JAVA(ret, name) JNIEXPORT ret JNICALL Java_org_breathoffire2_companion_GameActivity_##name

JAVA(void, nativeButtons)(JNIEnv *env, jclass cls, jint buttons)
{
    (void)env; (void)cls;
    atomic_store(&s_touch, (uint32_t)buttons);
    snesrecomp_android_input((uint32_t)buttons | atomic_load(&s_rear));
}

JAVA(void, nativeCommand)(JNIEnv *env, jclass cls, jint which, jboolean down)
{
    (void)env; (void)cls;
    if (which < 0 || which >= kCmdLast) return;
    if (which >= kCmdPad) {
        const uint32_t bit = 1u << (which - kCmdPad);
        if (down) atomic_fetch_or(&s_rear, bit); else atomic_fetch_and(&s_rear, ~bit);
        snesrecomp_android_input(atomic_load(&s_touch) | atomic_load(&s_rear));
        return;
    }
    if (which == kCmdGuide || which == kCmdParty) {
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
    e.key.mod = (SDL_Keymod)atomic_load(&s_mod[which]);
    e.key.down = down;
    SDL_PushEvent(&e);
}

/* What a back button is set to, as a nativeCommand index; -1 = nothing. */
JAVA(jint, nativeBackButton)(JNIEnv *env, jclass cls, jint which)
{
    (void)env; (void)cls;
    return which == 0 || which == 1 ? atomic_load(&s_back[which]) - 1 : -1;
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
