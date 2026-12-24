/* The options table: config.ini [Gameplay], the Esc menu's GAMEPLAY and COMFORT pages, and switching the features.
 *
 * Every option is a number in config.ini, written by the launcher (launcher/NativeConfig.cs) and by the menu. The
 * defaults are the original game, with none of the hooks armed, except FixCrashes, which is on. Test builds also read BOF2_OPTIONS,
 * e.g. "TextSpeed=2,Run=1", which wins over config.ini and is never saved. */
#include "bof2_options.h"
#include "bof2_fieldguide.h"
#include "bof2_mouse.h"
#include "bof2_motion.h"
#include "bof2_palette.h"
#include "bof2_lifetime.h"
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
static const char *const kBattleSpeed[] = { "NORMAL", "2X", "3X", "4X" };
static const char *const kOnOff[] = { "OFF", "ON" };
static const char *const kTimer[] = { "OFF", "REAL TIME", "GAME TIME", "BOTH" };
static const char *const kTimerStart[] = { "NEW GAME", "ANY SAVE FILE" };
static const char *const kTimerList[] = { "ALL BOSSES", "MY OWN LIST" };
static const char *const kCorner[] = { "TOP RIGHT", "TOP LEFT", "BOTTOM RIGHT", "BOTTOM LEFT", "HIDDEN" };
static const char *const kPointer[] = { "AUTO-HIDE", "ALWAYS", "NEVER" };
static const char *const kEnemyHp[] = { "OFF", "BARS", "BARS + NUMBERS" };
static const char *const kLook[] = { "SNES", "GBA" };
static const char *const kColors[] = { "AS ON THE GBA", "CORRECTED" };
static const char *const kShare[] = { "OFF", "HALF", "FULL", "EQUAL" };
static const char *const kParty[] = { "OFF", "BUTTON", "BUTTON AND START" };
static const char *const kDetails[] = { "ONCE BEATEN", "ONCE MET" };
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
    [OPT_CHARMS] = { "ScarfCollar", "SCARF AND COLLAR", kOnOff, 2, 0, 0, Bof2BattlesApply,
        "HOLYSF halves random battles and COLLAR doubles them, on anyone in the party. In the original they do little, and only on the one in front." },
    [OPT_BATTLE_SPEED] = { "BattleSpeed", "BATTLE SPEED", kBattleSpeed, 4, 0, 0, NULL,
        "How fast attacks, spells and enemy turns play out. Battle menus and messages keep their speed, and so does the music." },
    [OPT_CONFIRM] = { "ConfirmButton", "CONFIRM BUTTON", kConfirm, 2, 0, 0, Bof2ConfirmApply,
        "On a controller. B: the right button confirms, the bottom one cancels. A: the other way round." },
    [OPT_EXP] = { "ExpRate", "EXPERIENCE", kTimes, 9, 0, 0, Bof2RewardsApply,
        "Multiplies the experience each battle gives." },
    [OPT_ZENNY] = { "ZennyRate", "ZENNY", kTimes, 9, 0, 0, Bof2RewardsApply,
        "Multiplies the money each battle gives, up to 65535 a battle." },
    [OPT_MAX_STATS] = { "MaxStats", "MAX STATS", kOnOff, 2, 0, 0, NULL,
        "A cheat: everyone has the highest attack, defence, agility, wisdom and luck. HP and AP stay. OFF gives your own stats back." },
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
    [OPT_STATS] = { "Stats", "LIFETIME STATS", kOnOff, 2, 0, PAGE_STATS, Bof2StatsApply,
        "Counts battles, enemies, hits, fish, steps, zenny and time for each save and for all play. Your saves are not touched." },
    [OPT_TIMER] = { "Timer", "SPEEDRUN TIMER", kTimer, 4, 0, PAGE_STATS, Bof2StatsApply,
        "Real time is the clock on the wall. Game time counts the game's frames and stops in this menu. Files are in the speedrun folder." },
    [OPT_TIMER_START] = { "TimerStart", "TIMER STARTS WITH", kTimerStart, 2, 0, PAGE_STATS, NULL,
        "What starts a run: a new game, or any save file you choose." },
    [OPT_TIMER_LIST] = { "TimerSplits", "SPLITS", kTimerList, 2, 0, PAGE_STATS, Bof2StatsApply,
        "All bosses, in any order. Your own list is speedrun/splits.json; copy splits.example.json. Changing this restarts the run." },
    [OPT_TIMER_CORNER] = { "TimerCorner", "TIMER ON SCREEN", kCorner, 5, 0, PAGE_STATS, NULL,
        "The corner it is shown in. Hidden, it still counts and shows here." },
    [OPT_MOUSE] = { "Mouse", "MOUSE IN MENUS", kOnOff, 2, 0, PAGE_MOUSE, Bof2MouseApply,
        "Point at something to move the cursor there. Left click chooses, right click goes back, the wheel scrolls." },
    [OPT_POINTER] = { "MousePointer", "SHOW THE POINTER", kPointer, 3, 0, PAGE_MOUSE, Bof2MouseApply,
        "Auto-hide: while you move the mouse, and for three seconds after." },
    [OPT_MOTION] = { "SmoothMotion", "SMOOTH MOTION", kOnOff, 2, 0, PAGE_PICTURE, Bof2MotionApply,
        "On a screen faster than 60 Hz, pictures between frames make walking glide. One frame of input lag; run-ahead 1 takes it away. Not with a shader." },
    /* battle and menu extras */
    [OPT_ENEMY_HP] = { "EnemyHp", "ENEMY HP", kEnemyHp, 3, 0, PAGE_BATTLES, NULL,
        "In battle, a gauge under each enemy you can see. BARS + NUMBERS adds the HP it has left." },
    [OPT_COMPARE] = { "ShopCompare", "COMPARE GEAR IN SHOPS", kOnOff, 2, 0, PAGE_BATTLES, NULL,
        "When you buy gear, shows on each portrait what it would change. E: wears it now. V before the number: vigor. "
        "A wide picture also lists everyone who has joined. The equip page says \"same\" when nothing changes." },
    [OPT_OWNED] = { "ShopOwned", "SHOW WHAT YOU OWN IN SHOPS", kOnOff, 2, 0, PAGE_BATTLES, NULL,
        "When you buy, shows how many you have in the bag and in storage, and how many are worn." },
    [OPT_NOTES] = { "ClearNotes", "CLEARER DESCRIPTIONS", kOnOff, 2, 0, PAGE_BATTLES, Bof2RomEditRequest,
        "Attack spells tell their element, power and target. Accessories and gear with a hidden bonus tell it." },
    [OPT_BAG] = { "SortBag", "KEEP THE BAG IN ORDER", kOnOff, 2, 0, PAGE_BATTLES, NULL,
        "Does what Items, Clean does, each time you open the menu, a shop or a battle. Undoes an order made by hand." },
    [OPT_PORTRAITS] = { "Portraits", "PORTRAITS", kLook, 2, 0, PAGE_GBA, Bof2RomEditRequest,
        "GBA shows the faces of the Game Boy Advance version, read from your own GBA ROM or portrait patch above." },
    [OPT_GBA_COLORS] = { "GbaColors", "GBA COLORS", kColors, 2, 1, PAGE_GBA, Bof2RomEditRequest,
        "CORRECTED softens the colors, which were made for the dark GBA screen. A patch keeps its own colors." },
    [OPT_BATTLE_UI] = { "BattleUi", "BATTLE SCREEN", kLook, 2, 0, PAGE_GBA, NULL,
        "GBA draws the panels, windows and letters of the Game Boy Advance version in battle. Needs your GBA ROM." },
    [OPT_SHARE] = { "SharedExp", "SHARED EXPERIENCE", kShare, 4, 0, PAGE_DEFINITIVE, Bof2ShareApply,
        "Members who stay out of the fight learn too. EQUAL also lifts everyone to the most experience anyone has." },
    [OPT_PARTY] = { "PartyChange", "CHANGE PARTY", kParty, 3, 0, PAGE_DEFINITIVE, Bof2PartyApply,
#ifdef __ANDROID__
        "Opens the party screen while you walk: Change party in the touch panel, or Start as well."
#else
        "Opens the party screen while you walk: L3 or E, or Start as well."
#endif
        " Needs five members and a home in Township, and not where the story needs certain members." },
    [OPT_UNCAP_DAMAGE] = { "UncapDamage", "UNCAPPED DAMAGE", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2UncapApply,
        "A hit can do up to 9999 instead of 999." },
    [OPT_UNCAP_STATS] = { "UncapStats", "UNCAPPED STATS", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2UncapApply,
        "Attack, defence, agility and AP of your members go up to 999 instead of 511." },
    /* The Definitive Edition's numbers (bof2_balance.c) */
    [OPT_DE_ENEMIES] = { "DeEnemies", "ENEMIES", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Some enemies are weaker, others stronger, and several have a different weakness." },
    [OPT_DE_ITEMS] = { "DeItems", "ITEMS AND GEAR", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "New prices, strengths and elements. Two swords hit twice. Three new items." },
    [OPT_DE_SPELLS] = { "DeSpells", "SPELLS", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Attack spells hit harder. Dragons cost a fixed amount of AP instead of all of it." },
    [OPT_DE_LEARN] = { "DeLearn", "SPELL LEARNING", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Members learn some spells at other levels. Nina gets Warp and Jean gets Exit." },
    [OPT_DE_START] = { "DeStart", "STARTING STATS", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Members join with other stats and gear. Only for those who have not joined yet." },
    [OPT_DE_LEVELS] = { "DeLevels", "LEVELS", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Levels need less experience and give steadier stats. Enemies leave twice as much." },
    [OPT_DE_DROPS] = { "DeDrops", "TREASURE FROM ENEMIES", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Some enemies leave other items, or leave them more often." },
    [OPT_DE_SHOPS] = { "DeShops", "SHOPS", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "One shop sells another helmet." },
    /* and its rules (bof2_balance.c, bof2_definitive.c) */
    [OPT_DE_WISDOM] = { "DeWisdom", "SPELLS HURT FOES MORE", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2DefinitiveApply,
        "Wisdom no longer shields enemies: spells do about a quarter more than their base to them." },
    [OPT_DE_STATUS] = { "DeStatus", "STATUS SPELLS HIT MORE", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Sleep, silence and the like work more often. Holy light never misses the undead." },
    [OPT_DE_ELEMENTS] = { "DeElements", "ELEMENT GUARDS ADD UP", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Each piece of gear against an element takes more off. Three stop it." },
    [OPT_DE_GEAR] = { "DeGear", "STRONGER GEAR EFFECTS", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2DefinitiveApply,
        "DreamBR halves AP costs, some gear stops instant death, and healing gear and Spar regain HP on each step." },
    [OPT_DE_SKILLS] = { "DeSkills", "BETTER SKILLS", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Wake, Nature and Will succeed more often." },
    [OPT_DE_FUSION] = { "DeFusion", "FUSION LASTS", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2DefinitiveApply,
        "Shamans stay united at low HP. Only a knockout parts them." },
    [OPT_DE_SMOKE] = { "DeSmoke", "SMOKE STOPS BATTLES", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2DefinitiveApply,
        "The Smoke spell and item keep all random battles away for 128 steps." },
    [OPT_DE_WARP] = { "DeWarp", "WARP TO DOLOGANY", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2DefinitiveApply,
        "Dologany is on the Warp list once you have been there." },
    [OPT_DE_BOOMBADA] = { "DeBoombada", "EASIER BOOMBADA", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2DefinitiveApply,
        "Twenty lessons are enough to learn the spell." },
    [OPT_DE_NAMES] = { "DeNames", "DEFINITIVE NAMES", kOnOff, 2, 0, PAGE_DEFINITIVE, Bof2BalanceApply,
        "Items, gear with a sign for its kind, and monsters. The story keeps the old names." },
    [OPT_DE_ENDING] = { "DeEnding", "PLAY ON AFTER THE END", kOnOff, 2, 0, PAGE_DEFINITIVE, NULL,
        "When the ending is over, a button takes you back to the world, with Infinity's strength for Ryu." },
    /* the Field Guide */
    [OPT_GUIDE] = { "FieldGuide", "KEEP THE FIELD GUIDE", kOnOff, 2, 0, PAGE_GUIDE, Bof2GuideApply,
        "Records where you have been and what you have fought, from now on, and keeps it with each save." },
    [OPT_GUIDE_KEY] = { "GuideKey", "KEY", kBof2GuideKeys, 6, 0, PAGE_GUIDE, NULL,
        "Opens the Field Guide while you walk. On a controller: press the right stick, or the button you choose in the Companion." },
    [OPT_GUIDE_BESTIARY] = { "GuideMonsters", "MONSTER DETAILS", kDetails, 2, 0, PAGE_GUIDE, NULL,
        "When the guide tells a monster's strength, weak spots and drops." },
    [OPT_GUIDE_SPOIL] = { "GuideSpoilers", "SPOILERS", kOnOff, 2, 0, PAGE_GUIDE, NULL,
        "Also shows what you have not found: chests, hidden items, and who can live in your town and what they do." },
    [OPT_GUIDE_MISSABLE] = { "MissableNotices", "MISSABLE NOTICES", kOnOff, 2, 0, PAGE_GUIDE, NULL,
        "A short line when someone here could move to your town. Each house takes one person for good." },
    [OPT_GUIDE_WINDOW] = { "GuideWindow", "MAP WINDOW", kOnOff, 2, 0, PAGE_GUIDE, NULL,
        "The guide's map in a second window beside the game. Tab in it turns the page." },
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
    int n = 0;
    n += Bof2WideBindings(s_bindings + n);
    n += Bof2SoundBindings(s_bindings + n);
    n += Bof2LangBindings(s_bindings + n);
    n += Bof2PaletteBindings(s_bindings + n);
    for (int i = 0; i < OPT_COUNT; i++) {
        s_config[i] = kOptions[i].normal;
        s_bindings[n++] = (SnesConfigBinding){ .section = "Gameplay", .key = kOptions[i].key, .type = SNES_CONFIG_U8,
                                             .data = &s_config[i], .parse = Parse };
    }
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

static int s_page[PAGE_COUNT];
int Bof2OptionsPage(int page) { return s_page[page]; }

void Bof2OptionsExtraRow(const SnesSettingItem *item)
{
    const int before = snes_settings_menu_count();
    snes_settings_menu_add(item);
    if (snes_settings_menu_count() == before) fprintf(stderr, "[options] ERROR: the settings menu is full, no room for %s\n", item->label);
}

/* A phone has no mouse, no keys and one window. A tap is the mouse there, and the touch panel has its switch. */
static int Hidden(int i)
{
#ifdef __ANDROID__
    return i == OPT_MOUSE || i == OPT_POINTER || i == OPT_GUIDE_KEY || i == OPT_GUIDE_WINDOW;
#else
    (void)i;
    return 0;
#endif
}

/* The value in effect: the setting, or the original game where the language cannot have the option. */
static void Use(int i)
{
#ifdef __ANDROID__
    if (Hidden(i)) { g_bof2_opt[i] = i == OPT_MOUSE ? 1 : i == OPT_POINTER ? 2 : 0; return; }
#endif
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

/* The first row of the Definitive page: all of its rows at once. */
enum { MIXED = 2 };
static int AllDimmed(void *ud) { (void)ud; return !Bof2LangOptionWorks("DeEnemies"); }   /* a language that has none of them */
static int AllGet(void *ud)
{
    int on = 0, off = 0;
    (void)ud;
    for (int i = 0; i < OPT_COUNT; i++) if (kOptions[i].page == PAGE_DEFINITIVE) g_bof2_opt[i] ? on++ : off++;
    return !on ? 0 : off ? MIXED : 1;
}
static void AllSet(void *ud, int v)
{
    const int on = v == 1 || (v == MIXED && AllGet(ud) == 0);   /* MIXED is only shown; going back from OFF is ON */
    for (int i = 0; i < OPT_COUNT; i++)
        if (kOptions[i].page == PAGE_DEFINITIVE && (g_bof2_opt[i] != 0) != on)
            OnSet((void *)(intptr_t)i, on ? i == OPT_SHARE ? 2 : 1 : 0);
}

void Bof2OptionsOnMachineReady(void)
{
    for (int i = 0; i < OPT_COUNT; i++) Use(i);
#if BOF2_TEST_TOOLS
    ReadTestOptions();
#endif
    for (int i = 0; i < OPT_COUNT; i++)
        if (kOptions[i].apply) kOptions[i].apply();

    enum { PAGES = PAGE_COUNT };
    static const char *const kPages[PAGES] = { "GAMEPLAY", "COMFORT", "FIXES", "BATTLES AND MENUS", "GBA VERSION", "DEFINITIVE", "STATS AND TIMER", "MOUSE", "PICTURE", "FIELD GUIDE" };
    static const char *const kPageHelp[PAGES] = {
        "Text speed, running, confirm button, random battles, experience and zenny.",
        "Reduce flashing and hold wavy pictures still.",
        "Slowdown, crashes and bugs of the original game.",
        "Enemy HP and extra notes in the menus.",
        "Pictures from your own copy of the Game Boy Advance version.",
        "Rules and balance from the Definitive Edition, and changing the party on the way.",
        "What you have done in this game, and a speedrun timer.",
        "Use the mouse in the game's own menus.",
        "Smooth motion on fast screens, whole-number scaling, and other colours for characters and enemies.",
        "Maps of where you have been, monsters, shamans, your town and your own notes." };
    const int before = snes_settings_menu_count();
    int wanted = 1;
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Header, .label = "GAME" });
    Bof2LangMenuRows();
    wanted++;
    for (int p = 0; p < PAGES; p++) {
#ifdef __ANDROID__
        if (p == PAGE_MOUSE) continue;
#endif
        const int page = s_page[p] = snes_settings_menu_new_page();
        snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Page, .label = kPages[p], .target = page,
                                                   .help = kPageHelp[p] });
        wanted++;
        if (p == PAGE_GBA) wanted += Bof2GbaRows(page);
        if (p == PAGE_DEFINITIVE) {
            static const char *const kAll[] = { "OFF", "ON", "MIXED" };
            snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Choice, .label = "ALL OF THIS PAGE", .choices = kAll,
                .count = 3, .get = AllGet, .set = AllSet, .dimmed = AllDimmed, .page = page,
                .help = Bof2LangBuiltIn("DeEnemies") ? "The Definitive Edition already has everything on this page." : AllDimmed(NULL) ? "Not in this language. It works in the original English and Spanish." : "Turns every option below on or off together." });
            wanted++;
        }
        if (p == PAGE_GUIDE) {
            snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Action, .label = "OPEN THE FIELD GUIDE",
                .action = Bof2GuideOpenAction, .page = page, .dimmed = OnDimmed, .ud = (void *)(intptr_t)OPT_GUIDE,
                .help = AllDimmed(NULL) ? "Not in this language. It works in the original English and Spanish." : "Opens it now. It opens only while you can walk." });
            wanted++;
        }
        for (int i = 0; i < OPT_COUNT; i++) {
            if (kOptions[i].page != p || Hidden(i)) continue;
            snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Choice, .label = kOptions[i].label,
                .choices = kOptions[i].choices, .count = kOptions[i].count, .get = OnGet, .set = OnSet,
                .ud = (void *)(intptr_t)i, .dimmed = OnDimmed, .page = page,
                .help = Bof2LangOptionWorks(kOptions[i].key) ? kOptions[i].help
                    : i == OPT_RUN ? "This translation has its own dash: hold B. Your setting is kept for the other languages."
                    : Bof2LangBuiltIn(kOptions[i].key) ? "The Definitive Edition has this built in, so there is nothing to switch."
                    : "Not in this language: the translation has its own code here. Your setting is kept for the others." });
            wanted++;
        }
    }
    const int added = snes_settings_menu_count() - before;
    fprintf(stderr, "[options] menu rows %d of %d\n", added, wanted);
    if (added != wanted) fprintf(stderr, "[options] ERROR: the settings menu is full, rows are missing\n");
}
