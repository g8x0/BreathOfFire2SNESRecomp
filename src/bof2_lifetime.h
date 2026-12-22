#ifndef BOF2_LIFETIME_H
#define BOF2_LIFETIME_H
/* Lifetime stats, and the observer of battles, maps and save files that the speedrun timer listens to (bof2_lifetime.c). */
#include <stddef.h>
#include <stdint.h>
#include "mod_hook.h"

typedef enum Bof2StatId {
    STAT_BATTLES,        /* started, random and story */
    STAT_STORY,          /* of which story battles */
    STAT_WON, STAT_FLED, STAT_WIPED,
    STAT_ENEMIES,        /* enemies defeated */
    STAT_HIT, STAT_TAKEN,/* biggest single hit given and taken */
    STAT_KOS,            /* party members knocked out */
    STAT_FISH, STAT_STEPS,
    STAT_ZENNY, STAT_EXP,/* won in battle, multipliers included */
    STAT_FRAMES,         /* frames played; seconds = frames / 60.0988 */
    STAT_ASSISTED,       /* battles won while a multiplier was on */
    STAT_COUNT
} Bof2StatId;
enum { STATS_SLOTS = 3, STATS_ENEMIES = 256, STATS_FISH = 8 };
typedef enum Bof2StatScope { STATS_SAVE, STATS_GLOBAL } Bof2StatScope;

uint32_t Bof2StatsGet(Bof2StatScope scope, Bof2StatId id);
uint32_t Bof2StatsKills(Bof2StatScope scope, int enemy);
int Bof2StatsInGame(void);                            /* a save file is being played (not the title) */
void Bof2StatsTime(uint32_t frames, char *out, size_t cap);
void Bof2EnemyName(int enemy, char *out, size_t cap); /* from the player's ROM */
int Bof2StatsTest(const char *key);                   /* test builds: a value of this save by its file key, or -1 */

/* What happened, for other features. Only on real frames, never on run-ahead's. */
typedef enum Bof2EventKind {
    EV_GAME_STARTED,     /* play begins from the file menu: a = 1 for a file never played before; b = slot */
    EV_BATTLE_START,     /* a = story battle number, 0 = random */
    EV_BATTLE_END,       /* a = story battle number, b = Bof2Outcome */
    EV_ENEMY_SEEN,       /* a = enemy id */
    EV_ENEMY_DEFEATED,   /* a = enemy id */
    EV_MAP,              /* a = new map, b = old map */
    EV_JUMP,             /* memory moved under the game: a = 1 console reset, 0 save state or rewind */
} Bof2EventKind;
typedef enum Bof2Outcome { OUT_WON, OUT_FLED, OUT_WIPED, OUT_SCRIPTED } Bof2Outcome;
void Bof2StatsListen(void (*fn)(Bof2EventKind kind, int a, int b));

/* Text files in the data folder, written to a temporary file and swapped. leaf may hold one folder. */
int Bof2WriteText(const char *leaf, const char *text, int keep_backup);
char *Bof2ReadText(const char *leaf);                 /* malloc'ed, or NULL */

void Bof2StatsApply(void);                            /* the Stats or Timer option changed */
void Bof2StatsOnMachineReady(void);
void Bof2StatsPanelOnMachineReady(void);              /* bof2_statspanel.c */
void Bof2StatsPanelShow(void);
void Bof2StatsAfterFrame(void);
void Bof2StatsOnReset(void);
void Bof2StatsOnStateLoaded(void);
void Bof2StatsOnShutdown(void);

/* recomp/bankc0.cfg, bankc3.cfg */
uint32 Bof2StatsLoad(CpuState *cpu, uint32 pc24);
uint32 Bof2StatsSave(CpuState *cpu, uint32 pc24);
uint32 Bof2StatsErase(CpuState *cpu, uint32 pc24);
uint32 Bof2StatsNew(CpuState *cpu, uint32 pc24);
uint32 Bof2StatsFish(CpuState *cpu, uint32 pc24);
#endif
