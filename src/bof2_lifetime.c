/* Lifetime stats, for each save file and for everything played with this data folder (docs/STATS.md).
 *
 * Counted from the game's memory at the end of each frame; nothing in the game is written. The hooks only tell which
 * save file is read, written or erased, and when a fish goes into the bag. In a battle ($0C80 = 8):
 *   result       $0FF1: $20 no enemy left, $10 fled, $40 the party is down, $80 / $02 / $04 / $08 ended by the story
 *   fighters     party $1000 + $A0*i, enemies $1400 + $80*i: +0 in play, +$0E enemy id, +$45 bit 7 down (party), +$48 HP,
 *                +$72 the damage of the blow under way (negative: healing), back to 0 in the frame the HP falls
 *   rewards      $0F32 zenny, $0F34 EXP, already multiplied (bof2_rewards.c); zeroed when the battle closes
 * Story battle 1 cannot be won, so losing it is not counted as a defeat.
 *
 * Per save: the numbers of "this save" are those stored with the file when it was loaded, plus play since. An in-game
 * save stores them with the file, so going back to an older save brings back its numbers, like its zenny. The global
 * numbers never go back. File: save.stats beside the save file, the one before kept as .bak. */
#include "bof2_lifetime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#include "bof2_options.h"
#include "bof2_saveslots.h"
#include "bof2_timer.h"
#include "common_rtl.h"
#include "desktop/host_api.h"
#include "host_paths.h"

enum { MODE = 0x0C80, SCRIPT = 0x0CA7, MAP = 0x0C99, PAD = 0x0CAE, TILE = 0x0E50, SLOT_BIT = 0x1D75,
       ENDS = 0x0FF1, ZENNY = 0x0F32, EXP = 0x0F34, MAGIC = 0x5002, CLOCK = 0x56A8,
       BATTLE = 8, FIELD = 2, TITLE_MAP = 0x26C, PARTY = 4, FIGHTERS = 10, WRITE_EVERY = 3600, FILE_VERSION = 1 };
enum { HOOK_ERASE = 0xC0397C, HOOK_NEW = 0xC024A3, HOOK_FISH = 0xC356C9 };

typedef struct Record { uint32_t v[STAT_COUNT], kills[STATS_ENEMIES], fish[STATS_FISH]; } Record;
static const char *const kKeys[STAT_COUNT] = {
    "battles", "battles_story", "won", "fled", "wiped", "enemies", "biggest_hit", "biggest_taken", "kos", "fish", "steps",
    "zenny", "exp", "frames", "assisted_battles" };

static Record s_all, s_live, s_slot[STATS_SLOTS];
static uint8_t s_present[STATS_SLOTS];
static int s_cur = -1;                  /* the file being played */
static int s_menu;                      /* a file was loaded in the file menu and play has not begun: 1, or 2 if never played */
static int s_dirty, s_since_write, s_log, s_ready;

/* The frame before. */
static struct { uint16_t hp[FIGHTERS], blow[FIGHTERS]; uint8_t up[FIGHTERS], tile[2], mode; unsigned map; } s_was;
static struct { int on, script, down; unsigned ends, zenny, exp; uint8_t seen[STATS_ENEMIES]; } s_battle;
static uint64_t s_loads;
static int s_frames_since_jump;
static void (*s_listener[4])(Bof2EventKind, int, int);

static unsigned rd16(unsigned a) { return g_ram[a] | g_ram[a + 1] << 8; }
static unsigned rd24(unsigned a) { return rd16(a) | (unsigned)g_ram[a + 2] << 16; }
static unsigned fighter(int i) { return i < PARTY ? 0x1000 + 0xA0 * i : 0x1400 + 0x80 * (i - PARTY); }
static int active(int i) { return (g_ram[fighter(i)] & 0x80) != 0; }

int Bof2StatsInGame(void)
{
    return (!memcmp(&g_ram[MAGIC], "SAN!BOF2", 8) || !memcmp(&g_ram[MAGIC], "D4S!BOF2", 8) /* translations with their own code */) && rd16(MAP) != TITLE_MAP && !s_menu;
}

void Bof2StatsListen(void (*fn)(Bof2EventKind, int, int))
{
    for (int i = 0; i < 4; i++) if (!s_listener[i] || s_listener[i] == fn) { s_listener[i] = fn; return; }
}
static void announce(Bof2EventKind kind, int a, int b)
{
    for (int i = 0; i < 4; i++) if (s_listener[i]) s_listener[i](kind, a, b);
}

static void add(Bof2StatId id, uint32_t n)
{
    if (!g_bof2_opt[OPT_STATS]) return;
    s_all.v[id] += n; s_live.v[id] += n; s_dirty = 1;
}
static void most(Bof2StatId id, uint32_t n)
{
    if (!g_bof2_opt[OPT_STATS]) return;
    if (n > s_all.v[id]) { s_all.v[id] = n; s_dirty = 1; }
    if (n > s_live.v[id]) { s_live.v[id] = n; s_dirty = 1; }
}

uint32_t Bof2StatsGet(Bof2StatScope scope, Bof2StatId id) { return (scope == STATS_GLOBAL ? &s_all : &s_live)->v[id]; }
uint32_t Bof2StatsKills(Bof2StatScope scope, int e) { return (scope == STATS_GLOBAL ? &s_all : &s_live)->kills[e & 255]; }

void Bof2StatsTime(uint32_t frames, char *out, size_t cap)
{
    const unsigned s = (unsigned)(frames / 60.0988);
    snprintf(out, cap, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
}

void Bof2EnemyName(int enemy, char *out, size_t cap)
{
    const uint8_t *n = RomPtr(0xC59000u + 32u * (unsigned)(enemy & 255));
    size_t k = 0;
    for (int i = 0; i < 8 && n[i] && k + 1 < cap; i++)
        if (n[i] >= 0x20 && n[i] < 0x7F && n[i] != '"' && n[i] != '\\') out[k++] = (char)n[i];
    while (k && out[k - 1] == ' ') k--;
    out[k] = 0;
    if (!k) snprintf(out, cap, "Enemy %02X", enemy);
}

int Bof2StatsTest(const char *key)
{
    for (int i = 0; i < STAT_COUNT; i++) if (!strcmp(key, kKeys[i])) return (int)s_live.v[i];
    if (!strncmp(key, "all.", 4)) for (int i = 0; i < STAT_COUNT; i++) if (!strcmp(key + 4, kKeys[i])) return (int)s_all.v[i];
    return -1;
}

/* ---- files ------------------------------------------------------------------------------------------------------- */

static int swap_file(const char *from, const char *to)
{
#ifdef _WIN32
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(from, to) == 0;
#endif
}

int Bof2WriteText(const char *leaf, const char *text, int keep_backup)
{
    char path[1024], other[1040];
    if (!snesrecomp_exe_dir_path(leaf, path, sizeof path)) return 0;
    snprintf(other, sizeof other, "%s", path);
    for (char *p = other + strlen(other); p > other; p--) if (*p == '/' || *p == '\\') { *p = 0; break; }
#ifdef _WIN32
    _mkdir(other);
#else
    mkdir(other, 0755);
#endif
    snprintf(other, sizeof other, "%s.tmp", path);
    FILE *f = fopen(other, "wb");
    if (!f) { fprintf(stderr, "[stats] cannot write %s\n", other); return 0; }
    fputs(text, f);
    const int ok = fflush(f) == 0 && !ferror(f);
    if (fclose(f) != 0 || !ok) { remove(other); return 0; }
    if (keep_backup) {
        char bak[1040];
        snprintf(bak, sizeof bak, "%s.bak", path);
        if ((f = fopen(path, "rb")) != NULL) { fclose(f); swap_file(path, bak); }
    }
    if (swap_file(other, path)) return 1;
    fprintf(stderr, "[stats] cannot replace %s\n", path);
    remove(other);
    return 0;
}

char *Bof2ReadText(const char *leaf)
{
    char path[1024];
    FILE *f = snesrecomp_exe_dir_path(leaf, path, sizeof path) ? fopen(path, "rb") : NULL;
    if (!f) return NULL;
    enum { MOST = 1 << 20 };
    char *text = malloc(MOST + 1);
    if (text) text[fread(text, 1, MOST, f)] = 0;
    fclose(f);
    return text;
}

static size_t put_record(char *o, size_t cap, const char *name, const Record *r)
{
    size_t n = (size_t)snprintf(o, cap, "\n[%s]\n", name);
    char t[32];
    for (int i = 0; i < STAT_COUNT; i++) n += (size_t)snprintf(o + n, cap - n, "%s=%u\n", kKeys[i], r->v[i]);
    Bof2StatsTime(r->v[STAT_FRAMES], t, sizeof t);
    n += (size_t)snprintf(o + n, cap - n, "play_time=%s\n", t);   /* to read; frames is the value */
    for (int i = 0; i < STATS_ENEMIES; i++) if (r->kills[i]) n += (size_t)snprintf(o + n, cap - n, "kills.%02X=%u\n", (unsigned)i, r->kills[i]);
    for (int i = 0; i < STATS_FISH; i++) if (r->fish[i]) n += (size_t)snprintf(o + n, cap - n, "fish.%d=%u\n", i, r->fish[i]);
    return n;
}

/* Beside the save file it belongs to: each language, randomizer seed and Archipelago room has its own. */
static const char *stats_file(const char *tail)
{
    static char path[1024];
    snprintf(path, sizeof path, "%s/save.stats%s", RtlSaveBaseRoot(), tail);
    return path;
}

static void write_stats(void)
{
    static char o[48000];   /* four records of at most 8 KB */
    size_t n = (size_t)snprintf(o, sizeof o, "# Breath of Fire II lifetime stats. [global]: everything played. [slotN]: stored with save "
                                             "file N\n# at its last in-game save. Play time = frames / 60.0988.\nversion=%d\n", FILE_VERSION);
    n += put_record(o + n, sizeof o - n, "global", &s_all);
    for (int i = 0; i < STATS_SLOTS; i++) {
        char name[16];
        snprintf(name, sizeof name, "slot%d", i + 1);
        if (s_present[i]) n += put_record(o + n, sizeof o - n, name, &s_slot[i]);
    }
    snprintf(o + n, sizeof o - n, "\n[end]\n");
    if (Bof2WriteText(stats_file(""), o, 1)) s_dirty = 0;
    s_since_write = 0;
}

static int read_stats(const char *leaf)
{
    static Record all, slot[STATS_SLOTS];
    uint8_t present[STATS_SLOTS] = { 0 };
    int whole = 0, version = 0;
    Record *cur = NULL;
    char *text = Bof2ReadText(leaf);
    if (!text) return 0;
    memset(&all, 0, sizeof all);
    memset(slot, 0, sizeof slot);
    for (char *line = text, *next; line; line = next) {
        unsigned n;
        if ((next = strchr(line, '\n')) != NULL) *next++ = 0;
        line[strcspn(line, "\r")] = 0;
        if (line[0] == '#') continue;
        if (line[0] == '[') {
            cur = NULL;
            if (!strcmp(line, "[global]")) cur = &all;
            else if (sscanf(line, "[slot%u]", &n) == 1 && n >= 1 && n <= STATS_SLOTS) { cur = &slot[n - 1]; present[n - 1] = 1; }
            else if (!strcmp(line, "[end]")) whole = 1;
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const uint32_t v = (uint32_t)strtoul(eq + 1, NULL, 10);
        if (!strcmp(line, "version")) version = (int)v;
        else if (!cur) continue;
        else if (sscanf(line, "kills.%x", &n) == 1) { if (n < STATS_ENEMIES) cur->kills[n] = v; }
        else if (sscanf(line, "fish.%u", &n) == 1) { if (n < STATS_FISH) cur->fish[n] = v; }
        else for (int i = 0; i < STAT_COUNT; i++) if (!strcmp(line, kKeys[i])) cur->v[i] = v;
    }
    free(text);
    if (!whole || version != FILE_VERSION) return 0;   /* cut short: the backup is tried */
    s_all = all;
    memcpy(s_slot, slot, sizeof slot);
    memcpy(s_present, present, sizeof present);
    return 1;
}

/* ---- save files -------------------------------------------------------------------------------------------------- */

static int wram_slot(void) { const int b = g_ram[SLOT_BIT]; return b == 1 ? 0 : b == 2 ? 1 : b == 4 ? 2 : -1; }

static void use_slot(int slot)
{
    s_cur = slot;
    if (slot >= 0) s_live = s_slot[slot];
    else memset(&s_live, 0, sizeof s_live);
}

uint32 Bof2StatsLoad(CpuState *cpu, uint32 pc24)
{
    (void)cpu; (void)pc24;
    if (!snesrecomp_host_frame_is_live()) return 0;
    use_slot(wram_slot());
    s_menu = 1;   /* AfterFrame looks at the clock in it and waits for the first map */
    if (s_log) fprintf(stderr, "[stats] file %d read at frame %d\n", s_cur + 1, snes_frame_counter);
    return 0;
}

uint32 Bof2StatsNew(CpuState *cpu, uint32 pc24)
{
    (void)cpu; (void)pc24;
    if (snesrecomp_host_frame_is_live()) use_slot(-1);   /* the save that follows starts the file at nothing */
    return 0;
}

uint32 Bof2StatsSave(CpuState *cpu, uint32 pc24)
{
    (void)cpu; (void)pc24;
    const int slot = wram_slot();
    if (!snesrecomp_host_frame_is_live() || slot < 0) return 0;
    s_cur = slot;
    s_slot[slot] = s_live;
    s_present[slot] = 1;
    if (g_bof2_opt[OPT_STATS]) write_stats();
    if (s_log) fprintf(stderr, "[stats] file %d written at frame %d\n", slot + 1, snes_frame_counter);
    return 0;
}

uint32 Bof2StatsErase(CpuState *cpu, uint32 pc24)
{
    (void)cpu; (void)pc24;
    const int slot = wram_slot();
    if (!snesrecomp_host_frame_is_live() || slot < 0) return 0;
    memset(&s_slot[slot], 0, sizeof s_slot[slot]);
    s_present[slot] = 0;
    s_dirty = 1;
    return 0;
}

uint32 Bof2StatsFish(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const unsigned kind = g_ram[(uint16_t)(cpu->D + 0x0F)];   /* 0-7 fish; above: things that are fished up */
    if (!snesrecomp_host_frame_is_live() || kind >= STATS_FISH || !g_bof2_opt[OPT_STATS]) return 0;
    add(STAT_FISH, 1);
    s_all.fish[kind]++; s_live.fish[kind]++;
    if (s_log) fprintf(stderr, "[stats] fish %u at frame %d\n", kind, snes_frame_counter);
    return 0;
}

/* ---- every frame ------------------------------------------------------------------------------------------------- */

static int standing(int i)   /* +$45 is $FF for bosses, who take no status: only the party's says who is down */
{
    const unsigned f = fighter(i);
    return active(i) && rd16(f + 0x48) != 0 && (i >= PARTY || !(g_ram[f + 0x45] & 0x80));
}

static void remember(void)
{
    for (int i = 0; i < FIGHTERS; i++) {
        s_was.hp[i] = (uint16_t)rd16(fighter(i) + 0x48);
        s_was.blow[i] = (uint16_t)rd16(fighter(i) + 0x72);
        s_was.up[i] = (uint8_t)standing(i);
    }
    s_was.tile[0] = g_ram[TILE]; s_was.tile[1] = g_ram[TILE + 1];
    s_was.mode = g_ram[MODE];
    s_was.map = rd16(MAP);
}

static void battle_begin(void)
{
    memset(&s_battle, 0, sizeof s_battle);
    s_battle.on = 1;
    s_battle.script = g_ram[SCRIPT];
    add(STAT_BATTLES, 1);
    if (s_battle.script) add(STAT_STORY, 1);
    if (s_log) fprintf(stderr, "[stats] battle %02X starts at frame %d\n", (unsigned)s_battle.script, snes_frame_counter);
    announce(EV_BATTLE_START, s_battle.script, 0);
}

static void battle_frame(void)
{
    int party = 0, up = 0;
    for (int i = 0; i < FIGHTERS; i++) {
        const unsigned f = fighter(i), hp = rd16(f + 0x48);
        const int now = standing(i), id = g_ram[f + 0x0E];
        if (i < PARTY) { party += active(i); up += now; }
        else if (now && !s_battle.seen[id]) { s_battle.seen[id] = 1; announce(EV_ENEMY_SEEN, id, 0); }
        if (hp < s_was.hp[i] && s_was.blow[i] && s_was.blow[i] < 0x8000) most(i < PARTY ? STAT_TAKEN : STAT_HIT, s_was.blow[i]);
        if (!s_was.up[i] || now || !active(i)) continue;   /* below: one who falls in this frame */
        if (i < PARTY) { add(STAT_KOS, 1); continue; }
        add(STAT_ENEMIES, 1);
        if (g_bof2_opt[OPT_STATS]) { s_all.kills[id]++; s_live.kills[id]++; }
        if (s_log) fprintf(stderr, "[stats] enemy %02X defeated at frame %d\n", (unsigned)id, snes_frame_counter);
        announce(EV_ENEMY_DEFEATED, id, 0);
    }
    s_battle.down = party && !up;
    s_battle.ends |= g_ram[ENDS];
    if (rd16(ZENNY) > s_battle.zenny) s_battle.zenny = rd16(ZENNY);
    if (rd24(EXP) > s_battle.exp) s_battle.exp = rd24(EXP);
}

static void battle_over(void)
{
    const unsigned e = s_battle.ends;
    const Bof2Outcome out = s_battle.script == 1 ? OUT_SCRIPTED : e & 0x20 ? OUT_WON : e & 0x40 || s_battle.down ? OUT_WIPED
                          : e & 0x10 ? OUT_FLED : OUT_WON;
    s_battle.on = 0;
    if (out == OUT_WON) {
        add(STAT_WON, 1);
        add(STAT_ZENNY, s_battle.zenny);
        add(STAT_EXP, s_battle.exp);
        if (g_bof2_opt[OPT_EXP] || g_bof2_opt[OPT_ZENNY] || g_bof2_opt[OPT_MAX_STATS]) add(STAT_ASSISTED, 1);
    } else if (out != OUT_SCRIPTED) add(out == OUT_FLED ? STAT_FLED : STAT_WIPED, 1);
    if (s_log) fprintf(stderr, "[stats] battle %02X over at frame %d: %s, flags %02X, exp %u, zenny %u\n", (unsigned)s_battle.script,
                       snes_frame_counter, out == OUT_WON ? "won" : out == OUT_FLED ? "fled" : out == OUT_WIPED ? "lost" : "story",
                       e, s_battle.exp, s_battle.zenny);
    announce(EV_BATTLE_END, s_battle.script, out);
    if (g_bof2_opt[OPT_STATS]) write_stats();
}

void Bof2StatsAfterFrame(void)
{
    if (RtlSpeculativeFrame() || (!g_bof2_opt[OPT_STATS] && !g_bof2_opt[OPT_TIMER])) return;
    if (!s_ready) { remember(); s_ready = 1; }
    s_frames_since_jump++;
    const int mode = g_ram[MODE];
    const unsigned map = rd16(MAP);
    if (s_menu == 1) s_menu = rd24(CLOCK) | rd24(CLOCK + 3) ? 3 : 2;   /* no time on its clock: a new game */
    if (s_menu && map != TITLE_MAP && map) {
        const int fresh = s_menu == 2;
        s_menu = 0;
        if (s_log) fprintf(stderr, "[stats] play begins, file %d%s, frame %d\n", s_cur + 1, fresh ? ", new game" : "", snes_frame_counter);
        announce(EV_GAME_STARTED, fresh, s_cur);
    }
    const int playing = Bof2StatsInGame();
    if (playing && mode == BATTLE) {
        if (s_was.mode != BATTLE) battle_begin();
        else if (s_battle.on) battle_frame();
    } else if (s_was.mode == BATTLE && s_battle.on) battle_over();
    if (playing) {
        add(STAT_FRAMES, 1);
        if (map != s_was.map) announce(EV_MAP, (int)map, (int)s_was.map);
        else if (mode == FIELD && s_was.mode == FIELD && g_ram[PAD + 1] & 0x0F) {   /* a step he took himself */
            const int dx = abs(g_ram[TILE] - s_was.tile[0]), dy = abs(g_ram[TILE + 1] - s_was.tile[1]);
            if (dx <= 1 && dy <= 1 && dx + dy) add(STAT_STEPS, 1);
        }
        if (++s_since_write >= WRITE_EVERY && s_dirty) write_stats();
    }
    remember();
}

/* Memory moved under the game: take it as it is and count nothing from the difference. */
static void jump(int reset)
{
    s_battle.on = 0;
    s_menu = 0;
    s_frames_since_jump = 0;
    remember();
    const int slot = wram_slot();
    if (Bof2StatsInGame() && slot >= 0 && slot != s_cur) use_slot(slot);
    if (s_log) fprintf(stderr, "[stats] %s at frame %d\n", reset ? "reset" : "state", snes_frame_counter);
    announce(EV_JUMP, reset, 0);
}

/* The host calls this for a console reset, but also for a load (its own call follows) and when a panel closes. */
void Bof2StatsOnReset(void)
{
    if (RtlStateLoadCount() == s_loads && snes_frame_counter == 0 && s_frames_since_jump > 0) jump(1);
}

void Bof2StatsOnStateLoaded(void)
{
    s_loads = RtlStateLoadCount();
    if (s_ready) jump(0);
    else if (Bof2StatsInGame()) use_slot(wram_slot());   /* the first frame of a start from a state */
}

void Bof2StatsOnShutdown(void) { if (s_dirty && g_bof2_opt[OPT_STATS]) write_stats(); }

static char s_from[1024];   /* the file last read */

static void open_stats(void)
{
    if (strcmp(s_from, stats_file(""))) {   /* another folder's numbers do not go on here */
        snprintf(s_from, sizeof s_from, "%s", stats_file(""));
        memset(&s_all, 0, sizeof s_all);
        memset(s_slot, 0, sizeof s_slot);
        memset(s_present, 0, sizeof s_present);
    }
    if (!read_stats(stats_file(""))) read_stats(stats_file(".bak"));
    use_slot(Bof2StatsInGame() ? wram_slot() : -1);
}

void Bof2StatsApply(void)
{
    static const uint32 hooks[] = { HOOK_ERASE, HOOK_NEW, HOOK_FISH };
    static int was;
    const int on = g_bof2_opt[OPT_STATS] || g_bof2_opt[OPT_TIMER];
    if (on && !was) {   /* from now on: nothing that happened while it was off is guessed */
        s_ready = 0;
        s_battle.on = 0;
        open_stats();
    }
    if (!on && was && s_dirty) write_stats();
    was = on;
    for (size_t i = 0; i < sizeof hooks / sizeof hooks[0]; i++) Bof2Arm(hooks[i], on);
    Bof2SaveSlotsApply();
    Bof2TimerApply();
}

void Bof2StatsOnMachineReady(void)
{
    s_log = getenv("BOF2_STATS_LOG") != NULL;
    /* The randomizer and Archipelago choose their save folder after the options were applied. */
    if ((g_bof2_opt[OPT_STATS] || g_bof2_opt[OPT_TIMER]) && strcmp(s_from, stats_file(""))) open_stats();
    Bof2TimerOnMachineReady();
    Bof2StatsPanelOnMachineReady();
}
