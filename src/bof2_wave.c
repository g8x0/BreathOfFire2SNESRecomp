/* Wave effects: On (the game as it is) / Off (accessibility, for motion sickness).
 *
 * Every wavy picture in the game is a table of scroll values that HDMA writes to a layer's BGnHOFS or BGnVOFS line
 * by line; the tables are set up through one allocator ($C0:5073, 42 descriptors at $C0:5104), by maps, story scenes
 * and spells. The same descriptors also split the screen or slide bands, so the cause does not tell which is a wave:
 * the lines do. The picture is cut where a layer's scroll jumps; a part is a wave when its scroll changes a few
 * pixels at a time, stays within kSpan pixels and turns back at least twice.
 *
 * Off draws such a part with one value on every line: the scroll the interrupt gave the layer for this picture
 * ($C9-$D4, read before the frame runs), or the middle of the wave when that lies outside it.
 *
 * Display only: the lines are drawn as the framework's beam driver draws them, with the layer's scroll set between
 * a line's register writes and its pixels; ppu_rasterRenderEnd puts the game's registers back. Saves, rewind and
 * run-ahead see the same game. BOF2_WAVE_LOG=1 (test builds) prints every
 * wave, 2 every other moving part too. */
#include "bof2_options.h"
#include "bof2_picture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "snes/dma.h"
#include "snes/ppu.h"
#include "snes/snes.h"

extern Ppu *g_ppu;
extern Snes *g_snes;
extern int snes_frame_counter;

enum { kLines = 224, kSpan = 64, kStep = 12, kTurns = 2, kChanges = 8, kAxes = 6 };   /* BG1 H, V, BG2 H, V, BG3 H, V */

static uint16_t s_scroll[kAxes];   /* $C9-$D4 as the frame being run began */

void Bof2WaveBeforeFrame(void)
{
    for (int a = 0; a < kAxes; a++) s_scroll[a] = (uint16_t)((g_ram[0xC9 + 2 * a] | g_ram[0xCA + 2 * a] << 8) & 0x3FF);
}

static uint16_t *Axis(int a) { return a & 1 ? &g_ppu->vScroll[a >> 1] : &g_ppu->hScroll[a >> 1]; }
/* A scroll value repeats with the tile map: a map one screen wide shows 255 as -1, and the tables rely on it. */
static int s_size = 1024;
static int Diff(unsigned a, unsigned b) { return (int)((a - b + s_size / 2) & (s_size - 1)) - s_size / 2; }
static int MapSize(int a)
{
    const int two = a & 1 ? PPU_bgTilemapHigher(g_ppu, a >> 1) : PPU_bgTilemapWider(g_ppu, a >> 1);
    return (two ? 512 : 256) * (PPU_bigTiles(g_ppu, a >> 1) ? 2 : 1);
}

static int16_t s_hold[kAxes][kLines];   /* the value to draw each line with, or -1 */

/* Lines from..to-1, without a jump among them: hold them if they wave. */
static int Still(const uint16_t *v, int axis, int from, int to)
{
    int lo = 0, hi = 0, at = 0, turns = 0, dir = 0, changes = 0;   /* relative to the first line */
    for (int i = from + 1; i < to; i++) {
        const int d = Diff(v[i], v[i - 1]);
        if (!d) continue;
        changes++;
        if (dir && (d > 0) != (dir > 0)) turns++;
        dir = d;
        at += d;
        if (at < lo) lo = at;
        if (at > hi) hi = at;
    }
#if BOF2_TEST_TOOLS
    static int log = -1;   /* BOF2_WAVE_LOG: 1 waves, 2 every moving part of a layer */
    if (log < 0) log = getenv("BOF2_WAVE_LOG") ? atoi(getenv("BOF2_WAVE_LOG")) : 0;
    const int wave = turns >= kTurns && changes >= kChanges && hi - lo <= kSpan;
    if (log > !wave && changes)
        fprintf(stderr, "[%s] f=%d map=%X BG%d%c lines=%d..%d changes=%d turns=%d range=%d..%d first=%d scroll=%d\n",
                wave ? "wave" : "split", snes_frame_counter, g_ram[0x0C99] | g_ram[0x0C9A] << 8, axis / 2 + 1,
                axis & 1 ? 'V' : 'H', from, to - 1, changes, turns, lo, hi, v[from], s_scroll[axis]);
#endif
    if (turns < kTurns || changes < kChanges || hi - lo > kSpan) return 0;
    const int base = Diff(s_scroll[axis], v[from]);
    const int still = (v[from] + (base >= lo && base <= hi ? base : (lo + hi) / 2)) & 0x3FF;
    for (int i = from; i < to; i++) s_hold[axis][i] = (int16_t)still;
    return 1;
}

static int FindWaves(void)
{
    static uint16_t v[kAxes][kLines];
    int found = 0, size[kAxes];
    ppu_rasterRenderBegin(g_ppu);
    for (int line = 0; line < kLines; line++) {
        ppu_rasterApplyLine(g_ppu, line);
        for (int a = 0; a < kAxes; a++) v[a][line] = *Axis(a) & 0x3FF;
        for (int a = 0; line == kLines / 2 && a < kAxes; a++) size[a] = MapSize(a);
    }
    ppu_rasterRenderEnd(g_ppu);
    memset(s_hold, 0xFF, sizeof s_hold);
    for (int a = 0; a < kAxes; a++) {
        int from = 0;
        s_size = size[a];
        for (int i = 1; i <= kLines; i++) {
            if (i < kLines && abs(Diff(v[a][i], v[a][i - 1])) <= kStep) continue;
            found += Still(v[a], a, from, i);
            from = i;
        }
    }
    return found;
}

void Bof2WaveDraw(int dim, SnesBeamRasterObserver *observer, void *context)
{
    const int look = !g_bof2_opt[OPT_WAVES] && g_snesrecomp_last_hdmaen && g_ppu && PpuPixelsRequested()
                  && ppu_rasterReplayReady();
    const int waves = look ? FindWaves() : 0;
    if (!waves && dim == 15) {
        snes_beam_frame_driver_draw_ppu_frame_observed(observer, context);
        return;
    }
    ppu_rasterRenderBegin(g_ppu);
    for (int line = 1; line <= kLines; line++) {
        ppu_rasterApplyLine(g_ppu, line - 1);
        const uint8_t bright = g_ppu->inidisp;
        uint16_t was[kAxes];
        for (int a = 0; waves && a < kAxes; a++) {
            was[a] = *Axis(a);
            if (s_hold[a][line - 1] >= 0) *Axis(a) = (uint16_t)s_hold[a][line - 1];
        }
        if (dim < 15 && (bright & 15)) {
            const int b = (bright & 15) * dim / 15;
            g_ppu->inidisp = (uint8_t)((bright & 0xF0) | (b ? b : 1));
        }
        if (!g_snes->disableRender || observer) ppu_renderRasterLine(g_ppu, line);
        if (observer) observer(g_ppu, (unsigned)line, context);
        g_ppu->inidisp = bright;
        for (int a = 0; waves && a < kAxes; a++) *Axis(a) = was[a];
    }
    ppu_rasterRenderEnd(g_ppu);
}
