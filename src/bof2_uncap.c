/* Uncapped damage (999 becomes 9999, four digits on the screen) and uncapped stats (511 becomes 999).
 *
 * Every limit in the game is the same few instructions: CMP #limit ; BCC over ; LDA #limit. A hook on the CMP does it
 * with the new limit and goes to what follows.
 *
 * Damage is one set of routines for both sides. A member has 999 HP at most, so enemies gain nothing from it.
 * Stats are lifted for members only: where fighters' stats are doubled in battle the routine also serves enemies, and
 * they keep 511.
 *
 * Numbers over a target are sprites. The digits' tiles are written by $C0:C2BC, three to a target, and drawn by one
 * animation per target (six of them, $E6:B88A), each digit hopping a moment after the one before. With damage
 * uncapped there are four tiles to a target and the animations are rewritten with a fourth digit in front, on the same
 * hop. Three digits stand where they always stood. */
#include "bof2_options.h"
#include "bof2_romedit.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "snes/snes.h"

enum { DAMAGE_TOP = 9999, STAT_TOP = 999, ENEMIES = 0x1400, PAST = 8 /* CMP, BCC, LDA */ };

static int s_four;   /* the animations hold four digits: the image was the one we know */

static uint32 Past(uint32 pc24) { return (pc24 & 0xFF0000u) | ((pc24 + PAST) & 0xFFFFu); }

uint32 Bof2UncapDamage(CpuState *cpu, uint32 pc24)
{
    if (!s_four) return 0;
    if (cpu->A > DAMAGE_TOP) cpu->A = DAMAGE_TOP;
    return Past(pc24);
}

uint32 Bof2UncapShown(CpuState *cpu, uint32 pc24)
{
    if (!s_four) return 0;
    if (cpu->X > DAMAGE_TOP) cpu->X = DAMAGE_TOP;
    return Past(pc24);
}

/* $C0:C2C0: the number is in $0004/$0005 as decimal digits. */
uint32 Bof2UncapDigits(CpuState *cpu, uint32 pc24)
{
    enum { DIGITS = 0x5DC0, LENGTH = 0x0F48, TILE = 0x20, FONT = 0x90B0, ROOM = 6 * 4 * TILE, DONE = 0xC2E7 };
    uint8 *ram = cpu->ram;
    unsigned at = ram[LENGTH] | ram[LENGTH + 1] << 8;
    int blank = 1;
    if (!s_four || at + 4 * TILE > ROOM) return 0;
    for (int i = 0; i < 4; i++, at += TILE) {
        const unsigned digit = ram[5 - i / 2] >> (i & 1 ? 0 : 4) & 15;
        if (digit || i == 3) blank = 0;
        for (int k = 0; k < TILE; k++)
            ram[DIGITS + at + k] = blank ? 0 : cpu_read8(cpu, cpu->DB, (uint16)(FONT + digit * TILE + k));
    }
    ram[LENGTH] = (uint8)at;
    ram[LENGTH + 1] = (uint8)(at >> 8);
    return (pc24 & 0xFF0000u) | DONE;
}

/* $C0:C32F reads one byte of the length to see whether there is anything to send; two targets make $0100. */
uint32 Bof2UncapSend(CpuState *cpu, uint32 pc24)
{
    enum { LENGTH = 0x0F48, SEND = 0xC334 };
    return cpu->ram[LENGTH] || cpu->ram[LENGTH + 1] ? (pc24 & 0xFF0000u) | SEND : 0;
}

/* Members' stats: menus, levels and items. */
uint32 Bof2UncapStat(CpuState *cpu, uint32 pc24)
{
    if (cpu->A > STAT_TOP) cpu->A = STAT_TOP;
    return Past(pc24);
}

/* In battle, for the fighter at D... */
uint32 Bof2UncapFighterD(CpuState *cpu, uint32 pc24) { return cpu->D < ENEMIES ? Bof2UncapStat(cpu, pc24) : 0; }
/* ...or at X. */
uint32 Bof2UncapFighterX(CpuState *cpu, uint32 pc24) { return cpu->X < ENEMIES ? Bof2UncapStat(cpu, pc24) : 0; }

/* An agility seed stops at the limit instead of being used up ($C0:6F74). */
uint32 Bof2UncapSeed(CpuState *cpu, uint32 pc24)
{
    enum { REFUSED = 0x6F86, TAKEN = 0x6F79 };
    return (pc24 & 0xFF0000u) | (cpu->A >= STAT_TOP ? REFUSED : TAKEN);
}

/* Most AP. Above the limit the shamans' part is made smaller, so that parting them leaves the member's own.
 * A level ($C0:C97D): Y is the fighter, A the new sum. */
uint32 Bof2UncapApLevel(CpuState *cpu, uint32 pc24)
{
    enum { STORE = 0xC9B0, UNION_AP = 0x554A };
    if (cpu->A > STAT_TOP) {
        const unsigned over = cpu->A - STAT_TOP, id = cpu->ram[(uint16)(cpu->Y + 0x46)];
        if (id < 8) {
            uint8 *u = cpu->ram + UNION_AP + 16 * id;
            const unsigned part = u[0] | u[1] << 8, left = part > over ? part - over : 0;
            u[0] = (uint8)left;
            u[1] = (uint8)(left >> 8);
        }
        cpu->A = STAT_TOP;
    }
    return (pc24 & 0xFF0000u) | STORE;
}

/* A union ($C3:E435): $0005 is the shamans' part, which $001A has just stepped past. */
uint32 Bof2UncapApUnion(CpuState *cpu, uint32 pc24)
{
    enum { STORE = 0xE459, UNION = 0x5540, NEXT = 0x001A, PART = 0x0005 };
    uint8 *ram = cpu->ram;
    if (cpu->A > STAT_TOP) {
        const unsigned over = cpu->A - STAT_TOP, part = ram[PART] | ram[PART + 1] << 8, left = part > over ? part - over : 0;
        const unsigned next = (ram[NEXT] | ram[NEXT + 1] << 8) - 2;
        ram[NEXT] = (uint8)next;
        ram[NEXT + 1] = (uint8)(next >> 8);
        ram[UNION + next] = (uint8)left;
        ram[UNION + next + 1] = (uint8)(left >> 8);
        cpu->A = STAT_TOP;
    }
    return (pc24 & 0xFF0000u) | STORE;
}

/* ---- Four digits: the six animations ---------------------------------------------------------------------- */

enum { GROUPS = 6, FRAMES = 14, POINTERS = 0x2600A0, SHAPES = 0x26B88A, SHAPES_END = 0x26BC06, FIRST_TILE = 4 };

static unsigned Word(const uint8 *p) { return p[0] | p[1] << 8; }
static uint8 *Pointer(uint8 *rom, int group, int frame)
{
    return rom + 0x260000 + ((Word(rom + POINTERS + 2 * group) + 3 * frame) & 0xFFFF);
}

static void FillDigits(uint8 *rom, uint32 size)
{
    /* How one digit hops, frame by frame: up, across and down to its place. */
    static const signed char kHop[][2] = { { -4, 8 }, { -10, 6 }, { -12, 4 }, { -12, 1 }, { -11, 0 }, { 0, 0 }, { -6, 0 }, { -4, 0 } };
    enum { SPARKS = 4, HOPS = sizeof kHop / sizeof kHop[0], DIGITS = 4, LEFT = -24, BYTES = SHAPES_END - SHAPES };
    uint8 shapes[BYTES];
    unsigned used = 0, spark[SPARKS] = { 0 };
    s_four = 0;
    if (!g_bof2_opt[OPT_UNCAP_DAMAGE] || size < SHAPES_END) return;
    /* The first shape of each group, as the original has it. */
    for (int g = 0; g < GROUPS; g++) {
        const uint8 *p = Pointer(rom, g, 0), *last = Pointer(rom, g, FRAMES - 1), *s = rom + 0x260000 + Word(last + 1);
        if (p[0] != 1 || Word(p + 1) < (SHAPES & 0xFFFF) || last[0] != 3 || s[2] != (g ? 6 : 4) + 3 * g) {
            fprintf(stderr, "[uncap] damage stays at 999: this translation has other number animations\n");
            return;
        }
    }
    for (int f = 0; f < SPARKS; f++) {                      /* the flash before the digits, shared by all */
        const uint8 *p = Pointer(rom, 0, f);
        spark[f] = used;
        memcpy(shapes + used, rom + 0x260000 + Word(p + 1), 4u * p[0]);
        used += 4u * p[0];
    }
    uint8 table[GROUPS][FRAMES][3];
    for (int g = 0; g < GROUPS; g++)
        for (int f = 0; f < FRAMES; f++) {
            uint8 *t = table[g][f];
            unsigned at = f < SPARKS ? spark[f] : used, n = f < SPARKS ? Pointer(rom, 0, f)[0] : 0;
            for (int d = DIGITS - 1; d >= 0 && f >= SPARKS; d--) {
                const int step = f == FRAMES - 1 ? HOPS : f - SPARKS - d;   /* the last one holds: all at rest */
                if (step < 0) continue;
                const signed char *h = kHop[step < HOPS ? step : HOPS - 1];
                shapes[used++] = (uint8)h[0];
                shapes[used++] = (uint8)(LEFT + 8 * d + (step < HOPS ? h[1] : 0));
                shapes[used++] = (uint8)(FIRST_TILE + DIGITS * g + d);
                shapes[used++] = 0;
                n++;
            }
            t[0] = (uint8)n;
            t[1] = (uint8)(SHAPES + at);
            t[2] = (uint8)((SHAPES + at) >> 8);
        }
    if (used > BYTES) { fprintf(stderr, "[uncap] ERROR: %u bytes of number shapes\n", used); return; }
    for (int g = 0; g < GROUPS; g++)
        for (int f = 0; f < FRAMES; f++) memcpy(Pointer(rom, g, f), table[g][f], 3);
    memcpy(rom + SHAPES, shapes, used);
    s_four = 1;
}

/* ---- Switching --------------------------------------------------------------------------------------------- */

void Bof2UncapApply(void)
{
    static const uint32 kDamage[] = { 0xC24CD0, 0xC24D0E, 0xC24D30, 0xC24DAA, 0xC24DEA, 0xC24F4D, 0xC25F89, 0xC28F5F, 0xC0C2C0, 0xC0C32F };
    static const uint32 kStats[] = { 0xC248DA, 0xC248F2, 0xC24956, 0xC249AC, 0xC249CD, 0xC26AE5, 0xC3B44F, 0xC3B496, 0xC3B4FA, 0xC3B5A0,
                                     0xC3B5B6, 0xC3B5CC, 0xC42885, 0xC428A4, 0xC0C9BA, 0xC09495, 0xC0C97D, 0xC3E435, 0xC06F74 };
    static int added;
    if (!added) { added = 1; Bof2RomEditAdd(FillDigits); }
    else Bof2RomEditRequest();
    for (size_t i = 0; i < sizeof kDamage / sizeof kDamage[0]; i++) Bof2Arm(kDamage[i], g_bof2_opt[OPT_UNCAP_DAMAGE]);
    for (size_t i = 0; i < sizeof kStats / sizeof kStats[0]; i++) Bof2Arm(kStats[i], g_bof2_opt[OPT_UNCAP_STATS]);
}
