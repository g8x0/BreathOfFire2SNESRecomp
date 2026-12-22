/* Experience and zenny from battles: 1x to 8x, and 16x.
 *
 * Every enemy that falls adds its EXP to $0F34 (24-bit, at most 99999) and its zenny to $0F32 (16-bit, at most
 * 65535). When the battle is won, $C2:0DF0 starts the results; the hook at $C2:0DFF, which runs once, multiplies
 * both totals. The game then does the rest: each living member gets the total (more when far below the enemies'
 * level), levels go up one by one with their messages, 9,999,999 stays the most a member and the purse can hold,
 * and the numbers shown are the numbers given.
 *
 * The screen has six digits for the party's EXP together. 160000 x 4 members x the 1.56 bonus is 998400, so that is
 * the ceiling here; only the last battles reach it. */
#include "bof2_options.h"

#define HOOK 0xC20DFFu
enum { ZENNY = 0x0F32, EXP = 0x0F34, EXP_TOP = 160000 };

static uint32 Times(int opt) { return g_bof2_opt[opt] == 8 ? 16 : g_bof2_opt[opt] + 1u; }   /* the ninth choice is 16x */

uint32 Bof2RewardsTotal(CpuState *cpu, uint32 pc24)
{
    uint8 *ram = cpu->ram;
    uint32 zenny = (ram[ZENNY] | (uint32)ram[ZENNY + 1] << 8) * Times(OPT_ZENNY);
    uint32 exp = (ram[EXP] | (uint32)ram[EXP + 1] << 8 | (uint32)ram[EXP + 2] << 16) * Times(OPT_EXP);
    (void)pc24;
    if (zenny > 0xFFFF) zenny = 0xFFFF;
    if (exp > EXP_TOP) exp = EXP_TOP;
    for (int i = 0; i < 2; i++) ram[ZENNY + i] = (uint8)(zenny >> 8 * i);
    for (int i = 0; i < 3; i++) ram[EXP + i] = (uint8)(exp >> 8 * i);
    Bof2ShareStart(ram);
    return 0;
}

void Bof2RewardsApply(void) { Bof2Arm(HOOK, g_bof2_opt[OPT_EXP] || g_bof2_opt[OPT_ZENNY] || g_bof2_opt[OPT_SHARE]); }
