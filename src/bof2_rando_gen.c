/* See bof2_rando_gen.h.
 *
 * In the ROM (offsets into the 3 MB image):
 *   063D3A  the chest table: 160 item ids. A chest's number is its place here and its flag at $7E:5630.
 *   05B500  dressers: a word per map (0 none) to a count and 4-byte records x, y, item, flag at $7E:5650. A wide
 *           dresser has a record for each half. Flags from $80 up are signs and other things to look at.
 *   03FAC0  what shops sell: 33 lists of item ids, each ended by 0. Lists 0-10 sell things to use, 12-32 things to
 *           wear; list 11 (the whale watcher's cakes) stays.
 *   054B40  what enemies drop: 64 pairs, the common item and the rare one.
 *   070000  item records of 16 bytes, the name first.
 *
 * The shuffle, the same on every PC for the same seed and options:
 *   key = 64-bit FNV-1a of "BOF2RANDO/1|seed=<text>|hidden=h|fishing=f|shops=s|drops=d"
 *   SplitMix64 from the key gives a, b, c; the folder name is the top half of a; PCG32 starts from b and c. Shops and
 *   drops have their own streams (key ^ "SHOP", key ^ "DROP"), so neither changes where the chests' items go.
 *   Fisher-Yates over the items that take part; then a sunken chest that got money swaps with a chest that has none,
 *   because the catch code would put the money in the bag as a thing.
 * Key items are not in any chest, so the story cannot break (docs/RANDOMIZER.md, "What was proven"). */
#include "bof2_rando_gen.h"
#include "bof2_icons.h"

#include <stdio.h>
#include <string.h>

enum { CHESTS = 0x63D3A, DRESSERS = 0x5B500, ITEMS = 0x70000, MAPS = 0x201, SHOPS = 33, CAKES = 11 };

/* FNV-1a sums of the original tables: chests (160 bytes), dressers (the first $772 bytes), shop lists. */
#define BOF2_CHEST_SUM 0x968F2902u
#define BOF2_DRESSER_SUM 0x02FA99F8u
#define BOF2_SHOP_SUM 0xBC033D97u

static uint32_t W(const uint8_t *rom, uint32_t at) { return rom[at] | (uint32_t)rom[at + 1] << 8; }

static uint32_t Fnv32(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

int Bof2RandoLocate(const uint8_t *rom, size_t size, Bof2Loc *out, int most)
{
    enum { CHEST, HIDDEN, SUNKEN, KEY };
    static const Bof2Loc kList[] = {
#define LOC(kind, number, place, spot, story, fixed, missable) \
        { kind, number, story, fixed, missable, 0, 0, { 0 }, place, spot },
#include "bof2_locations.inc"
#undef LOC
    };
    const int n = (int)(sizeof kList / sizeof kList[0]);
    if (!rom || size < 0x300000 || n > most) return -1;
    if (Fnv32(rom + CHESTS, 160) != BOF2_CHEST_SUM || Fnv32(rom + DRESSERS, 0x772) != BOF2_DRESSER_SUM) return -1;
    memcpy(out, kList, sizeof kList);
    for (int i = 0; i < n; i++) {
        Bof2Loc *l = &out[i];
        if (l->kind == kBof2Key) { l->item = l->number; continue; }
        if (l->kind != kBof2Hidden) { l->at[l->spots++] = CHESTS + l->number; l->item = rom[CHESTS + l->number]; continue; }
        for (uint32_t m = 0; m < MAPS; m++) {
            const uint32_t p = W(rom, DRESSERS + m * 2);
            if (!p) continue;
            for (uint32_t k = 0, at = DRESSERS + p + 1; k < rom[DRESSERS + p]; k++, at += 4) {
                if (rom[at + 3] != l->number) continue;
                if (l->spots == kBof2MostSpots) return -1;
                l->at[l->spots++] = at + 2;
            }
        }
        if (!l->spots) return -1;
        l->item = rom[l->at[0]];
    }
    return n;
}

int Bof2RandoIsMoney(uint8_t item) { return item >= 0x53 && item <= 0x56; }

int Bof2RandoTakesPart(const Bof2Loc *l, const Bof2RandoOptions *opt)
{
    if (l->fixed) return 0;
    switch (l->kind) {
    case kBof2Chest: return 1;
    case kBof2Hidden: return opt->hidden;
    case kBof2Sunken: return opt->fishing;
    }
    return 0;
}

/* ---- numbers from a seed */

uint64_t Bof2RandoKey(const char *seed, const Bof2RandoOptions *opt)
{
    char text[256];
    snprintf(text, sizeof text, BOF2_RANDO_GENERATOR "|seed=%s|hidden=%d|fishing=%d|shops=%d|drops=%d", seed ? seed : "",
             !!opt->hidden, !!opt->fishing, !!opt->shops, !!opt->drops);
    uint64_t h = 0xCBF29CE484222325ull;
    for (const char *p = text; *p; p++) h = (h ^ (uint8_t)*p) * 0x100000001B3ull;
    return h;
}

static uint64_t SplitMix(uint64_t *x)
{
    uint64_t z = (*x += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

void Bof2RandoHash(uint64_t key, char out[9])
{
    snprintf(out, 9, "%08x", (unsigned)(SplitMix(&key) >> 32));
}

typedef struct Pcg { uint64_t state, inc; } Pcg;

static uint32_t Next(Pcg *r)
{
    const uint64_t old = r->state;
    r->state = old * 6364136223846793005ull + r->inc;
    const uint32_t x = (uint32_t)(((old >> 18) ^ old) >> 27), rot = (uint32_t)(old >> 59);
    return x >> rot | x << ((32 - rot) & 31);
}

static Pcg Start(uint64_t key)
{
    SplitMix(&key);
    const uint64_t b = SplitMix(&key), c = SplitMix(&key);
    Pcg r = { 0, c << 1 | 1 };
    Next(&r);
    r.state += b;
    Next(&r);
    return r;
}

static int Below(Pcg *r, int n)
{
    const uint32_t from = (uint32_t)(0u - (uint32_t)n) % (uint32_t)n;
    uint32_t v;
    while ((v = Next(r)) < from) {}
    return (int)(v % (uint32_t)n);
}

static void Swap(uint8_t *a, uint8_t *b) { const uint8_t t = *a; *a = *b; *b = t; }

static void Shuffle(Pcg *r, uint8_t *bytes, const int *slot, int n)
{
    for (int i = n - 1; i > 0; i--) Swap(&bytes[slot[i]], &bytes[slot[Below(r, i + 1)]]);
}

int Bof2RandoItems(const Bof2Loc *locs, int n, const Bof2RandoOptions *opt, uint64_t key, uint8_t *items)
{
    int slot[kBof2MostLocs], m = 0;
    for (int i = 0; i < n; i++) {
        items[i] = locs[i].item;
        if (Bof2RandoTakesPart(&locs[i], opt)) slot[m++] = i;
    }
    Pcg r = Start(key);
    Shuffle(&r, items, slot, m);
    for (int k = 0; k < m; k++) {
        const int f = slot[k];
        int other[kBof2MostLocs], c = 0;
        if (locs[f].kind != kBof2Sunken || !Bof2RandoIsMoney(items[f])) continue;
        for (int q = 0; q < m; q++)
            if (locs[slot[q]].kind != kBof2Sunken && !Bof2RandoIsMoney(items[slot[q]])) other[c++] = slot[q];
        Swap(&items[f], &items[other[Below(&r, c)]]);
    }
    return m;
}

int Bof2RandoShops(const uint8_t *rom, size_t size, const Bof2RandoOptions *opt, uint64_t key, uint8_t *out)
{
    if (!rom || size < 0x300000 || Fnv32(rom + kBof2ShopAt, kBof2ShopBytes) != BOF2_SHOP_SUM) return -1;
    memcpy(out, rom + kBof2ShopAt, kBof2ShopBytes);
    if (!opt->shops) return 0;
    int list[kBof2ShopBytes], total = 0;
    for (int i = 0, l = 0; i < kBof2ShopBytes; i++) { list[i] = out[i] ? l : -1; l += !out[i]; }
    Pcg r = Start(key ^ 0x53484F5053484F50ull);
    for (int wear = 0; wear < 2; wear++) {
        int slot[kBof2ShopBytes], m = 0;
        for (int i = 0; i < kBof2ShopBytes; i++)
            if (list[i] >= 0 && list[i] != CAKES && (list[i] > CAKES) == wear) slot[m++] = i;
        Shuffle(&r, out, slot, m);
        /* A shop never sells one thing twice: the second one trades places with a slot elsewhere that takes it. */
        for (int i = 0; i < m; i++)
            for (int tries = 0; tries < 200; tries++) {
                const int a = slot[i];
                int twice = 0, bad = 0;
                for (int k = 0; k < kBof2ShopBytes; k++) twice |= k != a && list[k] == list[a] && out[k] == out[a];
                if (!twice) break;
                const int b = slot[Below(&r, m)];
                if (list[b] == list[a]) continue;
                for (int k = 0; k < kBof2ShopBytes; k++)
                    bad |= (k != b && list[k] == list[b] && out[k] == out[a]) || (k != a && list[k] == list[a] && out[k] == out[b]);
                if (!bad) Swap(&out[a], &out[b]);
            }
        total += m;
    }
    return total;
}

int Bof2RandoDrops(const uint8_t *rom, size_t size, const Bof2RandoOptions *opt, uint64_t key, uint8_t *out)
{
    if (!rom || size < 0x300000) return -1;
    memcpy(out, rom + kBof2DropAt, kBof2DropBytes);
    if (!opt->drops) return 0;
    Pcg r = Start(key ^ 0x44524F5044524F50ull);
    for (int rare = 0; rare < 2; rare++) {   /* common among common, rare among rare */
        int slot[kBof2DropBytes / 2];
        for (int i = 0; i < kBof2DropBytes / 2; i++) slot[i] = i * 2 + rare;
        Shuffle(&r, out, slot, kBof2DropBytes / 2);
    }
    return kBof2DropBytes;
}

void Bof2RandoItemName(const uint8_t *rom, size_t size, uint8_t item, char *out, size_t cap)
{
    /* The money bags' own names are "1C", "100C" and so on. */
    size_t n = 0;
    const char *kind = ITEMS + item * 16u < size ? Bof2IconWord(rom[ITEMS + item * 16u]) : NULL;
    for (int i = kind != NULL; i < 8 && ITEMS + item * 16u + 8 <= size && n + 1 < cap; i++) {
        const uint8_t c = rom[ITEMS + item * 16u + i];
        if (!c) break;
        out[n++] = c > 0x20 && c < 0x7F && c != '<' ? (char)c : c == '<' ? '\'' : '-';
    }
    out[n] = 0;
    if (kind && n + strlen(kind) + 1 < cap) snprintf(out + n, cap - n, " %s", kind);
    if (!n) snprintf(out, cap, "#%02X", item);
}
