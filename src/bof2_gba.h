#ifndef BOF2_GBA_H
#define BOF2_GBA_H
/* The player's own GBA ROM and portrait patch (docs/GBA.md). Both are read into memory and never copied or written. */
#include "types.h"

void Bof2GbaStart(void);          /* machine ready, before Bof2RomEditStart: reads the two files the player chose */
int Bof2GbaRows(int page);        /* their rows on the Esc menu's GBA page; how many there should be */
int Bof2GbaVerified(void);        /* the GBA ROM is the right one */
void Bof2GbaUiLoad(const uint8 *rom);   /* bof2_gbaui.c: takes the battle art out of the ROM; NULL: there is none */
uint16 Bof2GbaColor(uint16 c);    /* one of its colours (BGR555) as "GBA colours" wants it */
int Bof2GbaTest(const char *args, char *out, size_t cap);   /* test builds: "rom PATH", "patch PATH", "" for the state */

#endif
