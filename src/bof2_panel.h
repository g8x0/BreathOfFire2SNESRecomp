#ifndef BOF2_PANEL_H
#define BOF2_PANEL_H
/* Drawing on the finished picture, in the game's own pixels: enemy HP (bof2_enemyhp.c), notes in the menus
 * (bof2_menuinfo.c), the GBA battle screen (bof2_gbaui.c). Letters, digits and window frames are the tiles the game
 * has in video memory at that moment, so a translation's letters are used too, and none of its art is stored here.
 *
 * Display only: nothing here writes game memory. It is part of the picture, so shaders, widescreen, scaling, fades
 * and "Reduce flashing" treat it like the rest. Coordinates are those of the 256 x 224 screen; in widescreen x may
 * go below 0 and past 255. */
#include "types.h"
#include "beam_frame_driver.h"

typedef struct Bof2Line {      /* what one line of the picture was drawn with */
    uint8 mode, bright, on;    /* $2105; brightness 0-15; layers on either screen */
    uint8 bg3sc;
    uint16 bg3x, bg3y;
} Bof2Line;

extern Bof2Line g_bof2_line[224];

int Bof2PanelsWanted(void);                                       /* something may want to draw: record the lines */
void Bof2PanelRecord(const struct Ppu *ppu, unsigned line, void *context);
void Bof2PanelsDraw(void);                                        /* after the whole picture, sides included */

int Bof2SideWidth(void);                                          /* columns there are left and right of the 256 */
enum { BOF2_NONE = 0x8000 };                                      /* "no colour" */
void Bof2Plot(int x, int y, unsigned colour);                     /* a 15-bit SNES colour */
void Bof2Fill(int x, int y, int w, int h, unsigned colour);
uint32 Bof2PixelGet(int x, int y);
void Bof2PlotAdd(int x, int y, unsigned colour);                  /* the picture plus a colour, as the PPU adds */
void Bof2PlotRgb(int x, int y, uint32 rgb);                       /* 0xRRGGBB, dimmed like the line */

unsigned Bof2BoldTile(unsigned c);   /* the tile of a bold letter in the menus' font */
int Bof2TextPixel(int x, int y);                                  /* BG3 (windows and text) covers this pixel */
unsigned Bof2TilePixel(unsigned tile, int x, int y);              /* 0-3 of a BG3 tile */
/* One 8 x 8 tile of BG3 in palette `pal`, colour 0 left out. outline: a colour round the lit pixels, or BOF2_NONE. */
void Bof2Tile(unsigned tile, int pal, int x, int y, unsigned outline);
/* The bold 8 x 8 letters: digits, A-Z, a-z and / as the status screens write them. Returns the width. */
int Bof2BoldText(const char *text, int pal, int x, int y, unsigned outline);
/* The thin 8 x 16 letters of the menus. */
int Bof2ThinText(const char *text, int pal, int x, int y);
/* A window in the game's own frame, w and h in tiles, its inside added to the picture as the menus do. */
void Bof2Window(int x, int y, int w, int h);

/* The features: each draws itself if its option is on and its screen is up. */
int Bof2MenuInfoWanted(void);
void Bof2MenuInfoDraw(void);
void Bof2MenuInfoTest(int member, unsigned item, char *out, size_t cap);
int Bof2GbaUiWanted(void);
const char *Bof2GbaUiSeen(void);
void Bof2GbaUiDraw(void);
int Bof2GbaUiPoint(int px, int py, int *x, int *y);   /* the mouse: a place of the picture to a cell of the SNES box */
int Bof2EnemyHpWanted(void);
void Bof2EnemyHpDraw(void);
int Bof2EnemyHpDrawn(void);          /* tests: a bit for each of the five enemies whose gauge the last picture has */

#endif
