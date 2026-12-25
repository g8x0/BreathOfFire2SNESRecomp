#ifndef BOF2_LANG_H
#define BOF2_LANG_H
/* Languages from the player's own translation patch (src/bof2_lang.c, docs/LANGUAGES.md). */
#include <stddef.h>
#include <stdint.h>

/* Host hook prepare_rom: applies the chosen patch to the image in memory. The ROM file is never written. */
void Bof2LangPrepareRom(uint8_t **rom, size_t *size);
/* First at machine ready: this language's save folder, achievements off, what went wrong if anything did. */
void Bof2LangOnMachineReady(void);
void Bof2LangMenuRows(void);
/* config.ini [Language], so the host knows the section. Returns how many. */
struct SnesConfigBinding;
int Bof2LangBindings(struct SnesConfigBinding *out);

const char *Bof2LangCode(void);   /* "en", "es", ... as playing now */

/* THE QUESTION FOR EVERY FEATURE: is this the game's own code? 1 in English and in translations that only change text
 * and pictures. 0 in one with its own program parts: assume nothing about code, tables or memory there. */
int Bof2StockCode(void);
/* 1 until a translation's own check of the ROM is over (once, at its first start). If one byte differs from what its
 * maker had, it stops for good at "Failure! Did you patch it correctly?". */
int Bof2LangCheckingRom(void);
int Bof2LangDefinitive(void);   /* the whole hack is playing: its own shops, treasure and rules */
/* 1 when the loaded image has the original's bytes around this address. Bof2Arm asks it for every hook. */
int Bof2LangSameBytes(uint32_t pc24);
/* A byte of the original image, whatever is playing. For names: the translations keep theirs in another form elsewhere and
 * have other text in the original's tables. */
uint8_t Bof2LangStockByte(uint32_t offset);
/* 1 when an option (its config.ini key) is proven in the language playing now. Others are held at the original. */
int Bof2LangOptionWorks(const char *key);
/* A hack that brings this option's change itself: the row is dimmed and says so. */
int Bof2LangBuiltIn(const char *key);

#endif
