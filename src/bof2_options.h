#ifndef BOF2_OPTIONS_H
#define BOF2_OPTIONS_H
/* The game's own options (docs/OPTIONS.md): one table for config.ini [Gameplay], the Esc menu and the features. */
#include "mod_hook.h"

enum { OPT_TEXT, OPT_RUN, OPT_BATTLES, OPT_CHARMS, OPT_BATTLE_SPEED, OPT_EXP, OPT_ZENNY, OPT_MAX_STATS, OPT_FLASH, OPT_WAVES, OPT_SLOWDOWN, OPT_CRASHES,
       OPT_AGILITY_UP, OPT_SHAMAN_LUCK, OPT_KUWADORA, OPT_BABARUKU, OPT_ENEMY_MAGIC, OPT_CONFIRM,
       /* bof2_lifetime.c, bof2_timer.c */
       OPT_STATS, OPT_TIMER, OPT_TIMER_START, OPT_TIMER_LIST, OPT_TIMER_CORNER,
       OPT_MOUSE, OPT_POINTER, OPT_MOTION,  /* bof2_mouse.c, bof2_motion.c */
       OPT_ENEMY_HP, OPT_COMPARE, OPT_OWNED, OPT_NOTES, OPT_BAG, OPT_PORTRAITS, OPT_GBA_COLORS, OPT_BATTLE_UI,
       OPT_SHARE, OPT_PARTY, OPT_UNCAP_DAMAGE, OPT_UNCAP_STATS,
       OPT_DE_ENEMIES, OPT_DE_ITEMS, OPT_DE_SPELLS, OPT_DE_LEARN, OPT_DE_START, OPT_DE_LEVELS, OPT_DE_DROPS, OPT_DE_SHOPS,
       OPT_DE_WISDOM, OPT_DE_STATUS, OPT_DE_ELEMENTS, OPT_DE_GEAR, OPT_DE_SKILLS, OPT_DE_FUSION,
       OPT_DE_SMOKE, OPT_DE_WARP, OPT_DE_BOOMBADA, OPT_DE_NAMES, OPT_DE_ENDING,
       OPT_GUIDE, OPT_GUIDE_KEY, OPT_GUIDE_BESTIARY, OPT_GUIDE_SPOIL, OPT_GUIDE_MISSABLE, OPT_GUIDE_WINDOW,
       OPT_COUNT };
enum { PAGE_GAMEPLAY, PAGE_COMFORT, PAGE_FIXES, PAGE_BATTLES, PAGE_GBA, PAGE_DEFINITIVE,
       PAGE_STATS, PAGE_MOUSE, PAGE_PICTURE, PAGE_GUIDE, PAGE_COUNT };

/* Current values: an index into the option's choices (bof2_options.c). */
extern uint8 g_bof2_opt[OPT_COUNT];

void Bof2OptionsBeforeConfig(void);     /* before snesrecomp_desktop_main: config.ini's [Gameplay] keys */
void Bof2OptionsOnMachineReady(void);   /* hooks and menu rows */
void Bof2OptionsAfterFrame(void);
void Bof2RunAfterFrame(void);
void Bof2BagAfterFrame(void);
void Bof2BagOnStateLoaded(void);

int Bof2OptionsPage(int page);          /* the menu's number for PAGE_x, for rows that are not in the table */
struct SnesSettingItem;
void Bof2OptionsExtraRow(const struct SnesSettingItem *item);   /* adds it and complains when the menu is full */

int Bof2OptionsTest(const char *args);  /* test builds: "Run=1" or "Run"; the value, or -1 */

/* Each feature arms its hooks for the current value; called at start and after every change. */
void Bof2TextApply(void);
void Bof2RunApply(void);
void Bof2BattlesApply(void);
void Bof2RewardsApply(void);
void Bof2FlashReset(void);
void Bof2FixesApply(void);
void Bof2ConfirmApply(void);
void Bof2ShareApply(void);
void Bof2PartyApply(void);
void Bof2UncapApply(void);
void Bof2BalanceApply(void);
void Bof2DefinitiveApply(void);
void Bof2DefinitiveBeforeFrame(void);   /* playing on after the ending */
void Bof2Arm(uint32 pc24, int on);      /* arms one hook; says so in the log when it is missing */

/* mod_hook callbacks, declared in recomp/bankc0.cfg, bankc2.cfg and bankc3.cfg. */
uint32 Bof2TextStep(CpuState *cpu, uint32 pc24);
uint32 Bof2RunStep(CpuState *cpu, uint32 pc24);
uint32 Bof2BattlesCheck(CpuState *cpu, uint32 pc24);
uint32 Bof2BattlesCount(CpuState *cpu, uint32 pc24);
uint32 Bof2BattlesAgain(CpuState *cpu, uint32 pc24);
uint32 Bof2RewardsTotal(CpuState *cpu, uint32 pc24);
uint32 Bof2FixTradeIn(CpuState *cpu, uint32 pc24);
uint32 Bof2FixAgilityUp(CpuState *cpu, uint32 pc24);
uint32 Bof2FixShamanLuck(CpuState *cpu, uint32 pc24);
uint32 Bof2FixKuwadora(CpuState *cpu, uint32 pc24);
uint32 Bof2FixBabarukuHp(CpuState *cpu, uint32 pc24);
uint32 Bof2FixBabarukuAp(CpuState *cpu, uint32 pc24);
uint32 Bof2FixMagicLevel(CpuState *cpu, uint32 pc24);
uint32 Bof2FixGuardian(CpuState *cpu, uint32 pc24);
uint32 Bof2FixLowAp(CpuState *cpu, uint32 pc24);
uint32 Bof2FixOldMan(CpuState *cpu, uint32 pc24);
uint32 Bof2ShareNext(CpuState *cpu, uint32 pc24);
uint32 Bof2PartyButton(CpuState *cpu, uint32 pc24);
uint32 Bof2PartyBack(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapDigits(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapSend(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapStat(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapApLevel(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapSeed(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapDamage(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapShown(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapFighterD(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapFighterX(CpuState *cpu, uint32 pc24);
uint32 Bof2UncapApUnion(CpuState *cpu, uint32 pc24);
uint32 Bof2DeWisdom(CpuState *cpu, uint32 pc24);
uint32 Bof2DeFusionBattle(CpuState *cpu, uint32 pc24);
uint32 Bof2DeFusionPoison(CpuState *cpu, uint32 pc24);
uint32 Bof2DeFusionField(CpuState *cpu, uint32 pc24);
uint32 Bof2DeSmoke(CpuState *cpu, uint32 pc24);
uint32 Bof2DeChance(CpuState *cpu, uint32 pc24);
uint32 Bof2DeNoDeath(CpuState *cpu, uint32 pc24);
uint32 Bof2DeCharm(CpuState *cpu, uint32 pc24);
uint32 Bof2DeApTake(CpuState *cpu, uint32 pc24);
uint32 Bof2DeApShown(CpuState *cpu, uint32 pc24);
uint32 Bof2DeApEnough(CpuState *cpu, uint32 pc24);
uint32 Bof2DeApField(CpuState *cpu, uint32 pc24);
uint32 Bof2DeApFieldShown(CpuState *cpu, uint32 pc24);
uint32 Bof2DeRegain(CpuState *cpu, uint32 pc24);
uint32 Bof2DeWarpList(CpuState *cpu, uint32 pc24);
uint32 Bof2DeWarpTo(CpuState *cpu, uint32 pc24);
uint32 Bof2DeBoombada(CpuState *cpu, uint32 pc24);

void Bof2ShareStart(uint8 *ram);        /* called by Bof2RewardsTotal */

#endif
