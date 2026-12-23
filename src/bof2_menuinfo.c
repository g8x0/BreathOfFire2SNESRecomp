/* Shop notes: what gear on sale would change for each member, and how many you have already.
 *
 * The game's own buy list shows only who can wear a thing. Here each portrait also gets the change of the stat the
 * thing is for (attack for a weapon, defense for the rest) and, on top, of vigor when its weight costs some; E is
 * "wears it now". From 16:9 up a window beside the picture names every member who has joined, with every change.
 *
 * Shop screen: $0D96 = $263, $1CBC = $8F with $1CBB = 4 in a gear shop's list and 7 in another shop's, item $1CC3.
 * The second kind may sell gear too, beside the portraits; and item shops sell accessories, which have no portraits there
 * but still get the window beside the picture.
 *
 * Equip page: the original puts the new numbers beside the old ones, but nothing at all for a thing that changes none,
 * such as a fishing rod. Then each stat says "same".
 * Members: 64 bytes each from $51E0, the four who walk along first; +$04 bit 7 not joined, +$06 id, +$16 weapon,
 * shield, armour, helmet and two accessories (words). Bag $5060 and store $50D0: 48 and 126 pairs of id and count.
 *
 * The stat math is a C copy of $C3:B3BA: base values, then the bonuses of single items (ROM $3BAF9), power, the
 * united shaman's bonuses ($7E:5540, so a fused form is right), and vigor, which is agility less the armour's weight. Old and new come
 * from the same copy. tools/route/lua/check_menuinfo.lua compares it with the game's own numbers. */
#include "bof2_panel.h"

#include <stdio.h>
#include <string.h>

#include "bof2_options.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes/snes.h"

extern Snes *g_snes;

enum { ITEMS = 0x70000, WEARS = 0x1FE45, BONUS_ID = 0x3BAF9, BONUS = 0x3BB10, BONUSES = 22 };
enum { PARTY = 0x51E0, MEMBERS = 9, UNITED = 0x5540, BAG = 0x5060, BAG_SLOTS = 48, STORE = 0x50D0, STORE_SLOTS = 126 };
enum { OFF, DEF, VIG, WIS, LUCK, STATS };
enum { GREEN = 0x23E8, RED = 0x211F, WHITE = 0x7FFF, GREY = 0x4210, SOFT = 0x6318, YELLOW = 0x23FF, INK = 0, WOOD = 0x10C7 };

static uint16 W(uint32 a) { return (uint16)(g_ram[a] | g_ram[a + 1] << 8); }
static const uint8 *Item(unsigned id) { return g_snes->cart->rom + ITEMS + 16 * id; }
static int Cap(int v, int most) { return v > most ? most : v; }

static void Work(const uint8 *m, const uint8 worn[6], int out[STATS])
{
    const int top = g_bof2_opt[OPT_UNCAP_STATS] ? 999 : 511;
    const uint8 *rom = g_snes->cart->rom, *united = g_ram + UNITED + (m[6] == 8 ? 0 : 16 * m[6]);
    const int plus[STATS] = { united[0] | united[1] << 8, united[2] | united[3] << 8, united[4] | united[5] << 8,
                              united[6] | united[7] << 8, united[8] | united[9] << 8 };
    int s[STATS] = { m[0x11], m[0x12], m[0x13] | m[0x14] << 8, m[0x2C], m[0x2D] }, weight = 0;
    for (int b = 0; b < BONUSES; b++) for (int k = 0; k < 6; k++)
        if (worn[k] && worn[k] == rom[BONUS_ID + b])
            for (int i = 0; i < STATS; i++) s[i] = Cap(s[i] + rom[BONUS + 5 * b + i], i < WIS ? top : 255);
    if (worn[0]) s[OFF] = Cap(s[OFF] + Item(worn[0])[14], top);
    s[OFF] = Cap(s[OFF] + plus[OFF], top);
    for (int k = 1; k < 4; k++) if (worn[k]) {
        s[DEF] = Cap(s[DEF] + Item(worn[k])[14], top);
        weight = Cap(weight + (Item(worn[k])[15] & 0x3F), 255);
    }
    s[DEF] = Cap(s[DEF] + plus[DEF], top);
    s[VIG] = Cap(s[VIG] + plus[VIG], top) - weight;
    if (s[VIG] < 0) s[VIG] = 0;
    s[WIS] = Cap(s[WIS] + plus[WIS], 255);
    if (g_bof2_opt[OPT_SHAMAN_LUCK]) s[LUCK] = Cap(s[LUCK] + plus[LUCK], 255);
    memcpy(out, s, sizeof s);
}

static void Worn(const uint8 *m, uint8 worn[6]) { for (int k = 0; k < 6; k++) worn[k] = m[0x16 + 2 * k]; }

/* The slot an item goes in ($C3:F8DF); -1 when it is no gear. An accessory takes the empty slot, or the first. */
static int Slot(unsigned id, const uint8 worn[6])
{
    const uint8 *t = Item(id);
    if (!t[13]) return -1;
    if (id < 0x5C) return worn[4] && !worn[5] ? 5 : 4;
    return id < 0xB3 ? 0 : t[15] & 0x80 ? 3 : t[15] & 0x40 ? 1 : 2;
}

/* 0 cannot wear it, 1 can, 2 wears it now. */
static int Compare(const uint8 *m, unsigned id, int now[STATS], int then[STATS])
{
    uint8 worn[6];
    Worn(m, worn);
    const int slot = Slot(id, worn);
    if (slot < 0 || !(Item(id)[13] & g_snes->cart->rom[WEARS + m[6]])) return 0;
    Work(m, worn, now);
    for (int k = 0; k < 6; k++) if (worn[k] == id) { memcpy(then, now, STATS * sizeof *now); return 2; }
    worn[slot] = (uint8)id;
    Work(m, worn, then);
    return 1;
}

static int Joined(const uint8 *m) { return !(m[4] & 0x80) && m[6] < MEMBERS; }

static void Count(unsigned id, int *bag, int *store, int *worn)
{
    *bag = *store = *worn = 0;
    for (int i = 0; i < BAG_SLOTS; i++) {
        const uint8 *e = g_ram + BAG + 2 * i;
        if (e[0] == id && e[1]) *bag += e[1] & 15 ? e[1] & 15 : 1;
    }
    for (int i = 0; i < STORE_SLOTS; i++) {
        const uint8 *e = g_ram + STORE + 2 * i;
        if (e[0] == id && e[1]) *store += e[1] & 15 ? e[1] & 15 : 1;
    }
    for (int i = 0; i < MEMBERS; i++) {
        const uint8 *m = g_ram + PARTY + 64 * i;
        for (int k = 0; k < 6; k++) if (Joined(m) && m[0x16 + 2 * k] == id) ++*worn;
    }
}

/* The panel left of the list: the portraits, or how many places of the bag are free ("Empty", from column 2 of row 20). */
static int BagPanel(void)
{
    const uint16 *map = g_ppu->vram + PPU_bgTilemapAdr(g_ppu, 2);
    for (int x = 2; x < 6; x++) if (map[20 * 32 + x] == map[15 * 32 + 2]) return 0;
    return 1;
}

static int Shop(void)   /* 1 a list beside the portraits, 2 beside the bag's panel */
{
    enum { SCREEN = 0x0D96, STEP = 0x1CBB, PAGE = 0x1CBC };
    if (W(SCREEN) != 0x263 || g_ram[PAGE] != 0x8F) return 0;
    return g_ram[STEP] == 4 ? 1 : g_ram[STEP] != 7 ? 0 : BagPanel() ? 2 : 1;
}

/* The equip page's list is up with a thing highlighted, and the original shows no new number. Read from the tilemap it
 * drew: stats in rows 8 to 17, a new number in columns 15 to 18, the frame in 19, the list from 21, highlighted in palette 1. */
static int EquipSame(void)
{
    if (W(0x0D96) != 0x263 || g_ram[0x1CBC] != 0xC8 || g_ppu->bgXsc[2] != 0x5C) return 0;
    const uint16 *map = g_ppu->vram + PPU_bgTilemapAdr(g_ppu, 2);
    const uint16 blank = map[8 * 32 + 2];
    int lit = 0;
    for (int y = 8; y < 18; y++) {
        for (int x = 15; x < 19; x++) if (map[y * 32 + x] != blank) return 0;
        if (map[y * 32 + 1] == blank || map[y * 32 + 19] == blank) return 0;
        for (int x = 21; x < 25; x++) lit |= map[y * 32 + x] >> 10 & 1;   /* an item's icon stays unlit */
    }
    return lit;
}

/* The bold letters in any colour, with a dark edge when they lie on a picture. */
static void Write(const char *text, int x, int y, unsigned colour, int edge)
{
    for (int pass = edge ? 0 : 1; pass < 2; pass++)
        for (int k = 0; text[k]; k++) {
            if (text[k] == ' ') continue;
            const unsigned tile = Bof2BoldTile((uint8)text[k]);
            for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
                const unsigned p = Bof2TilePixel(tile, i, j);
                if (p != 1 && p != 2) continue;
                if (pass) Bof2Plot(x + 8 * k + i, y + j, colour);
                else for (int n = 0; n < 9; n++) Bof2Plot(x + 8 * k + i + n % 3 - 1, y + j + n / 3 - 1, INK);
            }
        }
}

static unsigned Tone(int change) { return change > 0 ? GREEN : change < 0 ? RED : WHITE; }

/* The stat the thing is for: attack or defense, or what an accessory changes. */
static int MainStat(unsigned id, const int now[STATS], const int then[STATS])
{
    int main = id < 0x5C || id >= 0xB3 ? DEF : OFF;
    if (id < 0x5C) for (int k = STATS - 1; k >= 0; k--) if (then[k] != now[k]) main = k;
    return main;
}

static void Portraits(unsigned id)
{
    for (int i = 0; i < 4; i++) {
        const uint8 *m = g_ram + PARTY + 64 * i;
        int now[STATS], then[STATS];
        const int x = 16 + 40 * (i & 1), y = 120 + 40 * (i >> 1);
        if (g_ram[0x5054 + i] == 0xFF || !Joined(m)) continue;
        const int can = Compare(m, id, now, then);
        if (!can) continue;
        if (can == 2) { Write("E", x + 12, y + 25, YELLOW, 1); continue; }
        const int main = MainStat(id, now, then);
        char text[12];
        const int change = then[main] - now[main];
        snprintf(text, sizeof text, "%+d", change);
        Write(text, x + (32 - 8 * (int)strlen(text)) / 2, y + 25, Tone(change), 1);
        if (main != VIG && then[VIG] != now[VIG]) {
            snprintf(text, sizeof text, "V%+d", then[VIG] - now[VIG]);
            Write(text, x + (32 - 8 * (int)strlen(text)) / 2, y - 1, Tone(then[VIG] - now[VIG]), 1);
        }
    }
}

/* The window beside the picture: every member, the four who walk along first. */
static void Everyone(unsigned id)
{
    static const char *const kName[STATS] = { "Off", "Def", "Vig", "Wis", "Luk" };
    const int side = Bof2SideWidth(), wide = side >= 112, tiny = side < 64, cols = wide ? 13 : tiny ? 5 : 8;
    const int in = tiny ? 4 : 8;   /* 16:9 leaves five tiles: the same two numbers as on the portraits */
    struct { char text[12]; int name, stat, change, tone; } row[40];
    int rows = 0;
    for (int strict = 0; strict < 3; strict++) {   /* too many lines: first without those who cannot wear it */
        rows = 0;
        for (int i = 0; i < (strict == 2 ? 4 : MEMBERS); i++) {
            const uint8 *m = g_ram + PARTY + 64 * i;
            int now[STATS], then[STATS];
            if (!Joined(m)) continue;
            const int can = Compare(m, id, now, then);
            if (!can && strict) continue;
            for (int k = 0; k < 4; k++) row[rows].text[k] = (char)(m[k] >= 0x20 && m[k] < 0x7F ? m[k] : ' ');
            strcpy(row[rows].text + 4, can == 2 && !tiny ? " E" : "");
            row[rows].stat = -1;
            row[rows].name = 1;
            row[rows++].tone = can == 2 ? YELLOW : can ? WHITE : GREY;
            for (int k = 0, some = 0; can == 1 && k < STATS; k++) {
                const int change = then[k] - now[k];
                if (!change && (some || k < STATS - 1)) continue;
                if (tiny && change && k != VIG && k != MainStat(id, now, then)) continue;
                if (!change) { row[rows].name = 0; strcpy(row[rows].text, tiny ? "  +0" : "same"); row[rows].stat = -1; row[rows++].tone = GREY; continue; }
                some = 1;
                if (wide) snprintf(row[rows].text, sizeof row[rows].text, "%s %3d", kName[k], then[k]);
                else snprintf(row[rows].text, sizeof row[rows].text, "%s", !tiny ? kName[k] : k == VIG ? "V" : "");
                row[rows].name = 0;
                row[rows].stat = k;
                row[rows].change = change;
                row[rows++].tone = WHITE;
            }
        }
        if (rows <= 25) break;
    }
    int members = 0;
    for (int i = 0; i < rows; i++) members += row[i].name;
    const int gap = rows * 8 + members * 4 <= 200 ? 4 : 0, body = rows * 8 + (members - 1) * gap;
    const int x = 256 + (side - 8 * cols) / 2, high = (body + 23) / 8, y = (224 - 8 * high) / 2;
    Bof2Fill(x + 4, y + 4, 8 * cols - 8, 8 * high - 8, WOOD);
    Bof2Window(x, y, cols, high);
    for (int i = 0, ty = y + (8 * high - body) / 2 - 8; i < rows; i++) {
        ty += i && row[i].name ? 8 + gap : 8;
        Write(row[i].text, x + in, ty, row[i].tone, 0);
        if (row[i].stat < 0) continue;
        char text[8];
        snprintf(text, sizeof text, "%+d", row[i].change);
        Write(text, x + 8 * cols - in - 8 * (int)strlen(text), ty, Tone(row[i].change), 0);
    }
}

int Bof2MenuInfoWanted(void)
{
    return ((g_bof2_opt[OPT_COMPARE] || g_bof2_opt[OPT_OWNED]) && Shop()) || (g_bof2_opt[OPT_COMPARE] && EquipSame());
}

void Bof2MenuInfoDraw(void)
{
    static int same;                      /* pictures in a row: the original takes a few to write its numbers */
    same = g_bof2_opt[OPT_COMPARE] && EquipSame() ? same + 1 : 0;
    if (same > 6) for (int k = 0; k < STATS; k++) Write("same", 120, 68 + 16 * k, SOFT, 0);
    const int shop = Shop();
    const unsigned id = g_ram[0x1CC3];
    if (!shop || !id) return;
    static const uint8 none[6];
    if (g_bof2_opt[OPT_COMPARE] && Slot(id, none) >= 0) {
        if (shop == 1) Portraits(id);
        if (Bof2SideWidth() >= 40) Everyone(id);
    }
    if (!g_bof2_opt[OPT_OWNED]) return;
    int bag, store, worn;
    char text[24];
    Count(id, &bag, &store, &worn);
    if (shop == 2) {
        /* The original writes the name and the number in the bag here, or nothing when the bag has none. */
        if (!bag) Bof2ThinText("Own", 0, 16, 128);
        if (bag && store) Bof2Window(8, 197, 11, 3);
        snprintf(text, sizeof text, bag ? "Stored%3d" : "%d", store);
        if (!bag || store) Bof2ThinText(text, 0, 88 - 8 * (int)strlen(text), bag ? 201 : 144);
    } else {
        Bof2Window(104, 197, 18, 3);
        snprintf(text, sizeof text, "Own %d", bag + store);
        Bof2ThinText(text, 0, 112, 201);
        snprintf(text, sizeof text, "Worn %d", worn);
        Bof2ThinText(text, 0, 240 - 8 * (int)strlen(text), 201);
    }
}

/* Tests: the five stats of record `i` by this copy, and with item `id` put on. */
void Bof2MenuInfoTest(int i, unsigned id, char *out, size_t cap)
{
    const uint8 *m = g_ram + PARTY + 64 * i;
    uint8 worn[6];
    int now[STATS], then[STATS];
    Worn(m, worn);
    Work(m, worn, now);
    memcpy(then, now, sizeof then);
    const int can = id ? Compare(m, id, now, then) : 0;
    snprintf(out, cap, "%d %d %d %d %d %d %d %d %d %d %d", now[0], now[1], now[2], now[3], now[4], can,
        then[0], then[1], then[2], then[3], then[4]);
}
