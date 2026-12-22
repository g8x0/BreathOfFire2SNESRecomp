/*
 * Developer test tools: the two that need host code. The rest (go to a map, party, levels, items, encounters
 * off) are Lua, in tools/route/lua/testtools.lua. Use: tools/playtest/README.md.
 *
 *   Formation  Lua's game.command("formation", "24") makes the next random battle fight formation $24.
 *              The battle loader ($C0:DF20) picks a row by map or world zone and rolls one of eight; the hook
 *              at $C0:DF25 goes straight to $C0:DF90 with the number in A. That also skips the loader's own
 *              guard, an endless loop for random battles on maps that have none (towns).
 *   Rewind     Lua's game.command("rewind", "20") goes 20 snapshots back, as the player's filmstrip does.
 *   Option     game.command("option", "Run=1") sets one of our options (docs/OPTIONS.md) for the session.
 *   Stats      game.command("stat", "won") or "all.won"; game.command("timer") tells "state frames splits practice".
 *   Picture    game.command("shot", "<file.bmp>") writes the picture as drawn, side areas included;
 *              game.command("hud", "<file.bmp>") the same at twice the size with captions and other HUD parts.
 *              game.command("dump", "<file>") writes what it was drawn from (tools/widescreen/check.py).
 *   Mark       The B key saves a save state, the picture and a line with map and position to
 *              <data dir>/diagnostics. Play is not paused. BOF2_MARK_AT=<frame> marks once, for headless tests.
 *   Cost       BOF2_COST_LOG=<file> writes "frame milliseconds" for the emulation of every frame (not drawing
 *              or presenting), to find the frames that could make the game stutter.
 *   Hashes     BOF2_HASH_LOG=<file> writes "frame hash" of work RAM at the start of every frame, to compare a
 *              build with the interpreter. BOF2_HASH_DUMP=<frame>:<file> writes work RAM itself at one frame.
 */
#include "bof2_testtools.h"
#include "bof2_options.h"
#include "bof2_gba.h"
#include "bof2_panel.h"
#include "bof2_party.h"
#include "bof2_fieldguide.h"
#include "bof2_lifetime.h"
#include "desktop/config.h"
#include "bof2_widescreen.h"
#include "bof2_mouse.h"
#include "bof2_palette.h"
#include "bof2_stats.h"
#include "bof2_timer.h"

#if !BOF2_TEST_TOOLS

void Bof2TestToolsOnMachineReady(void) {}
void Bof2TestToolsBeforeFrame(void) {}
void Bof2TestToolsAfterFrame(void) {}
void Bof2TestToolsAfterDraw(void) {}
uint32 Bof2TestFormation(CpuState *cpu, uint32 pc24) { (void)cpu; (void)pc24; return 0; }

#else

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#define MakeDir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MakeDir(p) mkdir(p, 0755)
#endif

#include "desktop/sdl_compat.h"
#include "common_rtl.h"
#include "cpu_state.h"
#include "host_paths.h"
#include "lua_bridge.h"
#include "snes/ppu.h"
#include "snes_hud.h"
#include "snes_osd.h"
#include "snes_rewind.h"
#include "snes_runahead.h"
#include "snes_settings_menu.h"

extern Ppu *g_ppu;

#define FORMATION_HOOK 0xC0DF25u
static int s_formation = -1;

uint32 Bof2TestFormation(CpuState *cpu, uint32 pc24)
{
    if (s_formation < 0) return 0;
    cpu->A = (uint16)((cpu->A & 0xFF00) | s_formation);
    fprintf(stderr, "[test] formation %02X\n", (unsigned)s_formation);
    s_formation = -1;
    return (pc24 & 0xFF0000u) | 0xDF90u;
}

static void WriteBmp(const char *path);
static void WriteHud(const char *path);
static void SaveBmp(const char *path, const uint8_t *px, size_t pitch, int w, int h);

/* Everything a picture is made of, for offline checks: work RAM, VRAM, colours, sprites, then 32 bytes of
 * registers (mode, brightness, the four tilemap registers, tile bases, main and sub screen, the eight scrolls). */
static int DumpPicture(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    uint8_t r[32] = {g_ppu->bgmode, g_ppu->inidisp, g_ppu->bgXsc[0], g_ppu->bgXsc[1], g_ppu->bgXsc[2], g_ppu->bgXsc[3],
                     (uint8_t)g_ppu->bgTileAdr, (uint8_t)(g_ppu->bgTileAdr >> 8), g_ppu->screenEnabled[0],
                     g_ppu->screenEnabled[1], g_ppu->cgwsel, g_ppu->cgadsub};
    for (int i = 0; i < 4; i++) {
        r[12 + i * 4] = (uint8_t)g_ppu->hScroll[i]; r[13 + i * 4] = (uint8_t)(g_ppu->hScroll[i] >> 8);
        r[14 + i * 4] = (uint8_t)g_ppu->vScroll[i]; r[15 + i * 4] = (uint8_t)(g_ppu->vScroll[i] >> 8);
    }
    fwrite(g_ram, 1, 0x20000, f);
    fwrite(g_ppu->vram, 1, 0x10000, f);
    fwrite(g_ppu->cgram, 1, 0x200, f);
    fwrite(g_ppu->oam, 1, 0x200, f);
    fwrite(g_ppu->highOam, 1, 0x20, f);
    fwrite(r, 1, sizeof r, f);
    return fclose(f) == 0;
}

#if SNESRECOMP_ENABLE_LUA
/* "DDE file.bmp": opens the Esc menu, presses Down, Up, Left, Right, Enter or Back, saves it as a picture and closes it. */
static void SaveBmp(const char *path, const uint8_t *px, size_t pitch, int w, int h);
static int MenuPicture(const char *args, char *result, size_t cap)
{
    static const struct { char c; int key; } kKeys[] = { { 'D', SDLK_DOWN }, { 'U', SDLK_UP }, { 'L', SDLK_LEFT },
                                                         { 'R', SDLK_RIGHT }, { 'E', SDLK_RETURN }, { 'B', SDLK_BACKSPACE } };
    const char *file = strchr(args, ' ');
    if (!file) { snprintf(result, cap, "menu wants keys and a file"); return 0; }
    snes_settings_menu_open();
    for (const char *k = args; k < file; k++)
        for (size_t i = 0; i < sizeof kKeys / sizeof kKeys[0]; i++)
            if (kKeys[i].c == *k) snes_settings_menu_handle_key(kKeys[i].key, 0);
    const uint32_t *px;
    int w, h;
    const int got = snes_settings_menu_overlay_image(&px, &w, &h);
    if (got) SaveBmp(file + 1, (const uint8_t *)px, (size_t)w * 4, w, h);
    snprintf(result, cap, "row %d of page %d", snes_settings_menu_selected(), snes_settings_menu_page());
    snes_settings_menu_close();
    return got;
}

static int GameCommand(const char *name, const char *args, char *result, size_t cap)
{
    if (!strcmp(name, "__reset")) { s_formation = -1; return 1; }
    if (!strcmp(name, "formation")) {
        char *end;
        long f = strtol(args, &end, 16);
        if (end == args || *end || f < 0 || f > 0xFF) { snprintf(result, cap, "formation wants 00-FF"); return 0; }
        s_formation = (int)f;
        return 1;
    }
    if (!strcmp(name, "rewind")) {   /* what the filmstrip does: open, step back, take that moment */
        if (!snes_rewind_open()) { snprintf(result, cap, "rewind did not open"); return 0; }
        for (int i = atoi(args); i > 0; i--) snes_rewind_step(-1);
        snes_rewind_commit();
        return 1;
    }
    if (!strcmp(name, "guide")) {   /* the Field Guide's record: Bof2GuideTest */
        Bof2GuideTest(args, result, cap);
        return 1;
    }
    if (!strcmp(name, "option")) {   /* "Run=1" sets an option for this session, "Run" tells its value */
        const int v = Bof2OptionsTest(args);
        snprintf(result, cap, "%d", v);
        return v >= 0;
    }
    if (!strcmp(name, "stats")) {   /* "3": the fourth record's stats as src/bof2_stats.c works them out */
        Bof2Stats s;
        Bof2StatsOf(g_ram, g_ram + 0x51E0 + 64 * (atoi(args) % 9), &s);
        snprintf(result, cap, "%d %d %d %d %d", s.attack, s.defence, s.agility, s.wisdom, s.luck);
        return 1;
    }
    if (!strcmp(name, "party")) { Bof2PartyTestPress(); snprintf(result, cap, "%d", Bof2PartyAllowed(g_ram)); return 1; }
    if (!strcmp(name, "pad")) {   /* what a pad's A, B, X and Y press: 6 is SNES A, 7 SNES B, 8 X, 9 Y */
        int cmd[4];
        for (int i = 0; i < 4; i++) cmd[i] = FindCmdForGamepadButton(kGamepadBtn_A + i, 0) - kKeys_Controls;
        snprintf(result, cap, "%d %d %d %d", cmd[0], cmd[1], cmd[2], cmd[3]);
        return 1;
    }
    if (!strcmp(name, "stat")) { snprintf(result, cap, "%d", Bof2StatsTest(args)); return 1; }   /* "won", "all.won" */
    if (!strcmp(name, "mouse")) return Bof2MouseTest(args, result, cap);   /* "" tells the lit box: x y w h in cells */
    if (!strcmp(name, "palette")) { snprintf(result, cap, "%d", Bof2PaletteTest(args)); return 1; }
    if (!strcmp(name, "lifetime")) { Bof2StatsPanelShow(); return 1; }   /* the page; SNESRECOMP_PANEL_SCRIPT drives it */
    if (!strcmp(name, "timer")) { Bof2TimerTest(result, cap); return 1; }
    if (!strcmp(name, "wide")) { Bof2WideReport(result, cap); return 1; }
    if (!strcmp(name, "shopstats")) {   /* "2 94": the shop notes' numbers for the third record, now and with item $94 */
        unsigned item = 0; int member = 0;
        sscanf(args, "%d %x", &member, &item);
        Bof2MenuInfoTest(member, item, result, cap);
        return 1;
    }
    if (!strcmp(name, "gba")) return Bof2GbaTest(args, result, cap);   /* "rom PATH", "patch PATH" ("-" for none), "" */
    if (!strcmp(name, "gauges")) { snprintf(result, cap, "%d", Bof2EnemyHpDrawn()); return 1; }
    if (!strcmp(name, "gbaui")) {   /* the battle window the GBA look last drew, and a sum of the whole picture */
        uint32 h = 2166136261u;
        const uint8 *b = g_ppu->renderBuffer;
        for (uint32 y = 0; y < 224; y++) for (uint32 i = 0; i < 256 * 4; i++) h = (h ^ b[y * g_ppu->renderPitch + i]) * 16777619u;
        snprintf(result, cap, "%s %08X", Bof2GbaUiSeen(), h);
        return 1;
    }
    if (!strcmp(name, "dump")) return DumpPicture(args);
    if (!strcmp(name, "shot")) { WriteBmp(args); return 1; }
    if (!strcmp(name, "hud")) { WriteHud(args); return 1; }
    if (!strcmp(name, "menu")) return MenuPicture(args, result, cap);
    snprintf(result, cap, "unknown command %s", name);
    return 0;
}
#endif

/* ---- marks ---- */
static char s_dir[1100];
static long long s_session;
static unsigned s_marks;
static int s_held, s_picture;

static void MarkPath(char *out, size_t n, const char *ext)
{
    snprintf(out, n, "%s/mark-%lld-%u.%s", s_dir, s_session, s_marks, ext);
}

static void SaveBmp(const char *path, const uint8_t *px, size_t pitch, int w, int h)   /* BGRX, top row first */
{
    const uint32_t row = ((uint32_t)w * 3u + 3u) & ~3u, img = row * (uint32_t)h, size = 54 + img;
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint8_t head[54] = {'B', 'M'};
    memcpy(head + 2, &size, 4);
    head[10] = 54; head[14] = 40;
    memcpy(head + 18, &w, 4);
    memcpy(head + 22, &h, 4);
    head[26] = 1; head[28] = 24;
    memcpy(head + 34, &img, 4);
    fwrite(head, 1, sizeof head, f);
    uint8_t *line = calloc(1, row);
    for (int y = h - 1; line && y >= 0; y--) {
        const uint8_t *src = px + (size_t)y * pitch;
        for (int x = 0; x < w; x++) memcpy(line + x * 3, src + x * 4, 3);   /* BGRX to BGR */
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
}

static void WriteBmp(const char *path)
{
    if (!g_ppu || !g_ppu->renderBuffer) return;
    SaveBmp(path, g_ppu->renderBuffer, g_ppu->renderPitch, 256 + g_ppu->extraFrameLeft + g_ppu->extraFrameRight, 224);
}

static void WriteHud(const char *path)
{
    if (!g_ppu || !g_ppu->renderBuffer) return;
    const int w = 2 * (256 + g_ppu->extraFrameLeft + g_ppu->extraFrameRight), h = 448;
    uint32_t *hud = calloc((size_t)w * h, 4), *out = malloc((size_t)w * h * 4);
    if (hud && out) {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                memcpy(out + (size_t)y * w + x, g_ppu->renderBuffer + (size_t)(y / 2) * g_ppu->renderPitch + (size_t)(x / 2) * 4, 4);
        SnesHudRect dirty = { 0, 0, 0, 0 };
        if (snes_hud_compose(hud, w, h, &dirty)) snes_hud_blit((uint8_t *)out, w * 4, w, h, hud, w, h, &dirty);
        SaveBmp(path, (const uint8_t *)out, (size_t)w * 4, w, h);
    }
    free(hud);
    free(out);
}

static void Mark(void)
{
    char path[1200], text[32];
    s_marks++;
    MakeDir(s_dir);
    MarkPath(path, sizeof path, "sav");
    const bool saved = RtlSaveSnapshot(path);
    snprintf(path, sizeof path, "%s/marks-%lld.txt", s_dir, s_session);
    FILE *f = fopen(path, "a");
    if (f) {
        fprintf(f, "MARK %u frame=%d map=%X pos=%u,%u facing=%u mode=%02X.%02X scene=%X area=%u\n", s_marks,
                snes_frame_counter, g_ram[0x0C99] | g_ram[0x0C9A] << 8, g_ram[0x0E50], g_ram[0x0E51], g_ram[0x12E0],
                g_ram[0x0C80], g_ram[0x0C81], g_ram[0x0D96] | g_ram[0x0D97] << 8, g_ram[0x0C9D]);
        fclose(f);
    }
    snprintf(text, sizeof text, saved && f ? "MARK %u" : "MARK %u FAILED", s_marks);
    snes_osd_push(text, 1500);
    s_picture = 1;
}

/* ---- memory fingerprints ---- */

/* The four tasks and the main loop each have a stack below these addresses. What lies at or below a stack's
   pointer is dead: the interrupt pushes its return address there, so it says where the CPU was, not what the game
   knows. Those bytes are blanked in the copy that is hashed; everything the game can still read is compared. */
static void BlankDeadStack(uint8_t *ram)
{
    static const uint16_t top[5] = { 0x1EFF, 0x1F3F, 0x1F7F, 0x1FBF, 0x1FFF };
    uint16_t cpu_s = g_cpu.S;
    for (int i = 0; i < 5; i++) {
        int low = i ? top[i - 1] + 1 : 0x1E00, sp;
        if (cpu_s >= low && cpu_s <= top[i]) sp = cpu_s;                 /* running now */
        else if (i == 4) sp = ram[0x3A] | ram[0x3B] << 8;                /* the main loop, while a task runs */
        else {
            uint8_t state = ram[0x40 + 16 * i];
            if (state == 0 || (state >= 5 && state < 0x80)) sp = top[i]; /* no task, or not started yet */
            else sp = ram[0x42 + 16 * i] | ram[0x43 + 16 * i] << 8;
        }
        if (sp >= low && sp <= top[i]) memset(ram + low, 0, (size_t)(sp - low + 1));
    }
    ram[0x39] = 0;       /* the main loop's count of the tasks it has looked at while it waits */
}

static void HashFrame(void)
{
    static FILE *log, *dump;
    static long frame, dump_at = -1;
    if (frame++ == 0) {
        const char *e = getenv("BOF2_HASH_LOG"), *d = getenv("BOF2_HASH_DUMP");
        const char *colon = d ? strchr(d, ':') : NULL;
        if (e && *e) log = fopen(e, "w");
        if (colon) { dump_at = atol(d); dump = fopen(colon + 1, "wb"); }
    }
    if (log) {
        static uint8_t copy[0x20000];
        uint64_t h = 0xcbf29ce484222325u, v;
        memcpy(copy, g_ram, sizeof copy);
        BlankDeadStack(copy);
        for (size_t i = 0; i < 0x20000; i += 8) {
            memcpy(&v, copy + i, 8);
            h = (h ^ v) * 0x100000001b3u;
            h ^= h >> 29;
        }
        /* "busy": a task was in the middle of its work when the frame ended, so the two builds can be a few
           instructions apart in it. "idle" frames must match exactly. */
        fprintf(log, "%ld %016llx %s %04X\n", frame, (unsigned long long)h, g_cpu.S > 0x1FBF ? "idle" : "busy", g_cpu.S);
        if (frame % 600 == 0) fflush(log);
    }
    if (dump && frame == dump_at) { fwrite(g_ram, 1, 0x20000, dump); fclose(dump); dump = NULL; }
}

void Bof2TestToolsOnMachineReady(void)
{
    const char *dir = snesrecomp_data_dir();
    snprintf(s_dir, sizeof s_dir, "%s/diagnostics", dir && *dir ? dir : ".");
    s_session = (long long)time(NULL);
    Bof2Arm(FORMATION_HOOK, 1);
#if SNESRECOMP_ENABLE_LUA
    lua_bridge_set_game_command_handler(GameCommand);
#endif
    fprintf(stderr, "[test] test tools on\n");
}

static FILE *s_cost;
static Uint64 s_cost_from;
static unsigned s_cost_frame;

void Bof2TestToolsAfterFrame(void)
{
    if (!s_cost) return;
    fprintf(s_cost, "%u %.3f\n", s_cost_frame,
            (double)(SDL_GetPerformanceCounter() - s_cost_from) * 1000.0 / (double)SDL_GetPerformanceFrequency());
}

static void StartCost(void)
{
    static int asked;
    if (!asked) {
        const char *e = getenv("BOF2_COST_LOG");
        asked = 1;
        if (e && *e) s_cost = fopen(e, "w");
    }
    if (!s_cost) return;
    s_cost_frame++;
    s_cost_from = SDL_GetPerformanceCounter();
}

void Bof2TestToolsBeforeFrame(void)
{
    static int at = -2, frame;
    HashFrame();
    if (at == -2) { const char *e = getenv("BOF2_MARK_AT"); at = e && *e ? atoi(e) : -1; }
#if SNESRECOMP_SDL3
    const bool *keys = SDL_GetKeyboardState(NULL);
#else
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
#endif
    const int down = (keys && keys[SDL_SCANCODE_B]) || ++frame == at;
    if (down && !s_held) Mark();
    s_held = down;
    StartCost();
}

/* With run-ahead on, the picture on screen is the speculated frame's, drawn after the real one. */
void Bof2TestToolsAfterDraw(void)
{
    if (!s_picture || (snes_runahead_active() && !RtlSpeculativeFrame())) return;
    char path[1200];
    s_picture = 0;
    MarkPath(path, sizeof path, "bmp");
    WriteBmp(path);
}

#endif
