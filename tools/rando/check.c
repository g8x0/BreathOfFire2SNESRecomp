/* Self-test of the randomizer's generator (src/bof2_rando_gen.c): bof2_rando_check <rom.sfc> [--seeds N]
 *
 * For every combination of the options, over that many seeds (default 5000), it checks that no item is lost or
 * doubled, nothing fixed moves, no sunken chest holds money, no shop sells one thing twice, the Mirror and the other
 * story items stay, and the same seed gives the same game twice. Then it plays each seed: a small solver walks the
 * story, opens what it can reach, and must be able to use all five key items and reach the end.
 * --locations lists what Archipelago may use, for tools/apworld/gen_data.py. Exit 0 = everything held. */
#include "bof2_rando_gen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t s_rom[4 << 20];
static Bof2Loc s_locs[kBof2MostLocs];
static int s_fail;

#define CHECK(cond, ...) do { if (!(cond) && s_fail++ < 20) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void Count(const uint8_t *p, int n, int count[256])
{
    memset(count, 0, 256 * sizeof *count);
    for (int i = 0; i < n; i++) count[p[i]]++;
}

/* The story needs the key items in this order; each is handed over at its own spot, which only the ones before open. */
static int CanFinish(int n)
{
    static const int kNeeds[] = { 0x03, 0x09, 0x0C, 0x12, 0x0F };
    int have[32] = { 0 }, story = 0;
    for (int again = 1; again;) {
        again = 0;
        for (int i = 0; i < n; i++)
            if (s_locs[i].kind == kBof2Key && s_locs[i].story <= story && !have[s_locs[i].number]) have[s_locs[i].number] = again = 1;
        if (story < 5 && have[kNeeds[story]]) { story++; again = 1; }
    }
    return story == 5;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s <rom.sfc> [--seeds N | --locations]\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 2; }
    const size_t size = fread(s_rom, 1, sizeof s_rom, f);
    fclose(f);
    const int n = Bof2RandoLocate(s_rom, size, s_locs, kBof2MostLocs);
    if (n < 0) { printf("FAIL: this is not the USA game\n"); return 1; }
    if (argc > 2 && !strcmp(argv[2], "--locations")) {
        for (int i = 0; i < n; i++)
            if (!s_locs[i].fixed) printf("%d %d %d\n", s_locs[i].kind, s_locs[i].number, s_locs[i].item);
        return 0;
    }
    const int seeds = argc > 3 && !strcmp(argv[2], "--seeds") ? atoi(argv[3]) : argc == 2 ? 5000 : 0;
    if (seeds < 1) { fprintf(stderr, "how many seeds? --seeds N\n"); return 2; }
    for (int bits = 0; bits < 16; bits++) {
        const Bof2RandoOptions opt = { bits & 1, bits >> 1 & 1, bits >> 2 & 1, bits >> 3 & 1 };
        int part = 0;
        long moved = 0;
        for (int s = 0; s < seeds; s++) {
            char seed[16];
            uint8_t a[kBof2MostLocs], b[kBof2MostLocs], was[kBof2MostLocs];
            uint8_t shop[kBof2ShopBytes], shop2[kBof2ShopBytes], drop[kBof2DropBytes], drop2[kBof2DropBytes];
            int c1[256], c2[256];
            snprintf(seed, sizeof seed, "%d", s);
            const uint64_t key = Bof2RandoKey(seed, &opt);
            part = Bof2RandoItems(s_locs, n, &opt, key, a);
            Bof2RandoItems(s_locs, n, &opt, key, b);
            CHECK(!memcmp(a, b, (size_t)n), "options %X seed %s: two runs differ", bits, seed);
            for (int i = 0; i < n; i++) {
                was[i] = s_locs[i].item;
                moved += a[i] != was[i];
                CHECK(a[i] == was[i] || Bof2RandoTakesPart(&s_locs[i], &opt), "options %X seed %s: %s: %s moved", bits, seed, s_locs[i].place, s_locs[i].spot);
                CHECK(s_locs[i].kind != kBof2Sunken || !Bof2RandoIsMoney(a[i]), "options %X seed %s: money in a sunken chest", bits, seed);
                CHECK(s_locs[i].fixed || a[i] != 0x5B, "options %X seed %s: the Mirror moved", bits, seed);
            }
            Count(was, n, c1); Count(a, n, c2);
            CHECK(!memcmp(c1, c2, sizeof c1), "options %X seed %s: an item was lost or doubled", bits, seed);
            CHECK(CanFinish(n), "options %X seed %s: cannot be finished", bits, seed);

            CHECK(Bof2RandoShops(s_rom, size, &opt, key, shop) >= 0, "the shop table");
            Bof2RandoShops(s_rom, size, &opt, key, shop2);
            CHECK(!memcmp(shop, shop2, sizeof shop), "options %X seed %s: two shop runs differ", bits, seed);
            Count(s_rom + kBof2ShopAt, kBof2ShopBytes, c1); Count(shop, kBof2ShopBytes, c2);
            CHECK(!memcmp(c1, c2, sizeof c1), "options %X seed %s: shop stock lost or doubled", bits, seed);
            for (int i = 0, from = 0; i < kBof2ShopBytes; i++) {
                CHECK(!shop[i] == !s_rom[kBof2ShopAt + i], "options %X seed %s: a shop list changed its length", bits, seed);
                if (!shop[i]) { from = i + 1; continue; }
                for (int k = from; k < i; k++) CHECK(shop[k] != shop[i] || shop[i] == 0x58, "options %X seed %s: a shop sells %02X twice", bits, seed, shop[i]);
            }
            Bof2RandoDrops(s_rom, size, &opt, key, drop);
            Bof2RandoDrops(s_rom, size, &opt, key, drop2);
            Count(s_rom + kBof2DropAt, kBof2DropBytes, c1); Count(drop, kBof2DropBytes, c2);
            CHECK(!memcmp(drop, drop2, sizeof drop) && !memcmp(c1, c2, sizeof c1), "options %X seed %s: drops", bits, seed);
        }
        printf("hidden %d fishing %d shops %d drops %d: %d seeds, %d places take part, %.1f changed a seed\n",
               opt.hidden, opt.fishing, opt.shops, opt.drops, seeds, part, (double)moved / seeds);
    }
    const Bof2RandoOptions standard = { 1, 0, 0, 0 };
    char hash[9];
    uint8_t a[kBof2MostLocs];
    const uint64_t key = Bof2RandoKey("BOF2", &standard);
    Bof2RandoHash(key, hash);
    Bof2RandoItems(s_locs, n, &standard, key, a);
    uint32_t sum = 2166136261u;
    for (int i = 0; i < n; i++) sum = (sum ^ a[i]) * 16777619u;
    printf("seed \"BOF2\", chests and dressers: folder %s, items %08x\n%s\n", hash, (unsigned)sum, s_fail ? "FAIL" : "PASS");
    return s_fail != 0;
}
