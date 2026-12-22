/* Smooth motion: pictures between two 60 Hz frames on faster screens. Off by default. docs/SMOOTH_MOTION.md.
 *
 * The host keeps the last shown fields as records (snesrecomp docs/SMOOTH_MOTION.md) and, while the option is on, asks
 * for a picture at alpha between frame N-1 and frame N. This file draws N's record again with everything that moved put
 * back by (1 - alpha) of its last step, at 1/k of a pixel. Nothing is blended and nothing is invented: an in-between
 * only ever shows N's own content, moved. At alpha 1 it is frame N exactly.
 *
 *   layers   line by line, the step of the layer's scroll between the two records. A scroll repeats with the tile map,
 *            so a pattern that starts over at its end still counts as one small step. A line moves only when both
 *            records show the same kind of picture on it and neither is dark.
 *   sprites  matched to the object that drew them. The game's sprite builder ($C0:580A) calls $C0:5954 once an object,
 *            with X = the object; its sprites follow one another ($80 - $A9 are written so far) in the list at $7E:0100.
 *            Two hooks that only read note who drew what; the list that equals the record's OAM is the one that belongs
 *            to it. A sprite moves by its object's step on the screen, so walking animation and turning do not matter.
 *            The leader's step on the screen is 0 (the camera follows), so they stand exactly where the game draws them.
 *            Sprites no object drew never move.
 *   Mode 7   the game has none: it never writes a Mode 7 matrix other than to multiply.
 *   cuts     nothing moves across a change of map or of mode (menu, battle, ...), or where the host dropped its history
 *            (reset, state loaded, rewind). A single layer or object does not move by a step over kReach pixels.
 *
 * k follows the screen: 2 at 120 Hz, 3 at 144 to 165 Hz, 4 at 240 Hz and at 75 to 90 Hz.
 *
 * Presentation only: the game runs the same frames with the option on or off.
 *
 * Test builds: BOF2_MOTION_HZ=<hz> stands in for the screen's refresh rate, BOF2_MOTION_TEST=<dir> draws each shown
 * field at alpha 1 and checks it against the field, dot by dot, and writes motion.csv; with BOF2_MOTION_FROM and _TO the
 * pictures a screen of that rate would get in those frames are written as well. */
#include "bof2_motion.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bof2_options.h"
#include "common_rtl.h"
#include "host_main.h"
#include "snes/ppu.h"
#include "snes_motion.h"

extern Ppu *g_ppu;

enum {
    kReach = 16,                          /* larger steps are cuts: doors, warps */
    kSlots = 128, kBuilds = 8,
    kStaging = 0x0100, kLeft = 0xA9,      /* sprites being written; how many are left, from $80 */
    kHookObject = 0xC05954, kHookBuilt = 0xC05862,
    kMode = 0x0C80, kMap = 0x0C99,
};

static double s_refresh, s_test_hz;

static uint16_t W(uint32_t a) { return (uint16_t)(g_ram[a] | g_ram[a + 1] << 8); }
static int Active(void) { return g_bof2_opt[OPT_MOTION]; }

/* ---- who drew which sprite -------------------------------------------------------------------------------------- */

typedef struct Emit { uint16_t obj; int16_t x, y; uint8_t first; } Emit;
typedef struct Build { unsigned n, end; int closed; Emit e[kSlots]; uint8_t oam[kSlots * 4]; } Build;
static Build s_builds[kBuilds];
static unsigned s_build;

static unsigned Written(void) { const unsigned left = g_ram[kLeft]; return left > 0x80 ? 0 : 0x80 - left; }

uint32 Bof2MotionObject(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    Build *b = &s_builds[s_build];
    if (b->closed) {
        b = &s_builds[s_build = (s_build + 1) % kBuilds];
        b->n = 0;
        b->closed = 0;
    }
    if (b->n >= kSlots) return 0;
    const unsigned x = cpu->X & 0xFFFF;
    const int fixed = g_ram[(x + 0x19) & 0xFFFF] & 0x40;   /* its place is on the screen, not on the map */
    b->e[b->n++] = (Emit){ (uint16_t)x, (int16_t)(W(x + 6) - (fixed ? 0 : W(0x0E53))),
                           (int16_t)(W(x + 9) - (fixed ? 0 : W(0x0E55))), (uint8_t)Written() };
    return 0;
}

uint32 Bof2MotionBuilt(CpuState *cpu, uint32 pc24)
{
    (void)cpu; (void)pc24;
    Build *b = &s_builds[s_build];
    if (b->closed) return 0;
    b->end = Written();
    memcpy(b->oam, &g_ram[kStaging], sizeof b->oam);
    b->closed = 1;
    return 0;
}

typedef struct Game {
    uint16_t map;
    uint8_t mode, owned;
    uint16_t owner[kSlots];
    int16_t x[kSlots], y[kSlots];
} Game;
_Static_assert(sizeof(Game) <= BOF2_MOTION_GAME_BYTES, "BOF2_MOTION_GAME_BYTES");

static void TestField(const SnesMotionRecord *r);

static int s_over_now, s_over_on;   /* something was painted over the picture: this field's; the latest record's */

void Bof2MotionCapture(struct SnesMotionRecord *r)
{
    s_over_on = s_over_now;
    s_over_now = 0;
    Game *g = r->game;
    if (!g) return;
    g->map = W(kMap);
    g->mode = g_ram[kMode];
    for (unsigned back = 0; back < kBuilds && !r->refused && r->oam[0]; back++) {
        const Build *b = &s_builds[(s_build - back) % kBuilds];
        if (!b->closed || !b->n || memcmp(b->oam, r->oam[0], b->end * 4u)) continue;
        for (unsigned i = 0; i < b->n; i++)
            for (unsigned s = b->e[i].first; s < (i + 1 < b->n ? b->e[i + 1].first : b->end) && s < kSlots; s++) {
                g->owner[s] = b->e[i].obj;
                g->x[s] = b->e[i].x;
                g->y[s] = b->e[i].y;
            }
        g->owned = 1;
        break;
    }
    TestField(r);
}

int Bof2MotionRecord(void) { return Active(); }

/* ---- a picture between two records ------------------------------------------------------------------------------- */

typedef struct Plan {
    double c;                                                 /* half an output dot: round to the nearest 1/k */
    float mx[kSnesMotionLines][4], my[kSnesMotionLines][4];   /* how far each layer is put back */
    float sx[kSlots], sy[kSlots];                             /* and each sprite */
    uint8_t line[kSnesMotionLines], sprite[kSlots];
    int layers, sprites;
    const char *cut;                                          /* why nothing moves */
} Plan;

static int Wrap(int d, int size) { return ((d + size / 2) & (size - 1)) - size / 2; }
static int Dark(const SnesRenderRegisters *g) { return (g->inidisp & 0x80) || !(g->inidisp & 0x0F); }

static int SamePicture(const SnesRenderRegisters *a, const SnesRenderRegisters *b)
{
    return a->bgmode == b->bgmode && !memcmp(a->bgXsc, b->bgXsc, 4) && a->bgTileAdr == b->bgTileAdr && a->obsel == b->obsel
        && !memcmp(a->screenEnabled, b->screenEnabled, sizeof a->screenEnabled);
}

static int MakePlan(const SnesMotionRecord *n, const SnesMotionRecord *p, double alpha, unsigned k, Plan *pl)
{
    memset(pl, 0, sizeof *pl);
    pl->c = 0.5 / (double)k;
    const double back = 1.0 - alpha;
    const Game *gn = n->game, *gp = p->game;
    if (!gn || !gp) { pl->cut = "no data"; return 0; }
    if (gn->map != gp->map) { pl->cut = "map"; return 0; }
    if (gn->mode != gp->mode) { pl->cut = "mode"; return 0; }
    if (n->width != p->width) { pl->cut = "width"; return 0; }
    for (unsigned y = 0; y < kSnesMotionLines; y++) {
        const SnesRenderRegisters *rn = &n->regs[y], *rp = &p->regs[y];
        const int mode = rn->bgmode & 7, layers = mode == 0 ? 4 : mode == 1 ? 3 : 2;
        if (mode == 7 || Dark(rn) || Dark(rp) || !SamePicture(rn, rp)) continue;
        for (int l = 0; l < layers; l++) {
            const int big = rn->bgmode >> (4 + l) & 1 ? 2 : 1;
            const int dx = Wrap(rn->hScroll[l] - rp->hScroll[l], (rn->bgXsc[l] & 1 ? 512 : 256) * big);
            const int dy = Wrap(rn->vScroll[l] - rp->vScroll[l], (rn->bgXsc[l] & 2 ? 512 : 256) * big);
            if ((!dx && !dy) || abs(dx) > kReach || abs(dy) > kReach) continue;
            pl->mx[y][l] = (float)(back * dx);
            pl->my[y][l] = (float)(back * dy);
            pl->line[y] = 1;
            pl->layers++;
        }
    }
    for (unsigned s = 0; gn->owned && gp->owned && s < kSlots; s++) {
        unsigned t = 0;
        if (!gn->owner[s]) continue;
        while (t < kSlots && gp->owner[t] != gn->owner[s]) t++;
        if (t == kSlots) continue;
        const int dx = Wrap(gn->x[s] - gp->x[t], 4096), dy = Wrap(gn->y[s] - gp->y[t], 4096);
        if ((!dx && !dy) || abs(dx) > kReach || abs(dy) > kReach) continue;
        pl->sx[s] = (float)(back * dx);
        pl->sy[s] = (float)(back * dy);
        pl->sprite[s] = 1;
        pl->sprites++;
    }
    if (!pl->layers && !pl->sprites) { pl->cut = "still"; return 0; }
    return 1;
}

/* A layer put back by m, seen at the middle of the output dot. */
static void LineFn(void *context, const SnesMotionRecord *record, const SnesMotionPhase *ph, unsigned y, SnesRenderRegisters *regs)
{
    (void)record;
    const Plan *pl = context;
    if (!pl->line[y]) return;
    for (int l = 0; l < 4; l++) {
        if (pl->mx[y][l] != 0) regs->hScroll[l] = (uint16_t)(regs->hScroll[l] + (int)floor(ph->fx + pl->c - pl->mx[y][l]));
        if (pl->my[y][l] != 0) regs->vScroll[l] = (uint16_t)(regs->vScroll[l] + (int)floor(ph->fy + pl->c - pl->my[y][l]));
    }
}

static void OamFn(void *context, const SnesMotionRecord *record, const SnesMotionPhase *ph, unsigned first_y,
                  uint16_t oam[256], uint8_t high_oam[32])
{
    (void)record; (void)first_y;
    const Plan *pl = context;
    for (unsigned s = 0; s < kSlots; s++) {
        if (!pl->sprite[s] || oam[2 * s] >> 8 == 0xE0) continue;
        const unsigned sh = (s & 3) * 2;
        const int x = ((oam[2 * s] & 0xFF) | (high_oam[s >> 2] >> sh & 1) << 8) - (int)floor(ph->fx + pl->c + pl->sx[s]);
        const int y = (oam[2 * s] >> 8) - (int)floor(ph->fy + pl->c + pl->sy[s]);
        oam[2 * s] = (uint16_t)((x & 0xFF) | (y & 0xFF) << 8);
        high_oam[s >> 2] = (uint8_t)((high_oam[s >> 2] & ~(1u << sh)) | (unsigned)(x >> 8 & 1) << sh);
    }
}

/* Side areas the PPU did not draw (black, or the blurred battle sides) come from the field as shown. */
static void OwnSides(const SnesMotionRecord *n, uint8_t *dst, size_t pitch, const uint8_t *field, size_t field_pitch, unsigned k)
{
    const int left = n->frame_left - n->side_left, right = n->frame_left + 256 + n->side_right;
    if (!field || (left <= 0 && right >= n->width)) return;
    for (int y = 0; y < n->height; y++) {
        const uint32_t *from = (const uint32_t *)(field + (size_t)y * field_pitch);
        uint32_t *to = (uint32_t *)(dst + (size_t)y * k * pitch);
        for (int x = 0; x < n->width; x++)
            if (x < left || x >= right) for (unsigned i = 0; i < k; i++) to[(size_t)x * k + i] = from[x];
        for (unsigned i = 1; i < k; i++) {
            if (left > 0) memcpy(dst + ((size_t)y * k + i) * pitch, to, (size_t)left * k * 4);
            if (right < n->width) memcpy(dst + ((size_t)y * k + i) * pitch + (size_t)right * k * 4, to + (size_t)right * k, (size_t)(n->width - right) * k * 4);
        }
    }
}

/* What is painted on the finished picture (bof2_panel.c: enemy HP, notes, the GBA battle screen) is not in the record.
 * Its pixels are found by comparing the picture before and after, and laid over the in-between pictures. */
static uint32_t *s_before;
static uint8_t *s_over;
static size_t s_over_cap;
static int s_over_w;

void Bof2MotionBeforePanels(void)
{
    s_over_w = 0;
    if (!Active()) return;
    const int w = 256 + 2 * g_ppu->extraLeftRight;
    const size_t need = (size_t)w * 224;
    if (need > s_over_cap) {
        free(s_before); free(s_over);
        s_before = malloc(need * 4); s_over = malloc(need);
        s_over_cap = s_before && s_over ? need : 0;
        if (!s_over_cap) return;
    }
    for (int y = 0; y < 224; y++) memcpy(s_before + (size_t)y * w, g_ppu->renderBuffer + (size_t)y * g_ppu->renderPitch, (size_t)w * 4);
    s_over_w = w;
}

void Bof2MotionAfterPanels(void)
{
    s_over_now = 0;
    for (int y = 0; y < 224 && s_over_w; y++) {
        const uint32_t *now = (const uint32_t *)(g_ppu->renderBuffer + (size_t)y * g_ppu->renderPitch), *was = s_before + (size_t)y * s_over_w;
        uint8_t *over = s_over + (size_t)y * s_over_w;
        for (int x = 0; x < s_over_w; x++) s_over_now |= over[x] = ((now[x] ^ was[x]) & 0xFFFFFF) != 0;
    }
}

static void Overlay(uint8_t *dst, size_t pitch, const uint8_t *field, size_t field_pitch, int w, int h, unsigned k)
{
    if (!s_over_on || !field || w != s_over_w) return;
    for (int y = 0; y < h && y < 224; y++) {
        const uint8_t *over = s_over + (size_t)y * w;
        const uint32_t *from = (const uint32_t *)(field + (size_t)y * field_pitch);
        for (int x = 0; x < w; x++) {
            if (!over[x]) continue;
            for (unsigned j = 0; j < k; j++) {
                uint32_t *to = (uint32_t *)(dst + ((size_t)y * k + j) * pitch) + (size_t)x * k;
                for (unsigned i = 0; i < k; i++) to[i] = from[x];
            }
        }
    }
}

/* 0: nothing moves (or it cannot be drawn), and the host shows frame N as it is. */
static int DrawAt(uint8_t *dst, size_t pitch, const uint8_t *field, size_t field_pitch, int w, int h, unsigned k, double alpha,
                  int force, Plan *pl, SnesMotionRenderStats *st)
{
    const SnesMotionRecord *n = SnesMotionLatest(), *p = SnesMotionPrevious();
    static Plan own;
    if (!pl) pl = &own;
    memset(pl, 0, sizeof *pl);
    if (!n || n->refused || n->width != w || n->height != h) { pl->cut = "record"; return 0; }
    if (!p || p->refused) { pl->cut = "history"; return 0; }
    if (!MakePlan(n, p, alpha < 0 ? 0 : alpha > 1 ? 1 : alpha, k, pl)) {
        if (!force) return 0;
        const char *cut = pl->cut;
        memset(pl, 0, sizeof *pl);
        pl->cut = cut;
        pl->c = 0.5 / (double)k;
    }
    const SnesMotionTransform t = { .line = LineFn, .oam = OamFn };
    if (!SnesMotionRender(n, k, &t, pl, dst, pitch, st)) return 0;
    OwnSides(n, dst, pitch, field, field_pitch, k);
    Overlay(dst, pitch, field, field_pitch, w, h, k);
    return 1;
}

/* ---- the host's presentation hooks -------------------------------------------------------------------------------- */

double Bof2MotionPresentationHz(double refresh)
{
    if (refresh > 0) s_refresh = refresh;
    if (s_test_hz > 0) s_refresh = s_test_hz;
    return Active() && s_refresh >= 65 ? s_refresh : 0;   /* a 60 Hz screen already shows every frame once */
}

int Bof2MotionPresentationVsync(void) { return Active(); }

static int ScaleFor(double hz) { return hz < 65 ? 1 : hz < 100 ? 4 : hz < 130 ? 2 : hz < 200 ? 3 : 4; }

int Bof2MotionPresentScale(int w, int h)
{
    (void)w; (void)h;
    return Active() ? ScaleFor(s_refresh) : 1;
}

int Bof2MotionDrawFrameScaled(uint8_t *dst, size_t pitch, const uint8_t *field, int w, int h, int k, double alpha)
{
    if (!Active() || alpha >= 1 || k < 2) return 0;
    return DrawAt(dst, pitch, field, (size_t)w * 4, w, h, (unsigned)k, alpha, 0, NULL, NULL);
}

void Bof2MotionApply(void)
{
    static int was;
    const int on = Active();
#if BOF2_TEST_TOOLS
    if (getenv("BOF2_MOTION_HZ")) s_test_hz = atof(getenv("BOF2_MOTION_HZ"));
#endif
    if (on == was) return;
    was = on;
    memset(s_builds, 0, sizeof s_builds);
    s_builds[s_build = 0].closed = 1;
    Bof2Arm(kHookObject, on);
    Bof2Arm(kHookBuilt, on);
    snesrecomp_desktop_request_clock_reset();
}

/* ---- BOF2_MOTION_TEST --------------------------------------------------------------------------------------------- */

#if BOF2_TEST_TOOLS
static void WritePpm(const char *path, const uint8_t *px, size_t pitch, int w, int h)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t *c = px + (size_t)y * pitch + (size_t)x * 4, rgb[3] = { c[2], c[1], c[0] };
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}

static void TestField(const SnesMotionRecord *r)
{
    static const char *dir;
    static int init, from = -1, to = -1;
    static unsigned long fields, shows;
    static FILE *log;
    static uint8_t *buf;
    static size_t cap;
    static double hz;
    char path[1200];
    if (!init) {
        init = 1;
        dir = getenv("BOF2_MOTION_TEST");
        if (getenv("BOF2_MOTION_FROM")) from = atoi(getenv("BOF2_MOTION_FROM"));
        if (getenv("BOF2_MOTION_TO")) to = atoi(getenv("BOF2_MOTION_TO"));
        hz = s_test_hz > 0 ? s_test_hz : 120;
        if (dir) {
            snprintf(path, sizeof path, "%s/motion.csv", dir);
            log = fopen(path, "w");
            if (log) fprintf(log, "frame,map,mode,bgmode,cut,layers,sprites,owned,identity,draws,ms\n");
        }
    }
    if (!log || !g_ppu || !g_ppu->renderBuffer) return;
    const unsigned k = (unsigned)ScaleFor(hz) < 2 ? 2 : (unsigned)ScaleFor(hz);
    const int w = r->width, h = r->height;
    const size_t pitch = (size_t)w * k * 4, need = pitch * (size_t)h * k;
    if (need > cap) { free(buf); buf = malloc(need); cap = buf ? need : 0; }
    if (!buf) return;
    const Game *g = r->game;
    Plan pl;
    SnesMotionRenderStats st = { 0 };
    const uint8_t *field = g_ppu->renderBuffer;
    int id = -1;
    if (DrawAt(buf, pitch, field, g_ppu->renderPitch, w, h, k, 1.0, 1, &pl, &st)) {
        id = 1;
        for (int y = 0; y < h * (int)k && id; y++) {
            const uint32_t *o = (const uint32_t *)(buf + (size_t)y * pitch), *fr = (const uint32_t *)(field + (size_t)(y / (int)k) * g_ppu->renderPitch);
            for (int x = 0; x < w * (int)k; x++) if ((o[x] ^ fr[x / (int)k]) & 0xFFFFFF) { id = 0; break; }
        }
    }
    const int dump = from >= 0 && (int)r->frame >= from && (int)r->frame <= (to >= 0 ? to : from);
    static int bad;
    const int show_bad = !id && bad++ < 6;
    if (dump || show_bad) {
        snprintf(path, sizeof path, "%s/f%06u.ppm", dir, r->frame);
        WritePpm(path, field, g_ppu->renderPitch, w, h);
    }
    if (show_bad) {
        snprintf(path, sizeof path, "%s/f%06u_bad.ppm", dir, r->frame);
        WritePpm(path, buf, pitch, w * (int)k, h * (int)k);
    }
    /* what a screen of this rate shows from frame N-1 up to frame N */
    int drawn = 0;
    fields++;
    double ms = 0;
    for (double at; at = (double)shows * 60.0988 / hz, at < (double)fields; shows++) {
        const double alpha = at - (double)(fields - 1);
        memset(&st, 0, sizeof st);
        const int ok = DrawAt(buf, pitch, field, g_ppu->renderPitch, w, h, k, alpha, 0, &pl, &st);
        drawn += ok;
        ms += st.plan_ms + st.render_ms + st.gather_ms;
        if (dump) {
            if (!ok) DrawAt(buf, pitch, field, g_ppu->renderPitch, w, h, k, 1.0, 1, NULL, NULL);
            snprintf(path, sizeof path, "%s/s%07lu_f%06u_a%03d.ppm", dir, shows, r->frame, (int)(alpha * 1000));
            WritePpm(path, buf, pitch, w * (int)k, h * (int)k);
        }
    }
    MakePlan(r, SnesMotionPrevious() ? SnesMotionPrevious() : r, 0.5, k, &pl);
    fprintf(log, "%u,%X,%u,%u,%s,%d,%d,%d,%d,%d,%.2f\n", r->frame, g ? g->map : 0, g ? g->mode : 0, r->regs[100].bgmode & 7,
            pl.cut ? pl.cut : "", pl.layers, pl.sprites, g ? g->owned : 0, id, drawn, ms);
    fflush(log);
}
#else
static void TestField(const SnesMotionRecord *r) { (void)r; }
#endif
