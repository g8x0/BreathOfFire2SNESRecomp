/* SHOW STATS in the Esc menu: a page over the frozen game with this save's numbers beside everything ever played, and
 * the enemies defeated most. It only reads. A, B, Esc, Backspace or a click closes it. */
#include "bof2_playtest.h"
#include "bof2_lifetime.h"

#include <stdio.h>
#include <string.h>

#include "bof2_options.h"
#include "common_rtl.h"
#include "snes_overlay_draw.h"
#include "snes_overlay_panel.h"
#include "snes_settings_menu.h"

enum { W = 512, H = 448, ROWS = 13 };
static uint32_t s_px[W * H];
static int s_id = -1, s_shut;

static void text(int x, int y, const char *s, uint32_t c) { snes_ovl_draw_text(s_px, W, H, x, y, s, c, 2); }
static void right(int x, int y, const char *s, uint32_t c) { text(x - 16 * (int)strlen(s), y, s, c); }

static void value(int row, Bof2StatScope scope, char *out, size_t cap)
{
    static const uint8_t ids[ROWS] = { STAT_BATTLES, STAT_WON, STAT_FLED, STAT_WIPED, STAT_ENEMIES, STAT_HIT, STAT_TAKEN, STAT_KOS, STAT_FISH,
                                       STAT_STEPS, STAT_ZENNY, STAT_EXP, STAT_FRAMES };
    const uint32_t v = Bof2StatsGet(scope, ids[row]), minutes = (uint32_t)(v / 60.0988 / 60);
    if (ids[row] == STAT_FRAMES) snprintf(out, cap, "%uH%02uM", minutes / 60, minutes % 60);
    else if (v > 9999999) snprintf(out, cap, "%uK", v / 1000);   /* seven letters fit a column */
    else snprintf(out, cap, "%u", v);
}

static int image(const uint32_t **px, int *w, int *h)
{
    Bof2PlaytestPanelPump("lifetime stats");
    static const char *const kRows[ROWS] = { "BATTLES", " WON", " FLED", " LOST", "ENEMIES", "BIGGEST HIT", "BIGGEST TAKEN", "KNOCK-OUTS", "FISH CAUGHT",
                                             "STEPS", "ZENNY WON", "EXP WON", "PLAY TIME" };
    const uint32_t white = 0xFFFFFFFFu, dim = 0xFF98A0B0u, gold = 0xFFFFD24Du;
    const int playing = Bof2StatsInGame();
    char s[32];
    snes_ovl_fill_rect(s_px, W, H, 0, 0, W, H, 0xF0101828u);
    snes_ovl_stroke_rect(s_px, W, H, 8, 8, W - 16, H - 16, 0xFFC8D0E0u);
    text(24, 22, "LIFETIME STATS", gold);
    right(366, 50, "THIS SAVE", dim);
    right(490, 50, "ALL", dim);
    for (int r = 0; r < ROWS; r++) {
        const int y = 70 + 20 * r;
        text(24, y, kRows[r], white);
        if (playing) { value(r, STATS_SAVE, s, sizeof s); right(366, y, s, white); } else right(366, y, "-", dim);
        value(r, STATS_GLOBAL, s, sizeof s);
        right(490, y, s, gold);
    }
    text(24, 340, "MOST DEFEATED, ALL PLAY", dim);
    uint8_t used[STATS_ENEMIES] = { 0 };
    for (int k = 0; k < 5; k++) {
        int best = -1;
        for (int i = 0; i < STATS_ENEMIES; i++)
            if (!used[i] && Bof2StatsKills(STATS_GLOBAL, i) && (best < 0 || Bof2StatsKills(STATS_GLOBAL, i) > Bof2StatsKills(STATS_GLOBAL, best))) best = i;
        if (best < 0) { if (!k) text(24, 362, "NONE YET", dim); break; }
        used[best] = 1;
        const int x = k < 3 ? 24 : 266, y = 362 + 20 * (k % 3);
        Bof2EnemyName(best, s, sizeof s);
        text(x, y, s, white);
        snprintf(s, sizeof s, "%u", Bof2StatsKills(STATS_GLOBAL, best));
        right(x + 224, y, s, gold);
    }
    text(266, 402, "B: CLOSE", dim);
    *px = s_px; *w = W; *h = H;
    return 1;
}

static int is_open(void) { return !s_shut; }
static void poll_nav(uint32_t pad, uint32_t ticks)
{
    static uint32_t was;
    (void)ticks;
    if (pad & ~was & (SNES_PAD_A | SNES_PAD_B)) s_shut = 1;
    was = pad;
}
static void handle_key(int key, int repeat) { (void)repeat; if (key == 27 || key == 8) s_shut = 1; }
static void handle_mouse(const SnesOverlayMouse *m) { if (m->event == kSnesOverlayMouse_Down) s_shut = 1; }
void Bof2StatsPanelShow(void) { s_shut = 0; if (s_id >= 0) snes_overlay_panel_open(s_id); }
static void show(void *ud) { (void)ud; Bof2StatsPanelShow(); }

void Bof2StatsPanelOnMachineReady(void)
{
    s_id = snes_overlay_panel_register(&(SnesOverlayPanel){ .name = "lifetime stats", .is_open = is_open, .poll_nav = poll_nav,
        .handle_key = handle_key, .handle_mouse = handle_mouse, .image = image, .after_shader = 1 });
    Bof2OptionsExtraRow(&(SnesSettingItem){ .kind = kSnesSetting_Action, .label = "SHOW STATS", .action = show, .page = Bof2OptionsPage(PAGE_STATS),
        .help = "This save's numbers beside everything you have played, and the enemies you defeat most." });
}
