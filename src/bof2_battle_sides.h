#ifndef BOF2_BATTLE_SIDES_H
#define BOF2_BATTLE_SIDES_H

#include <stdint.h>

/* How the battle grounds go on at the sides in widescreen. Made ahead of time; see tools/widescreen/make_sides.py. */
enum { kBattleSideCols = 28, kBattleSideRows = 20 };
typedef struct Bof2BattleSides {
    uint64_t map;                       /* FNV-1a over the picture's 640 tilemap entries */
    int first;                          /* the map row the picture starts at */
    const char *row[kBattleSideRows][2]; /* left and right, kBattleSideCols cells of two base-36 digits */
} Bof2BattleSides;
extern const Bof2BattleSides kBof2BattleSides[];
extern const int kBof2BattleSidesCount;

#endif
