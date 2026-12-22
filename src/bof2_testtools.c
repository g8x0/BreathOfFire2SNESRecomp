/*
 * Developer test tools: the two that need host code. The rest (go to a map, party, levels, items, encounters
 * off) are Lua, in tools/route/lua/testtools.lua. Use: tools/playtest/README.md.
 *
 *   Formation  Lua's game.command("formation", "24") makes the next random battle fight formation $24.
 *              The battle loader ($C0:DF20) picks a row by map or world zone and rolls one of eight; the hook
 *              at $C0:DF25 goes straight to $C0:DF90 with the number in A. That also skips the loader's own
 *              guard, an endless loop for random battles on maps that have none (towns).
 *   Mark       The B key saves a save state, the picture and a line with map and position to
 *              <data dir>/diagnostics. Play is not paused. BOF2_MARK_AT=<frame> marks once, for headless tests.
 */
#include "bof2_testtools.h"

#if !BOF2_TEST_TOOLS

void Bof2TestToolsOnMachineReady(void) {}
void Bof2TestToolsBeforeFrame(void) {}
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
#include "host_paths.h"
#include "lua_bridge.h"
#include "snes/ppu.h"
#include "snes_osd.h"
#include "snes_runahead.h"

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

#if SNESRECOMP_ENABLE_LUA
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

static void WriteBmp(const char *path)
{
    if (!g_ppu || !g_ppu->renderBuffer) return;
    const int w = 256 + g_ppu->extraFrameLeft + g_ppu->extraFrameRight, h = 224;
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
        const uint8_t *src = g_ppu->renderBuffer + (size_t)y * g_ppu->renderPitch;
        for (int x = 0; x < w; x++) memcpy(line + x * 3, src + x * 4, 3);   /* BGRX to BGR */
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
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

void Bof2TestToolsOnMachineReady(void)
{
    const char *dir = snesrecomp_data_dir();
    snprintf(s_dir, sizeof s_dir, "%s/diagnostics", dir && *dir ? dir : ".");
    s_session = (long long)time(NULL);
    if (!snes_mod_hook_arm(FORMATION_HOOK, true)) fprintf(stderr, "[test] the formation hook is missing: regenerate\n");
#if SNESRECOMP_ENABLE_LUA
    lua_bridge_set_game_command_handler(GameCommand);
#endif
    fprintf(stderr, "[test] test tools on\n");
}

void Bof2TestToolsBeforeFrame(void)
{
    static int at = -2, frame;
    if (at == -2) { const char *e = getenv("BOF2_MARK_AT"); at = e && *e ? atoi(e) : -1; }
#if SNESRECOMP_SDL3
    const bool *keys = SDL_GetKeyboardState(NULL);
#else
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
#endif
    const int down = (keys && keys[SDL_SCANCODE_B]) || ++frame == at;
    if (down && !s_held) Mark();
    s_held = down;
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
