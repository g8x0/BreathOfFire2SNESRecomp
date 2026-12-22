/* Fixes for bugs in the original game. Each is proven in the original first; docs/FIXES.md has the evidence.
 *
 * "Fix crashes" ([Fixes] Crashes in config.ini) covers bugs that stop the game or destroy its memory. It is on by
 * default: it changes nothing until the moment the original would have crashed.
 */
#include "bof2_fixes.h"

#include <stdio.h>
#include <stdlib.h>

#include "cpu_state.h"
#include "host_main.h"
#include "snes_osd.h"
#include "snes_settings_menu.h"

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

static int crashes_get(void *ud)
{
    char text[16];
    (void)ud;
    return !snesrecomp_desktop_config_get("Fixes", "Crashes", text, sizeof text) || !text[0] || atoi(text) != 0;
}

static void arm(void)
{
    if (!snes_mod_hook_arm(kHook_TradeIn, crashes_get(NULL) != 0)) fprintf(stderr, "[fixes] a hook is missing: regenerate\n");
}

static void crashes_set(void *ud, int v)
{
    (void)ud;
    if (snesrecomp_desktop_config_set("Fixes", "Crashes", v ? "1" : "0") < 0) snes_osd_push("Setting could not be saved", 4000);
    arm();
}

void Bof2FixesOnMachineReady(void)
{
    arm();
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Header, .label = "BUG FIXES" });
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Toggle, .label = "FIX CRASHES", .get = crashes_get,
        .set = crashes_set, .help = "STOPS CRASHES THE ORIGINAL GAME HAS, LIKE TRADING IN A PRICELESS ITEM AT A SHOP." });
}
