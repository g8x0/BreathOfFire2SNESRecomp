/* Random battles: Off, 1/4, 1/2, Normal, 2x, 3x, 4x, 8x, 16x.
 *
 * $C3:2701 is asked once at the end of each step, walking or swimming. It finds the place's rate, counts the step
 * ($12DC; $C3:274A) and rolls a chance that grows with the count: none for the first four steps, certain at 64.
 * Items that attract or repel enemies change the chance there too. Story and boss battles never come through here.
 *
 *   Off        the question is answered "no" at once ($C3:2712).
 *   1/2, 1/4   that share of the steps is counted, the others go past the count ($C3:279E).
 *   2x to 16x  after a "no" ($C3:279E) the count and the roll run again: one step is worth that many.
 *
 * Which steps count at 1/2 and 1/4 comes from the game's own memory, so a replay or a rewind gives the same.
 *
 * Scarf and Collar: the original ($C3:2774) halves the roll for a HolySF and doubles it for a Collar, and looks only at
 * the member in front. Since a battle is certain at step 64 all the same, that is about 25% fewer and 30% more. With
 * the switch, one of them on any of the four makes a step worth half or double, so battles really halve or double. One
 * of each cancel out; two of a kind count once. The original's own look at them is skipped (Bof2DeSmoke). */
#include "bof2_options.h"

#define CHECK 0xC32701u
#define COUNT 0xC3274Au
#define AGAIN 0xC3279Eu
#define ROLL 0xC32774u
enum { OFF, QUARTER, HALF, NORMAL, TWICE };

static int s_more;    /* rounds this step still has after the one that runs */
static int s_again;   /* the count was asked for by Bof2BattlesAgain, not by a new step */

static uint32 To(uint32 pc24, uint32 pc) { return (pc24 & 0xFF0000u) | pc; }

/* What a step is worth, in eighths. */
static unsigned Worth(const uint8 *ram)
{
    enum { PARTY = 0x5050, NOBODY = 0xFF, FIRST = 0x105E, SECOND = 0x1060, BLOCK = 0xA0, COLLAR = 0x44, HOLY_SCARF = 0x45 };
    static const uint8 kEighths[] = { 0, 2, 4, 8, 16, 24, 32, 64, 128 };
    unsigned worth = kEighths[g_bof2_opt[OPT_BATTLES]];
    int collar = 0, scarf = 0;
    if (!g_bof2_opt[OPT_CHARMS]) return worth;
    for (int i = 0; i < 4; i++) {
        if (ram[PARTY + i] == NOBODY) continue;
        const uint8 a = ram[FIRST + BLOCK * i], b = ram[SECOND + BLOCK * i];
        collar |= a == COLLAR || b == COLLAR;
        scarf |= a == HOLY_SCARF || b == HOLY_SCARF;
    }
    return collar == scarf ? worth : collar ? worth * 2 : worth / 2;
}

uint32 Bof2BattlesCheck(CpuState *cpu, uint32 pc24) { (void)cpu; return To(pc24, 0x2712); }

uint32 Bof2BattlesCount(CpuState *cpu, uint32 pc24)
{
    const uint8 *r = cpu->ram;
    if (s_again) { s_again = 0; return 0; }
    const unsigned worth = Worth(r), part = worth % 8;
    int rounds = (int)(worth / 8);
    if (part) {
        /* Place, position, steps and the random seed; the clock ($90, frames) tells two visits of a tile apart. */
        uint32 h = r[0x12CB] | (uint32)r[0x12CC] << 8 | (uint32)r[0xD6] << 16 | (uint32)r[0xD7] << 24;
        h = (h ^ (r[0x90] | (uint32)r[0x12DC] << 8 | (uint32)r[0x0C99] << 16)) * 0x9E3779B1u;
        h = (h ^ h >> 15) * 0x85EBCA6Bu;
        rounds += (h >> 24) % (8 / part) == 0;      /* a part is 1, 2 or 4 eighths */
    }
    s_more = rounds > 0 ? rounds - 1 : 0;
    return rounds ? 0 : To(pc24, 0x279E);
}

uint32 Bof2BattlesAgain(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    if (s_more <= 0) return 0;
    s_more--;
    s_again = 1;
    return To(pc24, 0x274A);
}

void Bof2BattlesApply(void)
{
    const int v = g_bof2_opt[OPT_BATTLES], charms = g_bof2_opt[OPT_CHARMS];
    s_more = s_again = 0;
    Bof2Arm(CHECK, v == OFF);
    Bof2Arm(COUNT, v != NORMAL || charms);
    Bof2Arm(AGAIN, v > NORMAL || charms);
    Bof2Arm(ROLL, charms || g_bof2_opt[OPT_DE_SMOKE]);
}
