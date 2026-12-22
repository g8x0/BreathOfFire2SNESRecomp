/* Wave effects: On (the game as it is) / Off (accessibility, for motion sickness).
 *
 * Every wavy picture in the game is a table of scroll values that HDMA writes to a layer's BGnHOFS or BGnVOFS line
 * by line; the tables are set up through one allocator ($C0:5073, 42 descriptors at $C0:5104), by maps, story scenes
 * and spells. The same descriptors also split the screen or slide bands, so the cause does not tell which is a wave:
 * the lines do. A layer's scroll is a wave when, down the 224 lines, it takes many values within kSpan pixels,
 * changes by a few pixels at a time and turns back at least twice.
 *
 * Off draws such a layer with one value on every line: the scroll the interrupt gave the layer for this picture
 * ($C9-$D4, read before the frame runs), or the middle of the wave when that lies outside it.
 *
 * Display only: the lines are drawn as the framework's beam driver draws them, with the layer's scroll set between
 * a line's register writes and its pixels; ppu_rasterRenderEnd puts the game's registers back. Saves, rewind and
 * run-ahead see the same game. BOF2_WAVE_LOG=1 (test builds) prints every wave found. */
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
static int Diff(unsigned a, unsigned b) { return (int)((a - b + 512) & 0x3FF) - 512; }

/* The value to hold a waving layer at, or -1. */
static int Still(const uint16_t *v, int axis)
{
    int lo = 0, hi = 0, at = 0, turns = 0, dir = 0, changes = 0;   /* relative to the first line */
    for (int i = 1; i < kLines; i++) {
        const int d = Diff(v[i], v[i - 1]);
        if (!d) continue;
        if (d > kStep || d < -kStep) return -1;
        changes++;
        if (dir && (d > 0) != (dir > 0)) turns++;
        dir = d;
        at += d;
        if (at < lo) lo = at;
        if (at > hi) hi = at;
    }
    if (turns < kTurns || changes < kChanges || hi - lo > kSpan) return -1;
    const int base = Diff(s_scroll[axis], v[0]);
    return (v[0] + (base >= lo && base <= hi ? base : (lo + hi) / 2)) & 0x3FF;
}

static int FindWaves(int hold[kAxes])
{
    static uint16_t v[kAxes][kLines];
    int found = 0;
    ppu_rasterRenderBegin(g_ppu);
    for (int line = 0; line < kLines; line++) {
        ppu_rasterApplyLine(g_ppu, line);
        for (int a = 0; a < kAxes; a++) v[a][line] = *Axis(a) & 0x3FF;
    }
    ppu_rasterRenderEnd(g_ppu);
    for (int a = 0; a < kAxes; a++) found += (hold[a] = Still(v[a], a)) >= 0;
#if BOF2_TEST_TOOLS
    static int log = -1;
    if (log < 0) log = getenv("BOF2_WAVE_LOG") != NULL;
    for (int a = 0; log && a < kAxes; a++)
        if (hold[a] >= 0) fprintf(stderr, "[wave] f=%d map=%X BG%d%c held=%d scroll=%d\n", snes_frame_counter,
                                  g_ram[0x0C99] | g_ram[0x0C9A] << 8, a / 2 + 1, a & 1 ? 'V' : 'H', hold[a], s_scroll[a]);
#endif
    return found;
}

void Bof2WaveDraw(int dim, SnesBeamRasterObserver *observer, void *context)
{
    int hold[kAxes];
    const int look = !g_bof2_opt[OPT_WAVES] && g_snesrecomp_last_hdmaen && g_ppu && PpuPixelsRequested()
                  && ppu_rasterReplayReady();
    const int waves = look ? FindWaves(hold) : 0;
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
            if (hold[a] >= 0) *Axis(a) = (uint16_t)hold[a];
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
