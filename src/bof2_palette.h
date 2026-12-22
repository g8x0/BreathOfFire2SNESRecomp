#ifndef BOF2_PALETTE_H
#define BOF2_PALETTE_H
/* Palette packs (bof2_palette.c, docs/PALETTE_PACKS.md). */
#include <stdint.h>
struct SnesConfigBinding;
int Bof2PaletteBindings(struct SnesConfigBinding *out);   /* config.ini [Gameplay] PalettePack; returns how many */
void Bof2PaletteOnMachineReady(void);                     /* after the options: adds its Esc-menu rows */
int Bof2PaletteTest(const char *args);                    /* test builds: "use <name>", "save", "" = lines matched so far */
#endif
