#ifndef BOF2_SYSTEM_H
#define BOF2_SYSTEM_H
/* Saves, speed and achievements: the Esc-menu rows of the toolkit features this port turns on, and the battery save
 * written while playing (src/bof2_system.c); the in-game RetroAchievements sign-in (src/bof2_signin.c). */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

int Bof2SystemPrepareRom(uint8_t **rom, size_t *size, const char *path);
void Bof2SystemOnMachineReady(void);
void Bof2SystemAfterFrame(void);
void Bof2SystemOnStateLoaded(int source);
/* The battery memory holds at least one save of the game: loading a slot then keeps the saves the player has now. */
bool Bof2SystemHasSave(const uint8_t *sram, size_t size);

/* The ROM file being played. */
const char *Bof2RomPath(void);

/* Adds the SIGN IN and SIGN OUT rows and the panel behind them. */
void Bof2SignInOnMachineReady(void);
bool Bof2SignInIsOpen(void);

#endif
