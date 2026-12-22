/* Reduce flashing: Off / On (accessibility).
 *
 * Spells, hits, transformations and story scenes flash the picture in several ways (palettes to white, the fixed
 * colour, layers off for a few frames, the master brightness), so this looks at the result and not at the cause.
 * The method is the Breath of Fire port's (its src/bof_flash.c). Every shown picture is measured in 16 x 16 pixel
 * cells. Each cell has a reference level: it drops at once when the picture gets darker and climbs back slowly. When
 * more than an eighth of the cells are clearly brighter than their reference, the whole picture is drawn darker,
 * just enough to end that, and it comes back one brightness step a picture at most, so a pattern that alternates
 * every frame does not turn into dimming that alternates. A small step (walking from dark to bright ground) is left
 * alone until the third within 60 pictures.
 *
 * A cell may brighten at once by 0.08 of full relative luminance, below the 0.10 that WCAG 2 counts as a flash;
 * from the second flash in a second on it is 0.06 and the climb is slower, or the two together pass 0.10.
 * Strong red counts as brighter than it looks, because red flashes are the more dangerous kind.
 *
 * This lowers the risk; it is not a guarantee. Small flashing areas (an eighth of the picture or less) stay, and
 * nobody has certified the result.
 *
 * Display only: the picture is drawn once more with each line's master brightness ($2100) scaled (bof2_wave.c),
 * and the game's registers are put back afterwards. Saves, rewind and run-ahead see the same game.
 *
 * Test builds: BOF2_FLASH_LOG=<file> writes, for every shown picture, the frame number, the brightness and the mean
 * linear R, G, B of each cell (tools/route/flash_meter.py reads it). */
#include "bof2_options.h"
#include "bof2_picture.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "snes/ppu.h"

extern int snes_frame_counter;
extern Ppu *g_ppu;

enum { kSize = 16, kCells = 256 / kSize * (224 / kSize), kSpare = kCells / 8 };
enum { kBig = 11, kRepeat = 3, kSecond = 60 };
static const float kStep = 0.08f;      /* a cell may brighten this much at once */
static const float kRise = 0.5f / 60;  /* and its reference climbs this much a picture */
static const float kStepAgain = 0.06f, kRiseAgain = 0.12f / 60;   /* both, while it keeps flashing */

static FILE *s_log;
static float s_lin[256];
static float s_ref[kCells];
static int s_have_ref;
static int s_last = 15;   /* the last picture's brightness */
static int s_over;        /* the last picture was too bright as drawn */
static unsigned s_picture = kSecond, s_step[kRepeat];   /* when the latest such steps began, newest first */

static void OpenLog(void)
{
    static int tried;
    if (tried) return;
    tried = 1;
    for (int i = 0; i < 256; i++) s_lin[i] = powf((float)i / 255.0f, 2.2f);
#if BOF2_TEST_TOOLS
    const char *e = getenv("BOF2_FLASH_LOG");
    if (e && *e) s_log = fopen(e, "wb");
#endif
}

static int CompareFloat(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

/* Mean linear R, G, B of the cells of the 256 x 224 middle, every second pixel each way. */
static void Cells(float out[kCells][3])
{
    const int size = kSize, cols = 256 / size, budget = g_ppu->extraLeftRight;
    for (int i = 0; i < kCells; i++) {
        float sum[3] = { 0, 0, 0 };
        for (int y = 0; y < size; y += 2) {
            const uint8_t *px = &g_ppu->renderBuffer[(size_t)(i / cols * size + y) * g_ppu->renderPitch]
                              + 4 * (budget + i % cols * size);
            for (int x = 0; x < size; x += 2, px += 8)
                for (int c = 0; c < 3; c++) sum[c] += s_lin[px[2 - c]];
        }
        for (int c = 0; c < 3; c++) out[i][c] = sum[c] / (float)(size * size / 4);
    }
}

static float Level(const float rgb[3])
{
    const float lum = 0.2126f * rgb[0] + 0.7152f * rgb[1] + 0.0722f * rgb[2];
    const float red = 0.6f * (rgb[0] - rgb[1] - rgb[2]);   /* saturated red */
    return red > lum ? red : lum;
}

static void Log(int dim)
{
    float c[kCells][3];
    uint16_t out[2 + kCells * 3];
    Cells(c);
    out[0] = (uint16_t)snes_frame_counter;
    out[1] = (uint16_t)dim;
    for (int i = 0; i < kCells * 3; i++) out[2 + i] = (uint16_t)(c[i / 3][i % 3] * 65535.0f);
    fwrite(out, sizeof out, 1, s_log);
}

int Bof2FlashMeasure(void)
{
    const int on = g_bof2_opt[OPT_FLASH];
    OpenLog();
    if ((!on && !s_log) || !g_ppu || !g_ppu->renderBuffer) return 15;
    int dim = 15;
    if (on) {
        float rgb[kCells][3], lv[kCells], gain[kCells];
        const int again = s_picture - s_step[1] < kSecond;   /* the second flash within a second, or a later one */
        Cells(rgb);
        for (int i = 0; i < kCells; i++) {
            lv[i] = Level(rgb[i]);
            if (!s_have_ref) s_ref[i] = lv[i];
            const float top = s_ref[i] + (again ? kStepAgain : kStep);
            gain[i] = lv[i] > top ? top / lv[i] : 1.0f;
        }
        s_have_ref = 1;
        qsort(gain, kCells, sizeof gain[0], CompareFloat);
        /* The master brightness scales the picture before the display's gamma. Rounded down, and never to black. */
        dim = (int)(15.0f * powf(gain[kSpare], 1.0f / 2.2f) + 0.001f);
        if (dim < 1) dim = 1;
        s_picture++;
        if (dim < 15 && !s_over) {
            memmove(s_step + 1, s_step, sizeof s_step - sizeof s_step[0]);
            s_step[0] = s_picture;
        }
        s_over = dim < 15;
        if (s_last == 15 && dim > kBig && s_picture - s_step[kRepeat - 1] >= kSecond) dim = 15;
        if (dim > s_last + 1) dim = s_last + 1;
        s_last = dim;
        const float shown = powf((float)dim / 15.0f, 2.2f);
        for (int i = 0; i < kCells; i++) {
            const float now = lv[i] * shown, up = s_ref[i] + (again ? kRiseAgain : kRise);
            s_ref[i] = now < up ? now : up;
        }
    }
    if (dim == 15 && s_log) Log(15);
    return dim;
}

int Bof2FlashDim(void) { return g_bof2_opt[OPT_FLASH] ? s_last : 15; }

void Bof2FlashReset(void)
{
    s_have_ref = 0;
    s_last = 15;
}

void Bof2PictureDraw(SnesBeamRasterObserver *observer, void *context)
{
    Bof2WaveDraw(15, observer, context);
    if (!PpuPixelsRequested()) return;
    const int dim = Bof2FlashMeasure();
    if (dim == 15) return;
    Bof2WaveDraw(dim, observer, context);
    if (s_log) Log(dim);
}
