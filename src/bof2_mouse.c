/* Mouse in the game's own menus (docs/MOUSE.md). Off by default.
 *
 * It never writes the game's cursor. It presses the d-pad for the player through the host's title_inputs, so the game
 * moves its own cursor with its own sound, and rewind and replays record it like a pad.
 *
 * One rule serves every screen, because the game draws all of them one way: text is background 3, whose map the game
 * keeps at $7E:2000 (32 x 28 cells, a letter is two cells high), and what the cursor is on has palette 1, or 4 when it
 * is greyed out. Several things can be lit at once (the menu, its submenu, the item): the one lit last is the cursor.
 * So: find the lit box and the frame around it, find the word under the pointer in that frame, and press towards it
 * until the lit box is on it. A press that does not bring it nearer is taken back and not tried again there.
 *
 * Extra care: party members are blocks of five rows; equipment slots are half a row; in battle the text is squeezed to
 * 12.5 lines a row, the three command frames count as one, and enemies and friends can be pointed at themselves
 * (names stand in the order of the fighters, $1400 + $80*i and $1000 + $A0*i). Menus stay in the middle of a wide
 * picture. Any button on the pad or keyboard cancels what the mouse was doing. */
#include "bof2_mouse.h"
#include "bof2_panel.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bof2_options.h"
#include "common_rtl.h"
#include "desktop/sdl_compat.h"
#include "host_main.h"
#include "runner_input.h"

enum { B = 0x0001, START = 0x0008, UP = 0x0010, DOWN = 0x0020, LEFT = 0x0040, RIGHT = 0x0080, A = 0x0100 };
enum { COLS = 32, ROWS = 28, TEXT = 0x2000, BLANK = 3, BOXES = 12,
       HOLD = 2, GAP = 2, SETTLE = 14, AFTER_BUTTON = 12, CLICK_LIFE = 300, TOGETHER = 10, HIDE_MS = 3000 };
enum { MODE = 0x0C80, MAP = 0x0C99, IN_FIELD = 2, IN_TEXT = 4, IN_MENU = 6, IN_BATTLE = 8, TITLE = 0x26C,
       BATTLE_ASKS = 0x0F01, BATTLE_SCREEN = 0x0F02 };   /* 6 while a command is chosen; 2 commands, 8 and $A a target */

typedef struct Box { int x, y, w, h; } Box;

static unsigned rd16(unsigned a) { return g_ram[a] | g_ram[a + 1] << 8; }

/* ---- the screen as text ------------------------------------------------------------------------------------------- */

static unsigned cell(int x, int y) { return x < 0 || y < 0 || x >= COLS || y >= ROWS ? 0 : rd16(TEXT + 2u * (unsigned)(y * COLS + x)); }
static int lit(int x, int y) { const unsigned p = cell(x, y) >> 10 & 7; return (p == 1 || p == 4) && (cell(x, y) & 0x3FF); }
static int battle(void) { return g_ram[MODE] == IN_BATTLE; }
static int frame_at(int x, int y)
{
    const unsigned t = cell(x, y) & 0x3FF;
    return t == 0 || (t >= 0x09 && t <= 0x10) || (battle() && y == 19);
}
static int ink(int x, int y) { return !frame_at(x, y) && (cell(x, y) & 0x3FF) != BLANK && (cell(x, y) >> 10 & 7) != 6; }   /* 6: HP bars */
static int letter(int x, int y) { return ink(x, y) || ink(x, y + 1); }
static int inside(const Box *b, int x, int y) { return x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h; }
static int same(const Box *a, const Box *b) { return !memcmp(a, b, sizeof *a); }

static Box window_of(int x, int y)
{
    int l = x, r = x, t = y, b = y;
    while (!frame_at(l - 1, y)) l--;
    while (!frame_at(r + 1, y)) r++;
    while (!frame_at(x, t - 1)) t--;
    while (!frame_at(x, b + 1)) b++;
    return (Box){ l, t, r - l + 1, b - t + 1 };
}

static unsigned text_sum(void)   /* changes when anything on the screen does */
{
    unsigned h = 2166136261u;
    for (int i = 0; i < COLS * ROWS * 2; i++) h = (h ^ g_ram[TEXT + i]) * 16777619u;
    return h;
}

static struct { Box box; unsigned since; } s_box[BOXES];
static int s_boxes;
static unsigned s_frame, s_cursor_at;

/* The lit boxes, and the one that is the cursor. Boxes that came within a few frames of each other were drawn together:
 * the cursor is then the one to the right, or below. */
static int find_cursor(Box *out)
{
    Box now[BOXES];
    unsigned since[BOXES];
    int n = 0, best = -1;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS && n < BOXES; x++) {
            int known = 0;
            if (!lit(x, y)) continue;
            for (int i = 0; i < n && !known; i++) known = inside(&now[i], x, y);
            if (known) continue;
            Box b = { x, y, 1, 1 };
            while (lit(b.x + b.w, y)) b.w++;
            while (lit(x, b.y + b.h)) b.h++;
            now[n++] = b;
        }
    for (int i = 0; i < n; i++) {
        since[i] = s_frame;
        for (int j = 0; j < s_boxes; j++) if (same(&now[i], &s_box[j].box)) since[i] = s_box[j].since;
    }
    s_boxes = n;
    for (int i = 0; i < n; i++) { s_box[i].box = now[i]; s_box[i].since = since[i]; }
    for (int i = 0; i < n; i++) {
        if (battle() && g_ram[BATTLE_SCREEN] == 2 && now[i].x < 12) continue;   /* the name of who is asked */
        if (best >= 0) {
            const int later = (int)(since[i] - since[best]);
            if (later < -TOGETHER) continue;
            if (later <= TOGETHER && (now[i].x < now[best].x || (now[i].x == now[best].x && now[i].y < now[best].y))) continue;
        }
        best = i;
    }
    if (best >= 0) *out = now[best];
    return best >= 0;
}

/* ---- what is under the pointer ----------------------------------------------------------------------------------- */

/* 2: a list of the GBA battle screen lies over the fighters. */
static int to_cell(int px, int py, int *x, int *y)
{
    const int gba = battle() ? Bof2GbaUiPoint(px, py, x, y) : 0;   /* that screen has it elsewhere */
    if (gba) return gba;
    *x = px >> 3;
    *y = battle() && py >= 159 ? 20 + 2 * ((py - 159) * 2 / 25) : py >> 3;
    return 0;
}

/* The word at a cell, whose lines of text start at row top or an even number of rows from it. */
static int word_at(int x, int y, int top, Box *out)
{
    const int r = y - (((y - top) % 2) + 2) % 2;
    int l = x, e = x;
    if (!letter(x, r)) return 0;
    while (letter(l - 1, r)) l--;
    while (letter(e + 1, r)) e++;
    *out = (Box){ l, r, e - l + 1, 2 };
    return 1;
}

/* The fighter under the pointer, as its place in the list of names; -1 if none. */
static int fighter_at(unsigned base, unsigned stride, int count, int px, int py)
{
    int best = -1, near = 1 << 30, k = 0;
    for (int i = 0; i < count; i++) {
        const unsigned f = base + stride * (unsigned)i;
        if (!(g_ram[f] & 0x80)) continue;
        const int dx = px - (int)(rd16(f + 6) - rd16(0x0E53)), dy = py - (int)(rd16(f + 9) - rd16(0x0E55));
        if (abs(dx) <= 28 && dy <= 6 && dy >= -60 && abs(dx) + abs(dy + 20) < near) { near = abs(dx) + abs(dy + 20); best = k; }
        k++;
    }
    return best;
}

/* A shop's list, where left and right change how many: the pointer only picks the line. */
static int buying(const Box *cur) { return g_ram[MODE] == IN_TEXT && rd16(0x0D96) == 0x263 && cur->x == 14 && cur->w == 8; }

/* What the pointer asks for, given where the cursor is. 1: *out; 0: nothing; -1: it is in the frame of a menu behind. */
static int wanted(int px, int py, const Box *cur, Box *out)
{
    int x, y;
    const int covered = to_cell(px, py, &x, &y) == 2;
    const Box win = window_of(cur->x, cur->y);
    if (battle() && g_ram[BATTLE_SCREEN] >= 8 && win.y >= 19 && py < 150 && !covered) {   /* choosing a target on the field */
        const int friends = cur->w < 8;   /* an enemy's name is lit eight letters wide */
        const int k = friends ? fighter_at(0x1000, 0xA0, 4, px, py) : fighter_at(0x1400, 0x80, 6, px, py);
        if (k < 0) return 0;
        *out = friends ? (Box){ cur->x, 20 + 2 * k, cur->w, 2 } : (Box){ 3 + 9 * (k % 3), 20 + 4 * (k / 3), 8, 2 };
        return 1;
    }
    if (!inside(&win, x, y)) {
        if (battle() && g_ram[BATTLE_SCREEN] == 2 && x >= 15 && x <= 23 && y >= 20 && !frame_at(x, y)) {   /* Auto, the commands, Run */
            const Box other = window_of(x, y);
            if (other.w <= 2) { *out = other; return 1; }
            return word_at(x, y, 20, out);
        }
        for (int i = 0; i < s_boxes; i++) {
            const Box behind = window_of(s_box[i].box.x, s_box[i].box.y);
            Box w;
            if (!same(&s_box[i].box, cur) && inside(&behind, x, y) && word_at(x, y, s_box[i].box.y, &w)) return -1;
        }
        return 0;
    }
    if (win.w <= 2) { *out = win; return 1; }
    if (g_ram[MODE] == IN_MENU && cur->x == 14 && win.x == 9 && win.h >= 19) {      /* the party: portrait, name and numbers */
        const int top = win.y + 5 * ((y - win.y) / 5);
        *out = (Box){ 14, top, cur->w, 2 };
        return letter(14, top);
    }
    if (g_ram[MODE] == IN_MENU && cur->w == 4 && win.y >= 19 && win.w == 28) {       /* six slots of equipment */
        *out = (Box){ x < 17 ? 2 : 17, y - (y - cur->y) % 2, 14, 2 };
        return letter(out->x, out->y);
    }
    if (battle() && g_ram[BATTLE_SCREEN] >= 8 && cur->w == 8 && letter(cur->x, cur->y)) {
        const Box name = { 3 + 9 * ((x - 3) / 9), y - (y - cur->y) % 2, 8, 2 };      /* names a space apart */
        *out = name;
        return x >= 3 && letter(name.x, name.y);
    }
    if (inside(cur, x, y)) { *out = *cur; return 1; }
    if (buying(cur)) { *out = (Box){ cur->x, y - (((y - cur->y) % 2) + 2) % 2, cur->w, 2 }; return letter(cur->x, out->y); }
    if (cur->w == 1) { *out = (Box){ x, y - (((y - cur->y) % 2) + 2) % 2, 1, 2 }; return letter(x, out->y); }   /* the alphabet */
    if (x >= cur->x && x < cur->x + cur->w) {   /* another line of the cursor's column: gaps between its words count too */
        *out = (Box){ cur->x, y - (((y - cur->y) % 2) + 2) % 2, cur->w, 2 };
        for (int i = 0; i < cur->w; i++) if (letter(cur->x + i, out->y)) return 1;
        return 0;
    }
    return word_at(x, y, cur->y, out);
}

/* "Choose Qty. With Pad" in a shop: the number is written in palette 2, in a frame of its own at the bottom, and left
 * and right change it. The list above keeps its light but is not asked. */
static int counting(void)
{
    if (g_ram[MODE] != IN_TEXT || rd16(0x0D96) != 0x263) return 0;
    for (int y = 19; y < ROWS; y++) for (int x = 0; x < COLS; x++) if ((cell(x, y) >> 10 & 7) == 2 && ink(x, y)) return 1;
    return 0;
}

static int gap(int a, int an, int b, int bn) { return a + an <= b ? b - a - an + 1 : b + bn <= a ? a - b - bn + 1 : 0; }

/* ---- pointer and events ------------------------------------------------------------------------------------------ */

static int s_px = -1, s_py = -1, s_moved, s_click, s_back, s_wheel, s_used, s_scripted, s_shown = -1, s_log = -1;
static uint64_t s_last;

static void show_pointer(void)
{
    int mode = kSnesPointer_Hidden;
    if (g_bof2_opt[OPT_MOUSE] && s_used && !s_scripted
        && (g_bof2_opt[OPT_POINTER] == 1 || (g_bof2_opt[OPT_POINTER] == 0 && (uint64_t)SDL_GetTicks() - s_last < HIDE_MS)))
        mode = kSnesPointer_OverPicture;
    if (mode != s_shown) { s_shown = mode; snesrecomp_desktop_set_pointer_mode(mode); }
}

static void point(int x, int y)
{
    s_px = x; s_py = y;
    s_moved = s_used = 1;
    s_last = (uint64_t)SDL_GetTicks();
}

static int on_picture(float wx, float wy, int *x, int *y)
{
    if (!snesrecomp_desktop_pointer_to_field(wx, wy, x, y)) return 0;
    *x -= (snesrecomp_desktop_frame_width() - 256) / 2;   /* the menus are in the middle of a wide picture */
    return 1;
}

int Bof2MouseEvent(const union SDL_Event *e)
{
    int x, y;
    if (!g_bof2_opt[OPT_MOUSE] || s_scripted) return 0;
    if (e->type == SDL_MOUSEMOTION) {
        if (on_picture((float)e->motion.x, (float)e->motion.y, &x, &y)) point(x, y);
        else { s_px = s_py = -1; s_last = (uint64_t)SDL_GetTicks(); }
    } else if (e->type == SDL_MOUSEBUTTONDOWN && s_used) {
        if (e->button.button == SDL_BUTTON_LEFT && on_picture((float)e->button.x, (float)e->button.y, &x, &y)) { point(x, y); s_click = 1; }
        if (e->button.button == SDL_BUTTON_RIGHT) s_back = 1;
    } else if (e->type == SDL_MOUSEWHEEL && s_used && !(SDL_GetModState() & KMOD_CTRL)) {   /* with Ctrl: the window's size */
        s_wheel += (float)e->wheel.y > 0 ? -1 : (float)e->wheel.y < 0 ? 1 : 0;
        if (s_wheel > 8) s_wheel = 8;
        if (s_wheel < -8) s_wheel = -8;
    }
    return 0;
}

/* ---- pressing ----------------------------------------------------------------------------------------------------- */

static struct {
    int on, press_a, age;       /* going to *to; then A */
    Box to;
    int no_v, no_h;             /* up and down, or left and right, did not help */
} s_goal;
static struct { uint16_t button; int hold, gap, settle, goal; Box from; int dv, dh; unsigned text; } s_step;
static struct { Box win, to; int ok; } s_known[8];   /* words found out of reach, or good enough from the same line */
static int s_known_next;

static void forget(void)
{
    memset(&s_goal, 0, sizeof s_goal);
    memset(&s_step, 0, sizeof s_step);
    s_click = s_back = s_wheel = 0;
}

static uint32_t press(uint16_t button, const Box *cur, int goal)
{
    memset(&s_step, 0, sizeof s_step);
    s_step.button = button;
    s_step.hold = HOLD;
    s_step.gap = button == A || button == B ? AFTER_BUTTON : GAP;
    s_step.goal = goal;
    s_step.text = text_sum();
    if (cur) {
        s_step.settle = button == A || button == B ? 0 : SETTLE;
        s_step.from = *cur;
        s_step.dv = gap(cur->y, cur->h, s_goal.to.y, s_goal.to.h);
        s_step.dh = gap(cur->x, cur->w, s_goal.to.x, s_goal.to.w);
    }
    if (s_log) fprintf(stderr, "[mouse] %u press %s from %d,%d to %d,%d\n", s_frame, button == A ? "A" : button == B ? "B" : button == UP ? "up"
                       : button == DOWN ? "down" : button == LEFT ? "left" : "right", cur ? cur->x : -1, cur ? cur->y : -1, s_goal.to.x, s_goal.to.y);
    return SnesInputPackSeat(button, 0);
}

static void learn(const Box *cur, int ok)
{
    s_known[s_known_next].win = window_of(cur->x, cur->y);
    s_known[s_known_next].to = s_goal.to;
    s_known[s_known_next].ok = ok;
    s_known_next = (s_known_next + 1) % 8;
}
static int known(const Box *cur, const Box *to)
{
    const Box win = window_of(cur->x, cur->y);
    for (int i = 0; i < 8; i++) if (s_known[i].win.w && same(&s_known[i].win, &win) && same(&s_known[i].to, to)) return s_known[i].ok ? 1 : -1;
    return 0;
}

static int rows_under(const Box *cur)   /* lines of text in the cursor's column: 1 means left and right move it */
{
    const Box win = window_of(cur->x, cur->y);
    int n = 0;
    for (int y = win.y + (cur->y - win.y) % 2; y < win.y + win.h; y += 2) n += letter(cur->x, y);
    return n;
}

uint32_t Bof2MouseInputs(uint32_t human)
{
    static const uint16_t kOther[] = { [UP] = DOWN, [DOWN] = UP, [LEFT] = RIGHT, [RIGHT] = LEFT };
    s_frame++;
    if (!g_bof2_opt[OPT_MOUSE]) return 0;
    if (s_log < 0) s_log = getenv("BOF2_MOUSE_LOG") != NULL;
    show_pointer();
    if (!s_used) return 0;
    if (SnesInputSeat(human, 0) & 0x0FFF) { forget(); s_moved = 0; return 0; }   /* the pad and keyboard come first */
    if (s_step.hold > 1) { s_step.hold--; return SnesInputPackSeat(s_step.button, 0); }
    if (s_step.gap > 0) { s_step.gap--; return 0; }

    const int mode = g_ram[MODE], title = rd16(MAP) == TITLE && mode == IN_FIELD;
    Box cur = { 0, 0, 0, 0 };
    if (mode == 0 && rd16(MAP) == 0 && s_click) { forget(); return press(START, NULL, 0); }   /* the logos; a translation's opening */
    if (mode != IN_MENU && mode != IN_TEXT && !battle() && !title) { forget(); s_boxes = 0; s_moved = 0; return 0; }
    const int asked = !battle() || g_ram[BATTLE_ASKS] == 6;
    if (!asked || !find_cursor(&cur)) {   /* text to read, or a page to look at */
        const int click = s_click, back = s_back;
        if (title && click && s_frame - s_cursor_at > 60) { forget(); return press(START, NULL, 0); }   /* the logo, not a menu between two windows */
        if (!title && click) { forget(); return press(A, NULL, 0); }
        if (!title && back) { forget(); return press(B, NULL, 0); }
        forget();
        return 0;
    }
    s_cursor_at = s_frame;

    /* The step before: has the cursor moved, and nearer? */
    if (s_step.settle) {
        if (same(&cur, &s_step.from)) {
            if (--s_step.settle > 0) return 0;
            if (s_step.goal) {
                const int v = s_step.button == UP || s_step.button == DOWN, text = s_step.text != text_sum();
                *(v ? &s_goal.no_v : &s_goal.no_h) = 1;
                if (text) return press(kOther[s_step.button], &cur, 0);   /* the list rolled, or a number changed */
            }
        } else if (s_step.goal) {
            const int v = s_step.button == UP || s_step.button == DOWN;
            const int now = v ? gap(cur.y, cur.h, s_goal.to.y, s_goal.to.h) : gap(cur.x, cur.w, s_goal.to.x, s_goal.to.w);
            s_step.settle = 0;
            if (now >= (v ? s_step.dv : s_step.dh)) {
                *(v ? &s_goal.no_v : &s_goal.no_h) = 1;
                return press(kOther[s_step.button], &cur, 0);
            }
        }
        s_step.settle = 0;
    }

    if (s_back) { forget(); return press(B, &cur, 0); }
    if (counting()) {
        const int click = s_click && s_py >= 19 * 8, wheel = s_wheel;
        forget();
        s_moved = 0;
        if (click) return press(A, &cur, 0);
        if (!wheel) return 0;
        s_wheel = wheel - (wheel > 0 ? 1 : -1);
        return press(wheel > 0 ? LEFT : RIGHT, &cur, 0);
    }
    if (s_wheel) {
        const int down = s_wheel > 0, wheel = s_wheel - (down ? 1 : -1), side = rows_under(&cur) <= 1;
        const int amount = buying(&cur) && s_px >= 22 * 8 && s_py >= 48;
        forget();
        s_wheel = wheel;
        if (amount) return press(down ? LEFT : RIGHT, &cur, 0);   /* over the prices: how many */
        return press(side ? (down ? RIGHT : LEFT) : down ? DOWN : UP, &cur, 0);
    }
    if (s_moved || s_click) {
        Box to;
        const int got = s_px < 0 ? 0 : wanted(s_px, s_py, &cur, &to);
        if (got < 0 && s_click) {   /* a menu behind: back to it, then on */
            if (++s_goal.age > 4) { forget(); return 0; }
            const int age = s_goal.age;
            s_goal.on = 0;
            s_moved = 0;
            const uint32_t b = press(B, &cur, 0);
            s_goal.age = age;
            s_step.gap = 30;
            return b;
        }
        if (got > 0 && !(s_goal.on && same(&to, &s_goal.to))) {
            memset(&s_goal, 0, sizeof s_goal);
            s_goal.to = to;
            s_goal.on = 1;
        }
        if (got <= 0) s_goal.on = 0;
        if (s_click && s_goal.on) { s_goal.press_a = 1; s_goal.age = 0; }
        s_moved = s_click = 0;
    }
    if (!s_goal.on) return 0;
    if (++s_goal.age > CLICK_LIFE) { s_goal.on = 0; return 0; }

    const int dv = gap(cur.y, cur.h, s_goal.to.y, s_goal.to.h), dh = gap(cur.x, cur.w, s_goal.to.x, s_goal.to.w), k = known(&cur, &s_goal.to);
    const int stuck_h = s_goal.no_h || k > 0;
    if (!dv && (!dh || stuck_h)) {   /* on it, or on its line and no nearer to be had: a price beside its item */
        if (dh && !k) learn(&cur, 1);
        s_goal.on = 0;
        return s_goal.press_a ? press(A, &cur, 0) : 0;
    }
    if (k < 0) { s_goal.on = 0; return 0; }
    if (dv && !s_goal.no_v) return press(s_goal.to.y > cur.y ? DOWN : UP, &cur, 1);
    if (dh && !s_goal.no_h) return press(s_goal.to.x > cur.x ? RIGHT : LEFT, &cur, 1);
    learn(&cur, 0);
    s_goal.on = 0;
    return 0;
}

void Bof2MouseApply(void)
{
    forget();
    s_moved = 0;
    if (!g_bof2_opt[OPT_MOUSE]) s_used = 0;
    show_pointer();
}

int Bof2MouseTest(const char *args, char *out, size_t cap)
{
    int x, y;
    if (!g_bof2_opt[OPT_MOUSE] && args[0]) return 1;   /* as with real events */
    if (sscanf(args, "move %d %d", &x, &y) == 2) { s_scripted = 1; point(x, y); return 1; }
    if (!strcmp(args, "click")) { s_click = 1; return 1; }
    if (!strcmp(args, "back")) { s_back = 1; return 1; }
    if (sscanf(args, "wheel %d", &x) == 1) { s_wheel += x; return 1; }
    if (sscanf(args, "window %d %d", &x, &y) == 2) {   /* where a place in the window lands on the picture */
        if (on_picture((float)x, (float)y, &x, &y)) snprintf(out, cap, "%d %d", x, y);
        else snprintf(out, cap, "outside");
        return 1;
    }
    Box cur;
    if (find_cursor(&cur)) snprintf(out, cap, "%d %d %d %d", cur.x, cur.y, cur.w, cur.h);
    else snprintf(out, cap, "none");
    return 1;
}
