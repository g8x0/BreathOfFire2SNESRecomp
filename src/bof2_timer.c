/* Speedrun timer (docs/STATS.md). Off by default; it only watches.
 *
 * Game time counts the game's frames after each real one, lag included, the Esc menu not. Real time is the clock on
 * the wall. A run starts with the first map after a new game, or after any file is chosen. Splits come from
 * bof2_lifetime.c: "boss:XX" a story battle won ($0CA7), "map:XXX" a map entered ($0C99). The built-in list is every boss
 * in any order and ends with the last battle. A runner's own list goes in speedrun/splits.json, in the shape of
 * speedrun/splits.example.json; with "ordered": true a later split is noted as out of order and the pointer stays.
 * A save state or rewind makes the run practice: it still times but sets no record. A console reset does not.
 * Written in the data folder: speedrun/current.json at each split, speedrun/pb.json at the end of a
 * run (pb-own.json for the runner's own list). */
#include "bof2_timer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bof2_options.h"
#include "bof2_lifetime.h"
#include "common_rtl.h"
#include "desktop/sdl_compat.h"
#include "snes_hud.h"
#include "snes_overlay_draw.h"
#include "snes_settings_menu.h"

enum { MOST = 96, TEXT = 32768 };
enum { SHOW_OFF, SHOW_REAL, SHOW_GAME, SHOW_BOTH };
enum { OFF, WAITING, RUNNING, FINISHED };
static const double kFps = 60.0988;

typedef struct Split {
    char name[40], event[16];
    uint32_t frames, best, gold;   /* game time reached in this run; in the best run; shortest segment. 0: none */
    double real;
    int late;                      /* out of order */
} Split;

/* Story battles that are bosses, about in story order. The last one ends the run. Names are read from the ROM. */
static const uint8_t kBosses[] = {
    0x04, 0x05, 0x06, 0x0C, 0x0D, 0x0E, 0x14, 0x10, 0x11, 0x13, 0x12, 0x15, 0x16, 0x17, 0x18, 0x1A, 0x1B, 0x19, 0x1C,
    0x40, 0x1D, 0x1F, 0x2E, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2B, 0x2D, 0x31, 0x32, 0x33, 0x3F, 0x02, 0x41,
    0x42, 0x48, 0x43, 0x4A };
enum { BOSSES = (int)sizeof kBosses };

static Split s_split[MOST];
static int s_count, s_ordered, s_own, s_next, s_state, s_practice, s_log;
static uint32_t s_frames, s_best_total;
static double s_from, s_to;

static double now(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }
static double real_time(void) { return s_state == RUNNING ? now() - s_from : s_state == FINISHED ? s_to - s_from : 0; }

static void clock_text(double seconds, char *out, size_t cap)
{
    const unsigned c = (unsigned)(seconds * 100 + 0.5), s = c / 100;
    if (s >= 3600) snprintf(out, cap, "%u:%02u:%02u.%02u", s / 3600, s / 60 % 60, s % 60, c % 100);
    else snprintf(out, cap, "%u:%02u.%02u", s / 60, s % 60, c % 100);
}

/* ---- lists and files --------------------------------------------------------------------------------------------- */

static void boss_name(int script, char *out, size_t cap)
{
    const uint8_t *row = RomPtr(0xC0E49Eu + 7u * (unsigned)(script - 1));
    int enemy = 0xFF;
    for (int i = 1; i < 7 && enemy == 0xFF; i++) {   /* the first that can fight: Chiroru stands behind villagers */
        const uint8_t *hp = RomPtr(0xC59008u + 32u * row[i]);
        if (row[i] != 0xFF && (hp[0] | hp[1] << 8) >= 10) enemy = row[i];
    }
    if (enemy == 0xFF) enemy = row[1];
    Bof2EnemyName(enemy, out, cap);
}

/* The value of "key" inside the object that starts at p. Enough for the three small files this module knows. */
static const char *json_value(const char *p, const char *key)
{
    char pat[40];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *end = strchr(p, '}'), *k = strstr(p, pat);
    if (!k || (end && k > end) || !(k = strchr(k + strlen(pat), ':'))) return NULL;
    for (k++; *k == ' ' || *k == '\t' || *k == '\r' || *k == '\n'; k++) {}
    return k;
}
static int json_text(const char *p, const char *key, char *out, size_t cap)
{
    const char *v = json_value(p, key);
    size_t n = 0;
    if (!v || *v != '"') return 0;
    for (v++; *v && *v != '"' && n + 1 < cap; v++) if (*v != '\\' && (unsigned char)*v >= 0x20) out[n++] = *v;
    out[n] = 0;
    return n > 0;
}
static uint32_t json_number(const char *p, const char *key)
{
    const char *v = json_value(p, key);
    return v ? (uint32_t)strtoul(v, NULL, 10) : 0;
}

static void builtin_list(void)
{
    s_count = s_ordered = s_own = 0;
    for (int i = 0; i < BOSSES; i++) {
        Split *sp = &s_split[s_count++];
        char name[24];
        int same = 1;
        memset(sp, 0, sizeof *sp);
        boss_name(kBosses[i], name, sizeof name);
        for (int j = 0; j < i; j++) { char other[24]; boss_name(kBosses[j], other, sizeof other); same += !strcmp(other, name); }
        if (same > 1) snprintf(sp->name, sizeof sp->name, "%s %d", name, same);
        else snprintf(sp->name, sizeof sp->name, "%s", name);
        snprintf(sp->event, sizeof sp->event, "boss:%02X", (unsigned)kBosses[i]);
    }
}

static int own_list(void)
{
    char *text = Bof2ReadText("speedrun/splits.json");
    if (!text) return 0;
    const char *o = strstr(text, "\"ordered\""), *p = strstr(text, "\"splits\"");
    s_ordered = !(o && (o = strchr(o, ':')) && !strncmp(o + 1 + strspn(o + 1, " \t"), "false", 5));
    s_count = 0;
    for (p = p ? strchr(p, '[') : NULL; p && (p = strchr(p, '{')) && s_count < MOST; p++) {
        Split sp;
        memset(&sp, 0, sizeof sp);
        if (json_text(p, "name", sp.name, sizeof sp.name) && json_text(p, "event", sp.event, sizeof sp.event)) s_split[s_count++] = sp;
    }
    free(text);
    return s_own = s_count > 0;
}

static const char *best_file(void) { return s_own ? "speedrun/pb-own.json" : "speedrun/pb.json"; }

static void read_best(void)
{
    int all = 0, known = 0;
    s_best_total = 0;
    char *text = Bof2ReadText(best_file());
    if (!text && s_own) text = Bof2ReadText("speedrun/pb.json");   /* both lists shared it up to 0.4.4 */
    if (!text) return;
    const char *p = strstr(text, "\"splits\"");
    if (p) s_best_total = json_number(strchr(text, '{') ? strchr(text, '{') : text, "pb_total");
    while (p && (p = strchr(p, '{')) != NULL) {
        char event[16];
        int hit = 0;
        if (json_text(p, "event", event, sizeof event))
            for (int i = 0; i < s_count; i++)
                if (!strcmp(s_split[i].event, event)) { s_split[i].best = json_number(p, "pb"); s_split[i].gold = json_number(p, "gold"); hit = 1; }
        all++; known += hit;
        p++;
    }
    if (all != s_count || known != s_count) s_best_total = 0;   /* the total of another list cannot be beaten or lost to */
    free(text);
}

static void write_example(void)
{
    static char b[TEXT];
    size_t n = (size_t)snprintf(b, sizeof b, "{\n  \"ordered\": false,\n  \"splits\": [\n");
    for (int i = 0; i < BOSSES; i++) {
        char name[24];
        boss_name(kBosses[i], name, sizeof name);
        n += (size_t)snprintf(b + n, sizeof b - n, "    {\"name\": \"%s\", \"event\": \"boss:%02X\"}%s\n", name, (unsigned)kBosses[i],
                              i + 1 < BOSSES ? "," : "");
    }
    snprintf(b + n, sizeof b - n, "  ]\n}\n");
    Bof2WriteText("speedrun/splits.example.json", b, 0);
}

static void write_best(void)
{
    static char b[TEXT];
    size_t n = (size_t)snprintf(b, sizeof b, "{\n  \"timing\": \"game time, frames at 60.0988\",\n  \"pb_total\": %u,\n  \"splits\": [\n", s_best_total);
    for (int i = 0; i < s_count; i++)
        n += (size_t)snprintf(b + n, sizeof b - n, "    {\"name\": \"%s\", \"event\": \"%s\", \"pb\": %u, \"gold\": %u}%s\n", s_split[i].name,
                              s_split[i].event, s_split[i].best, s_split[i].gold, i + 1 < s_count ? "," : "");
    snprintf(b + n, sizeof b - n, "  ]\n}\n");
    Bof2WriteText(best_file(), b, 1);
}

static void write_current(void)
{
    static char b[TEXT];
    static const char *const kState[] = { "off", "waiting", "running", "finished" };
    size_t n = (size_t)snprintf(b, sizeof b, "{\n  \"state\": \"%s\",\n  \"practice\": %s,\n  \"game_frames\": %u,\n  \"game_seconds\": %.3f,\n"
        "  \"real_seconds\": %.3f,\n  \"splits\": [\n", kState[s_state], s_practice ? "true" : "false", s_frames, s_frames / kFps, real_time());
    for (int i = 0; i < s_count; i++)
        n += (size_t)snprintf(b + n, sizeof b - n, "    {\"name\": \"%s\", \"event\": \"%s\", \"game_frames\": %u, \"real_seconds\": %.3f, "
            "\"out_of_order\": %s}%s\n", s_split[i].name, s_split[i].event, s_split[i].frames, s_split[i].real, s_split[i].late ? "true" : "false",
            i + 1 < s_count ? "," : "");
    snprintf(b + n, sizeof b - n, "  ]\n}\n");
    Bof2WriteText("speedrun/current.json", b, 0);
}

/* ---- the run ----------------------------------------------------------------------------------------------------- */

static void clear_run(void)
{
    for (int i = 0; i < s_count; i++) { s_split[i].frames = 0; s_split[i].real = 0; s_split[i].late = 0; }
    s_next = s_practice = 0;
    s_frames = 0;
    s_state = g_bof2_opt[OPT_TIMER] ? WAITING : OFF;
}

static void start(void)
{
    clear_run();
    s_state = RUNNING;
    s_from = now();
    if (s_log) fprintf(stderr, "[timer] start at frame %d\n", snes_frame_counter);
    write_current();
}

static void finish(void)
{
    s_state = FINISHED;
    s_to = now();
    if (!s_practice) {
        for (int i = 0; i < s_count; i++) {   /* a segment is the time since the split reached just before it */
            uint32_t before = 0;
            if (!s_split[i].frames) continue;
            for (int j = 0; j < s_count; j++)
                if (s_split[j].frames < s_split[i].frames && s_split[j].frames > before) before = s_split[j].frames;
            const uint32_t took = s_split[i].frames - before;
            if (!s_split[i].gold || took < s_split[i].gold) s_split[i].gold = took;
        }
        if (!s_best_total || s_frames < s_best_total) {
            s_best_total = s_frames;
            for (int i = 0; i < s_count; i++) s_split[i].best = s_split[i].frames;
        }
        write_best();
    }
    if (s_log) fprintf(stderr, "[timer] finished at %u frames%s\n", s_frames, s_practice ? ", practice" : "");
    write_current();
}

static void reach(const char *event)
{
    if (s_state != RUNNING) return;
    for (int i = 0; i < s_count; i++) {
        Split *sp = &s_split[i];
        if (sp->frames || strcmp(sp->event, event)) continue;
        sp->frames = s_frames ? s_frames : 1;
        sp->real = now() - s_from;
        if (s_ordered && i != s_next) sp->late = 1;
        while (s_ordered && s_next < s_count && s_split[s_next].frames) s_next++;
        if (s_log) fprintf(stderr, "[timer] split %s (%s) at %u frames\n", sp->name, event, sp->frames);
        if (i == s_count - 1) finish();
        else write_current();
        return;
    }
}

static void on_event(Bof2EventKind kind, int a, int b)
{
    char e[16];
    if (!g_bof2_opt[OPT_TIMER]) return;
    if (kind == EV_GAME_STARTED && (a || (g_bof2_opt[OPT_TIMER_START] && s_state != RUNNING))) start();
    if (kind == EV_BATTLE_END && a && b == OUT_WON) { snprintf(e, sizeof e, "boss:%02X", (unsigned)a); reach(e); }
    if (kind == EV_MAP) { snprintf(e, sizeof e, "map:%03X", (unsigned)a); reach(e); }
    if (kind == EV_JUMP && !a && s_state == RUNNING && !s_practice) { s_practice = 1; write_current(); }
}

void Bof2TimerAfterFrame(void) { if (s_state == RUNNING && !RtlSpeculativeFrame()) s_frames++; }
void Bof2TimerOnShutdown(void) { if (s_state == RUNNING) write_current(); }

void Bof2TimerTest(char *out, size_t cap)
{
    int done = 0;
    for (int i = 0; i < s_count; i++) done += s_split[i].frames != 0;
    snprintf(out, cap, "%d %u %d %d", s_state, s_frames, done, s_practice);
}

void Bof2TimerApply(void)
{
    static int was_on, was_list = -1;
    const int on = g_bof2_opt[OPT_TIMER] != 0;
    if (on && (!was_on || was_list != g_bof2_opt[OPT_TIMER_LIST])) {
        was_list = g_bof2_opt[OPT_TIMER_LIST];
        if (!was_list || !own_list()) builtin_list();
        read_best();
        if (!was_on) write_example();
        clear_run();
    }
    if (!on && was_on) { Bof2TimerOnShutdown(); s_state = OFF; }
    was_on = on;
}

/* ---- on the picture and in the menu ------------------------------------------------------------------------------ */

/* The box in its corner: the clock or clocks, then the last split with how far ahead or behind the best run it was. */
static int draw(uint32_t *px, int stride, int w, int h)
{
    const int corner = g_bof2_opt[OPT_TIMER_CORNER], show = g_bof2_opt[OPT_TIMER];
    if (s_state < RUNNING || corner == 4) return 0;
    char line[4][40], real[24], game[24];
    uint32_t col[4] = { 0 };
    int n = 0, last = -1, wide = 0;
    clock_text(real_time(), real, sizeof real);
    clock_text(s_frames / kFps, game, sizeof game);
    col[n] = s_state == FINISHED ? 0xFFFFD24Du : 0xFFFFFFFFu;
    snprintf(line[n++], sizeof line[0], "%s", show == SHOW_GAME ? game : real);
    if (show == SHOW_BOTH) { col[n] = 0xFFB0B8C8u; snprintf(line[n++], sizeof line[0], "GAME %s", game); }
    for (int i = 0; i < s_count; i++) if (s_split[i].frames && (last < 0 || s_split[i].frames >= s_split[last].frames)) last = i;
    if (last >= 0) {
        const Split *sp = &s_split[last];
        col[n] = 0xFFB0B8C8u;
        snprintf(line[n++], sizeof line[0], "%.14s", sp->name);
        if (sp->best && !s_practice) {
            const int behind = sp->frames > sp->best;
            char d[24];
            clock_text((behind ? sp->frames - sp->best : sp->best - sp->frames) / kFps, d, sizeof d);
            col[n] = behind ? 0xFFFF8060u : 0xFF60E080u;
            snprintf(line[n++], sizeof line[0], "%c%s", behind ? '+' : '-', d);
        }
    }
    if (s_practice) { col[n] = 0xFFFF8060u; snprintf(line[n++], sizeof line[0], "PRACTICE"); }
    for (int i = 0; i < n; i++) if ((int)strlen(line[i]) * 16 > wide) wide = (int)strlen(line[i]) * 16;
    const int bw = wide + 12, bh = n * 20 + 8, x = corner == 0 || corner == 2 ? w - bw - 8 : 8, y = corner >= 2 ? h - bh - 8 : 8;
    snes_ovl_fill_rect(px, stride, h, x, y, bw, bh, 0xC0000000u);
    for (int i = 0; i < n; i++) snes_ovl_draw_text(px, stride, h, x + 6, y + 6 + 20 * i, line[i], col[i], 2);
    return 1;
}

static int no_value(void *ud) { (void)ud; return 0; }
static void state_text(void *ud, int v, char *out, size_t cap)
{
    (void)ud; (void)v;
    if (s_state == OFF) { snprintf(out, cap, "OFF"); return; }
    if (s_state == WAITING) { snprintf(out, cap, g_bof2_opt[OPT_TIMER_START] ? "WAITS FOR A SAVE FILE" : "WAITS FOR A NEW GAME"); return; }
    char t[24];
    int done = 0;
    for (int i = 0; i < s_count; i++) done += s_split[i].frames != 0;
    clock_text(g_bof2_opt[OPT_TIMER] == SHOW_GAME ? s_frames / kFps : real_time(), t, sizeof t);
    snprintf(out, cap, "%s  %d/%d%s", t, done, s_count, s_practice ? " PRACTICE" : "");
}

void Bof2TimerOnMachineReady(void)
{
    s_log = getenv("BOF2_STATS_LOG") != NULL;
    Bof2StatsListen(on_event);
    snes_hud_register_draw(draw);
    Bof2OptionsExtraRow(&(SnesSettingItem){ .kind = kSnesSetting_Info, .label = "THIS RUN", .get = no_value, .value_text = state_text,
                                            .indent = 1, .page = Bof2OptionsPage(PAGE_STATS) });
}
