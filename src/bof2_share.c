/* Shared experience: the members who are not in the fight learn from it too.
 *
 * After a won battle $C2:0DDE works through the four fighters at $1000/$10A0/$1140/$11E0, one call of $C2:0E3B each,
 * and $C0:C70E gives a fighter the experience in $0F34: level, stats, spells and the member's record at $7E51E0. The
 * hook at $C2:0E1A, right after the fourth, sends the same code round again for each other member who has joined and
 * is not knocked out. It reads a fighter, so the member's record is laid out as one where the first enemies were; those bytes are put
 * back afterwards. All of it runs inside one frame.
 *
 * The number on the screen stays what the fighters got, and only fighters announce their levels.
 *
 * EQUAL first lifts every joined member to the most experience anyone has; the battle then gives everybody the same. */
#include "bof2_options.h"

#include <string.h>

enum { OFF, HALF, FULL, EQUAL };
enum { HOOK_AFTER = 0xC20E1A, GIVE_ONE = 0x0E17,
       STEP = 0x0F02, GAIN = 0x0F34, LEVELLED = 0x0F46, SHOWN = 0x0F80,
       RECORDS = 0x51E0, RECORD = 0x40, MEMBERS = 9, LEARNED = 0x51D0,
       FIGHTERS = 0x1000, ENEMIES = 0x1400, BLOCK = 0xA0 };

static uint8 s_block[BLOCK], s_shown[4], s_gain[3], s_levelled;   /* what stood there before */

static int Present(const uint8 *record) { return !(record[4] & 0x80) && !(record[5] & 0xC0); }   /* joined, on their feet */
static uint32 Exp(const uint8 *record) { return record[0x2E] | (uint32)record[0x2F] << 8 | (uint32)record[0x30] << 16; }

static int Fighting(const uint8 *ram, int member)
{
    for (int i = 0; i < 4; i++) {
        const uint8 *f = ram + FIGHTERS + BLOCK * i;
        if (f[0] && f[0x74] == 2 * (member + 1)) return 1;
    }
    return 0;
}

/* Called once per battle, with the multiplied total ready (bof2_rewards.c). */
void Bof2ShareStart(uint8 *ram)
{
    if (g_bof2_opt[OPT_SHARE] != EQUAL) return;
    uint32 top = 0;
    for (int m = 0; m < MEMBERS; m++) {
        const uint8 *r = ram + RECORDS + RECORD * m;
        if (!(r[4] & 0x80) && Exp(r) > top) top = Exp(r);
    }
    for (int m = 0; m < MEMBERS; m++) {
        uint8 *r = ram + RECORDS + RECORD * m;
        if (Present(r)) for (int i = 0; i < 3; i++) r[0x2E + i] = (uint8)(top >> 8 * i);
    }
}

/* $0F02 counts the fighters in twos and is 8 here; it goes on counting the members, and is 8 again at the end. */
uint32 Bof2ShareNext(CpuState *cpu, uint32 pc24)
{
    uint8 *ram = cpu->ram;
    int m = (ram[STEP] - 8) / 2;
    if (ram[STEP] < 8 || m > MEMBERS) return 0;
    uint8 *b = ram + ENEMIES;
    if (m > 0) {
        uint8 *r = ram + RECORDS + RECORD * (m - 1);
        ram[LEARNED + b[0x46]] = b[0x6D];
        memcpy(r + 8, b + 0x48, 2);          /* levels raise current HP as well */
    } else {
        memcpy(s_block, b, BLOCK);
        memcpy(s_shown, ram + SHOWN, 4);
        memcpy(s_gain, ram + GAIN, 3);
        s_levelled = ram[LEVELLED];
        if (g_bof2_opt[OPT_SHARE] == HALF) {
            const uint32 half = (ram[GAIN] | (uint32)ram[GAIN + 1] << 8 | (uint32)ram[GAIN + 2] << 16) / 2;
            for (int i = 0; i < 3; i++) ram[GAIN + i] = (uint8)(half >> 8 * i);
        }
    }
    for (; m < MEMBERS; m++) {
        const uint8 *r = ram + RECORDS + RECORD * m;
        if (!Present(r) || Fighting(ram, m)) continue;
        memset(b, 0, BLOCK);
        memcpy(b + 0x40, r, RECORD);
        b[0] = 0xFF;                         /* the game asks for not zero */
        b[0x74] = (uint8)(2 * (m + 1));
        ram[STEP] = (uint8)(8 + 2 * m);
        cpu->Y = ENEMIES;
        return (pc24 & 0xFF0000u) | GIVE_ONE;
    }
    memcpy(b, s_block, BLOCK);
    memcpy(ram + SHOWN, s_shown, 4);
    memcpy(ram + GAIN, s_gain, 3);
    ram[LEVELLED] = s_levelled;
    ram[STEP] = 8;
    return 0;
}

void Bof2ShareApply(void)
{
    Bof2Arm(HOOK_AFTER, g_bof2_opt[OPT_SHARE] != OFF);
    Bof2RewardsApply();
}
