/* The game reads or writes a save file ($C0:38CA, $C0:38F0). One hook fits at an address, and two features want to know:
 * the Field Guide and the lifetime stats with the timer. Both only take note. */
#include "bof2_saveslots.h"
#include "bof2_fieldguide.h"
#include "bof2_lifetime.h"
#include "bof2_options.h"

static int Guide(void) { return g_bof2_opt[OPT_GUIDE] != 0; }
static int Stats(void) { return g_bof2_opt[OPT_STATS] || g_bof2_opt[OPT_TIMER]; }

void Bof2SaveSlotsApply(void)
{
    const int on = Guide() || Stats();
    Bof2Arm(0xC038CA, on);
    Bof2Arm(0xC038F0, on);
}

uint32 Bof2SlotRead(CpuState *cpu, uint32 pc24)
{
    if (Guide()) Bof2GuideSlotLoaded(cpu, pc24);
    if (Stats()) Bof2StatsLoad(cpu, pc24);
    return 0;
}

uint32 Bof2SlotWritten(CpuState *cpu, uint32 pc24)
{
    if (Guide()) Bof2GuideSlotSaved(cpu, pc24);
    if (Stats()) Bof2StatsSave(cpu, pc24);
    return 0;
}
