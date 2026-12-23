/* The numbers of Breath of Fire II Definitive Edition 2.3, a fan hack, one switch per subject.
 *
 * They are tables, so a switch is an edit of the loaded cartridge image (bof2_romedit.c). A subject goes in as a whole
 * or not at all: every byte has to be the original's first. Translations keep these tables where they are, and one that
 * does not keeps its own numbers.
 *
 * The spells' strength is not in a table: each has its own LDA #n in $C2, set with snes_mod_operand_set.
 *
 * Three new items (an apple and two weapons) come with ITEMS. Nobody gets one while ITEMS is off. */
#include "bof2_balance.h"
#include "bof2_icons.h"
#include "bof2_options.h"
#include "bof2_romedit.h"

#include <stdio.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "mod_operand.h"
#include "snes/snes.h"

enum { APPLE = 0x4F, GOOKING_SWORD = 0xB0, OUROBOROS = 0xB1, ITEMS = 0x70000,
       EXP = 0x56880, EXP_ROW = 98 * 3, EXP_END = EXP + 8 * EXP_ROW };

static const uint8 kOption[BALANCE_COUNT] = { OPT_DE_ENEMIES, OPT_DE_ITEMS, OPT_DE_SPELLS, OPT_DE_LEARN, OPT_DE_START,
                                              OPT_DE_LEVELS, OPT_DE_DROPS, OPT_DE_SHOPS,
                                              OPT_DE_ELEMENTS, OPT_DE_STATUS, OPT_DE_SKILLS };
static uint8 s_on[BALANCE_COUNT];

int Bof2BalanceOn(int kind) { return s_on[kind]; }

static void Fill(uint8 *rom, uint32 size)
{
    uint8 fits[BALANCE_COUNT];
    memset(fits, 1, sizeof fits);
    unsigned at = 0;
    for (unsigned i = 0; i < kBof2BalanceRunCount; at += kBof2BalanceRuns[i++].length) {
        const Bof2BalanceRun *r = &kBof2BalanceRuns[i];
        if (r->at + r->length > size || memcmp(rom + r->at, kBof2BalanceWas + at, r->length)) fits[r->kind] = 0;
    }
    for (int k = 0; k < BALANCE_COUNT; k++) {
        const int want = g_bof2_opt[kOption[k]];
        s_on[k] = want && fits[k];
        if (want && !fits[k]) fprintf(stderr, "[balance] subject %d left alone: this translation has other numbers\n", k);
    }
    at = 0;
    for (unsigned i = 0; i < kBof2BalanceRunCount; at += kBof2BalanceRuns[i++].length) {
        const Bof2BalanceRun *r = &kBof2BalanceRuns[i];
        if (!s_on[r->kind]) continue;
        for (unsigned k = 0; k < r->length; k++) {
            const uint8 v = kBof2BalanceNow[at + k];
            const int new_item = r->kind == BALANCE_DROPS ? v == APPLE || v == GOOKING_SWORD
                               : r->kind == BALANCE_START && v == OUROBOROS;
            if (!new_item || s_on[BALANCE_ITEMS]) rom[r->at + k] = v;
        }
    }
    if (s_on[BALANCE_ITEMS]) memcpy(rom + ITEMS + 16 * APPLE, "Apple\0\0", 8);
    /* Names one by one, in the eight letters every window has. A translation's own names are left alone. */
    if (g_bof2_opt[OPT_DE_NAMES]) {
        const int signs = Bof2IconsFill(rom, size);
        for (unsigned i = 0; i < kBof2NameCount; i++)
            if ((signs || !Bof2IconWord(kBof2Names[i].now[0])) && kBof2Names[i].at + 8 <= size && !memcmp(rom + kBof2Names[i].at, kBof2Names[i].was, 8))
                memcpy(rom + kBof2Names[i].at, kBof2Names[i].now, 8);
    }
    for (unsigned i = 0; i < kBof2BalanceOpCount; i++) {
        const Bof2BalanceOp *o = &kBof2BalanceOps[i];
        if (!s_on[o->kind]) snes_mod_operand_clear(o->pc24);
        else if (!snes_mod_operand_set(o->pc24, o->value))
            fprintf(stderr, "[balance] ERROR: no operand at %06X: regenerate\n", (unsigned)o->pc24);
    }
}

uint32 Bof2BalanceExp(int definitive, int member, int level)
{
    static uint8 table[2][EXP_END - EXP];
    static int filled;
    if (!filled) {
        filled = 1;
        memcpy(table[0], g_snes->cart->rom + EXP, sizeof table[0]);
        unsigned at = 0;
        for (unsigned i = 0; i < kBof2BalanceRunCount; at += kBof2BalanceRuns[i++].length)   /* whatever is loaded now */
            if (kBof2BalanceRuns[i].kind == BALANCE_LEVELS)
                for (unsigned k = 0; k < kBof2BalanceRuns[i].length; k++) {
                    const uint32 b = kBof2BalanceRuns[i].at + k;
                    if (b >= EXP && b < EXP_END) table[0][b - EXP] = kBof2BalanceWas[at + k];
                }
        memcpy(table[1], table[0], sizeof table[1]);
        at = 0;
        for (unsigned i = 0; i < kBof2BalanceRunCount; at += kBof2BalanceRuns[i++].length)
            if (kBof2BalanceRuns[i].kind == BALANCE_LEVELS)
                for (unsigned k = 0; k < kBof2BalanceRuns[i].length; k++) {
                    const uint32 b = kBof2BalanceRuns[i].at + k;
                    if (b >= EXP && b < EXP_END) table[1][b - EXP] = kBof2BalanceNow[at + k];
                }
    }
    const uint8 *p = table[definitive != 0] + (member == 8 ? 4 : member) * EXP_ROW + 3 * (level - 1);
    return p[0] | (uint32)p[1] << 8 | (uint32)p[2] << 16;
}

void Bof2BalanceApply(void)
{
    static int added;
    if (!added) { added = 1; Bof2RomEditAdd(Fill); }
    else Bof2RomEditRequest();
}
