/* Signs in front of the Definitive names of gear.
 *
 * Every window draws a name's bytes through the letter table at $81:85A1 (two tiles for each code). In battle there
 * is a small font instead: $C2:2F74 turns most codes into tile code + $70. The codes here are free in the table, their
 * small tiles are blank ones no window uses, and their tall ones are tiles of the font no code points at.
 * The drawings were made for this port. */
#include "bof2_icons.h"

#include <string.h>

#ifndef BOF2_NO_GAME
#include "bof2_lang.h"
#include "snes/ppu.h"
#include "snes/snes.h"

extern Ppu *g_ppu;
extern Snes *g_snes;
#endif

enum { FONT = 0x176100, TABLE = 0x185A1, BLANK = 0x003, KINDS = 12, TALL = 5, SHORT = 8 };

static const struct { uint8_t code; uint8_t top, bottom; uint32_t small; const char *word, *art; } kIcon[KINDS] = {
    { 0xA0, 0x0F, 0x11, 0x177AF0, "sword",
      "......##" ".....##+" "....##+." "...##+.." "#.##+..." "+##+...." ".##....." "#++#...." },
    { 0xA1, 0x20, 0x21, 0x177B00, "dagger",
      "........" ".....##." "....##+." "...##+.." ".###+..." ".+##...." ".#++#..." "#+......" },
    { 0xA2, 0x2E, 0x40, 0x177B10, "bow",
      ".###...." ".+.##..." ".+..##.." ".+...##." ".+...##." ".+..##.." ".+.##..." ".###...." },
    { 0xA3, 0xD7, 0xD8, 0x177B20, "claws",
      "#..#..#." "#+.#+.#+" "#+.#+.#+" "##.##.##" ".#+.#+.#" ".######+" ".######+" "..++++.." },
    { 0xA4, 0xD9, 0xDA, 0x177B30, "staff",
      "....###." "...##.##" "...##.##" "....###." "...##+.." "..##+..." ".##+...." "##+....." },
    { 0xA5, BLANK, 0xDB, 0x177B40, "ring",
      "...##..." "..####.." "..+##+.." ".#....#." "#+....#+" "#+....#+" ".#+..#+." "..####.." },
    { 0xA6, 0xDC, 0xDD, 0x177B50, "whip",
      "..####.." ".#++++#." ".#+...#+" "..#...#+" ".....#+." "...##+.." ".##+...." "##+....." },
    { 0xA7, 0xE7, 0xE8, 0x177B60, "armor",
      ".#....#." "###..###" "########" "+######+" "..####.." "..####.." ".######." ".++++++." },
    { 0xA8, 0xE9, 0xEA, 0x177B70, "clothes",
      ".##..##." "###++###" "########" "#.####.#" "..####.." "..####.." "..####.." "..++++.." },
    { 0x8B, 0xEB, 0xEC, 0x177D90, "helmet",
      "...##..." "..####.." ".######." "########" "#++++++#" "##.##.##" "##.##.##" ".#....#." },
    { 0x8C, 0xED, 0xF5, 0x177DA0, "shield",
      "########" "#++##++#" "#++##++#" "########" "#++##++#" ".#+##+#." "..####.." "...##..." },
    { 0x8D, BLANK, 0xF6, 0x177DB0, "gloves",
      "..#.#.#." "..#.#.#." "#.#####." "##+####." ".######." "..####.." "..++++.." "..####.." },
};

const char *Bof2IconWord(uint8_t code)
{
    for (int i = 0; i < KINDS; i++) if (kIcon[i].code == code) return kIcon[i].word;
    return 0;
}

#ifndef BOF2_NO_GAME   /* the randomizer's self-test needs the names only */
static uint8_t *Tile(uint32_t tile) { return (uint8_t *)g_ppu->vram + 0x8000 + 16 * tile; }

static int OneByte(const uint8_t *p) { return (p[0] == 0 || p[0] == 0xFF) && !memcmp(p, p + 1, 15); }

/* Eight rows of the drawing into a 16-row letter from row `from` on, or into a tile (tall 0). */
static void Draw(uint8_t *upper, uint8_t *lower, const char *art, int from)
{
    memset(lower, 0xFF, 16);
    if (upper) memset(upper, 0xFF, 16);
    for (int y = 0; y < 8; y++) {
        uint8_t *row = (from + y < 8 ? upper ? upper : lower : lower) + 2 * ((from + y) & 7);
        row[0] = row[1] = 0;
        for (int x = 0; x < 8; x++) {
            const char c = art[8 * y + x];
            row[0] |= (uint8_t)((c != '+') << (7 - x));   /* 1 the letter's colour, 2 its shade, 3 the window */
            row[1] |= (uint8_t)((c != '#') << (7 - x));
        }
    }
}

int Bof2IconsFill(uint8_t *rom, uint32_t size)
{
    if (size < FONT + 0x100 * 16) return 0;
    for (int i = 0; i < KINDS; i++) {
        static const uint8_t none[4];
        if (memcmp(rom + TABLE + 4 * kIcon[i].code, none, 4) || !OneByte(rom + kIcon[i].small) ||
            !OneByte(rom + FONT + 16 * kIcon[i].top) || !OneByte(rom + FONT + 16 * kIcon[i].bottom)) return 0;
    }
    for (int i = 0; i < KINDS; i++) {
        const int tall = kIcon[i].top != BLANK;
        uint8_t *entry = rom + TABLE + 4 * kIcon[i].code;
        entry[0] = kIcon[i].top;
        entry[2] = kIcon[i].bottom;
        Draw(tall ? rom + FONT + 16 * kIcon[i].top : 0, rom + FONT + 16 * kIcon[i].bottom, kIcon[i].art, tall ? TALL : SHORT);
        Draw(0, rom + kIcon[i].small, kIcon[i].art, 0);
    }
    return 1;
}

static void Bring(uint8_t *there, const uint8_t *rom, const uint8_t *mine)
{
    if (!OneByte(rom) && memcmp(rom, mine, 16)) return;   /* a translation's own letter */
    if (memcmp(there, rom, 16) && (OneByte(there) || !memcmp(there, mine, 16))) memcpy(there, rom, 16);
}

void Bof2IconsBeforeFrame(void)
{
    /* The translations with their own code write the enemies' names into these tiles, and the signs are off there. */
    if (!Bof2StockCode()) return;
    if (!g_ppu || !g_snes || !g_snes->cart || g_snes->cart->romSize < FONT + 0x100 * 16) return;
    const uint8_t *rom = g_snes->cart->rom;
    const int tall = !memcmp(Tile(0x70), rom + FONT + 16 * 0x70, 256);            /* these letters are loaded now */
    const int small = !memcmp(Tile(0x60), rom + 0x177100, 256);
    if (!tall && !small) return;
    for (int i = 0; i < KINDS; i++) {
        uint8_t upper[16], lower[16];
        if (small) {
            Draw(0, lower, kIcon[i].art, 0);
            Bring(Tile((kIcon[i].code + 0x70) & 0xFF), rom + kIcon[i].small, lower);
        } else {
            const int two = kIcon[i].top != BLANK;
            Draw(two ? upper : 0, lower, kIcon[i].art, two ? TALL : SHORT);
            if (two) Bring(Tile(kIcon[i].top), rom + FONT + 16 * kIcon[i].top, upper);
            Bring(Tile(kIcon[i].bottom), rom + FONT + 16 * kIcon[i].bottom, lower);
        }
    }
}
#endif
