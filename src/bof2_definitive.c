/* Rules of Breath of Fire II Definitive Edition 2.3, a fan hack, written anew as switches. What the hack does was read
 * from its notes and its code; none of its code is here. Rules that are only numbers are in bof2_balance.c.
 *
 *   Wisdom    A spell's damage goes by the target's wisdom ($C2:4C74): members have their real wisdom and eight steps,
 *             124% to 76%; an enemy has a class from 0 to 7 (116% to 88%). The hack sends enemies through the members'
 *             steps, where every class counts as the lowest wisdom, so all of them take 124%.
 *   Fusion    Three places part united shamans at a quarter of the HP: the end of a turn, poison, and field damage.
 *   Smoke     The step's own chance is 0 while Smoke lasts, and the count that makes a battle certain starts anew.
 *             Smoke lasts $12F2 steps: 128 instead of 64.
 *   Gear      DreamBR (the hack's Spirit Ring) halves AP costs, in battle and in the field.
 *             DmndBR (Diamond Ring) and KingHT (Divine Helm) stop instant death, as LifeBR does in the original.
 *             LifeBR (Ivory Charm) halves elemental spells and, like SacredSH and SilverHT, the chance of status
 *             spells. LoveBR, LifeBR and the life armour ($DE) each give back 1 HP a step instead of 1 in all, and
 *             Spar regains 1 by nature.
 *   Warp      Dologany is place $1A; the list ($C3:A61D) and the arrivals ($C3:A62B) have no room for it.
 *   Boombada  The teacher asks for a flag ($C7:2B18) set by luck; now for 20 lessons counted at $7E502F. */
#include "bof2_options.h"
#include "bof2_romedit.h"

#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "mod_operand.h"
#include "snes/snes.h"

enum { ENEMIES = 0x1400, TARGET = 0x0F28, SPELL = 0x0F43,
       DMND_BR = 0x41, LOVE_BR = 0x47, LIFE_BR = 0x4B, DREAM_BR = 0x50, SACRED_SH = 0xDB, LIFE_ARMOUR = 0xDE,
       SILVER_HT = 0xF3, KING_HT = 0xF5,
       /* worn, in a fighter's block; a member's record has the same 0x40 lower */
       SHIELD = 0x5A, HELMET = 0x5C, FIRST = 0x5E, SECOND = 0x60, RECORD_IN_BLOCK = 0x40 };

static uint32 To(uint32 pc24, uint32 pc) { return (pc24 & 0xFF0000u) | pc; }
static unsigned Get(const uint8 *p) { return p[0] | p[1] << 8; }
static const uint8 *Spells(void) { return g_snes->cart->rom + 0x584F0; }
static int Wears(const uint8 *block, uint8 item) { return block[FIRST] == item || block[SECOND] == item; }

uint32 Bof2DeWisdom(CpuState *cpu, uint32 pc24) { (void)cpu; return To(pc24, 0x4C79); }

uint32 Bof2DeFusionBattle(CpuState *cpu, uint32 pc24) { (void)cpu; return To(pc24, 0x1153); }
uint32 Bof2DeFusionPoison(CpuState *cpu, uint32 pc24) { (void)cpu; return To(pc24, 0x6D3A); }
uint32 Bof2DeFusionField(CpuState *cpu, uint32 pc24) { (void)cpu; return To(pc24, 0xD1E4); }

/* $C3:2774: the step's chance has just been pushed. The game looks at the Collar, the HolySF and Smoke now; with the
 * switch for the first two (bof2_battles.c) only Smoke is left to do here. */
uint32 Bof2DeSmoke(CpuState *cpu, uint32 pc24)
{
    enum { SMOKE_LEFT = 0x12F2, STEPS = 0x12DC };
    uint8 *chance = cpu->ram + (uint16)(cpu->S + 1);
    if (cpu->ram[SMOKE_LEFT] && g_bof2_opt[OPT_DE_SMOKE]) *chance = cpu->ram[STEPS] = 0;
    else if (!g_bof2_opt[OPT_CHARMS]) return 0;
    else if (cpu->ram[SMOKE_LEFT]) *chance /= 2;
    return To(pc24, 0x2797);
}

/* A chance in A, of 256, against the target. */
uint32 Bof2DeChance(CpuState *cpu, uint32 pc24)
{
    const unsigned at = Get(cpu->ram + TARGET);
    (void)pc24;
    if (at >= ENEMIES) return 0;
    const uint8 *b = cpu->ram + at;
    unsigned a = cpu->A & 0xFF;
    if (Wears(b, LIFE_BR)) a /= 2;
    if (b[SHIELD] == SACRED_SH) a /= 2;
    if (b[HELMET] == SILVER_HT) a /= 2;
    cpu->A = (uint16)((cpu->A & 0xFF00) | a);
    return 0;
}

uint32 Bof2DeNoDeath(CpuState *cpu, uint32 pc24)
{
    const uint8 *b = cpu->ram + Get(cpu->ram + TARGET);
    return Wears(b, DMND_BR) || b[HELMET] == KING_HT ? To(pc24, 0x58D7) : 0;
}

/* $C2:4FA7: a spell's damage to a member, in A. */
uint32 Bof2DeCharm(CpuState *cpu, uint32 pc24)
{
    enum { ELEMENT = 12 };
    (void)pc24;
    if (cpu->ram[SPELL] < 0x54 && (Spells()[16 * cpu->ram[SPELL] + ELEMENT] & 0x0F) &&
        Wears(cpu->ram + Get(cpu->ram + TARGET), LIFE_BR)) cpu->A = (uint16)((cpu->A + 1) / 2);
    return 0;
}

/* AP costs. X is 16 times the spell, Y the fighter or 0x40 before the member's record. */
static unsigned Cost(const CpuState *cpu) { return Get(Spells() + (uint16)(cpu->X + 8)); }
static unsigned Saved(const CpuState *cpu, const uint8 *block) { return Wears(block, DREAM_BR) ? Cost(cpu) / 2 : 0; }

uint32 Bof2DeApTake(CpuState *cpu, uint32 pc24)      /* before SBC cost */
{
    (void)pc24;
    if (cpu->Y < ENEMIES) cpu->A = (uint16)(cpu->A + Saved(cpu, cpu->ram + cpu->Y));
    return 0;
}
uint32 Bof2DeApEnough(CpuState *cpu, uint32 pc24)    /* before CMP cost */
{
    return Bof2DeApTake(cpu, pc24);
}
uint32 Bof2DeApShown(CpuState *cpu, uint32 pc24)     /* the battle's list: LDA cost */
{
    cpu->A = (uint16)(Cost(cpu) - Saved(cpu, cpu->ram + Get(cpu->ram + 0x0F26)));
    return To(pc24, 0x3766);
}
uint32 Bof2DeApField(CpuState *cpu, uint32 pc24)     /* which names are white: LDA cost, DB is $7E */
{
    cpu->A = (uint16)(Cost(cpu) - Saved(cpu, cpu->ram + cpu->Y));
    return To(pc24, 0xB79A);
}
uint32 Bof2DeApFieldShown(CpuState *cpu, uint32 pc24)   /* the field's list, kept at D+$29 and taken when cast */
{
    const unsigned record = 0x5000 + Get(cpu->ram + (uint16)(cpu->D + 0x08));
    cpu->A = (uint16)(Cost(cpu) - Saved(cpu, cpu->ram + (uint16)(record - RECORD_IN_BLOCK)));
    return To(pc24, 0x99FE);
}

/* $C3:38CD, once a step for each member who is up and not poisoned: X is the record less $5000. */
uint32 Bof2DeRegain(CpuState *cpu, uint32 pc24)
{
    enum { HP = 8, MOST = 10, ID = 6, ARMOUR = 0x1A, SPAR = 7 };
    uint8 *r = cpu->ram + (uint16)(0x5000 + cpu->X);
    const unsigned more = (r[0x1E] == LOVE_BR || r[0x20] == LOVE_BR) + (r[0x1E] == LIFE_BR || r[0x20] == LIFE_BR) +
                          (r[ARMOUR] == LIFE_ARMOUR) + (r[ID] == SPAR);
    unsigned hp = Get(r + HP);
    if (more && hp < Get(r + MOST)) {
        hp = hp + more > Get(r + MOST) ? Get(r + MOST) : hp + more;
        uint8 *now = cpu->ram + (uint16)(cpu->D + 0x48);
        r[HP] = now[0] = (uint8)hp;
        r[HP + 1] = now[1] = (uint8)(hp >> 8);
    }
    return To(pc24, 0x38ED);
}

enum { WARP_END = 13, DOLOGANY = 0x1A };   /* the list ends at 13; place $1A goes there */
uint32 Bof2DeWarpList(CpuState *cpu, uint32 pc24)
{
    if (cpu->X == WARP_END) { cpu->A = (uint16)((cpu->A & 0xFF00) | DOLOGANY); return To(pc24, 0xA5D0); }
    return cpu->X > WARP_END ? To(pc24, 0xA61A) : 0;
}
uint32 Bof2DeWarpTo(CpuState *cpu, uint32 pc24)
{
    if (cpu->X != 4 * WARP_END) return 0;
    cpu->X = 0x01F8;
    cpu->Y = 0x024C;
    cpu->A = DOLOGANY;        /* not on the world map: the place itself, as in the hack */
    return To(pc24, 0x30A2);
}

uint32 Bof2DeBoombada(CpuState *cpu, uint32 pc24)
{
    enum { AFTER_FLAG = 0x2B19, LESSONS = 0x502F, ENOUGH = 20 };
    if (cpu->X != AFTER_FLAG) return 0;
    return To(pc24, cpu->ram[LESSONS] >= ENOUGH ? 0xC061 : 0xC064);
}

void Bof2DefinitiveApply(void)
{
    static const struct { uint32 pc; uint8 option; } kHooks[] = {
        { 0xC24C77, OPT_DE_WISDOM },
        { 0xC2114C, OPT_DE_FUSION }, { 0xC36D22, OPT_DE_FUSION }, { 0xC4D1C8, OPT_DE_FUSION },
        { 0xC24754, OPT_DE_GEAR }, { 0xC247A5, OPT_DE_GEAR }, { 0xC258B1, OPT_DE_GEAR }, { 0xC24FA7, OPT_DE_GEAR },
        { 0xC20AAC, OPT_DE_GEAR }, { 0xC23762, OPT_DE_GEAR }, { 0xC2392B, OPT_DE_GEAR }, { 0xC3B796, OPT_DE_GEAR },
        { 0xC399FA, OPT_DE_GEAR }, { 0xC338CD, OPT_DE_GEAR },
        { 0xC3A5CA, OPT_DE_WARP }, { 0xC43095, OPT_DE_WARP },
        { 0xC3C05B, OPT_DE_BOOMBADA },
    };
    if (g_bof2_opt[OPT_NOTES]) Bof2RomEditRequest();         /* the clearer descriptions tell what the gear does now */
    static const uint32 kSmoke[] = { 0xC06FED, 0xC07236 };   /* the item, the spell */
    for (size_t i = 0; i < sizeof kHooks / sizeof kHooks[0]; i++) Bof2Arm(kHooks[i].pc, g_bof2_opt[kHooks[i].option]);
    Bof2BattlesApply();     /* its hook has two switches */
    for (int i = 0; i < 2; i++) {
        if (g_bof2_opt[OPT_DE_SMOKE]) snes_mod_operand_set(kSmoke[i], 128);
        else snes_mod_operand_clear(kSmoke[i]);
    }
}

/* The ending is chapter 10. Its last scene, 6, is the credits; at step $18 the last picture stands still for ever. A
 * button there now goes back to the world as chapter 9, scene 0, which does nothing by itself. No event is
 * left waiting, as after the game's own returns ($C0:A755); the hack starts event 5 here, which moves the party on to
 * map AD, a Dragon God's room. The flags at $55D4 and $55DD are the hack's; the place is where Warp takes you for its first town. Infinity's four numbers go where a shaman's would. */
void Bof2DefinitiveBeforeFrame(void)
{
    enum { MODE = 0x0C80, CHAPTER = 0x0C8C, SCENE = 0x0C8D, STEP = 0x0C8E, EVENT = 0x0C91, HERE = 0x0C99, BEFORE = 0x0C9B,
           LAYERS_OFF = 0x0E63, NO_WALKERS = 0x0CB9, NO_MENU = 0x12DD, SCRIPT = 0x12DE, PRESSED = 0x00DC, ENDING = 10, CREDITS = 6, THE_END = 0x18,
           TO = 0x5030, UNION = 0x5540, MAP = 0, X = 0x0A68, Y = 0x067C, DOWN = 2 };
    static const uint16 kInfinity[4] = { 300, 250, 150, 100 };   /* attack, defence, agility, wisdom */
    uint8 *ram = g_ram;
    if (!g_bof2_opt[OPT_DE_ENDING] || ram[CHAPTER] != ENDING || ram[SCENE] != CREDITS || ram[STEP] < THE_END) return;
    if (!ram[PRESSED] && !ram[PRESSED + 1]) return;

    ram[CHAPTER] = ENDING - 1;
    memset(ram + SCENE, 0, 4);
    ram[EVENT] = ram[EVENT + 1] = 0;
    ram[0x55D4] = 0xFF; ram[0x55D5] = 0xD9; ram[0x55DD] = 0x0D;
    if (!ram[UNION] && !ram[UNION + 1])
        for (int i = 0; i < 4; i++) { ram[UNION + 2 * i] = (uint8)kInfinity[i]; ram[UNION + 2 * i + 1] = (uint8)(kInfinity[i] >> 8); }
    for (int i = 0; i < 4; i++) ram[0x1091 + 0xA0 * i] &= (uint8)~8;   /* walkers are seen again */
    ram[NO_WALKERS] = 0;
    ram[LAYERS_OFF] = 0;                                                /* the credits hide the ground */
    ram[NO_MENU] &= (uint8)~0x20;
    ram[SCRIPT] &= (uint8)~0x80;

    ram[BEFORE] = ram[HERE]; ram[BEFORE + 1] = ram[HERE + 1];          /* as $C4:03CB does */
    ram[HERE] = ram[HERE + 1] = ram[TO] = ram[TO + 1] = MAP;
    ram[TO + 3] = (uint8)((X & 0xF0) | 8); ram[TO + 4] = X >> 8;
    ram[TO + 6] = (uint8)((Y & 0xF0) | 12); ram[TO + 7] = Y >> 8;
    ram[TO + 8] = DOWN;
    ram[MODE] = 0;
}
