/* Readers for the game's own data (bof2_gamedata.h). Offsets are places in the USA cartridge file; what the tables
 * mean was worked out from the code that reads them, named beside each reader. */
#include "bof2_gamedata.h"
#include "bof2_lang.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "snes/cart.h"
#include "snes/ppu.h"
#include "snes/snes.h"

uint8 GdRom(uint32 a) { return g_snes && g_snes->cart && a < g_snes->cart->romSize ? g_snes->cart->rom[a] : 0; }
uint16 GdRom16(uint32 a) { return (uint16)(GdRom(a) | GdRom(a + 1) << 8); }
static uint32 Rom24(uint32 a) { return GdRom16(a) | (uint32)GdRom(a + 2) << 16; }

/* ================================================================================ names */

/* Names are always the original game's: a translation has other text at these places (Bof2LangStockByte). */
static int Stock16(uint32 a) { return Bof2LangStockByte(a) | Bof2LangStockByte(a + 1) << 8; }

static void Name(uint32 at, int len, char *out)
{
    int n = 0;
    for (int i = 0; i < len; i++) {
        const uint8 c = Bof2LangStockByte(at + (uint32)i);
        if (!c) break;
        out[n++] = c == 0xFF ? ' ' : (char)c;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
}

void GdItemName(int item, char out[GD_NAME]) { Name(0x70000 + 16u * (uint32)(item & 255), 8, out); }
void GdShamanName(int s, char out[GD_NAME]) { Name(0x3B2BF + 4u * (uint32)s, 4, out); }
int GdItemPrice(int item) { return GdRom16(0x70008 + 16u * (uint32)(item & 255)); }

/* $C5:4C80 pairs: name number, then bit 7 "show it"; the names are 8 letters each at $C5:5160. */
int GdPlaceId(int map) { return map >= 0 && map < GD_MAPS ? GdRom(0x54C80 + 2u * (uint32)map) : 0; }
void GdPlaceName(int map, char out[GD_NAME])
{
    out[0] = 0;
    if (map >= 0 && map < GD_MAPS) Name(0x55160 + 8u * (uint32)GdPlaceId(map), 8, out);
}

/* The script: four banks, offsets at $E2:E000, a dictionary at $E2:DE00. A line starts with the speaker's name. */
void GdSpeaker(int id, char out[GD_NAME])
{
    const uint32 bank = id < Stock16(0x22DDF2) ? 0x290000 : id < Stock16(0x22DDF4) ? 0x2A0000 :
                        id < Stock16(0x22DDF6) ? 0x2B0000 : 0x2C0000;
    uint32 at = bank + Stock16(0x22E000 + 2u * (uint32)id);
    int n = 0;
    for (int guard = 0; guard < 40 && n < GD_NAME - 1; guard++) {
        const uint8 c = Bof2LangStockByte(at++);
        if (c >= 0x20) { out[n++] = c == 0xFF ? ' ' : (char)c; continue; }
        if (c == 3) {
            const uint32 word = 0x22D000 + Stock16(0x22DE00 + 2u * Bof2LangStockByte(at++));
            for (int i = 0; i < Bof2LangStockByte(word) && n < GD_NAME - 1; i++) {
                const uint8 g = Bof2LangStockByte(word + 1 + (uint32)i);
                out[n++] = g == 0xFF ? ' ' : (char)g;
            }
            continue;
        }
        if (c >= 7 && c <= 10) { at++; continue; }
        if (c == 11) { at += 2; continue; }
        if (c <= 2 && n) break;
        if (c < 2) break;
    }
    out[n] = 0;
    char *s = out;
    while (*s == ' ') s++;
    memmove(out, s, strlen(s) + 1);
    n = (int)strlen(out);
    while (n && out[n - 1] == ' ') out[--n] = 0;
}

/* ================================================================================ things on a map */

/* The object list of a map ($C5:0000): conditions with their arguments, then records. Kind 3 is a chest and its extra
 * byte the chest's number; no chest in the game depends on more than a story flag, so conditions are passed over. */
int GdChests(int map, GdChest *out, int max)
{
    const uint16 list = map >= 0 && map < GD_MAPS ? GdRom16(0x50000 + 2u * (uint32)map) : 0;
    int n = 0;
    if (!list) return 0;
    uint32 a = 0x50000 + list;
    for (int guard = 0; guard < 400; guard++) {
        const uint8 c = GdRom(a);
        if (c == 0x80) break;
        if (c == 0x8E || c == 0x90 || c == 0x92 || c == 0xAC || c == 0xAE) { a += 2; continue; }
        if (c == 0x96) { a += 3; continue; }
        if (c == 0x86 || c == 0x88) { a++; continue; }
        const int extra = (GdRom(a + 2) & 0x20) != 0;
        if ((c & 7) == 3 && extra && n < max) {
            const uint8 index = GdRom(a + 4);
            int have = 0;
            for (int i = 0; i < n; i++) have |= out[i].index == index;
            if (!have) out[n++] = (GdChest){ GdRom(a + 1), GdRom(a + 3), index, GdRom(0x63D3A + index) };
        }
        a += extra ? 5 : 4;
    }
    return n;
}

int GdSearchSpots(int map, GdChest *out, int max)
{
    const uint16 list = map >= 0 && map < 0x1B0 ? GdRom16(0x5B500 + 2u * (uint32)map) : 0;
    int n = 0;
    if (!list) return 0;
    const uint32 a = 0x5B500 + list;
    for (int i = 0; i < GdRom(a) && n < max; i++) {
        const uint32 e = a + 1 + 4u * (uint32)i;
        int have = 0;   /* a chest of drawers is two tiles wide */
        for (int k = 0; k < n; k++) have |= out[k].index == GdRom(e + 3);
        if (!have && !(GdRom(e + 3) & 0x80)) out[n++] = (GdChest){ GdRom(e), GdRom(e + 1), GdRom(e + 3), GdRom(e + 2) };
    }
    return n;
}

int GdExits(int map, GdExit *out, int max)
{
    const uint16 list = map >= 0 && map < GD_MAPS ? GdRom16(0x51800 + 2u * (uint32)map) : 0;
    int n = 0;
    if (!list) return 0;
    uint32 a = 0x51800 + list;
    if (GdRom(a) & 0x80) return 0;
    for (int kind = 0; kind < 2; kind++) {   /* stepped on, then doors */
        const int count = GdRom(a++);
        for (int i = 0; i < count; i++, a += 7)
            if (n < max) out[n++] = (GdExit){ GdRom(a), GdRom(a + 1), (uint16)(GdRom16(a + 4) >> 2) };
    }
    return n;
}

/* ================================================================================ enemies */

static GdEnemy s_enemy[GD_ENEMIES];
static int s_enemies_built;

static void Formation(int f, int map, int square)
{
    const uint32 at = 0x57DF0 + 7u * (uint32)f;
    for (uint32 i = 1; i <= 5; i++) {
        const uint8 id = GdRom(at + i);
        if (id >= GD_ENEMIES) continue;
        GdEnemy *e = &s_enemy[id];
        if (map == 0) { e->world = 1; e->world_at[square >> 3] |= (uint8)(1 << (square & 7)); continue; }
        int have = 0;
        for (int k = 0; k < e->nmaps; k++) have |= e->maps[k] == map;
        if (!have && e->nmaps < 24) e->maps[e->nmaps++] = (uint16)map;
    }
}

static void BuildEnemies(void)
{
    s_enemies_built = 1;
    memset(s_enemy, 0, sizeof s_enemy);
    for (int id = 0; id < GD_ENEMIES; id++) {
        const uint32 r = 0x59000 + 32u * (uint32)id;
        GdEnemy *e = &s_enemy[id];
        Name(r, 8, e->name);
        e->hp = GdRom16(r + 8); e->ap = GdRom16(r + 10);
        e->atk = GdRom(r + 13); e->def = GdRom(r + 15); e->agi = GdRom(r + 17); e->wis = GdRom(r + 19);
        e->exp = GdRom16(r + 20); e->zenny = GdRom16(r + 22);
        e->type = GdRom(r + 25);
        const uint32 set = 0x54B40 + 2u * GdRom(r + 24);
        e->drop_common = GdRom(set); e->drop_rare = GdRom(set + 1);
        e->drop_256 = GdRom(0x192A5 + (GdRom(r + 26) >> 4 & 7u));
    }
    /* $C0:DF2A picks a formation: the world map by 16x16-tile zone, other places by map. */
    for (int i = 0; i < 256; i++) {
        const uint32 z = GdRom(0x55460 + (uint32)i);
        if (z < 204) for (uint32 k = 0; k < 8; k++) Formation(GdRom(0x55660 + 8 * z + k), 0, i);
    }
    for (int m = 0x20; m < 0x1AD; m++) {
        if (GdAreaType(m) != 3 || (m > 0x6C && m < 0x180)) continue;
        const uint32 row = (uint32)(m >= 0x100 ? m - 0x110 : m) - 0x20;
        for (uint32 k = 0; k < 8; k++) Formation(GdRom(0x55CC0 + 8 * row + k), m, 0);
    }
    for (int id = 0; id < GD_ENEMIES; id++) s_enemy[id].story = !s_enemy[id].world && !s_enemy[id].nmaps;
}

const GdEnemy *GdEnemyInfo(int id)
{
    if (!s_enemies_built) BuildEnemies();
    return &s_enemy[id < 0 || id >= GD_ENEMIES ? 0 : id];
}

int GdShop(int shop, uint8 *out, int max)
{
    const uint32 at = 0x3FA60 + GdRom16(0x3FA60 + 2u * (uint32)shop);
    int n = 0;
    while (n < max && GdRom(at + (uint32)n)) { out[n] = GdRom(at + (uint32)n); n++; }
    return n;
}

/* ================================================================================ map pictures

   The map header ($C6:CF00) names a tile set, a picture list, colours and up to two layers of 16x16 blocks, each
   256 pixels square. A block is 8x8 groups, a group 2x2 cells, a cell 2x2 tiles. The loaders are $C1:0700-$0A00. */

typedef struct Tile { uint32 key; uint32 px[256 + 64 + 16 + 4 + 1]; } Tile;

struct GdMap {
    uint8 look[4];
    int id;
    uint32 used;
    uint8 flags, second;           /* second: BG2 moves with BG1 and is drawn */
    uint8 block[2][256];
    uint16 *groups, *cells;        /* block*64+n -> group; group*4+n -> cell */
    int ngroups, ncells;
    uint32 tiles;                  /* cell*8 -> four tilemap words */
    uint8 vram[0x400 * 32], have[0x400];
    uint32 colour[128];
    Tile *cache;
    int ncache, room, *hash;
};
enum { kKeep = 4, kHash = 8192 };
static GdMap *s_map[kKeep];
static uint32 s_clock;

static uint32 At(uint32 a24) { return a24 & 0x3FFFFF; }

/* $C0:4D52. */
static void Unpack(uint32 a24, int len, uint8 *out)
{
    uint32 p = At(a24);
    int x = 0, left = len;
#define PUT(v) do { const uint8 b_ = (v); if (x < len) out[x] = b_; x++; } while (0)
    if (!(a24 & 0x400000)) {
        const uint8 fill = GdRom(p++);
        for (; left >= 0; left -= 16) {
            const unsigned bits = (unsigned)(GdRom(p) << 8 | GdRom(p + 1));
            p += 2;
            for (int i = 15; i >= 0; i--) PUT(bits >> i & 1 ? GdRom(p++) : fill);
        }
        return;
    }
    const uint8 raw = GdRom(p), next = GdRom(p + 1);
    p += 2;
    for (int guard = 0; left >= 0 && guard < 0x4000; guard++) {
        const uint8 c = GdRom(p);
        if (c == next) { p = (p & 0xFF0000) + 0x10000; continue; }
        p++;
        if (c == raw) {
            for (int i = 0; i < 16; i++) PUT(GdRom(p++));
        } else {
            const unsigned bits = (unsigned)(GdRom(p) << 8 | GdRom(p + 1));
            p += 2;
            for (int i = 15; i >= 0; i--) PUT(bits >> i & 1 ? GdRom(p++) : c);
        }
        left -= 16;
    }
#undef PUT
}

/* Low bytes, then `planes` bit planes with the higher bits, first plane highest. */
static void HighBits(uint16 *v, int n, const uint8 *bits, uint32 rom, int planes)
{
    uint32 q = 0;
    for (int p = 0; p < planes; p++) {
        const uint16 add = (uint16)(0x100 << (planes - 1 - p));
        for (int i = 0; i < n; i += 8, q++) {
            const uint8 b = bits ? bits[q] : GdRom(rom + q);
            for (int j = 0; j < 8 && i + j < n; j++) if (b >> (7 - j) & 1) v[i + j] |= add;
        }
    }
}

static uint32 Argb(uint16 c)
{
    const uint32 r = c & 31u, g = c >> 5 & 31u, b = c >> 10 & 31u;
    return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

static uint32 Header(int map, int *tileset, uint8 *flags, uint8 *s1, uint8 *s2)
{
    uint32 p = 0x6CF00 + GdRom16(0x6CF00 + 2u * (uint32)map);
    *flags = GdRom(p++);
    *s1 = *s2 = 0;
    if (!(*flags & 8)) *s1 = GdRom(p++);
    if (*flags & 2) *s2 = GdRom(p++);
    *tileset = GdRom(p) & 15;
    return p;
}

int GdAreaType(int map)   /* $C0:48A8 */
{
    int tileset;
    uint8 f, a, b;
    if (map < 0 || map >= GD_MAPS) return 0xFF;
    Header(map, &tileset, &f, &a, &b);
    return GdRom(0x1814A + (uint32)tileset);
}

static uint32 UnpackLayer(uint32 p, uint8 *block, int cols, int rows, uint8 fill, int first)
{
    memset(block, fill & 0x7F, 256);
    for (int r = 0; r < rows; r++, first += 16) {
        int x = first;
        for (int c = 0; c < cols; c++) {
            const uint8 k = GdRom(p++);
            for (int i = 7; i >= 0; i--, x++)
                if (k >> i & 1) { const uint8 b = GdRom(p++); if (x < 256) block[x] = b; }
        }
    }
    return p;
}

static void FreeMap(GdMap *m)
{
    if (!m) return;
    free(m->groups); free(m->cells); free(m->cache); free(m->hash); free(m);
}

static GdMap *Build(int map, const uint8 look[4])
{
    int tileset, variant;
    uint8 s1, s2;
    GdMap *m = (GdMap *)calloc(1, sizeof *m);
    if (!m) return NULL;
    m->id = map;
    memcpy(m->look, look, 4);
    uint32 p = Header(map, &tileset, &m->flags, &s1, &s2);
    const uint8 f = m->flags;
    const int gfx = GdRom16(p) >> 4;
    p += 2;
    const int palette = GdRom(p++);
    uint8 anim[32];
    int nanim = 0;
    if (f & 0x20) {
        const int n = GdRom(p++);
        for (int i = 0; i < n; i++) { const uint8 a = GdRom(p++); if (nanim < 32) anim[nanim++] = a; }
    }
    if (f & 8) {
        const uint8 b = GdRom(p++);
        variant = b >> 7;
        m->block[0][0] = b & 0x7F;
        if (f & 0x10) m->block[0][16] = GdRom(p++) & 0x7F;
    } else {
        const int cols = GdRom(p), rows = GdRom(p + 1), first = f & 1 ? 0 : 0x11;
        const uint8 fill = GdRom(p + 2);
        p += 3;
        if (cols > 2 || rows > 16) { FreeMap(m); return NULL; }
        variant = fill >> 7;
        p = UnpackLayer(p, m->block[0], cols, rows, fill, first);
        if ((f & 2) && !(f & 4)) { UnpackLayer(p, m->block[1], cols, rows, fill, first); m->second = s1 == s2; }
        /* one block over and over, moving with the wind or the water: only where it is mixed into the picture */
        if ((f & 2) && (f & 4) && (look[2] & 2) && (look[3] & 0x3F)) { memset(m->block[1], GdRom(p) & 0x7F, 256); m->second = 1; }
    }
    /* blocks -> groups */
    const uint32 e = 0xEC000 + 5u * (uint32)(tileset * 2 + variant);
    const int len = GdRom16(e + 3);
    uint8 *raw = (uint8 *)calloc(1, (size_t)len + 0x2000);
    if (!raw || len < 3) { free(raw); FreeMap(m); return NULL; }
    Unpack(Rom24(e), len, raw);
    m->ngroups = raw[0] | raw[1] << 8;
    if (m->ngroups > len) m->ngroups = 0;
    m->groups = (uint16 *)calloc((size_t)m->ngroups + 1, 2);
    if (m->groups) {
        for (int i = 0; i < m->ngroups; i++) m->groups[i] = raw[2 + i];
        HighBits(m->groups, m->ngroups, raw + 2 + m->ngroups, 0, 3);
    }
    free(raw);
    /* groups -> cells -> tiles */
    const uint32 t = 0x1096D + 9u * (uint32)tileset, cells = At(Rom24(t));
    m->tiles = At(Rom24(t + 3));
    m->ncells = GdRom16(cells) * 4;
    m->cells = (uint16 *)calloc((size_t)m->ncells + 1, 2);
    if (m->cells) {
        for (int i = 0; i < m->ncells; i++) m->cells[i] = GdRom(cells + 2 + (uint32)i);
        HighBits(m->cells, m->ncells, NULL, cells + 2 + (uint32)m->ncells, 2);
    }
    m->hash = (int *)malloc(kHash * sizeof(int));
    if (!m->groups || !m->cells || !m->hash || !m->ngroups) { FreeMap(m); return NULL; }
    for (int i = 0; i < kHash; i++) m->hash[i] = -1;
    /* pictures: tiles 1-15 are plain colours the game loads once at the start */
    for (int n = 0; n < 16; n++) {
        for (int y = 0; y < 8; y++) for (int b = 0; b < 4; b++)
            m->vram[n * 32 + (b >> 1) * 16 + y * 2 + (b & 1)] = n >> b & 1 ? 0xFF : 0;
        m->have[n] = 1;
    }
    if (gfx < 0x300) {
        static uint8 one[0x10000];
        uint32 q = 0x60000 + GdRom16(0x6BD00 + 2u * (uint32)gfx);
        for (int guard = 0; guard < 64; guard++, q += 2) {
            const uint32 s = 0x110000 + 5u * GdRom(q), a24 = Rom24(s);
            const uint8 dest = GdRom(q + 1);
            const int n = GdRom16(s + 3);
            const uint32 to = (uint32)(dest & 0x7F) << 9;
            if (a24 & 0x800000) for (int i = 0; i < n; i++) one[i] = GdRom(At(a24) + (uint32)i);
            else Unpack(a24, n, one);
            for (uint32 i = 0; i < (uint32)n && to + i < sizeof m->vram; i++) {
                m->vram[to + i] = one[i];
                m->have[(to + i) >> 5] = 1;
            }
            if (dest & 0x80) break;
        }
    }
    /* colours */
    for (int i = 0; i < 128; i++) m->colour[i] = 0xFF000000u;
    uint32 q = 0x6F300 + GdRom16(0x6F300 + 2u * (uint32)palette);
    const uint8 rows = GdRom(q++);
    for (int r = 0; r < 8; r++) {
        if (!(rows >> (7 - r) & 1)) continue;
        const uint32 s = 0x80000 + GdRom16(q);
        q += 2;
        for (uint32 j = 0; j < 16; j++) m->colour[16 * (uint32)r + j] = Argb(GdRom16(s + 2 * j));
    }
    for (int i = 0; i < nanim; i++) {   /* moving colours start on their first step ($C1:08C1) */
        const uint32 a = 0x8A000 + 5u * anim[i], steps = GdRom(0x8A000 + GdRom16(a + 1));
        const uint32 c = 0x8A000 + GdRom16(a + 3), count = steps ? GdRom(c) / steps : 0;
        for (uint32 k = 0; k < count && GdRom(a) + k < 128; k++) m->colour[GdRom(a) + k] = Argb(GdRom16(c + 1 + 2 * k));
    }
    /* A few maps draw tiles that arrive later, as part of an animation: taken from the game while it is there. */
    if (g_ppu && (g_ram[0x0C99] | g_ram[0x0C9A] << 8) == map && g_ram[0x0C80] == 2)
        for (int n = 16; n < 0x400; n++)
            if (!m->have[n]) memcpy(m->vram + 32 * n, (const uint8 *)g_ppu->vram + 32 * n, 32);
    return m;
}

void GdMapForget(void)
{
    for (int i = 0; i < kKeep; i++) { FreeMap(s_map[i]); s_map[i] = NULL; }
    s_enemies_built = 0;
}

const GdMap *GdMapLoad(int map, const uint8 look[4])
{
    static const uint8 kPlain[4] = { 3, 0, 0, 0 };
    if (!look || !(look[0] & 3)) look = kPlain;
    int slot = 0;
    if (map < 0 || map >= GD_MAPS) return NULL;
    for (int i = 0; i < kKeep; i++) {
        if (s_map[i] && s_map[i]->id == map && !memcmp(s_map[i]->look, look, 4)) { s_map[i]->used = ++s_clock; return s_map[i]; }
        if (!s_map[i] || (s_map[slot] && s_map[i]->used < s_map[slot]->used)) slot = i;
    }
    FreeMap(s_map[slot]);
    s_map[slot] = Build(map, look);
    if (s_map[slot]) s_map[slot]->used = ++s_clock;
    return s_map[slot];
}

static int CellAt(const GdMap *m, int layer, int x, int y)
{
    const int group = m->block[layer][(y >> 4) * 16 + (x >> 4)] * 64 + (y >> 1 & 7) * 8 + (x >> 1 & 7);
    const int g = group < m->ngroups ? m->groups[group] : 0, c = g * 4 + (y & 1) * 2 + (x & 1);
    return c < m->ncells ? m->cells[c] : 0;
}

/* One layer's 16x16 colours; z = 0 where it is see-through. */
static void DrawCell(const GdMap *m, int cell, int layer, uint32 *px, uint8 *z)
{
    for (int s = 0; s < 4; s++) {
        const uint16 t = GdRom16(m->tiles + (uint32)cell * 8 + (uint32)s * 2);
        const uint8 *v = m->vram + (t & 0x3FF) * 32;
        const uint32 *colour = m->colour + (t >> 10 & 7) * 16;
        for (int y = 0; y < 8; y++) {
            const int yy = t & 0x8000 ? 7 - y : y;
            for (int x = 0; x < 8; x++) {
                const int b = t & 0x4000 ? x : 7 - x, at = ((s >> 1) * 8 + y) * 16 + (s & 1) * 8 + x;
                const int c = (v[2 * yy] >> b & 1) | (v[2 * yy + 1] >> b & 1) << 1 | (v[16 + 2 * yy] >> b & 1) << 2 |
                              (v[17 + 2 * yy] >> b & 1) << 3;
                if (c) { z[at] = (uint8)(t & 0x2000 ? (layer ? 3 : 4) : (layer ? 1 : 2)); px[at] = colour[c]; }
            }
        }
    }
}

static uint32 Maths(uint32 a, uint32 b, uint8 how)
{
    uint32 out = 0xFF000000u;
    for (int s = 0; s < 24; s += 8) {
        int v = (int)(a >> s & 255) + (how & 0x80 ? -1 : 1) * (int)(b >> s & 255);
        if (v < 0) v = 0;
        if (how & 0x40) v /= 2;
        out |= (uint32)(v > 255 ? 255 : v) << s;
    }
    return out;
}

/* The two layers put together the way the screen registers say: the main screen, and the sub screen mixed into it. */
static void DrawTile(const GdMap *m, int one, int two, uint32 *px)
{
    uint32 c[2][256];
    uint8 z[2][256] = { { 0 } };
    DrawCell(m, one, 0, c[0], z[0]);
    if (two != 0xFFFF) DrawCell(m, two, 1, c[1], z[1]);
    for (int i = 0; i < 256; i++) {
        uint32 col[2] = { 0xFF000000u, 0xFF000000u };
        int top[2] = { -1, -1 };
        for (int screen = 0; screen < 2; screen++)
            for (int l = 0, best = 0; l < 2; l++)
                if (m->look[screen] >> l & 1 && z[l][i] > best) { best = z[l][i]; top[screen] = l; col[screen] = c[l][i]; }
        const uint8 bit = top[0] < 0 ? 0x20 : (uint8)(1 << top[0]);
        px[i] = top[1] >= 0 && m->look[2] & 2 && m->look[3] & bit ? Maths(col[0], col[1], m->look[3]) : col[0];
    }
}

const uint32 *GdMapTile(const GdMap *cm, int x, int y, int size)
{
    static const uint32 kBlack[256];
    GdMap *m = (GdMap *)cm;
    x &= 255; y &= 255;
    const uint32 one = (uint32)CellAt(m, 0, x, y), two = m->second ? (uint32)CellAt(m, 1, x, y) : 0xFFFF;
    const uint32 key = one << 16 | two;
    uint32 h = (key * 2654435761u) >> 19;
    int at;
    while ((at = m->hash[h]) >= 0 && m->cache[at].key != key) h = (h + 1) % kHash;
    if (at < 0) {
        if (m->ncache >= kHash * 3 / 4) return kBlack;
        if (m->ncache == m->room) {
            const int room = m->room ? m->room * 2 : 256;
            Tile *more = (Tile *)realloc(m->cache, (size_t)room * sizeof(Tile));
            if (!more) return kBlack;
            m->cache = more; m->room = room;
        }
        at = m->hash[h] = m->ncache++;
        Tile *t = &m->cache[at];
        t->key = key;
        DrawTile(m, (int)one, (int)two, t->px);
        for (uint32 *from = t->px, *to = t->px + 256, n = 16; n > 1; from = to, to += (n / 2) * (n / 2), n /= 2)
            for (uint32 v = 0; v < n / 2; v++) for (uint32 u = 0; u < n / 2; u++) {
                const uint32 *q = from + 2 * v * n + 2 * u, a = q[0], b = q[1], c = q[n], d = q[n + 1];
                const uint32 rb = ((a & 0xFF00FF) + (b & 0xFF00FF) + (c & 0xFF00FF) + (d & 0xFF00FF)) >> 2 & 0xFF00FF;
                const uint32 g = ((a & 0xFF00) + (b & 0xFF00) + (c & 0xFF00) + (d & 0xFF00)) >> 2 & 0xFF00;
                to[v * (n / 2) + u] = 0xFF000000u | rb | g;
            }
    }
    return m->cache[at].px + (size == 16 ? 0 : size == 8 ? 256 : size == 4 ? 320 : size == 2 ? 336 : 340);
}

/* ================================================================================ drawing */

void GdFill(GdCanvas *c, int x, int y, int w, int h, uint32 colour)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > c->w) w = c->w - x;
    if (y + h > c->h) h = c->h - y;
    for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) c->px[(y + v) * c->w + x + u] = colour;
}

static uint32 Mix(uint32 under, uint32 over, unsigned a)
{
    uint32 out = 0xFF000000u;
    for (int s = 0; s < 24; s += 8) out |= (((under >> s & 255) * (255 - a) + (over >> s & 255) * a) / 255) << s;
    return out;
}

void GdBlend(GdCanvas *c, int x, int y, int w, int h, uint32 colour)
{
    for (int v = y < 0 ? 0 : y; v < y + h && v < c->h; v++)
        for (int u = x < 0 ? 0 : x; u < x + w && u < c->w; u++) {
            uint32 *p = &c->px[v * c->w + u];
            *p = Mix(*p, colour, colour >> 24);
        }
}

/* The menu's colours: eight sets of four, for the window colour the player chose ($7E:56DF). */
static uint32 MenuColour(int set, int index)
{
    const uint32 table = 0x80000 + GdRom16(0xBB93 + (g_ram[0x56DF] & 14u));
    return Argb(GdRom16(table + 8u * (uint32)set + 2u * (uint32)index));
}

uint32 GdInk(int which)
{
    switch (which) {
    case GD_GREY: return Mix(MenuColour(0, 3), MenuColour(0, 1), 178);
    case GD_GREEN: return MenuColour(5, 1) == 0xFF000000u ? 0xFF00D094u : Mix(MenuColour(5, 1), 0xFFFFFFFFu, 60);
    case GD_RED: return Mix(MenuColour(6, 1), 0xFFFFFFFFu, 70);
    case GD_GOLD: return 0xFFF7D070u;   /* the one colour the menu does not have */
    default: return MenuColour(0, 1);
    }
}

/* Signs the game's font lacks. */
static const struct { char c; uint8 row[16]; } kExtra[] = {
    { '+', { 0, 0, 0, 0, 0, 0x10, 0x10, 0x10, 0x7C, 0x10, 0x10, 0x10, 0, 0, 0, 0 } },
    { '/', { 0, 0, 0, 0x04, 0x04, 0x08, 0x08, 0x10, 0x10, 0x20, 0x20, 0x40, 0x40, 0, 0, 0 } },
    { '%', { 0, 0, 0, 0x62, 0x94, 0x94, 0x68, 0x08, 0x10, 0x16, 0x29, 0x29, 0x46, 0, 0, 0 } },
    { '<', { 0, 0, 0, 0, 0x08, 0x18, 0x38, 0x78, 0x78, 0x38, 0x18, 0x08, 0, 0, 0, 0 } },
    { '>', { 0, 0, 0, 0, 0x20, 0x30, 0x38, 0x3C, 0x3C, 0x38, 0x30, 0x20, 0, 0, 0, 0 } },
    { '*', { 0, 0, 0, 0, 0, 0x10, 0x38, 0x7C, 0x7C, 0x7C, 0x38, 0x10, 0, 0, 0, 0 } },
};

static uint8 Glyph(char c)
{
    switch (c) {
    case ' ': return 0;
    case '!': return 0x3E;
    case '?': return 0x3F;
    case ',': return 0x3B;
    case '\'': return 0x3C;
    case '.': return 0x2D;
    case ':': return 0x2E;
    case '-': return 0x29;
    case '(': return 0x7C;
    case ')': return 0x7D;
    default: return (uint8)c;
    }
}

void GdText(GdCanvas *c, int x, int y, const char *text, uint32 colour, int scale)
{
    const uint32 shade = Mix(0xFF000000u | (colour & 0xFFFFFF), 0xFF000000u, 110);
    for (; *text; text++, x += 8 * scale) {
        const uint8 *own = NULL;
        for (size_t i = 0; i < sizeof kExtra / sizeof kExtra[0]; i++) if (kExtra[i].c == *text) own = kExtra[i].row;
        const uint8 g = Glyph(*text);
        if (!own && !g) continue;
        for (int v = 0; v < 16; v++) {
            uint8 a, b = 0;
            if (own) a = own[v];
            else {
                const uint32 tile = 0x176100 + (Stock16(0x185A1 + 4u * g + (v >= 8 ? 2 : 0)) & 0x3FFu) * 16 + (v & 7u) * 2;
                a = Bof2LangStockByte(tile); b = Bof2LangStockByte(tile + 1);   /* a translation's font has other signs */
            }
            for (int u = 0; u < 8; u++) {
                const int k = (a >> (7 - u) & 1) | (b >> (7 - u) & 1) << 1;
                if (k == 1) GdFill(c, x + u * scale, y + v * scale, scale, scale, colour);
                else if (k == 2) GdFill(c, x + u * scale, y + v * scale, scale, scale, shade);
            }
        }
    }
}

/* The frame's own tiles: 9 corner, 10 top, 11 side; the game turns them round for the other edges. */
static void FrameTile(GdCanvas *c, int x, int y, int tile, int fx, int fy, int set)
{
    for (int v = 0; v < 8; v++) {
        const uint32 at = 0x176100 + 16u * (uint32)tile + 2u * (uint32)(fy ? 7 - v : v);
        for (int u = 0; u < 8; u++) {
            const int b = fx ? u : 7 - u, k = (GdRom(at) >> b & 1) | (GdRom(at + 1) >> b & 1) << 1;
            if ((k == 1 || k == 2) && x + u >= 0 && x + u < c->w && y + v >= 0 && y + v < c->h)
                c->px[(y + v) * c->w + x + u] = MenuColour(set, k);
        }
    }
}

void GdWindow(GdCanvas *c, int x, int y, int w, int h, int bright)
{
    const uint32 base = MenuColour(bright ? 1 : 0, 3), top = Mix(base, 0xFFFFFFFFu, 18), low = Mix(base, 0xFF000000u, 60);
    for (int v = 2; v < h - 2; v++) GdFill(c, x + 2, y + v, w - 4, 1, Mix(top, low, (unsigned)(v * 255 / (h > 1 ? h : 1))));
    for (int u = 8; u < w - 8; u += 8) {
        const int at = u > w - 16 ? w - 16 : u;
        FrameTile(c, x + at, y, 10, 0, 0, 0);
        FrameTile(c, x + at, y + h - 8, 10, 0, 1, 0);
    }
    for (int v = 8; v < h - 8; v += 8) {
        const int at = v > h - 16 ? h - 16 : v;
        FrameTile(c, x, y + at, 11, 0, 0, 0);
        FrameTile(c, x + w - 8, y + at, 11, 1, 0, 0);
    }
    FrameTile(c, x, y, 9, 0, 0, 0);
    FrameTile(c, x + w - 8, y, 9, 1, 0, 0);
    FrameTile(c, x, y + h - 8, 9, 0, 1, 0);
    FrameTile(c, x + w - 8, y + h - 8, 9, 1, 1, 0);
}
