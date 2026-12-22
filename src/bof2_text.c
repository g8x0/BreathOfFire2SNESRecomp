/* Text speed: Original / Fast / Instant.
 *
 * All dialogue, battle results and shop talk go through one engine, called once a frame ($C0:7517, page $1C80):
 * state $00 is 2 = next letter or code, 4 = the delay after a letter ($01 frames), 6 = "press a button" at the end
 * of a page, 8 = message finished, $A = scrolling, $C = a choice, $E = waiting for an icon's upload. The hook sits
 * where the state's routine has returned ($C0:7525, carry set = message closed) and sends the engine round again
 * ($C0:751C) while it is only writing letters, so every letter and code still runs the game's own code.
 *
 * It stops by itself at every state something else waits for: battle, shop and event code only ever wait for 8 or
 * for the closing carry. Left alone: pauses written into the text (bit 3 of $0B), text that turns its own pages in
 * time with a scene (bit 4), and lines the player may not hurry (bit 7).
 *
 * A guest frame has time for about a hundred letters; 24 a frame fills a page in three frames without slowing it. */
#include "bof2_lang.h"
#include "bof2_options.h"

/* The translations with their own code (src/bof2_lang.c) keep this engine but draw letters of different widths into one
 * line, which goes to video memory once a frame. A new line started in the same frame would lose the end of the one
 * before, so there the round stops when the next byte is a code, not a letter. */
static int LineMayEnd(const CpuState *cpu)
{
    enum { NEXT = 0x1C82, CODES = 0x13 };   /* the text pointer; bytes below this are codes */
    if (Bof2StockCode()) return 0;
    return cpu_read8((CpuState *)cpu, cpu->ram[NEXT + 2], (uint16)(cpu->ram[NEXT] | cpu->ram[NEXT + 1] << 8)) < CODES;
}

#define HOOK 0xC07525u
enum { ST = 0x1C80, FLAGS = 0x1C8B, FAST = 3, INSTANT = 24 };

uint32 Bof2TextStep(CpuState *cpu, uint32 pc24)
{
    static int s_done;   /* rounds in this call; always 0 between two frames */
    const uint8 state = cpu->ram[ST], flags = cpu->ram[FLAGS];
    const int most = g_bof2_opt[OPT_TEXT] == 2 ? INSTANT : FAST;
    if (!cpu->_flag_C && (state == 2 || (state == 4 && !(flags & 0x08))) && !(flags & 0x90) && !LineMayEnd(cpu) && ++s_done < most) {
        cpu->ram[ST] = 2;
        return (pc24 & 0xFF0000u) | 0x751Cu;
    }
    s_done = 0;
    return 0;
}

void Bof2TextApply(void) { Bof2Arm(HOOK, g_bof2_opt[OPT_TEXT] != 0); }
