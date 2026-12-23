/* Enemy HP in battle: off, bars, bars with numbers.
 *
 * A small copy of the party's own gauge under each enemy, and the HP left in the game's bold digits.
 *
 * Enemies are five blocks of $80 bytes from $1400: +$00 not 0 while the enemy is there, +$06 x and +$09 y of the
 * point it stands on, +$48 HP, +$4A most HP. The bar follows that point, so it is right in every formation and moves
 * with an enemy that jumps or is pushed. It shows only where the enemy can be seen: a sprite of the current picture
 * has to stand on the point, windows (BG3) and the sprites in front of the enemy (the party, the damage numbers) stay in
 * front of the bar, and while a spell or a scene has the screen (BG2 on, the ground gone, or not the battle's picture
 * mode) there is no bar.
 *
 * Three enemies have 65535 HP, which means "cannot be beaten"; they show an empty gauge and ???. */
#include "bof2_panel.h"

#include <stdio.h>
#include <string.h>

#include "bof2_lang.h"
#include "bof2_options.h"
#include "common_rtl.h"
#include "snes/ppu.h"

extern Ppu *g_ppu;

enum { MODE = 0x0C80, BATTLE = 8, ENEMY = 0x1400, SIZE = 0x80, X = 6, Y = 9, HP = 0x48, MOST = 0x4A };
enum { INSIDE = 26, NEVER = 0xFFFF, BOX = 151 };   /* inside of the gauge, pixels; top of the battle's box */
enum { INK = 0x0000, RIM = 0x5294, EMPTY = 0x1084 };

static uint16 W(uint32 a) { return (uint16)(g_ram[a] | g_ram[a + 1] << 8); }

/* The first sprite there, counted from 1; the first in the list is the one in front. */
static uint8 s_front[224][256];   /* one that can stay in front of the bars */
static uint8 s_enemy[224][256];   /* an enemy's */
static int s_behind;              /* where this enemy is in the list: what comes later lies behind it, as a raft does */
static int s_drawn;               /* tests */
static int s_shown[5], s_most[5]; /* the gauge runs down to the enemy's HP */

/* Enemies use the last four sprite palettes; the party, the numbers and most effects the first four. */
static void Sprites(void)
{
    static const uint8 kSmall[8] = { 8, 8, 8, 16, 16, 32, 16, 16 }, kLarge[8] = { 16, 32, 64, 32, 64, 64, 32, 32 };
    memset(s_front, 0, sizeof s_front);
    memset(s_enemy, 0, sizeof s_enemy);
    for (int i = 0; i < 128; i++) {
        const uint16 a = g_ppu->oam[2 * i], b = g_ppu->oam[2 * i + 1];
        const int hi = g_ppu->highOam[i >> 2] >> (i & 3) * 2 & 3, size = (hi & 2 ? kLarge : kSmall)[PPU_objSize(g_ppu)];
        const int x0 = (a & 255) - (hi & 1 ? 256 : 0), y0 = a >> 8;
        uint8 (*to)[256] = b & 0x0800 ? s_enemy : s_front;
        for (int y = 0; y < size; y++) {
            const int sy = (y0 + y) & 255, ty = b & 0x8000 ? size - 1 - y : y;
            if (sy > 223) continue;
            for (int x = 0; x < size; x++) {
                const int sx = x0 + x, tx = b & 0x4000 ? size - 1 - x : x;
                if (sx < 0 || sx > 255) continue;
                const unsigned tile = ((b & 0xF0) + (ty >> 3 << 4) & 0xF0) | ((b + (tx >> 3)) & 15);
                const unsigned at = (b & 0x100 ? PPU_objTileAdr2(g_ppu) : PPU_objTileAdr1(g_ppu)) + tile * 16 + (ty & 7);
                const uint16 p = g_ppu->vram[at & 0x7FFF] | g_ppu->vram[(at + 8) & 0x7FFF];
                if ((p | p >> 8) >> (7 - (tx & 7)) & 1 && !to[sy][sx]) to[sy][sx] = (uint8)(i + 1);
            }
        }
    }
}

static int Standing(int x, int y)
{
    int n = 0;
    s_behind = 129;
    for (int j = y - 24; j < y; j++) for (int i = x - 10; i < x + 10; i++)
        if (j >= 0 && j < 224 && i >= 0 && i < 256 && s_enemy[j][i]) {
            n++;
            if (s_enemy[j][i] < s_behind) s_behind = s_enemy[j][i];
        }
    return n >= 24;
}

static void Dot(int x, int y, unsigned colour)
{
    if (x < 0 || x > 255 || y < 0 || y > 223 || (s_front[y][x] && s_front[y][x] < s_behind) || Bof2TextPixel(x, y)) return;
    Bof2Plot(x, y, colour);
}

/* The gauge of the party's window in small: rounded rim, black gap, a bar lit from above. Green, yellow, red. */
static void Gauge(int x, int y, int lit)
{
    static const uint16 kBar[3][3] = { { 0x2BE7, 0x0340, 0x0200 }, { 0x3FFF, 0x033F, 0x01D7 }, { 0x3DFF, 0x001F, 0x0012 } };
    const uint16 *c = kBar[lit * 2 > INSIDE ? 0 : lit * 4 > INSIDE ? 1 : 2];
    const int w = INSIDE + 4;
    for (int j = 0; j < 7; j++) for (int i = 0; i < w; i++) {
        const int corner = (i == 0 || i == w - 1) && (j == 0 || j == 6);
        if (corner) continue;
        const int edge = i == 0 || i == w - 1 || j == 0 || j == 6;
        const int rim = i == 1 || i == w - 2 || j == 1 || j == 5;
        Dot(x + i, y + j, edge ? INK : rim ? RIM : i - 2 < lit ? c[j - 2] : EMPTY);
    }
}

/* The digits come from the original game's font: a translation can write names over the letters on the screen. */
static unsigned Letter(unsigned c, int i, int j)
{
    const uint32 at = 0x176100 + c * 16 + 2 * (unsigned)j;
    return (Bof2LangStockByte(at) >> (7 - i) & 1) | (Bof2LangStockByte(at + 1) >> (7 - i) & 1) << 1;
}

static void Number(const char *text, int x, int y)
{
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; text[k]; k++) for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
            const unsigned p = Letter((uint8)text[k], i, j);
            if (p != 1 && p != 2) continue;
            if (pass) Dot(x + 8 * k + i, y + j, 0x7FFF);
            else for (int n = 0; n < 9; n++) Dot(x + 8 * k + i + n % 3 - 1, y + j + n / 3 - 1, INK);
        }
}

int Bof2EnemyHpDrawn(void) { return Bof2EnemyHpWanted() ? s_drawn : 0; }
int Bof2EnemyHpWanted(void) { return g_bof2_opt[OPT_ENEMY_HP] && g_ram[MODE] == BATTLE; }

void Bof2EnemyHpDraw(void)
{
    int ready = 0;
    s_drawn = 0;
    for (int i = 0; i < 5; i++) {
        const unsigned a = ENEMY + SIZE * i;
        const int most = W(a + MOST), hp = W(a + HP);
        if (!g_ram[a] || !most) { s_most[i] = 0; continue; }
        if (s_most[i] != most) { s_most[i] = most; s_shown[i] = hp; }
        const int gap = hp - s_shown[i], move = most / 40 + 1;
        s_shown[i] += gap > move ? move : gap < -move ? -move : gap;
        const int x = (int16)W(a + X), y = (int16)W(a + Y);
        if (x < 0 || x > 255 || y < 8 || y > 200) continue;
        const Bof2Line *l = &g_bof2_line[y];
        if ((l->mode & 7) != 1 || !l->bright || (l->on & 0x13) != 0x11) continue;
        if (!ready++) Sprites();
        if (!Standing(x, y)) continue;
        s_drawn |= 1 << i;
        const int never = most == NEVER, w = INSIDE + 4;
        const int numbers = g_bof2_opt[OPT_ENEMY_HP] == 2, low = BOX - (numbers ? 16 : 8);
        int bx = x - w / 2, by = y + 4 < low ? y + 4 : low;
        if (bx < 1) bx = 1;
        if (bx > 255 - w) bx = 255 - w;
        Gauge(bx, by, never ? 0 : (s_shown[i] * INSIDE + most - 1) / most);
        if (numbers) {
            char text[8];
            snprintf(text, sizeof text, never ? "???" : "%d", s_shown[i]);
            Number(text, bx + (w - 8 * (int)strlen(text)) / 2, by + 7);
        }
    }
}
