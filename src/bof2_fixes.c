/* Fixes for bugs in the original game. Each is proven in the original first; docs/FIXES.md has the evidence.
 *
 * OPT_CRASHES covers bugs that stop the game or destroy its memory. It is on by default: it changes nothing until the
 * moment the original would have crashed. */
#include "bof2_options.h"
#include "cpu_state.h"

enum { kHook_TradeIn = 0xC3D8C5, kMsg_CantSell = 0x0906 };

/* Trading in a priceless item. The message is "We can't use it as a / trade-in", two lines in a one-line box; the code
 * that pads the line with blanks stops only when it meets the end of that line exactly, which is already behind it.
 * The Sell menu's own refusal, "We can't sell it", fits. */
uint32 Bof2FixTradeIn(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    cpu->X = kMsg_CantSell;
    return 0;
}

void Bof2FixesApply(void) { Bof2Arm(kHook_TradeIn, g_bof2_opt[OPT_CRASHES]); }
