/* See bof2_romedit.h. Adapted from Breath of Fire 1's bof_romedit.c. */
#include "bof2_romedit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bof2_lang.h"
#include "common_cpu_infra.h"
#include "program_sources.h"
#include "snes/snes.h"

enum { MOST = 16 };
static Bof2RomFill *s_fill[MOST];
static int s_fills, s_pending;
static uint8 *s_original;
static uint32 s_size;

void Bof2RomEditAdd(Bof2RomFill *fill)
{
    if (s_fills == MOST) { fprintf(stderr, "[romedit] ERROR: too many fillers\n"); return; }
    s_fill[s_fills++] = fill;
}

static int Commit(const char *why)
{
    SnesImageEdit edit;
    if (!s_original) return 1;
    if (!snes_image_edit_begin(&edit, g_snes->cart->rom, s_size, why)) return 0;
    memcpy(edit.data, s_original, s_size);
    for (int i = 0; i < s_fills; i++) s_fill[i](edit.data, s_size);
    const uint64_t before = snes_loaded_image_generation();
    const int ok = snes_image_edit_commit(&edit);
    snes_image_edit_cancel(&edit);
    if (!ok) fprintf(stderr, "[romedit] %s: did not commit, trying again next frame\n", why);
    else if (snes_loaded_image_generation() != before)
        fprintf(stderr, "[romedit] %s: applied; native bodies excluded now %u\n", why, snes_program_sources_invalidated());
    return ok;
}

void Bof2RomEditStart(void)
{
    if (!s_fills || !g_snes || !g_snes->cart || !g_snes->cart->rom || !g_snes->cart->romImageSize) return;
    s_size = (uint32)g_snes->cart->romImageSize;
    s_original = malloc(s_size);
    if (!s_original) return;
    memcpy(s_original, g_snes->cart->rom, s_size);
    s_pending = Bof2LangCheckingRom() || !Commit("start");
}

void Bof2RomEditRequest(void) { s_pending = 1; }
void Bof2RomEditBeforeFrame(void) { if (s_pending && !Bof2LangCheckingRom()) s_pending = !Commit("option"); }
