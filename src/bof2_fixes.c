/* Fixes for bugs in the original game. Each is proven in the original first; docs/FIXES.md has the evidence.
 *
 * "Fix crashes" ([Fixes] Crashes in config.ini) covers bugs that stop the game or destroy its memory. It is on by
 * default: it changes nothing until the moment the original would have crashed. The others change what happens in a
 * battle, so they are off by default, each with its own switch.
 */
#include "bof2_fixes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu_state.h"
#include "host_main.h"
#include "snes_osd.h"
#include "snes_settings_menu.h"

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

typedef struct {
    const char *key;       /* in [Fixes] of config.ini */
    int fallback;
    uint32 hooks[4];
    const char *label, *help;
} Fix;

static const Fix kFixes[] = {
    { "Crashes", 1, { 0xC3D8C5 }, "FIX CRASHES",
      "STOPS CRASHES THE ORIGINAL GAME HAS, LIKE TRADING IN A PRICELESS ITEM AT A SHOP." },
    { "AgilityUp", 0, { 0xC24989 }, "AG-UP SPELL WORKS",
      "THE SPELL DOUBLES AGILITY. IN THE ORIGINAL IT DOES NOTHING." },
    { "ShamanLuck", 0, { 0xC3B4D1 }, "SHAMANS CHANGE LUCK",
      "UNITED SHAMANS GIVE THEIR LUCK BONUS. SHOWS WHEN STATS ARE NEXT WORKED OUT." },
    { "Kuwadora", 0, { 0xC266CF }, "KUWADORA'S LAST PHASE",
      "HE CHANGES HIS ATTACKS BELOW A QUARTER OF HIS HP, AS HE WAS MEANT TO." },
    { "Babaruku", 0, { 0xC267D9, 0xC267F9, 0xC2493F }, "BABARUKU'S SPELLS",
      "HE CHOOSES SPELLS BY HIS OWN HP, NOT YOUR FIRST FIGHTER'S, AND SHIELD NO LONGER WEAKENS HIM." },
    { "EnemyMagic", 0, { 0xC2652E, 0xC26369, 0xC26389, 0xC265F7 }, "ENEMIES MIND THEIR HP AND AP",
      "GUARDIAN CURES HIMSELF, AND SOME ENEMIES DRAIN OR STOP CASTING WHEN LOW ON AP." },
};
enum { kFixCount = sizeof kFixes / sizeof kFixes[0] };

static int fix_get(void *ud)
{
    const Fix *f = ud;
    char text[16];
    if (!snesrecomp_desktop_config_get("Fixes", f->key, text, sizeof text) || !text[0]) return f->fallback;
    return atoi(text) != 0;
}

static void arm(const Fix *f, int on)
{
    for (int i = 0; i < 4 && f->hooks[i]; i++)
        if (!snes_mod_hook_arm(f->hooks[i], on != 0)) fprintf(stderr, "[fixes] %s: a hook is missing: regenerate\n", f->key);
}

static void fix_set(void *ud, int v)
{
    const Fix *f = ud;
    if (snesrecomp_desktop_config_set("Fixes", f->key, v ? "1" : "0") < 0) snes_osd_push("Setting could not be saved", 4000);
    arm(f, v);
}

int Bof2FixesTestSwitch(const char *key, int on)
{
    for (int i = 0; i < kFixCount; i++)
        if (!strcmp(kFixes[i].key, key)) { arm(&kFixes[i], on); return 1; }
    return 0;
}

void Bof2FixesOnMachineReady(void)
{
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Header, .label = "BUG FIXES" });
    for (int i = 0; i < kFixCount; i++) {
        const Fix *f = &kFixes[i];
        arm(f, fix_get((void *)f));
        snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Toggle, .label = f->label, .ud = (void *)f,
            .get = fix_get, .set = fix_set, .help = f->help });
    }
}
