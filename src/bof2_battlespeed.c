/* Battle speed: attacks, spells and enemy turns at 2x, 3x or 4x; everything the player reads or picks from at 1x.
 *
 * $0F00 is the battle's phase: 2 = choosing commands, 4 = the order of the round is worked out, 6 = the round is played
 * out, $0A = the results. In a round two things can be read: the window at the top with the name of what is being done
 * ($0EC0 is set while it is up, 30 frames), and the text engine's messages ($1C80, src/bof2_text.c). While one is up,
 * and for a moment after a message, the game runs at 1x.
 *
 * Only the pace changes: the host runs the same frames sooner (its title speed, docs/FRAME_PACING.md of snesrecomp), so
 * damage, random numbers and saves are what they would be at 1x. The player's own fast-forward wins while it is held. */
#include "bof2_battlespeed.h"

#include <stdio.h>
#include <stdlib.h>

#include "bof2_options.h"
#include "common_rtl.h"
#include "host_main.h"

enum { MODE = 0x0C80, BATTLE = 8, PHASE = 0x0F00, ROUND = 6, NAME_UP = 0x0EC0, TEXT = 0x1C80, AFTER_TEXT = 30 };

int Bof2BattleSpeedInBattle(void) { return g_bof2_opt[OPT_BATTLE_SPEED] && g_ram[MODE] == BATTLE; }

void Bof2BattleSpeedBeforeFrame(void)
{
    static int after;   /* frames left at 1x */
    int want = 0;       /* 0: the normal speed */
    if (Bof2BattleSpeedInBattle() && g_ram[PHASE] == ROUND) {
        if (g_ram[TEXT]) after = AFTER_TEXT;
        else if (after) after--;
        if (!after && !g_ram[NAME_UP]) want = g_bof2_opt[OPT_BATTLE_SPEED] + 1;
    } else after = 0;
    if (want == snesrecomp_desktop_title_speed()) return;
    snesrecomp_desktop_set_title_speed(want);
    if (getenv("BOF2_BATTLE_SPEED_LOG"))
        fprintf(stderr, "[battlespeed] frame %d: %d (phase %02X, name %02X, text %02X)\n", snes_frame_counter, want,
                g_ram[PHASE], g_ram[NAME_UP], g_ram[TEXT]);
}
