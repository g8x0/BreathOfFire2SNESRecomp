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
 * Which steps count at 1/2 and 1/4 comes from the game's own memory, so a replay or a rewind gives the same. */
#include "bof2_options.h"

#define CHECK 0xC32701u
#define COUNT 0xC3274Au
#define AGAIN 0xC3279Eu
enum { OFF, QUARTER, HALF, NORMAL, TWICE };

static uint32 To(uint32 pc24, uint32 pc) { return (pc24 & 0xFF0000u) | pc; }

uint32 Bof2BattlesCheck(CpuState *cpu, uint32 pc24) { (void)cpu; return To(pc24, 0x2712); }

uint32 Bof2BattlesCount(CpuState *cpu, uint32 pc24)
{
    /* Place, position, steps and the random seed; the clock ($90, frames) tells two visits of a tile apart. */
    const uint8 *r = cpu->ram;
    uint32 h = r[0x12CB] | (uint32)r[0x12CC] << 8 | (uint32)r[0xD6] << 16 | (uint32)r[0xD7] << 24;
    h = (h ^ (r[0x90] | (uint32)r[0x12DC] << 8 | (uint32)r[0x0C99] << 16)) * 0x9E3779B1u;
    h = (h ^ h >> 15) * 0x85EBCA6Bu;
    return (h >> 24) % (g_bof2_opt[OPT_BATTLES] == QUARTER ? 4 : 2) ? To(pc24, 0x279E) : 0;
}

uint32 Bof2BattlesAgain(CpuState *cpu, uint32 pc24)
{
    static const uint8 kExtra[] = { 1, 2, 3, 7, 15 };   /* 2x, 3x, 4x, 8x, 16x */
    static int s_done;   /* extra rounds of this step; 0 between two steps */
    (void)cpu;
    if (++s_done <= kExtra[g_bof2_opt[OPT_BATTLES] - TWICE]) return To(pc24, 0x274A);
    s_done = 0;
    return 0;
}

void Bof2BattlesApply(void)
{
    const int v = g_bof2_opt[OPT_BATTLES];
    Bof2Arm(CHECK, v == OFF);
    Bof2Arm(COUNT, v == QUARTER || v == HALF);
    Bof2Arm(AGAIN, v >= TWICE);
}
