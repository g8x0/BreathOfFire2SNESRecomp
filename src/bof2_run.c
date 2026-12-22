/* Run: Off / Hold B / Always (hold B to walk).
 *
 * B does nothing in the field in the original (docs/OPTIONS.md lists every button). A step of 16 pixels is set up
 * once, at $C3:1376: $C3:28DF picks the speed ($21/$24, 1/256 pixels) and the frame count ($2B/$2D) from the low
 * bits of $1E, and $C3:2985 the walkers' camera entry $0E60. The game has its own double speed there (2 pixels,
 * 8 frames, used by its walk-fast debug flag); the hook after both ($C3:138B) gives an ordinary step those values.
 * Followers copy the leader's speed and frame count for each step, so they keep in step, and the end-of-step code
 * (doors, events, encounter count) runs once a tile as always.
 *
 * Only a normal step (leader state 2) that the player's own d-pad started: slow ground and other speeds ($1E bits
 * 0-2 or 6 set), slides, swimming, abilities and scripted walks are left alone. */
#include "bof2_options.h"

#define HOOK 0xC3138Bu
enum { LEADER = 0x12C0, B_HELD = 0x08 };

static void W16(uint8 *p, unsigned v) { p[0] = (uint8)v; p[1] = (uint8)(v >> 8); }

uint32 Bof2RunStep(CpuState *cpu, uint32 pc24)
{
    uint8 *ram = cpu->ram, *who = ram + LEADER;
    const int b = (ram[0xD8] & B_HELD) != 0, always = g_bof2_opt[OPT_RUN] == 2;
    const uint8 pad = ram[0xD9] & 15;
    (void)pc24;
    if (b == always || who[1] != 2 || (who[0x1E] & 0x47) || !pad || (ram[0x0CB1] & 15) != pad) return 0;
    W16(who + 0x21, 0x0200);
    W16(who + 0x24, 0x0200);
    who[0x2B] = who[0x2D] = 7;
    ram[0x0E60] = 1;
    return 0;
}

void Bof2RunApply(void) { Bof2Arm(HOOK, g_bof2_opt[OPT_RUN] != 0); }
