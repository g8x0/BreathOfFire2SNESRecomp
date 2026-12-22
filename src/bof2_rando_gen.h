#ifndef BOF2_RANDO_GEN_H
#define BOF2_RANDO_GEN_H
/* The randomizer's generator: where the items are, what may move, and the shuffle. Pure C with no engine in it, so
 * the game and the self-test (tools/rando/check.c) run the same code. docs/RANDOMIZER.md explains it for players. */
#include <stddef.h>
#include <stdint.h>

#define BOF2_RANDO_GENERATOR "BOF2RANDO/1"

enum { kBof2Chest, kBof2Hidden, kBof2Sunken, kBof2Key };   /* LOC kinds of src/bof2_locations.inc */
enum { kBof2MostLocs = 220, kBof2MostSpots = 4 };

typedef struct Bof2Loc {
    uint8_t kind, number, story, fixed, missable;
    uint8_t item;                       /* the original item id; a KEY spot's key item */
    uint8_t spots;                      /* bytes in the ROM that hold the item: rooms can share one flag */
    uint32_t at[kBof2MostSpots];
    const char *place, *spot;
} Bof2Loc;

typedef struct Bof2RandoOptions {
    int hidden;                         /* dressers and hidden walls */
    int fishing;                        /* the sunken chests */
    int shops;                          /* what shops sell */
    int drops;                          /* what enemies drop */
} Bof2RandoOptions;

/* Every location, in the order of src/bof2_locations.inc. Returns the count, or -1 when the tables are not the
 * original's (another version, or a hack that moved them). */
int Bof2RandoLocate(const uint8_t *rom, size_t size, Bof2Loc *out, int most);

int Bof2RandoIsMoney(uint8_t item);
int Bof2RandoTakesPart(const Bof2Loc *loc, const Bof2RandoOptions *opt);

uint64_t Bof2RandoKey(const char *seed, const Bof2RandoOptions *opt);
void Bof2RandoHash(uint64_t key, char out[9]);

/* items[i] gets the item for locs[i], its own when it does not take part. Returns how many take part. */
int Bof2RandoItems(const Bof2Loc *locs, int n, const Bof2RandoOptions *opt, uint64_t key, uint8_t *items);

/* The shop lists and the drop table, shuffled. out holds kBof2ShopBytes / kBof2DropBytes. Returns the slots that moved
 * about, 0 when the option is off (out is then the original), -1 when the shop table is not the original's. */
enum { kBof2ShopAt = 0x3FAC0, kBof2ShopBytes = 0xF7, kBof2DropAt = 0x54B40, kBof2DropBytes = 128 };
int Bof2RandoShops(const uint8_t *rom, size_t size, const Bof2RandoOptions *opt, uint64_t key, uint8_t *out);
int Bof2RandoDrops(const uint8_t *rom, size_t size, const Bof2RandoOptions *opt, uint64_t key, uint8_t *out);

void Bof2RandoItemName(const uint8_t *rom, size_t size, uint8_t item, char *out, size_t cap);

#endif
