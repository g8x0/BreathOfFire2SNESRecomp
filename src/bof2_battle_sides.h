#ifndef BOF2_BATTLE_SIDES_H
#define BOF2_BATTLE_SIDES_H

#include <stdint.h>

/* How the battle grounds go on at the sides in widescreen. Made ahead of time; see tools/widescreen/make_sides.py. */
enum { kBattleSideCols = 36, kBattleSideRows = 20, kBattleSideMaxRows = 64 };
typedef struct Bof2BattleSides {
    uint64_t map;                       /* FNV-1a over 640 tilemap entries, 20 rows from first */
    int first;                          /* the map row the picture starts at */
    int rows;                           /* 20, or 64 where the view travels over the whole map */
    const char *const (*row)[2];        /* left and right, kBattleSideCols cells of two digits: 36 * a + b */
} Bof2BattleSides;
extern const Bof2BattleSides kBof2BattleSides[];
extern const int kBof2BattleSidesCount;

#endif
