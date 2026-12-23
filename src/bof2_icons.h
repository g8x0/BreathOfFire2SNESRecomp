#ifndef BOF2_ICONS_H
#define BOF2_ICONS_H
/* Signs for the kind of a weapon or armour, one letter wide, in front of the Definitive names (src/bof2_icons.c). */
#include <stdint.h>

/* Draws them into the loaded image's three places. 0, and nothing drawn, when a translation has other letters there. */
int Bof2IconsFill(uint8_t *rom, uint32_t size);
/* The game loads its letters when a map or a battle starts. This brings the signs into, or out of, letters that were
 * loaded before the switch or came with a save state. */
void Bof2IconsBeforeFrame(void);
/* "sword" and so on for a letter code that is a sign, else NULL. */
const char *Bof2IconWord(uint8_t code);

#endif
