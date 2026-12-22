/* The options table: config.ini [Gameplay], the Esc menu's GAMEPLAY and COMFORT pages, and switching the features.
 *
 * Every option is a number in config.ini, written by the launcher (launcher/NativeConfig.cs) and by the menu. The
 * defaults are the original game, with none of the hooks armed, except FixCrashes, which is on. Test builds also read BOF2_OPTIONS,
 * e.g. "TextSpeed=2,Run=1", which wins over config.ini and is never saved. */
#include "bof2_options.h"
#include "bof2_lang.h"
#include "bof2_sound.h"
#include "bof2_widescreen.h"
#include "bof2_romedit.h"
#include "bof2_gba.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "beam_frame_driver.h"
#include "desktop/config.h"
#include "common_rtl.h"
#include "host_main.h"
#include "snes_settings_menu.h"

typedef struct Option {
    const char *key, *label, *const *choices;
    uint8 count, normal, page;   /* page: an index into kPages */
    void (*apply)(void);
    const char *help;
} Option;

static const char *const kText[] = { "ORIGINAL", "FAST", "INSTANT" };
static const char *const kRun[] = { "OFF", "HOLD B", "ALWAYS" };
static const char *const kBattles[] = { "OFF", "1/4", "1/2", "NORMAL", "2X", "3X", "4X", "8X", "16X" };
static const char *const kTimes[] = { "1X", "2X", "3X", "4X", "5X", "6X", "7X", "8X", "16X" };
static const char *const kOnOff[] = { "OFF", "ON" };
static const char *const kEnemyHp[] = { "OFF", "BARS", "BARS + NUMBERS" };
static const char *const kLook[] = { "SNES", "GBA" };
static const char *const kColors[] = { "AS ON THE GBA", "CORRECTED" };
static const char *const kConfirm[] = { "B (NINTENDO)", "A (XBOX)" };

/* Native Pace: a late frame gets the time it needs, uncounted. Only in battle: a shop's Sell list counts on one late
 * frame and ignores the first press without it (docs/LAG.md). */
void Bof2OptionsAfterFrame(void)
{
    enum { MODE = 0x0C80, BATTLE = 8 };
    snes_beam_frame_driver_set_native_pace(g_bof2_opt[OPT_SLOWDOWN] && g_ram[MODE] == BATTLE);
}

static const Option kOptions[OPT_COUNT] = {
    [OPT_TEXT] = { "TextSpeed", "TEXT SPEED", kText, 3, 0, 0, Bof2TextApply,
        "How fast dialogue appears. Pauses, choices and scenes that play by themselves keep their timing." },
    [OPT_RUN] = { "Run", "RUN", kRun, 3, 0, 0, Bof2RunApply,
        "Walk at twice the speed. With ALWAYS, hold B to walk. Slow ground stays slow." },
    [OPT_BATTLES] = { "RandomBattles", "RANDOM BATTLES", kBattles, 9, 3, 0, Bof2BattlesApply,
        "How often enemies attack while you walk. Story and boss battles always happen." },
    [OPT_CONFIRM] = { "ConfirmButton", "CONFIRM BUTTON", kConfirm, 2, 0, 0, Bof2ConfirmApply,
        "On a controller. B: the right button confirms, the bottom one cancels. A: the other way round." },
    [OPT_EXP] = { "ExpRate", "EXPERIENCE", kTimes, 9, 0, 0, Bof2RewardsApply,
        "Multiplies the experience each battle gives." },
    [OPT_ZENNY] = { "ZennyRate", "ZENNY", kTimes, 9, 0, 0, Bof2RewardsApply,
        "Multiplies the money each battle gives, up to 65535 a battle." },
    [OPT_FLASH] = { "ReduceFlashing", "REDUCE FLASHING", kOnOff, 2, 0, 1, Bof2FlashReset,
        "Dims the picture when it flashes, so it brightens slowly. Lowers the risk for photosensitive players but "
        "cannot promise the game is safe." },
    [OPT_WAVES] = { "WaveEffects", "WAVE EFFECTS", kOnOff, 2, 1, 1, NULL,
        "Ripples in some places, spells and scenes. OFF holds the picture still." },
    [OPT_SLOWDOWN] = { "SmoothBattles", "SMOOTH BATTLES", kOnOff, 2, 0, 2, NULL,
        "Removes the slowdown the original has in busy battles. New, and tested less than the rest." },
    [OPT_CRASHES] = { "FixCrashes", "FIX CRASHES", kOnOff, 2, 1, 2, Bof2FixesApply,
        "Stops crashes the original game has, like trading in a priceless item at a shop." },
    [OPT_AGILITY_UP] = { "FixAgilityUp", "AG-UP SPELL WORKS", kOnOff, 2, 0, 2, Bof2FixesApply,
        "The spell doubles agility. In the original it does nothing." },
    [OPT_SHAMAN_LUCK] = { "FixShamanLuck", "SHAMANS CHANGE LUCK", kOnOff, 2, 0, 2, Bof2FixesApply,
        "United shamans give their luck bonus. Shows when stats are next worked out." },
    [OPT_KUWADORA] = { "FixKuwadora", "KUWADORA'S LAST PHASE", kOnOff, 2, 0, 2, Bof2FixesApply,
        "He changes his attacks below a quarter of his HP, as he was meant to." },
    [OPT_BABARUKU] = { "FixBabaruku", "BABARUKU'S SPELLS", kOnOff, 2, 0, 2, Bof2FixesApply,
        "He chooses spells by his own HP, not your first fighter's, and Shield no longer weakens him." },
    [OPT_ENEMY_MAGIC] = { "FixEnemyMagic", "ENEMIES MIND HP AND AP", kOnOff, 2, 0, 2, Bof2FixesApply,
        "Guardian cures himself, and some enemies drain or stop casting when low on AP." },
    /* page 3: battle and menu extras */
    [OPT_ENEMY_HP] = { "EnemyHp", "ENEMY HP", kEnemyHp, 3, 0, 3, NULL,
        "In battle, a gauge under each enemy you can see. BARS + NUMBERS adds the HP it has left." },
    [OPT_COMPARE] = { "ShopCompare", "COMPARE GEAR IN SHOPS", kOnOff, 2, 0, 3, NULL,
        "When you buy gear, shows on each portrait what it would change. E: wears it now. V before the number: vigor. "
        "A wide picture also lists everyone who has joined." },
    [OPT_OWNED] = { "ShopOwned", "SHOW WHAT YOU OWN IN SHOPS", kOnOff, 2, 0, 3, NULL,
        "When you buy, shows how many you have in the bag and in storage, and how many are worn." },
    [OPT_NOTES] = { "ClearNotes", "CLEARER DESCRIPTIONS", kOnOff, 2, 0, 3, Bof2RomEditRequest,
        "Attack spells tell their element, power and target. Accessories and gear with a hidden bonus tell it." },
    [OPT_BAG] = { "SortBag", "KEEP THE BAG IN ORDER", kOnOff, 2, 0, 3, NULL,
        "Does what Items, Clean does, each time you open the menu, a shop or a battle. Undoes an order made by hand." },
    [OPT_PORTRAITS] = { "Portraits", "PORTRAITS", kLook, 2, 0, 4, Bof2RomEditRequest,
        "GBA shows the faces of the Game Boy Advance version, read from your own GBA ROM or portrait patch above." },
    [OPT_GBA_COLORS] = { "GbaColors", "GBA COLORS", kColors, 2, 1, 4, Bof2RomEditRequest,
        "CORRECTED softens the colors, which were made for the dark GBA screen. A patch keeps its own colors." },
    [OPT_BATTLE_UI] = { "BattleUi", "BATTLE SCREEN", kLook, 2, 0, 4, NULL,
        "GBA draws the panels, windows and letters of the Game Boy Advance version in battle. Needs your GBA ROM." },
};

uint8 g_bof2_opt[OPT_COUNT];         /* in effect */
static uint8 s_config[OPT_COUNT];    /* as in config.ini: the same, but for what the language playing now rules out */
static SnesConfigBinding s_bindings[OPT_COUNT + 48];   /* widescreen, sound and others add their own, 48 at most */

static int Parse(void *data, const char *value)
{
    char *end;
    const long v = strtol(value, &end, 10);
    while (*end == ' ' || *end == '\t') end++;
    if (end == value || (*end && *end != '#' && *end != ';')) return 0;
    if (v < 0 || v >= kOptions[(uint8 *)data - s_config].count) return 0;
    *(uint8 *)data = (uint8)v;
    return 1;
}

void Bof2OptionsBeforeConfig(void)
{
    for (int i = 0; i < OPT_COUNT; i++) {
        s_config[i] = kOptions[i].normal;
        s_bindings[i] = (SnesConfigBinding){ .section = "Gameplay", .key = kOptions[i].key, .type = SNES_CONFIG_U8,
                                             .data = &s_config[i], .parse = Parse };
    }
    int n = OPT_COUNT;
    n += Bof2WideBindings(s_bindings + n);
    n += Bof2SoundBindings(s_bindings + n);
    n += Bof2LangBindings(s_bindings + n);
    ConfigSetBindings(s_bindings, n);
}

void Bof2Arm(uint32 pc24, int on)
{
    /* A translation with its own code may have other code here (src/bof2_lang.c). */
    if (on && !Bof2LangSameBytes(pc24)) {
        fprintf(stderr, "[options] the hook at %06X stays off: this translation has other code there\n", (unsigned)pc24);
        on = 0;
    }
    if (!snes_mod_hook_arm(pc24, on != 0) && on)
        fprintf(stderr, "[options] the hook at %06X is missing: regenerate\n", (unsigned)pc24);
}

/* The value in effect: the setting, or the original game where the language cannot have the option. */
static void Use(int i)
{
    const int works = Bof2LangOptionWorks(kOptions[i].key);
    g_bof2_opt[i] = works ? s_config[i] : i == OPT_CRASHES ? 0 : kOptions[i].normal;
}

static int OnGet(void *ud) { return g_bof2_opt[(intptr_t)ud]; }
static int OnDimmed(void *ud) { return !Bof2LangOptionWorks(kOptions[(intptr_t)ud].key); }

static void OnSet(void *ud, int v)
{
    const int i = (int)(intptr_t)ud;
    char text[8];
    if (v < 0 || v >= kOptions[i].count || OnDimmed(ud)) return;
    s_config[i] = (uint8)v;
    Use(i);
    snprintf(text, sizeof text, "%d", v);
    snesrecomp_desktop_config_set("Gameplay", kOptions[i].key, text);
    if (kOptions[i].apply) kOptions[i].apply();
}

#if BOF2_TEST_TOOLS
int Bof2OptionsTest(const char *args)
{
    const char *eq = strchr(args, '=');
    const size_t n = eq ? (size_t)(eq - args) : strlen(args);
    for (int i = 0; i < OPT_COUNT; i++) {
        if (strlen(kOptions[i].key) != n || strncmp(args, kOptions[i].key, n)) continue;
        if (eq && !Parse(&s_config[i], eq + 1)) return -1;
        Use(i);
        if (eq && kOptions[i].apply) kOptions[i].apply();
        return g_bof2_opt[i];
    }
    return Bof2SoundTest(args);
}

static void ReadTestOptions(void)
{
    const char *e = getenv("BOF2_OPTIONS");
    char word[256];
    snprintf(word, sizeof word, "%s", e ? e : "");
    for (char *p = strtok(word, ","); p; p = strtok(NULL, ","))
        fprintf(stderr, "[options] %s %s\n", p, Bof2OptionsTest(p) >= 0 ? "set" : "IS NOT AN OPTION");
}
#endif

void Bof2OptionsOnMachineReady(void)
{
    for (int i = 0; i < OPT_COUNT; i++) Use(i);
#if BOF2_TEST_TOOLS
    ReadTestOptions();
#endif
    for (int i = 0; i < OPT_COUNT; i++)
        if (kOptions[i].apply) kOptions[i].apply();

    enum { PAGES = 5 };
    static const char *const kPages[PAGES] = { "GAMEPLAY", "COMFORT", "FIXES", "BATTLES AND MENUS", "GBA VERSION" };
    static const char *const kPageHelp[PAGES] = {
        "Text speed, running, confirm button, random battles, experience and zenny.",
        "Reduce flashing and hold wavy pictures still.",
        "Slowdown, crashes and bugs of the original game.",
        "Enemy HP and extra notes in the menus.",
        "Pictures from your own copy of the Game Boy Advance version." };
    const int before = snes_settings_menu_count();
    int wanted = 1;
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Header, .label = "GAME" });
    Bof2LangMenuRows();
    wanted++;
    for (int p = 0; p < PAGES; p++) {
        const int page = snes_settings_menu_new_page();
        snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Page, .label = kPages[p], .target = page,
                                                   .help = kPageHelp[p] });
        wanted++;
        if (p == 4) wanted += Bof2GbaRows(page);
        for (int i = 0; i < OPT_COUNT; i++) {
            if (kOptions[i].page != p) continue;
            snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Choice, .label = kOptions[i].label,
                .choices = kOptions[i].choices, .count = kOptions[i].count, .get = OnGet, .set = OnSet,
                .ud = (void *)(intptr_t)i, .dimmed = OnDimmed, .page = page,
                .help = Bof2LangOptionWorks(kOptions[i].key) ? kOptions[i].help
                    : i == OPT_RUN ? "This translation has its own dash: hold B. Your setting is kept for the other languages."
                    : "Not in this language: the translation has its own code here. Your setting is kept for the others." });
            wanted++;
        }
    }
    const int added = snes_settings_menu_count() - before;
    fprintf(stderr, "[options] menu rows %d of %d\n", added, wanted);
    if (added != wanted) fprintf(stderr, "[options] ERROR: the settings menu is full, rows are missing\n");
}
