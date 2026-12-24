/* A member's stats, worked out again when a rule or a table behind them changes.
 *
 * The game keeps attack, defence, agility, wisdom and luck in each member's record ($7E51E0, 64 bytes each) and works
 * them out only when equipment, level or fusion changes ($C3:B3BA). A switch that changes the sums has to do it as
 * well: on the change, and after loading a save or save state that was written under other rules.
 *
 * $7E51DA (saved with the game, never touched by it) says which rules the stats in memory follow: 0 is the original.
 * It is compared while the player stands on the field, so nothing changes inside a battle, a menu or a scene, and with
 * every switch off a save from the original is never written to.
 *
 * The "max stats" cheat is one more such rule. Only the worked-out stats go to the top; the member's own ones, which
 * levels and seeds add to, stay as they are, so switching it off gives everything back. HP and AP have no worked-out
 * copy and are left alone for that reason. */
#include "bof2_stats.h"
#include "bof2_balance.h"
#include "bof2_lang.h"
#include "bof2_options.h"

#include <stdio.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "snes/snes.h"

enum { RULES = 0x51DA, RECORDS = 0x51E0, RECORD = 0x40, MEMBERS = 9, UNION = 0x5540,
       MODE = 0x0C80, FIELD = 2, REQUEST = 0x0C86, IN_PARTY = 0x5050 };

static unsigned Get(const uint8 *p) { return p[0] | p[1] << 8; }
static void Put(uint8 *p, unsigned v) { p[0] = (uint8)v; p[1] = (uint8)(v >> 8); }
static const uint8 *Rom(unsigned pc24) { return g_snes->cart->rom + (pc24 & 0x3FFFFF); }
static unsigned Least(unsigned a, unsigned b) { return a < b ? a : b; }

/* The most a member can have. */
static unsigned Top(void) { return g_bof2_opt[OPT_UNCAP_STATS] || Bof2LangDefinitive() ? 999 : 511; }

/* An item's strength [0] and weight [1]. The Definitive Edition itself has longer rows somewhere else. */
static const uint8 *Worth(unsigned item) { return Bof2LangDefinitive() ? Rom(0xF8191E + 32 * item) : Rom(0xC7000E + 16 * item); }

/* The same sums in the same order as $C3:B3E5-B600. The Definitive Edition's differ in the top, the items, the shamans'
 * luck and where the ninth record looks for shamans. */
void Bof2StatsOf(const uint8 *ram, const uint8 *r, Bof2Stats *s)
{
    const unsigned top = Top();
    const int definitive = Bof2LangDefinitive();
    const uint8 *u = ram + UNION + 16 * (r[6] != 8 ? r[6] : definitive ? 11 : 0);
    unsigned atk = r[0x11], def = r[0x12], agi = Get(r + 0x13), wis = r[0x2C], luck = r[0x2D], weight = 0;
    for (const uint8 *a = Rom(0xC3BAF9); *a; a++)
        for (int k = 0; k < 6; k++) {
            if (r[0x16 + 2 * k] != *a) continue;
            const uint8 *add = Rom(0xC3BB10 + 5 * (unsigned)(a - Rom(0xC3BAF9)));
            atk = Least(atk + add[0], top);
            def = Least(def + add[1], top);
            agi = Least(agi + add[2], top);
            wis = Least(wis + add[3], 255);
            luck = Least(luck + add[4], 255);
        }
    if (Get(r + 0x16)) atk = Least(atk + Worth(r[0x16])[0], top);
    atk = Least(atk + Get(u), top);
    for (int k = 0; k < 3; k++) {
        if (!Get(r + 0x18 + 2 * k)) continue;
        const uint8 *item = Worth(r[0x18 + 2 * k]);
        def = Least(def + item[0], top);
        weight = Least(weight + (item[1] & 0x3F), 255);
    }
    def = Least(def + Get(u + 2), top);
    agi = Least(agi + Get(u + 4), top);
    agi = agi > weight ? agi - weight : 0;
    wis = Least(wis + Get(u + 6), 255);
    if (g_bof2_opt[OPT_SHAMAN_LUCK] || definitive) luck = Least(luck + Get(u + 8), 255);
    if (g_bof2_opt[OPT_MAX_STATS]) atk = def = agi = top, wis = luck = 255;
    *s = (Bof2Stats){ (uint16)atk, (uint16)def, (uint16)agi, (uint8)wis, (uint8)luck };
}

/* The other curve asks for other sums: a member stays at the same level and the same way along it. */
static void MoveExp(uint8 *r, int definitive)
{
    const int level = r[7];
    if (level < 1 || level > 98) return;
    const uint32 now = r[0x2E] | (uint32)r[0x2F] << 8 | (uint32)r[0x30] << 16;
    const uint32 lo = level > 1 ? Bof2BalanceExp(!definitive, r[6], level - 1) : 0, hi = Bof2BalanceExp(!definitive, r[6], level);
    const uint32 to = level > 1 ? Bof2BalanceExp(definitive, r[6], level - 1) : 0, end = Bof2BalanceExp(definitive, r[6], level);
    uint32 e = now <= lo ? to : now >= hi ? end : to + (uint32)(((uint64)(now - lo) * (end - to) + (hi - lo) / 2) / (hi - lo));
    if (now < hi && e >= end && end > to) e = end - 1;
    for (int i = 0; i < 3; i++) r[0x2E + i] = (uint8)(e >> 8 * i);
}

enum { UNCAPPED = 1, CURVE = 2, GEAR = 4, MAXED = 8 };

/* Which rules are on, as far as stats go; 0 for the original. */
static unsigned Rules(void)
{
    return (g_bof2_opt[OPT_UNCAP_STATS] ? UNCAPPED : 0) | (Bof2BalanceOn(BALANCE_LEVELS) ? CURVE : 0) |
           (Bof2BalanceOn(BALANCE_ITEMS) ? GEAR : 0) | (g_bof2_opt[OPT_MAX_STATS] ? MAXED : 0);
}

/* With the cheat on, a level or other gear makes the game work the real stats out again: someone is below the top. */
static int Below(const uint8 *ram)
{
    const unsigned top = Top();
    if (!g_bof2_opt[OPT_MAX_STATS]) return 0;
    for (int m = 0; m < MEMBERS; m++) {
        const uint8 *r = ram + RECORDS + RECORD * m;
        if (r[6] < MEMBERS && (Get(r + 0x22) != top || Get(r + 0x24) != top || Get(r + 0x26) != top || r[0x28] != 255 || r[0x29] != 255)) return 1;
    }
    return 0;
}

void Bof2StatsBeforeFrame(void)
{
    uint8 *ram = g_ram;
    const unsigned want = Rules();
    if (ram[MODE] != FIELD || ram[MODE + 1] || ram[REQUEST] || ram[IN_PARTY] >= MEMBERS || (ram[RULES] == want && !Below(ram))) return;
    for (int m = 0; m < MEMBERS; m++) {
        uint8 *r = ram + RECORDS + RECORD * m;
        Bof2Stats s;
        if (r[6] >= MEMBERS) continue;
        if (Top() < 999) {                              /* what the original can never have */
            Put(r + 0x13, Least(Get(r + 0x13), 511));
            Put(r + 0x0E, Least(Get(r + 0x0E), 511));
            Put(r + 0x0C, Least(Get(r + 0x0C), Get(r + 0x0E)));
        }
        if ((ram[RULES] ^ want) & CURVE) MoveExp(r, (want & CURVE) != 0);
        Bof2StatsOf(ram, r, &s);
        Put(r + 0x22, s.attack);
        Put(r + 0x24, s.defence);
        Put(r + 0x26, s.agility);
        r[0x28] = s.wisdom;
        r[0x29] = s.luck;
    }
    fprintf(stderr, "[stats] worked out again: rules %02X, were %02X\n", want, ram[RULES]);
    ram[RULES] = (uint8)want;
}
