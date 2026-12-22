/* Battle screen: the SNES game's own or the Game Boy Advance version's look, from the player's own GBA ROM.
 *
 * Only the picture changes. The SNES game keeps its battle windows as letters on a 32 x 32 map of BG3: one box at the
 * bottom (rows 19-28) that is the party, the commands, a list or the enemies' names, and small windows above. This
 * file reads that map, so it needs no knowledge of the game's own steps, and draws the same things the GBA's way:
 *   - the party's four panels along the bottom, always;
 *   - the acting member's face, name and level, and the command window, over the battle;
 *   - lists over the battle as well, where the GBA has them, and names of targets above the panels;
 *   - every other window where it is, with the GBA's frame, colours and letters.
 * A letter the GBA's font lacks (a translation's accents) keeps the SNES game's own shape.
 *
 * Places, tiles and words are the GBA game's (USA ROM): its battle art is loaded by $098:38C, its colours by $098:4D4;
 * the tables at $19:6664-$19:6B40 hold the panels' cells and columns, the command window, the name window, the enemy
 * gauge and the places of the highlight. Blank rows of its command window are half as high. Breath of Fire 1's
 * src/bof_gbaui.c showed the way: both GBA games share this art's order. */
#include "bof2_gba.h"
#include "bof2_panel.h"

#include <stdio.h>
#include <string.h>

#include "bof2_lang.h"
#include "bof2_options.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes/snes.h"

extern Ppu *g_ppu;
extern Snes *g_snes;

enum {
    HUD = 0x38EBDC, HUD_PAL = 0x38EBBC, WIN = 0x38E8FC, WIN_PAL = 0x38E8DC, GAUGE = 0x38FD5C, GAUGE_PAL = 0x38FD3C,
    HALVES = 0x3835B0, FACES = 0x384DB0, FACE_PAL = 0x387DB0, BOLD = 0x3793E0, THIN = 0x379920,
    LIT = 0x1965A0, AMBER = 0x1965C0, GREY = 0x1965E0, N_FACES = 24
};
enum { H = 0x4000, V = 0x8000 };

static uint8 s_hud[64][64], s_win[22][64], s_gauge[16][64], s_half[N_FACES][8][64], s_face[N_FACES][16][64];
static uint8 s_bold[224][64], s_thin[448][64];
static uint16 s_raw[4][16], s_raw_face[N_FACES][16];   /* as in the ROM: panels, windows, gauge, single colours */
static uint16 s_col[4][16], s_col_face[N_FACES][16];   /* as shown */
static int s_loaded, s_colors = -1;
static const char *s_seen = "";   /* which of the windows was drawn, for the tests */
const char *Bof2GbaUiSeen(void) { return s_seen; }

/* ---- the art ---- */

static uint16 R16(const uint8 *p) { return (uint16)(p[0] | p[1] << 8); }

static void Tiles(const uint8 *in, uint8 (*out)[64], int n)
{
    for (int t = 0; t < n; t++) for (int i = 0; i < 64; i++) out[t][i] = in[32 * t + i / 2] >> 4 * (i & 1) & 15;
}

/* The GBA's own packing (its BIOS call 11h). The ROM is known to be the right one, so the data is too. */
static void Font(const uint8 *in, uint8 (*out)[64], int n)
{
    static uint8 plain[448 * 32 + 32];
    const uint32 size = (uint32)n * 32;
    in += 4;
    for (uint32 at = 0; at < size;) {
        const unsigned flags = *in++;
        for (int k = 7; k >= 0 && at < size; k--) {
            if (!(flags >> k & 1)) { plain[at++] = *in++; continue; }
            const uint32 len = (in[0] >> 4) + 3u, back = ((in[0] & 15u) << 8 | in[1]) + 1;
            in += 2;
            for (uint32 i = 0; i < len && at < size; i++, at++) plain[at] = at >= back ? plain[at - back] : 0;
        }
    }
    Tiles(plain, out, n);
}

void Bof2GbaUiLoad(const uint8 *rom)
{
    static const uint32 kPal[3] = { HUD_PAL, WIN_PAL, GAUGE_PAL };
    s_loaded = rom != NULL;
    if (!rom) return;
    Tiles(rom + HUD, s_hud, 64);
    Tiles(rom + WIN, s_win, 22);
    Tiles(rom + GAUGE, s_gauge, 16);
    for (int f = 0; f < N_FACES; f++) {
        Tiles(rom + HALVES + 256 * f, s_half[f], 8);
        Tiles(rom + FACES + 512 * f, s_face[f], 16);
        for (int c = 0; c < 16; c++) s_raw_face[f][c] = R16(rom + FACE_PAL + 32 * f + 2 * c) & 0x7FFF;
    }
    for (int p = 0; p < 3; p++) for (int c = 0; c < 16; c++) s_raw[p][c] = R16(rom + kPal[p] + 2 * c) & 0x7FFF;
    s_raw[3][0] = R16(rom + LIT) & 0x7FFF;
    s_raw[3][1] = R16(rom + AMBER) & 0x7FFF;
    s_raw[3][2] = R16(rom + GREY) & 0x7FFF;
    Font(rom + BOLD, s_bold, 224);
    Font(rom + THIN, s_thin, 448);
    s_colors = -1;
}

static void Colors(void)
{
    if (s_colors == g_bof2_opt[OPT_GBA_COLORS]) return;
    s_colors = g_bof2_opt[OPT_GBA_COLORS];
    for (int p = 0; p < 4; p++) for (int c = 0; c < 16; c++) s_col[p][c] = Bof2GbaColor(s_raw[p][c]);
    for (int f = 0; f < N_FACES; f++) for (int c = 0; c < 16; c++) s_col_face[f][c] = Bof2GbaColor(s_raw_face[f][c]);
}
#define PANEL s_col[0]
#define FRAME s_col[1]
#define LETTER s_col[1][1]
#define HILITE s_col[3][0]

/* ---- pieces ---- */

/* One tile, colour 0 left out; only the first `rows` lines (a blank row is half as high). */
static void Tile(const uint8 t[64], const uint16 *pal, int flip, int x, int y, int rows)
{
    for (int j = 0; j < rows; j++) for (int i = 0; i < 8; i++) {
        const unsigned v = t[(flip & V ? 7 - j : j) * 8 + (flip & H ? 7 - i : i)];
        if (v) Bof2Plot(x + i, y + j, pal[v]);
    }
}
static void Win(int tile, int x, int y, int rows) { Tile(s_win[(tile & 0xFF) - 0x40], FRAME, tile, x, y, rows); }

/* The red inside of the windows: six tiles along the diagonal, laid in the picture. */
static void Inside(int x0, int y0, int w, int h)
{
    for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++)
        Bof2Plot(x, y, FRAME[s_win[1 + ((x >> 3) - (y >> 3) + 60) % 6][(y & 7) * 8 + (x & 7)]]);
}

/* The GBA's letter codes less $20, which is also the place in its fonts. */
static int Code(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'Z') return c - 'A' + 0x0A;
    if (c >= 'a' && c <= 'z') return c - 'a' + 0x28;
    return c == '/' ? 0x24 : c == '!' ? 0x25 : c == '?' ? 0x26 : c == '\'' ? 0x42 : c == ',' ? 0x43 : c == ':' ? 0x44
         : c == '&' ? 0x47 : c == ';' ? 0x48 : c == '.' ? 0xCF : c == '-' ? 0xD0 : -1;
}

static void Bold(int c, int x, int y, unsigned ink)
{
    const int g = Code(c);
    if (g >= 0) for (int i = 0; i < 64; i++) if (s_bold[g][i]) Bof2Plot(x + (i & 7), y + (i >> 3), ink);
}
static void Thin(int c, int x, int y)
{
    const int g = Code(c);
    if (g >= 0) for (int i = 0; i < 128; i++)
        if (s_thin[g / 32 * 64 + g % 32 + 32 * (i >> 6)][i & 63]) Bof2Plot(x + (i & 7), y + (i >> 3), LETTER);
}
static void Words(const char *s, int x, int y, int dx, int dy)
{
    for (; *s; s++, x += dx, y += dy) Bold(*s, x, y, LETTER);
}

/* A plain window, w cells wide and h lines high. */
static void Box(int x, int y, int w, int h)
{
    Inside(x, y, 8 * w, h);
    for (int c = 0; c < w; c++) {
        const int side = c == 0 ? H : 0, edge = c == 0 || c == w - 1;
        Win((edge ? 0x4C : 0x4D) | side, x + 8 * c, y, 8);
        Win((edge ? 0x4C : 0x4D) | side | V, x + 8 * c, y + h - 8, 8);
        for (int j = 8; edge && j < h - 8; j += 8) Win(0x4E | (c ? H : 0), x + 8 * c, y + j, h - 8 - j < 8 ? h - 8 - j : 8);
    }
}

/* ---- the SNES game's windows ---- */

enum { TOP = 19, LAST = 28, STRIP = 151 };   /* rows of the box at the bottom; its first line of the picture */
static uint16 s_map[32][32];

static void ReadMap(void)
{
    const unsigned at = (g_bof2_line[200].bg3sc & 0xFCu) << 8;
    for (int i = 0; i < 1024; i++) s_map[i >> 5][i & 31] = g_ppu->vram[(at + i) & 0x7FFF];
}
static int T(int r, int c) { return s_map[r][c] & 0x3FF; }
static int P(int r, int c) { return s_map[r][c] >> 10 & 7; }
/* Under the cursor: palette 1, or 4 for a choice that cannot be taken now. */
static int Lit(int r, int c) { return P(r, c) == 1 || P(r, c) == 4; }

/* The bold letters of the battle windows. 0: not one of them. */
static int Letter(int t)
{
    if (t >= 0x82 && t <= 0x8F) return 'a' + t - 0x82;
    if (t >= 0x92 && t <= 0x9D) return 'o' + t - 0x92;
    if (t >= 0xB1 && t <= 0xCA) return 'A' + t - 0xB1;
    if (t >= '0' && t <= '9') return t;
    return t == 0x3C ? '.' : 0;
}

/* The colour of a cell's letters: white, grey when it cannot be chosen, else what the SNES game uses. */
static unsigned Ink(int pal)
{
    if (pal < 2) return LETTER;
    if (pal == 4) return Bof2GbaColor(s_raw[3][0] >> 1 & 0x3DEF);   /* dark on the highlight */
    const unsigned c = g_ppu->cgram[4 * pal + 1] & 0x7FFF;
    const int r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
    if (r < 20 && g < 20 && b < 20 && r - b < 5 && b - r < 5) return s_col[3][2];
    return c;
}

/* A cell's letter or drawing, without the inside of its window. */
static void Sign(int r, int c, int x, int y)
{
    const uint16 e = s_map[r][c];
    const int t = e & 0x3FF, pal = e >> 10 & 7, ch = Letter(t);
    if (!t || t == 3 || t == 0x20) return;
    if (ch) { Bold(ch, x, y, Ink(pal)); return; }
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
        const unsigned p = Bof2TilePixel(t, e & H ? 7 - i : i, e & V ? 7 - j : j);
        if (p == 1) Bof2Plot(x + i, y + j, Ink(pal));
        else if (p == 2) Bof2Plot(x + i, y + j, g_ppu->cgram[4 * pal + 2] & 0x7FFF);
    }
}

/* The GBA's piece for a piece of the SNES frame, or 0. */
static int FrameOf(uint16 e)
{
    switch (e & 0x3FF) {
    case 0x09: return 0x4C | ((e & H) ^ H) | (e & V);
    case 0x0A: return 0x4D | (e & V);
    case 0x0B: return 0x4E | (e & H);
    case 0x0C: return 0x55 | (e & (H | V));
    case 0x0D: return 0x4F | (e & H);
    default: return 0;
    }
}

/* The windows above the box, where they are, line by line (the game squeezes some of their rows). */
static void Above(void)
{
    for (int y = 0; y < STRIP; y++) {
        const Bof2Line *l = &g_bof2_line[y];
        if (!(l->on & 4) || !l->bright) continue;
        const int m = (y + 1 + l->bg3y) & 255, r = m >> 3, fy = m & 7;
        for (int c = 0; c < 32; c++) {
            const uint16 e = s_map[r][c];
            const int x = 8 * c - (l->bg3x & 7), t = e & 0x3FF, f = FrameOf(e), ch = Letter(t), pal = e >> 10 & 7;
            if (!t) continue;
            if (Lit(r, c)) Bof2Fill(x, y, 8, 1, HILITE); else Inside(x, y, 8, 1);
            for (int i = 0; i < 8; i++) {
                if (f) {
                    const unsigned v = s_win[(f & 0xFF) - 0x40][(f & V ? 7 - fy : fy) * 8 + (f & H ? 7 - i : i)];
                    if (v) Bof2Plot(x + i, y, FRAME[v]);
                } else if (ch) {
                    if (s_bold[Code(ch)][fy * 8 + i]) Bof2Plot(x + i, y, Ink(pal));
                } else if (t != 3) {
                    const unsigned p = Bof2TilePixel(t, e & H ? 7 - i : i, e & V ? 7 - fy : fy);
                    if (p == 1 || p == 2) Bof2Plot(x + i, y, p == 1 ? Ink(pal) : g_ppu->cgram[4 * pal + 2] & 0x7FFF);
                }
            }
        }
    }
}

/* ---- the party ---- */

enum { PARTY = 0x1000, PARTY_SIZE = 0xA0, REC = 0x40, FORMS = 0x58B09 };
enum { PANEL_X = 16, PANEL_STEP = 56, PANEL_Y = 188 };

static uint16 W(uint32 a) { return (uint16)(g_ram[a] | g_ram[a + 1] << 8); }
static int There(int m) { return g_ram[PARTY + PARTY_SIZE * m] != 0; }

/* As the GBA game finds it: a changed member's face is in the list of forms. */
static int FaceOf(int m)
{
    const uint8 *r = g_ram + PARTY + PARTY_SIZE * m + REC;
    const int f = r[0x10] ? g_snes->cart->rom[FORMS + 8 * r[0x10] + 6] / 2 : r[6];
    return f < N_FACES ? f : 0;
}
static const uint16 *FacePal(int m, uint16 dim[16])
{
    const uint16 *p = s_col_face[FaceOf(m)];
    if (W(PARTY + PARTY_SIZE * m + REC + 8)) return p;
    for (int c = 0; c < 16; c++) dim[c] = Bof2GbaColor(s_raw_face[FaceOf(m)][c] >> 1 & 0x3DEF);   /* fallen */
    return dim;
}

static void Count(int x, int y, int label, int one, int value)
{
    char s[8];
    snprintf(s, sizeof s, "%3d", value > 999 ? 999 : value);
    Tile(s_hud[label], PANEL, 0, x, y, 8);
    for (int k = 0; k < 3; k++)
        Tile(s_hud[s[k] == ' ' ? one + 10 : s[k] == '0' ? one + 9 : one + s[k] - '1'], PANEL, 0, x + 8 + 8 * k, y, 8);
}
static void Bar(int x, int y, int empty, int value, int most)
{
    int n = most ? value * 32 / most : 0;
    n = n > 32 ? 32 : !n && value ? 1 : n;
    for (int k = 0; k < 4; k++, n -= 8) Tile(s_hud[empty + (n < 0 ? 0 : n > 8 ? 8 : n)], PANEL, 0, x + 8 * k, y, 8);
}

static void Panel(int m, int x, int y)
{
    static const uint8 kLeft[4] = { 1, 17, 17, 16 }, kRight[4] = { 2, 18, 3, 19 };
    const uint32 r = PARTY + PARTY_SIZE * m + REC;
    uint16 dim[16];
    const uint16 *pal = FacePal(m, dim);
    for (int t = 0; t < 8; t++) Tile(s_half[FaceOf(m)][t], pal, 0, x + t % 2 * 8, y + t / 2 * 8, 8);
    for (int j = 0; j < 4; j++) {
        Tile(s_hud[kLeft[j]], PANEL, 0, x, y + 8 * j, 8);
        Tile(s_hud[kLeft[j]], PANEL, H, x + 8, y + 8 * j, 8);
        Tile(s_hud[kRight[j]], PANEL, 0, x + 48, y + 8 * j, 8);
    }
    Count(x + 16, y, 4, 5, W(r + 8));
    Bar(x + 16, y + 8, 32, W(r + 8), W(r + 0xA));
    Count(x + 16, y + 16, 20, 21, W(r + 0xC));
    Bar(x + 16, y + 24, 41, W(r + 0xC), W(r + 0xE));
}

/* ---- the GBA's screens ---- */

enum { CMD_X = 88, CMD_Y = 48 };

/* The GBA's word, or in a translation the game's own letters from the SNES window. */
static void Word(const char *word, int r, int c, int dr, int dc, int x, int y)
{
    if (Bof2LangCode()[0] == 'e' && Bof2LangCode()[1] == 'n') { Words(word, x, y, 8 * dc, 6 * dr); return; }
    for (int k = 0; k < 4; k++, r += dr, c += dc, x += 8 * dc, y += 6 * dr) Sign(r, c, x, y);
}

static void Commands(void)
{
    static const uint16 kTop[10] = { 0x4C | H, 0x47, 0x48, 0x4D, 0x4D, 0x4D, 0x4D, 0x49, 0x47 | H, 0x4C },
        kNext[10] = { 0x54, 0x4D, 0x55, 0x4D, 0x4D, 0x4D, 0x4D, 0x55 | H, 0x4D, 0x54 | H },
        kSide[10] = { 0x4E, 0, 0x4F, 0, 0, 0, 0, 0x4F | H, 0, 0x4E | H },
        kLow[10] = { 0x4C | H | V, 0x4D | V, 0x55 | V, 0x4D | V, 0x4D | V, 0x4D | V, 0x4D | V, 0x55 | H | V, 0x4D | V, 0x4C | V };
    static const char *const kWord[4] = { "ATTK", "", "SPEL", "ITEM" };
    Inside(CMD_X, CMD_Y, 80, 72);
    if (Lit(25, 16)) Bof2Fill(CMD_X + 8, CMD_Y + 16, 8, 44, HILITE);
    if (Lit(25, 23)) Bof2Fill(CMD_X + 64, CMD_Y + 16, 8, 44, HILITE);
    for (int k = 0; k < 4; k++) if (Lit(21 + 2 * k, 18)) Bof2Fill(CMD_X + 24, CMD_Y + 16 + 12 * k, 32, 8, HILITE);
    for (int c = 0; c < 10; c++) {
        Win(kTop[c], CMD_X + 8 * c, CMD_Y, 8);
        Win(kNext[c], CMD_X + 8 * c, CMD_Y + 8, 8);
        for (int y = 16; kSide[c] && y < 64; y += 8) Win(kSide[c], CMD_X + 8 * c, CMD_Y + y, 8);
        Win(kLow[c], CMD_X + 8 * c, CMD_Y + 64, 8);
    }
    for (int k = 0; k < 4; k++) {
        if (*kWord[k]) Word(kWord[k], 21 + 2 * k, 18, 0, 1, CMD_X + 24, CMD_Y + 16 + 12 * k);
        else for (int c = 0; c < 4; c++) Sign(21 + 2 * k, 18 + c, CMD_X + 24 + 8 * c, CMD_Y + 16 + 12 * k);
    }
    Word("AUTO", 21, 16, 2, 0, CMD_X + 8, CMD_Y + 16);
    Word("RUN", 21, 23, 2, 0, CMD_X + 64, CMD_Y + 16);
}

/* FORM (L) and DFND (R): a word in a window of its own beside the commands. */
static void Side(const char *word, int column, int x)
{
    Box(x, CMD_Y, 6, 24);
    Bof2Fill(x + 8, CMD_Y + 8, 32, 8, HILITE);
    Word(word, 21, column, 0, 1, x + 8, CMD_Y + 8);
}

static void Header(int m)
{
    const uint8 *r = g_ram + PARTY + PARTY_SIZE * m + REC;
    enum { X = 64, Y = 8, CELLS = 16 };
    uint16 dim[16];
    char lv[8];
    const uint16 *pal = FacePal(m, dim);
    Inside(X, Y, 8 * CELLS, 32);
    for (int t = 0; t < 16; t++) Tile(s_face[FaceOf(m)][t], pal, 0, X + t % 4 * 8, Y + t / 4 * 8, 8);
    for (int c = 0; c < CELLS; c++) {
        const int e = c == 0 ? 0x4C | H : c == CELLS - 1 ? 0x4C : c == 3 ? 0x50 : c == 4 ? 0x51 : 0x4D;
        Win(e, X + 8 * c, Y, 8);
        Win(e | V, X + 8 * c, Y + 24, 8);
        if (c == 0 || c == 3 || c == CELLS - 1) for (int j = 8; j < 24; j += 8) Win(0x4E | (c ? H : 0), X + 8 * c, Y + j, 8);
    }
    for (int c = 0; c < 4; c++) {
        const int ch = Letter(T(21 + 2 * m, 3 + c));
        if (ch) Thin(ch, X + 40 + 8 * c, Y + 8); else Sign(21 + 2 * m, 3 + c, X + 40 + 8 * c, Y + 14);
    }
    snprintf(lv, sizeof lv, "LV.%2d", r[7] % 100);
    for (int i = 0; lv[i]; i++) Thin(lv[i], X + 80 + 8 * i, Y + 8);
}

/* A list from the box: its own rows and columns over the battle, on the GBA's lines (letters 12 apart from line 64). */
static void List(int from, int to)
{
    static const uint8 kHigh[LAST - TOP + 1] = { 8, 4, 8, 4, 8, 4, 8, 4, 8, 8 };
    int y = 52;
    for (int r = TOP; r <= LAST; y += kHigh[r++ - TOP])
        for (int c = from; c <= to; c++) {
            const uint16 e = s_map[r][c];
            const int t = e & 0x3FF, high = kHigh[r - TOP];
            /* "HP" stands on the frame: the GBA has it as two pieces of the frame, the SNES as three by two cells. */
            const int f = t == 0x6B ? 0x4D : t == 0x6C ? 0x4A : t == 0x6D ? 0x4B : FrameOf(e);
            if (!t) continue;
            Inside(8 * c, y, 8, high);
            if (Lit(r, c) && high == 8) Bof2Fill(8 * c, y, 8, 8, HILITE);
            if (f) Win(f, 8 * c, y, high); else if (high == 8) Sign(r, c, 8 * c, y);
        }
}

/* ---- names, gauges and messages ---- */

enum { ENEMY = 0x1400, ENEMY_SIZE = 0x80, ENEMIES = 5, BAND_Y = 152, BAND_H = 36, NO_GAUGE = -2, SECRET = -1 };

/* What the SNES gauge starting at a cell shows, for the GBA's 32 pixels; SECRET: "?", its HP is not known. */
static int GaugeAt(int r, int c)
{
    int n = 0;
    for (int k = 0; k < 8; k++) {
        const int t = T(r, c + k);
        if (t >= 0x75 && t <= 0x77) return SECRET;
        if (t < 0x61 || t > 0x69) return NO_GAUGE;
        n += t - 0x61;
    }
    return (n + 1) / 2;
}

/* The GBA's gauge for enemies: HP, four cells (its "?" takes the middle two), end. */
static void Gauge(int x, int y, int value)
{
    for (int c = 0; c < 7; c++) {
        const int n = value - 8 * (c - 2);
        int t = c < 2 ? 1 + c : c == 6 ? 14 : n >= 8 ? 3 : 11 - (n < 0 ? 0 : n);
        if (value == SECRET && c > 1 && c < 6) t = c == 3 ? 12 : c == 4 ? 13 : 11;
        Tile(s_gauge[t], s_col[2], 0, x + 8 * c, y, 8);
    }
}

/* Where the GBA has it: half its length left of the enemy, just below its feet. */
static void Under(int enemy, int value)
{
    const uint32 a = ENEMY + ENEMY_SIZE * enemy;
    const int x = W(a + 6) - 32, y = W(a + 9) + 2;
    if (g_ram[a] && W(a + 6) < 256 && W(a + 9) < 224)
        Gauge(x < 0 ? 0 : x > 200 ? 200 : x, y > STRIP - 9 ? STRIP - 9 : y, value);
}

/* Two rows of letters in the empty band above the panels, where they hide nobody. */
static void Band(int r0, int step, int c0, int c1)
{
    const int w = c1 - c0 + 5, x = 128 - 4 * w;
    Box(x, BAND_Y, w, BAND_H);
    for (int k = 0; k < 2; k++) for (int c = c0; c <= c1; c++) {
        const int tx = x + 16 + 8 * (c - c0), ty = BAND_Y + 8 + 12 * k;
        if (Lit(r0 + step * k, c)) Bof2Fill(tx, ty, 8, 8, HILITE);
        Sign(r0 + step * k, c, tx, ty);
    }
}

/* The enemies to choose from: three names to a row, each over its gauge. Every enemy has its own place, so there are gaps. */
static int TargetAt(int k) { return GaugeAt(23 + k / 3 * 4, 3 + k % 3 * 9); }
static int Choosing(void)
{
    for (int k = 0; k < ENEMIES; k++) if (TargetAt(k) != NO_GAUGE) return 1;
    return 0;
}
static void Targets(void)
{
    Band(21, 4, 3, 28);
    if (Bof2EnemyHpWanted()) return;   /* those bars are there already */
    for (int k = 0; k < ENEMIES; k++)
        if (TargetAt(k) != NO_GAUGE && Lit(21 + k / 3 * 4, 3 + k % 3 * 9)) Under(k, TargetAt(k));
}

/* Who is being hit: a small window over the party's box, a name over its gauge. */
static void Hit(void)
{
    for (int r = 20; r < 24; r++) for (int c = 8; c < 24; c++) {
        if ((s_map[r][c] & (H | V | 0x3FF)) != 9 || GaugeAt(r + 4, c + 2) == NO_GAUGE) continue;
        s_seen = "hit";
        Box(72, BAND_Y, 14, BAND_H);
        for (int k = 0; k < 9; k++) Sign(r + 2, c + 2 + k, 96 + 8 * k, BAND_Y + 8);
        Gauge(100, BAND_Y + 20, GaugeAt(r + 4, c + 2));
        return;
    }
}

static int Empty(int r)
{
    for (int c = 2; c < 30; c++) if (T(r, c) != 3 || P(r, c)) return 0;
    return 1;
}

int Bof2GbaUiWanted(void)
{
    enum { MODE = 0x0C80, BATTLE = 8 };
    return s_loaded && g_bof2_opt[OPT_BATTLE_UI] && g_ram[MODE] == BATTLE;
}

void Bof2GbaUiDraw(void)
{
    const Bof2Line *l = &g_bof2_line[200];
    s_seen = "none";
    if ((l->mode & 7) != 1 || !(l->on & 4) || !l->bright) return;
    ReadMap();
    Colors();
    Above();
    const int box = T(TOP, 1) == 9 && T(LAST, 1) == 9;
    s_seen = "no box";
    if (!box) return;
    const int party = T(TOP, 8) == 0x6B, commands = party && T(26, 17) == 0x0D && T(26, 22) == 0x0D;
    Bof2Fill(0, STRIP, 256, 224 - STRIP, 0);
    for (int m = 0; m < 4; m++)
        if (There(m)) Panel(m, PANEL_X + PANEL_STEP * m, PANEL_Y - (party && !commands && Lit(21 + 2 * m, 3) ? 8 : 0));
    s_seen = commands ? "commands" : party ? "party" : "list";
    if (commands) {
        for (int m = 0; m < 4; m++) if (Lit(21 + 2 * m, 3)) { Header(m); break; }
        Commands();
        if (T(22, 12) == 9) s_seen = "form", Side("FORM", 13, CMD_X - 32);
        if (T(22, 22) == 9) s_seen = "defend", Side("DFND", 23, CMD_X + 64);
    } else if (party) Hit();
    else if (Choosing()) s_seen = "targets", Targets();
    else {
        /* A message of one or two lines fits the band. Lists have a line down the middle or a choice lit. */
        int plain = Empty(25) && Empty(27);
        for (int c = 2; c < 30; c++) if (T(TOP, c) != 0x0A || Lit(21, c) || Lit(23, c)) plain = 0;
        if (plain) s_seen = "message", Band(21, 2, 3, 28); else List(1, 30);
    }
}

/* For the mouse: the cell of the SNES game's own box that this look draws at a place of the picture, or -1, -1 where it
 * draws none of it. 0: the place needs no translation; 2: a list or the commands lie over the battle. */
int Bof2GbaUiPoint(int px, int py, int *x, int *y)
{
    if (!Bof2GbaUiWanted() || !strcmp(s_seen, "none") || !strcmp(s_seen, "no box")) return 0;
    *x = *y = -1;
    if (!strcmp(s_seen, "commands") || !strcmp(s_seen, "form") || !strcmp(s_seen, "defend")) {
        const int dx = px - CMD_X, dy = py - CMD_Y, k = dy < 16 ? 0 : (dy - 14) / 12;
        if (dy < 0 || dy >= 72) return 1;
        if (s_seen[0] == 'f' && dx >= -32 && dx < 16 && dy < 24) { *x = 13; *y = 20; return 1; }
        if (s_seen[0] == 'd' && dx >= 64 && dx < 112 && dy < 24) { *x = 23; *y = 20; return 1; }
        if (dx < 0 || dx >= 80) return 1;
        *x = dx < 20 ? 16 : dx < 60 ? 18 : 23;
        *y = 20 + 2 * (k > 3 ? 3 : k);
    } else if (py >= PANEL_Y - 8 && !strcmp(s_seen, "party")) {
        const int m = (px - PANEL_X) / PANEL_STEP;
        if (px >= PANEL_X && m < 4 && There(m)) { *x = 3; *y = 20 + 2 * m; }
    } else if (!strcmp(s_seen, "targets")) {
        if (py >= BAND_Y && py < BAND_Y + BAND_H) { *x = px >> 3; *y = py < BAND_Y + 18 ? 20 : 24; }
    } else if (!strcmp(s_seen, "list")) {
        if (py >= 60 && py < 60 + 48) { *x = px >> 3; *y = 20 + 2 * ((py - 60) / 12); }
        return 2;
    }
    return 1;
}
