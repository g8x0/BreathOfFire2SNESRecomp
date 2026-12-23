/* See bof2_panel.h. */
#include "bof2_panel.h"
#include "bof2_motion.h"

#include <stdlib.h>
#include <string.h>

#include "bof2_lang.h"
#include "bof2_options.h"
#include "bof2_picture.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes/snes.h"

extern Ppu *g_ppu;
extern Snes *g_snes;

enum { CHARS = 0x185A1 };   /* ROM: the two BG3 tiles, top and bottom, of each letter code; $C3:AB0F reads it */

Bof2Line g_bof2_line[224];
static uint8 s_gain[224];   /* line brightness times "Reduce flashing", 0-255 */
static int s_left, s_width;

/* The enemies are where the original has them in every translation. The other two read the original's menus and tables. */
int Bof2PanelsWanted(void) { return Bof2EnemyHpWanted() || (Bof2StockCode() && (Bof2MenuInfoWanted() || Bof2GbaUiWanted())); }

void Bof2PanelRecord(const Ppu *ppu, unsigned line, void *context)
{
    (void)context;
    if (line < 1 || line > 224) return;
    g_bof2_line[line - 1] = (Bof2Line){ ppu->bgmode, ppu->inidisp & 0x80 ? 0 : ppu->inidisp & 15,
        ppu->screenEnabled[0] | ppu->screenEnabled[1], ppu->bgXsc[2], ppu->hScroll[2], ppu->vScroll[2] };
}

int Bof2SideWidth(void) { return g_ppu->extraLeftRight; }

static uint32 *At(int x, int y)
{
    x += s_left;
    if (y < 0 || y > 223 || x < 0 || x >= s_width) return NULL;
    return (uint32 *)(g_ppu->renderBuffer + (size_t)y * g_ppu->renderPitch) + x;
}

static uint32 Rgb(unsigned c, int gain)
{
    uint32 out = 0;
    for (int i = 0; i < 3; i++) {
        const unsigned v = c >> 5 * i & 31;
        out |= (v << 3 | v >> 2) * gain / 255 << (16 - 8 * i);
    }
    return out;
}

void Bof2Plot(int x, int y, unsigned colour)
{
    uint32 *p = At(x, y);
    if (p && !(colour & BOF2_NONE)) *p = (*p & 0xFF000000u) | Rgb(colour, s_gain[y]);
}

void Bof2PlotRgb(int x, int y, uint32 rgb)
{
    uint32 *p = At(x, y), out = 0;
    if (!p) return;
    for (int i = 0; i < 24; i += 8) out |= (rgb >> i & 255) * s_gain[y] / 255 << i;
    *p = (*p & 0xFF000000u) | out;
}

void Bof2PlotAdd(int x, int y, unsigned colour)
{
    uint32 *p = At(x, y);
    if (!p) return;
    const uint32 a = *p, b = Rgb(colour, s_gain[y]), top = 255u * s_gain[y] / 255;
    uint32 out = a & 0xFF000000u;
    for (int i = 0; i < 24; i += 8) {
        const uint32 v = (a >> i & 255) + (b >> i & 255);
        out |= (v > top ? top : v) << i;
    }
    *p = out;
}

uint32 Bof2PixelGet(int x, int y) { const uint32 *p = At(x, y); return p ? *p & 0xFFFFFF : 0; }

void Bof2Fill(int x, int y, int w, int h, unsigned colour)
{
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) Bof2Plot(x + i, y + j, colour);
}

unsigned Bof2TilePixel(unsigned tile, int x, int y)
{
    const uint16 w = g_ppu->vram[(PPU_bgTileAdr(g_ppu, 2) + tile * 8 + (unsigned)y) & 0x7FFF];
    return (w >> (7 - x) & 1) | (w >> (15 - x) & 1) << 1;
}

int Bof2TextPixel(int x, int y)
{
    if (x < 0 || x > 255 || y < 0 || y > 223) return 0;
    const Bof2Line *l = &g_bof2_line[y];
    if (!(l->on & 4)) return 0;
    const int bx = (x + l->bg3x) & 511, by = (y + 1 + l->bg3y) & 511;
    unsigned map = (l->bg3sc & 0xFCu) << 8;
    if (bx > 255 && l->bg3sc & 1) map += 0x400;
    if (by > 255 && l->bg3sc & 2) map += l->bg3sc & 1 ? 0x800 : 0x400;
    const uint16 e = g_ppu->vram[(map + (by >> 3 & 31) * 32 + (bx >> 3 & 31)) & 0x7FFF];
    return Bof2TilePixel(e & 0x3FF, e & 0x4000 ? 7 - (bx & 7) : bx & 7, e & 0x8000 ? 7 - (by & 7) : by & 7) != 0;
}

void Bof2Tile(unsigned tile, int pal, int x, int y, unsigned outline)
{
    if (!(outline & BOF2_NONE))
        for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++)
            if ((Bof2TilePixel(tile, i, j) & 3) == 1 || Bof2TilePixel(tile, i, j) == 2)
                for (int k = 0; k < 9; k++) Bof2Plot(x + i + k % 3 - 1, y + j + k / 3 - 1, outline);
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
        const unsigned p = Bof2TilePixel(tile, i, j);
        /* Colour 3 is the window's inside; on the picture itself only the letter is wanted. */
        if (p && (p != 3 || (outline & BOF2_NONE))) Bof2Plot(x + i, y + j, g_ppu->cgram[pal * 4 + p] & 0x7FFF);
    }
}

unsigned Bof2BoldTile(unsigned c)
{
    return c == '+' ? 4 : c == '-' ? 6 : c >= 'a' && c <= 'n' ? c - 'a' + 0x12 : c >= 'o' && c <= 'z' ? c - 'o' + 0x22 : c;
}

int Bof2BoldText(const char *text, int pal, int x, int y, unsigned outline)
{
    const int x0 = x;
    for (int pass = outline & BOF2_NONE ? 1 : 0; pass < 2; pass++) {
        x = x0;
        for (const char *s = text; *s; s++, x += 8) {
            const unsigned c = (uint8)*s, tile = Bof2BoldTile(c);
            if (c == ' ') continue;
            if (pass) {
                for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
                    const unsigned p = Bof2TilePixel(tile, i, j);
                    if (p == 1 || p == 2) Bof2Plot(x + i, y + j, g_ppu->cgram[pal * 4 + p] & 0x7FFF);
                }
            } else Bof2Tile(tile, pal, x, y, outline);
        }
    }
    return x - x0;
}

int Bof2ThinText(const char *text, int pal, int x, int y)
{
    const int x0 = x;
    const uint8 *t = g_snes->cart->rom + CHARS;
    for (const char *s = text; *s; s++, x += 8) {
        const uint8 *e = t + 4 * (uint8)*s;
        for (int half = 0; half < 2; half++) {
            const unsigned tile = e[2 * half] | (e[2 * half + 1] & 3) << 8;
            for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
                const unsigned p = Bof2TilePixel(tile, i, j);
                if (tile && (p == 1 || p == 2)) Bof2PlotAdd(x + i, y + 8 * half + j, g_ppu->cgram[pal * 4 + p] & 0x7FFF);
            }
        }
    }
    return x - x0;
}

void Bof2Window(int x, int y, int w, int h)
{
    enum { CORNER = 9, TOP = 10, SIDE = 11, INSIDE = 3 };
    for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) {
        const int edge_y = r == 0 || r == h - 1, edge_x = c == 0 || c == w - 1;
        const unsigned tile = edge_x && edge_y ? CORNER : edge_y ? TOP : edge_x ? SIDE : INSIDE;
        const int fx = c == w - 1, fy = r == h - 1;
        for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
            const unsigned p = Bof2TilePixel(tile, fx ? 7 - i : i, fy ? 7 - j : j);
            if (p) Bof2PlotAdd(x + 8 * c + i, y + 8 * r + j, g_ppu->cgram[p] & 0x7FFF);
        }
    }
}

void Bof2PanelsDraw(void)
{
    if (!Bof2PanelsWanted() || !g_ppu || !g_ppu->renderBuffer || !PpuPixelsRequested()) return;
    s_left = g_ppu->extraLeftRight;
    s_width = 256 + 2 * s_left;
    const int dim = Bof2FlashDim();
    for (int y = 0; y < 224; y++) s_gain[y] = (uint8)(g_bof2_line[y].bright * dim * 255 / 225);
    Bof2MotionBeforePanels();
    if (Bof2EnemyHpWanted()) Bof2EnemyHpDraw();
    if (Bof2MenuInfoWanted()) Bof2MenuInfoDraw();
    if (Bof2GbaUiWanted()) Bof2GbaUiDraw();
    Bof2MotionAfterPanels();
}
