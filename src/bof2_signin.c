/* RetroAchievements sign-in inside the game.
 *
 * A player who starts the game without the Companion (RecompLauncher passes --no-launcher) has no other place to sign
 * in. The Esc menu's SIGN IN row opens this page: user name and password, typed on the keyboard or picked from an
 * on-screen keyboard with the pad. SnesRa_Login sends the password once, over HTTPS, and stores only the token it gets
 * back (retroachievements.token in the data folder). The password is kept in memory only while this page is open, is
 * never drawn, logged or written, and is wiped when it was sent or the page closes.
 *
 * Typing. The host hands a panel only keys that are not pad buttons, and several letters are (X, Z, S, A, C, V by
 * default), so the page reads SDL's own text and key events through an event watch while it is open, and takes the
 * keyboard's share out of the pad word.
 */
#include "bof2_system.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "achievements/snes_ra.h"
#include "desktop/sdl_compat.h"
#include "host_main.h"
#include "keybinds.h"
#include "snes_overlay_draw.h"
#include "snes_overlay_panel.h"
#include "snes_settings_menu.h"

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

enum { kW = 512, kH = 448, kCols = 12, kRows = 6, kTextMax = 64 };
enum { kField_User, kField_Password, kFieldCount };
/* The row under the letters. */
enum { kAct_Case, kAct_Erase, kAct_Next, kAct_SignIn, kAct_Close, kActCount };

static uint32_t s_px[kW * kH];
static int s_id = -1, s_open, s_close, s_watching;
static char s_text[kFieldCount][kTextMax + 1];
static int s_field, s_row, s_col, s_upper, s_sent;
static uint32_t s_prev, s_repeat_at;
static const char *s_note = "";

static const char kKeys[kRows][kCols + 1] = {
    "abcdefghijkl", "mnopqrstuvwx", "yz0123456789", "_-.@!?#$%&*+",
    "=/\\|:;,'\"`~^", "()[]{}<>    ",
};   /* the actions are one more row, kRows */

static void wipe(char *text, size_t size)
{
    volatile char *p = text;
    while (size--) *p++ = 0;
}

/* ---- editing ----------------------------------------------------------------------------------------------------- */

static void type_char(char c)
{
    char *text = s_text[s_field];
    const size_t n = strlen(text);
    if (c < 32 || c > 126 || n >= kTextMax) return;
    text[n] = c;
    text[n + 1] = 0;
    s_note = "";
}

static void erase(void)
{
    char *text = s_text[s_field];
    const size_t n = strlen(text);
    if (n) text[n - 1] = 0;
}

#if BOF2_TEST_TOOLS
/* Test builds: BOF2_SIGNIN_TYPE is typed through SDL's event queue once the page is open; a tab is the Tab key and a
 * new line is Enter. BOF2_RA_HOST sends the achievements requests to a server on this PC; without it, or if the
 * redirect did not take, a typed sign-in is never sent (test_blocked), so a test cannot reach the real site. */
struct rc_client_t;
extern void rc_client_set_host(struct rc_client_t *client, const char *hostname);
extern struct rc_client_t *__real_rc_client_create(void *read_memory, void *server_call);
static int s_redirected;
struct rc_client_t *__wrap_rc_client_create(void *read_memory, void *server_call)   /* CMakeLists.txt, --wrap */
{
    struct rc_client_t *client = __real_rc_client_create(read_memory, server_call);
    const char *host = getenv("BOF2_RA_HOST");
    if (client && host && strncmp(host, "http://127.0.0.1:", 17) == 0) {
        rc_client_set_host(client, host);
        s_redirected = 1;
    }
    return client;
}
static int test_blocked(void) { return getenv("BOF2_SIGNIN_TYPE") && !s_redirected; }
static void test_type(void)
{
    static int done;
    const char *s = getenv("BOF2_SIGNIN_TYPE");
    if (done || !s) return;
    done = 1;
    static char one[256][2];
    for (int i = 0; s[i] && i < 256; i++) {
        SDL_Event e;
        memset(&e, 0, sizeof e);
        if (s[i] == '\t' || s[i] == '\n') {
            e.type = SDL_KEYDOWN;
            SNESRECOMP_SDL_EVENT_KEY(e) = s[i] == '\t' ? SDLK_TAB : SDLK_RETURN;
        } else {
            one[i][0] = s[i];
            e.type = SDL_TEXTINPUT;
            e.text.text = one[i];
        }
        SDL_PushEvent(&e);
    }
}
#endif

static void sign_in(void)
{
    if (!s_text[kField_User][0]) { s_field = kField_User; s_note = "Type your user name first."; return; }
    if (!s_text[kField_Password][0]) { s_field = kField_Password; s_note = "Type your password too."; return; }
    (void)snesrecomp_desktop_config_set("General", "RetroAchievements", "1");
    SnesRa_SetEnabled(1);
    SnesRa_Init("Breath of Fire II", SNES_GAME_VERSION);
#if BOF2_TEST_TOOLS
    if (test_blocked()) { s_note = "Test build: sign-in blocked."; return; }
#endif
    if (!SnesRa_LoggedIn()) SnesRa_LoadGameFromFile(Bof2RomPath());   /* waits for the sign-in */
    SnesRa_Login(s_text[kField_User], s_text[kField_Password]);
    wipe(s_text[kField_Password], sizeof s_text[kField_Password]);
    s_sent = 1;
    s_note = "";
}

static void next_field(void)
{
    if (s_field == kField_User) s_field = kField_Password;
    else sign_in();
}

static void paste(void)
{
    char *clip = SDL_GetClipboardText();
    if (!clip) return;
    for (const char *p = clip; *p && *p != '\r' && *p != '\n'; p++) type_char(*p);
    wipe(clip, strlen(clip));
    SDL_free(clip);
}

/* SDL calls this on the thread that pumps events, the main one, as each event arrives. */
#if SNESRECOMP_SDL3
static bool SDLCALL on_event(void *ud, SDL_Event *event)
#else
static int SDLCALL on_event(void *ud, SDL_Event *event)
#endif
{
    (void)ud;
    if (!s_open || s_close) return 1;
    if (event->type == SDL_TEXTINPUT) {
        for (const char *p = event->text.text; p && *p; p++) type_char(*p);
    } else if (event->type == SDL_KEYDOWN) {
        const int repeat = SNESRECOMP_SDL_EVENT_REPEAT(*event);
        const SDL_Keycode key = SNESRECOMP_SDL_EVENT_KEY(*event);
        if (key == SDLK_BACKSPACE) erase();
        else if (repeat) return 1;
        else if (key == SDLK_ESCAPE) s_close = 1;
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) next_field();
        else if (key == SDLK_TAB || key == SDLK_UP || key == SDLK_DOWN) s_field ^= 1;
#if SNESRECOMP_SDL3
        else if (key == SDLK_V && (SNESRECOMP_SDL_EVENT_MOD(*event) & SDL_KMOD_CTRL)) paste();
#else
        else if (key == SDLK_v && (SNESRECOMP_SDL_EVENT_MOD(*event) & KMOD_CTRL)) paste();
#endif
    }
    return 1;
}

static SDL_Window *window(void)
{
    SDL_Window *w = SDL_GetKeyboardFocus();
#if SNESRECOMP_SDL3
    if (!w) {
        SDL_Window **all = SDL_GetWindows(NULL);
        if (all) { w = all[0]; SDL_free(all); }
    }
#endif
    return w;
}

static void typing(int on)
{
    if (on == s_watching) return;
    s_watching = on;
#if SNESRECOMP_SDL3
    SDL_Window *w = window();
    if (on) SDL_AddEventWatch(on_event, NULL);
    else SDL_RemoveEventWatch(on_event, NULL);
    if (w && on) SDL_StartTextInput(w);
    else if (w) SDL_StopTextInput(w);
#else
    (void)window;
    if (on) { SDL_AddEventWatch(on_event, NULL); SDL_StartTextInput(); }
    else { SDL_DelEventWatch(on_event, NULL); SDL_StopTextInput(); }
#endif
}

/* ---- drawing ----------------------------------------------------------------------------------------------------- */

static const uint32_t kBack = 0xF4101A28u, kEdge = 0xFFC8D0E0u, kWhite = 0xFFFFFFFFu, kDim = 0xFF98A6B8u,
                      kGold = 0xFFFFD24Du, kBox = 0xFF22344Cu;

/* The latin-1 font: the host's own panel font has capitals only, and a password needs both. */
static void text(int x, int y, const char *s, uint32_t colour, int scale)
{
    const SnesOvlFont *before = snes_ovl_get_font();
    snes_ovl_set_font(snes_ovl_font_latin1());
    snes_ovl_font_draw_text(s_px, kW, kH, x, y, s, colour, scale);
    snes_ovl_set_font(before == snes_ovl_font_builtin() ? NULL : before);
}

static void render(void)
{
    static const char *const kLabels[kFieldCount] = { "User name", "Password" };
    static const char *const kActs[kActCount] = { "abc/ABC", "Erase", "Next", "Sign in", "Close" };
    snes_ovl_fill_rect(s_px, kW, kH, 0, 0, kW, kH, kBack);
    snes_ovl_stroke_rect(s_px, kW, kH, 6, 6, kW - 12, kH - 12, kEdge);
    text(24, 14, "RetroAchievements sign-in", kGold, 2);
    for (int f = 0; f < kFieldCount; f++) {
        const int y = 46 + 34 * f;
        char shown[kTextMax + 2];
        const size_t n = strlen(s_text[f]);
        if (f == kField_Password) memset(shown, '*', n); else memcpy(shown, s_text[f], n);
        shown[n] = f == s_field ? '_' : 0;
        shown[n + 1] = 0;
        const char *tail = n > 20 ? shown + n - 20 : shown;   /* the end of a long one */
        text(24, y + 2, kLabels[f], f == s_field ? kWhite : kDim, 2);
        snes_ovl_fill_rect(s_px, kW, kH, 170, y, 318, 28, kBox);
        if (f == s_field) snes_ovl_stroke_rect(s_px, kW, kH, 170, y, 318, 28, kGold);
        text(178, y + 2, tail, kWhite, 2);
    }
    for (int r = 0; r < kRows; r++)
        for (int c = 0; c < kCols; c++) {
            char key[2] = { kKeys[r][c], 0 };
            if (key[0] == ' ') continue;
            if (s_upper && key[0] >= 'a' && key[0] <= 'z') key[0] -= 32;
            const int x = 28 + 38 * c, y = 124 + 30 * r;
            if (r == s_row && c == s_col) snes_ovl_fill_rect(s_px, kW, kH, x - 8, y - 2, 34, 28, 0xFF46648Cu);
            text(x, y, key, r == s_row && c == s_col ? kWhite : kEdge, 2);
        }
    static const int kActX[kActCount] = { 24, 142, 236, 310, 420 };
    for (int a = 0; a < kActCount; a++) {
        const int on = s_row == kRows && s_col == a;
        if (on) snes_ovl_fill_rect(s_px, kW, kH, kActX[a] - 6, 310, snes_ovl_font_text_width(kActs[a], 2) + 12, 28, 0xFF46648Cu);
        text(kActX[a], 312, kActs[a], on ? kWhite : kGold, 2);
    }
    char status[160] = "";
    if (s_note[0]) snprintf(status, sizeof status, "%s", s_note);
    else if (s_sent) SnesRa_Status(status, sizeof status);
    text(24, 348, status, kWhite, snes_ovl_font_text_width(status, 2) > kW - 48 ? 1 : 2);
    text(24, 374, "Keyboard: type, Enter for next, Esc to close.", kDim, 1);
    text(24, 388, "Controller: A types, B erases, Start signs in.", kDim, 1);
    text(24, 402, "The password goes to retroachievements.org, once.", kDim, 1);
    text(24, 416, "It is never saved. No account? Make one there.", kDim, 1);
}

/* ---- panel ------------------------------------------------------------------------------------------------------- */

static void press_action(int action)
{
    switch (action) {
    case kAct_Case: s_upper ^= 1; break;
    case kAct_Erase: erase(); break;
    case kAct_Next: s_field ^= 1; break;
    case kAct_SignIn: sign_in(); break;
    default: s_close = 1; break;
    }
}

static void move(uint32_t pad)
{
    const int from_actions = s_row == kRows;
    if (pad & SNES_PAD_UP) s_row = s_row ? s_row - 1 : kRows;
    if (pad & SNES_PAD_DOWN) s_row = s_row < kRows ? s_row + 1 : 0;
    /* Between the letters and the wider actions, stay under the same place. */
    if (!from_actions && s_row == kRows) s_col = s_col * kActCount / kCols;
    else if (from_actions && s_row != kRows) s_col = s_col * kCols / kActCount;
    const int columns = s_row == kRows ? kActCount : kCols;
    if (pad & SNES_PAD_LEFT) s_col = s_col ? s_col - 1 : columns - 1;
    if (pad & SNES_PAD_RIGHT) s_col = s_col + 1 < columns ? s_col + 1 : 0;
    if (s_row < kRows) while (kKeys[s_row][s_col] == ' ') s_col = (pad & SNES_PAD_RIGHT) ? 0 : s_col - 1;
}

static void poll_nav(uint32_t pad, uint32_t ticks)
{
    /* The keyboard types here; only a controller navigates. */
#if SNESRECOMP_SDL3
    const bool *held = SDL_GetKeyboardState(NULL);
#else
    const uint8_t *held = SDL_GetKeyboardState(NULL);
#endif
    pad &= ~(uint32_t)keybinds_read_player_runner((const uint8_t *)held, 1);
    const uint32_t arrows = pad & (SNES_PAD_UP | SNES_PAD_DOWN | SNES_PAD_LEFT | SNES_PAD_RIGHT);
    const uint32_t press = pad & ~s_prev;
    s_prev = pad;
    if (!s_open || s_close) return;
    if (press & arrows) { move(press & arrows); s_repeat_at = ticks + SNES_OVL_REPEAT_DELAY; }
    else if (arrows && (int32_t)(ticks - s_repeat_at) >= 0) { move(arrows); s_repeat_at = ticks + SNES_OVL_REPEAT_RATE; }
    if (press & SNES_PAD_A) {
        if (s_row == kRows) press_action(s_col);
        else {
            char c = kKeys[s_row][s_col];
            if (s_upper && c >= 'a' && c <= 'z') c -= 32;
            type_char(c);
        }
    }
    if (press & SNES_PAD_B) { if (s_text[s_field][0]) erase(); else s_close = 1; }
    if (press & SNES_PAD_SELECT) s_upper ^= 1;
    if (press & SNES_PAD_START) next_field();
}

/* Handled in on_event, which also sees the keys the host keeps for the pad. */
static void handle_key(int key, int repeat) { (void)key; (void)repeat; }

static int is_open(void) { return !s_close; }
bool Bof2SignInIsOpen(void) { return s_open && !s_close; }

static void on_close(void)
{
    typing(0);
    s_open = 0;
    wipe(s_text[kField_Password], sizeof s_text[kField_Password]);
}


static int image(const uint32_t **px, int *w, int *h)
{
    if (!s_open) {
        s_open = 1;
        s_field = s_text[kField_User][0] ? kField_Password : kField_User;
        s_row = s_col = s_upper = s_sent = 0;
        s_prev = ~0u;   /* what opened the page is not a press on it */
        s_note = "";
        typing(1);
    }
#if BOF2_TEST_TOOLS
    test_type();
#endif
    render();
    *px = s_px; *w = kW; *h = kH;
    return 1;
}

static void open_page(void *ud)
{
    (void)ud;
    if (s_id < 0) return;
    s_close = 0;
    snes_settings_menu_close();
    snes_overlay_panel_open(s_id);
}

static void sign_out(void *ud) { (void)ud; SnesRa_Logout(); }
static int signed_out(void *ud) { (void)ud; return !SnesRa_HasToken(); }

void Bof2SignInOnMachineReady(void)
{
    s_id = snes_overlay_panel_register(&(SnesOverlayPanel){
        .name = "achievements sign-in", .is_open = is_open, .close = on_close, .poll_nav = poll_nav,
        .handle_key = handle_key, .image = image, .after_shader = 1 });
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Action, .label = "SIGN IN", .action = open_page,
        .help = "TYPE YOUR RETROACHIEVEMENTS NAME AND PASSWORD. ONLY A SIGN-IN TOKEN IS KEPT, NEVER THE PASSWORD." });
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Action, .label = "SIGN OUT", .action = sign_out,
        .confirm = 1, .dimmed = signed_out,
        .help = "DELETES THE SIGN-IN TOKEN FROM THIS COMPUTER." });
}
