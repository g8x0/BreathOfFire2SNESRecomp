#ifndef BOF2_ROMEDIT_H
#define BOF2_ROMEDIT_H
/* Options that change the game's data (tables, names, pictures) in the loaded cartridge image. The player's ROM file is
 * never touched. Every change goes into one guarded SnesImageEdit, so the engine reselects native code for what
 * differs; nobody writes to g_snes->cart->rom. */
#include "types.h"

/* A filler writes what its options want into a private copy that starts as the player's own ROM (or translation). */
typedef void Bof2RomFill(uint8 *rom, uint32 size);

void Bof2RomEditAdd(Bof2RomFill *fill);   /* at machine ready, before Bof2RomEditStart */
void Bof2RomEditStart(void);              /* machine ready, last: keeps the original and applies the first edit; later while
                                           * a translation still checks the ROM (Bof2LangCheckingRom) */
void Bof2RomEditRequest(void);            /* an option changed: applied before the next frame, never inside a hook */
void Bof2RomEditBeforeFrame(void);

#endif
