#ifndef BOF2_GAMEDATA_H
#define BOF2_GAMEDATA_H
/* Readers for the game's own data, for the Field Guide (docs/FIELD_GUIDE.md): names, tables, map pictures, the menu
 * font and window. Everything comes from the cartridge the player loaded, at run time. Read only. */
#include <stddef.h>
#include "types.h"

uint8 GdRom(uint32 offset);        /* a byte of the loaded cartridge; 0 outside it */
uint16 GdRom16(uint32 offset);

/* ---- names. Every one ends in 0; characters are the game's own codes (letters and digits are ASCII). */
enum { GD_NAME = 24, GD_MAPS = 0x26D, GD_ENEMIES = 200 };
void GdItemName(int item, char out[GD_NAME]);
void GdPlaceName(int map, char out[GD_NAME]);       /* "" when the game has no name for it */
int GdPlaceId(int map);                             /* maps with the same id share a name */
int GdAreaType(int map);                            /* 0 world map, 1 town, 2 inside, 3 enemies about */
void GdSpeaker(int message, char out[GD_NAME]);     /* who says a line of the script */
void GdShamanName(int shaman, char out[GD_NAME]);

/* ---- things on a map */
typedef struct GdChest { uint8 x, y, index, item; } GdChest;
typedef struct GdExit { uint8 x, y; uint16 map; } GdExit;   /* map 0x2FF: depends on the story */
int GdChests(int map, GdChest *out, int max);
int GdSearchSpots(int map, GdChest *out, int max);  /* drawers, jars and so on that hold an item */
int GdExits(int map, GdExit *out, int max);

/* ---- enemies */
typedef struct GdEnemy {
    char name[GD_NAME];
    uint16 hp, ap, exp, zenny;
    uint8 atk, def, agi, wis;
    uint8 type;                 /* what it is made of: GD_T_* */
    uint8 drop_common, drop_rare, drop_256;   /* chance of any drop in 256; see DrawMonsters */
    uint8 world, story;         /* met on the world map; met in no random battle */
    uint8 world_at[32];         /* the world map squares, 16x16 tiles each, 16 in a row */
    uint16 nmaps, maps[24];
} GdEnemy;
enum { GD_T_SPIRIT = 1, GD_T_FIRE = 2, GD_T_WATER = 4, GD_T_ICE = 8, GD_T_WING = 16, GD_T_UNDEAD = 32 };
const GdEnemy *GdEnemyInfo(int id);

/* ---- shops: item ids, 0 at the end */
int GdShop(int shop, uint8 *out, int max);
int GdItemPrice(int item);

/* ---- pictures of maps. Coordinates are the game's 16x16 tiles, 0-255 across and down. */
typedef struct GdMap GdMap;
/* look: the screen the game set for this map (main and sub screen, CGWSEL, CGADSUB), or NULL: water, mist and light. */
const GdMap *GdMapLoad(int map, const uint8 look[4]);   /* keeps the last few; NULL when the map has no picture */
/* One tile at `size` 16, 8, 4, 2 or 1 pixels, size*size of ARGB. */
const uint32 *GdMapTile(const GdMap *m, int x, int y, int size);
void GdMapForget(void);            /* the cartridge changed */

/* ---- drawing in the menu's style, into a picture of w x h ARGB */
typedef struct GdCanvas { uint32 *px; int w, h; } GdCanvas;
void GdFill(GdCanvas *c, int x, int y, int w, int h, uint32 colour);
void GdBlend(GdCanvas *c, int x, int y, int w, int h, uint32 colour);   /* alpha in the top byte */
void GdText(GdCanvas *c, int x, int y, const char *text, uint32 colour, int scale);   /* 8x16 letters */
void GdWindow(GdCanvas *c, int x, int y, int w, int h, int bright);     /* the menu window in the player's colour */
uint32 GdInk(int which);           /* the menu's own text colours: GD_WHITE... */
enum { GD_WHITE, GD_GREY, GD_GREEN, GD_RED, GD_GOLD };

#endif
