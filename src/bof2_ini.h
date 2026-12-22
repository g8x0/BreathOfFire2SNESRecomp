#ifndef BOF2_INI_H
#define BOF2_INI_H
/* Small settings files in the data folder that the launcher writes too: randomizer.ini, archipelago.ini. */
#include <stddef.h>

int Bof2IniGet(const char *file, const char *section, const char *key, char *out, size_t cap);   /* 1 when there */
int Bof2IniSet(const char *file, const char *section, const char *key, const char *value);       /* other lines stay */
int Bof2IniOn(const char *value);                                  /* on, 1, true, yes */
void Bof2MakeFolders(const char *path);                            /* below the data folder, every level */
void Bof2RandomLetters(char *out, int n);                          /* n letters and digits nobody can misread */

#endif
