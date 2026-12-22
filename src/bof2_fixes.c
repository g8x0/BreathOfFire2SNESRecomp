/* Fixes for bugs in the original game. Each is proven in the original first; docs/FIXES.md has the evidence.
 *
 * OPT_CRASHES covers bugs that stop the game or destroy its memory. It is on by default: it changes nothing until the
 * moment the original would have crashed. The others change battles or stats, so they are off by default. */
#include "bof2_options.h"
#include "cpu_state.h"

enum { kMsg_CantSell = 0x0906 };
/* The first enemy's block in a battle, and offsets in every fighter's block. */
enum { kEnemy1 = 0x1400, kHP = 0x48, kMaxHP = 0x4A, kAP = 0x4C, kMaxAP = 0x4E, kKuwadoraPhase = 0x60, kAgility = 0x66 };

static uint16 wram16(CpuState *cpu, uint16 a) { return cpu_read16(cpu, 0x7E, a); }

/* Trading in a priceless item. The message is "We can't use it as a / trade-in", two lines in a one-line box; the code
 * that pads the line with blanks stops only when it meets the end of that line exactly, which is already behind it.
 * The Sell menu's own refusal, "We can't sell it", fits. */
uint32 Bof2FixTradeIn(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    cpu->X = kMsg_CantSell;
    return 0;
}

/* Agility Up. The doubled, capped agility is in A, and the original then loads the old one over it instead of
 * storing it. Store it here, so the load reads it back. */
uint32 Bof2FixAgilityUp(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    cpu_write16(cpu, 0x7E, (uint16)(cpu->D + kAgility), cpu->A);
    return 0;
}

/* Shaman luck. The step that adds the bonus is an RTS. Add it here: the character's united bonuses are at $7E:5540 plus
 * the word at $10, luck is the fifth word; Y is the character's record. A byte, 255 at most, like wisdom. */
uint32 Bof2FixShamanLuck(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    uint16 luck = (uint16)(cpu->Y + 0x29);
    unsigned sum = (cpu_read8(cpu, 0x7E, luck) + wram16(cpu, (uint16)(0x5548 + wram16(cpu, 0x0010)))) & 0xFFFF;
    cpu_write8(cpu, 0x7E, luck, (uint8)(sum > 255 ? 255 : sum));
    return 0;
}

/* Kuwadora. X is the row of actions to pick from: $1A, or $1B from half HP. Below a quarter bit 7 of his phase is set
 * and it should be $1C, but the original tests X instead of the phase. */
uint32 Bof2FixKuwadora(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (cpu_read8(cpu, 0x7E, kEnemy1 + kKuwadoraPhase) & 0x80) cpu->X = 0x1C;
    return 0;
}

/* "At most an eighth of its AP left": what the drain checks below mean to ask, as the carry of a compare. */
static void low_ap(CpuState *cpu, uint16 fighter)
{
    cpu->_flag_C = (wram16(cpu, (uint16)(fighter + kMaxAP)) >> 3) >= wram16(cpu, (uint16)(fighter + kAP));
}

/* Babaruku chooses his spells by the HP of the party's first member; it should be his own. */
uint32 Bof2FixBabarukuHp(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    cpu->A = wram16(cpu, kEnemy1 + kHP);
    return 0;
}

/* He also compares only the low bytes of his AP. */
uint32 Bof2FixBabarukuAp(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    low_ap(cpu, kEnemy1);
    return 0;
}

/* Shield raises an enemy's magic level by one, 7 at most. For one already at 7, him, the original loads the byte at 7
 * in his block (always 0) where the number was meant. */
uint32 Bof2FixMagicLevel(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    cpu->A = (uint16)((cpu->A & 0xFF00) | 7);
    return 0;
}

/* Guardian compares the number $1448 (the address of his HP) with a third of his HP, so he never cures himself. */
uint32 Bof2FixGuardian(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    cpu->A = wram16(cpu, kEnemy1 + kHP);
    return 0;
}

/* Two shared enemy routines read their AP one byte too far. Y is the enemy. */
uint32 Bof2FixLowAp(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    low_ap(cpu, cpu->Y);
    return 0;
}

/* The old man looks through his three Guardeyes for one low on AP. When the first is dead, a left-over carry makes the
 * step to the next one byte too long. */
uint32 Bof2FixOldMan(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    cpu->_flag_C = 0;
    return 0;
}

/* The switches (src/bof2_options.c) and their hooks. */
static const struct { uint8 option; uint32 hooks[4]; } kFixes[] = {
    { OPT_CRASHES, { 0xC3D8C5 } },
    { OPT_AGILITY_UP, { 0xC24989 } },
    { OPT_SHAMAN_LUCK, { 0xC3B4D1 } },
    { OPT_KUWADORA, { 0xC266CF } },
    { OPT_BABARUKU, { 0xC267D9, 0xC267F9, 0xC2493F } },
    { OPT_ENEMY_MAGIC, { 0xC2652E, 0xC26369, 0xC26389, 0xC265F7 } },
};

void Bof2FixesApply(void)
{
    for (unsigned f = 0; f < sizeof kFixes / sizeof kFixes[0]; f++)
        for (int i = 0; i < 4 && kFixes[f].hooks[i]; i++) Bof2Arm(kFixes[f].hooks[i], g_bof2_opt[kFixes[f].option]);
}
