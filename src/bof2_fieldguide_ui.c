/* The Field Guide's panel and its map window: six pages drawn with the game's own menu font, window and map pictures
 * (bof2_gamedata.c) over the frozen game. The host freezes the game and runs the loop (snes_overlay_panel.h).
 *
 * The panel is 448 lines high, two for each of the game's, and as wide as the game's picture up to kMaxW, so 4:3 gets
 * 512 and a wide window gets room for a bigger map. */
#include "bof2_fieldguide.h"
#include "bof2_playtest.h"
#include "bof2_lang.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bof2_options.h"
#include "common_rtl.h"
#include "desktop/sdl_compat.h"
#include "frame_views.h"
#include "snes_overlay_draw.h"
#include "snes_overlay_panel.h"

enum { kMaxW = 768, kH = 448, kTop = 36, kBottom = 416, kSide = 184, kRow = 17 };
enum { kMap, kWorld, kMonsters, kShamans, kTownPage, kNotes, kPages };
static const char *const kTab[kPages] = { "Map", "World", "Monsters", "Shamans", "Town", "Notes" };

/* What a view shows; the panel has one and the map window another. */
typedef struct View {
    int page, zoom[2];                 /* zoom: index into kSize, for places and for the world */
    int area, pan_x, pan_y, list;      /* area shown; list: choosing in the side list */
    int sel[kPages], top[kPages], who; /* who: party record on the Shamans page */
    int sure;                          /* a note is about to be deleted */
} View;
static View s_view = { .zoom = { 1, 2 } }, s_win = { .zoom = { 1, 2 } };
static View *V = &s_view;
static uint32 s_px[kMaxW * kH], s_win_px[512 * kH];
static GdCanvas C = { s_px, 512, kH };
static int s_width = 512, s_id = -1, s_open, s_tab_x[kPages], s_tab_w[kPages];
static uint32 s_ms, s_prev_pad, s_repeat;
static int s_drag, s_drag_x, s_drag_y;

void Bof2GuideFrameWidth(int width)
{
    width = width * 2 & ~15;
    s_width = width < 512 ? 512 : width > kMaxW ? kMaxW : width;
}

/* ---- small helpers */

static void Text(int x, int y, uint32 colour, const char *format, ...)
{
    char line[160];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    GdText(&C, x, y, line, colour, 1);
}

/* Breaks at spaces; returns the y after the last line. */
static int Wrap(int x, int y, int width, uint32 colour, const char *text)
{
    const int room = width / 8;
    while (*text) {
        int n = (int)strlen(text);
        if (n > room) {
            n = room;
            while (n > 1 && text[n] != ' ') n--;
        }
        Text(x, y, colour, "%.*s", n, text);
        y += kRow;
        text += n;
        while (*text == ' ') text++;
    }
    return y;
}

static void Row(int x, int y, int w, const char *label, uint32 colour, const char *format, ...)
{
    char value[64];
    va_list args;
    va_start(args, format);
    vsnprintf(value, sizeof value, format, args);
    va_end(args);
    Text(x, y, GdInk(GD_GREY), "%s", label);
    Text(x + w - 8 * (int)strlen(value), y, colour, "%s", value);
}

static void Cursor(int x, int y, int w) { GdBlend(&C, x, y - 1, w, kRow, 0x3CFFFFFFu); }
static void Line(int x, int y, int w) { GdBlend(&C, x, y, w, 1, 0x60FFFFFFu); }

static void ScrollBar(int x, int y, int h, int top, int rows, int count)
{
    if (count <= rows) return;
    const int size = h * rows / count < 12 ? 12 : h * rows / count;
    GdBlend(&C, x, y, 3, h, 0x50000000u);
    GdFill(&C, x, y + (h - size) * top / (count - rows), 3, size, GdInk(GD_GREY));
}

/* Keeps the chosen row in sight. */
static void Follow(int page, int count, int rows)
{
    int *sel = &V->sel[page], *top = &V->top[page];
    if (*sel >= count) *sel = count - 1;
    if (*sel < 0) *sel = 0;
    if (*sel < *top) *top = *sel;
    if (*sel >= *top + rows) *top = *sel - rows + 1;
    if (*top > count - rows) *top = count - rows;
    if (*top < 0) *top = 0;
}

static void Icon(int x, int y, const char *const *art, int rows, uint32 body, uint32 dark)
{
    for (int v = 0; v < rows; v++)
        for (int u = 0; art[v][u]; u++) {
            const char k = art[v][u];
            if (k != '.') GdFill(&C, x + u, y + v, 1, 1, k == '#' ? 0xFF100818u : k == 'o' ? body : k == 'w' ? 0xFFFFFFFFu : dark);
        }
}
static const char *const kChestShut[9] = { ".#########.", "#ooooooooo#", "#owwwwwwoo#", "#ooooooooo#", "#ddd###ddd#", "#oo##w##oo#",
                                           "#ooo###ooo#", "#ooooooooo#", ".#########." };
static const char *const kChestOpen[9] = { ".#########.", "#ddddddddd#", "#d#######d#", "###########", "#ooooooooo#", "#ooooooooo#",
                                           "#ooooooooo#", "#ooooooooo#", ".#########." };
static const char *const kFlagArt[10] = { "##.......", "#o###....", "#oooo###.", "#oooooow#", "#oooo###.", "#o###....", "##.......",
                                          "##.......", "##.......", "##......." };
static const char *const kSpot[7] = { "...#...", "..#o#..", ".#owo#.", "#owwwo#", ".#owo#.", "..#o#..", "...#..." };

static void ChestIcon(int x, int y, int open)
{
    Icon(x - 5, y - 4, open ? kChestOpen : kChestShut, 9, open ? 0xFF8C7C70u : 0xFFF0B030u, open ? 0xFF4C4040u : 0xFFA05818u);
}
static void ExitIcon(int x, int y, int been)
{
    GdFill(&C, x - 3, y - 3, 7, 7, 0xFF100818u);
    GdFill(&C, x - 2, y - 2, 5, 5, been ? 0xFF5CA8D0u : 0xFFFFFFFFu);
    if (!been) GdFill(&C, x - 1, y - 1, 3, 3, 0xFF3868D8u);
}
static void NoteIcon(int x, int y) { Icon(x - 1, y - 9, kFlagArt, 10, 0xFFE84040u, 0); }

/* ================================================================================ Map and World */

static const int kSize[4] = { 16, 8, 4, 2 };   /* pixels a tile; the world has 2 as its widest, places 4 */
static struct { int x, y, w, h, cx, cy, size; } s_box;   /* the picture's place, the tile in its middle */

static int Areas(uint16 *out, int max)   /* the maps the player has been to, in the order of their names' numbers */
{
    int n = 0;
    for (int id = 0; id < 256; id++)
        for (int m = 1; m < GD_MAPS && n < max; m++)
            if (GdPlaceId(m) == id && FgEntered(m)) out[n++] = (uint16)m;
    return n;
}

/* A map the game gives no name is told by the nearest one that has: up to three doors away. */
static void AreaName(int map, char out[GD_NAME])
{
    static int16 near[GD_MAPS];
    static int built;
    if (!built) {
        built = 1;
        for (int m = 1; m < GD_MAPS; m++) { char t[GD_NAME]; GdPlaceName(m, t); near[m] = (int16)(t[0] ? m : 0); }
        for (int step = 0; step < 3; step++) {
            static int16 next[GD_MAPS];
            memcpy(next, near, sizeof next);
            for (int m = 1; m < GD_MAPS; m++) {
                GdExit e[64];
                const int n = GdExits(m, e, 64);
                for (int i = 0; i < n; i++) {
                    if (e[i].map >= GD_MAPS || !e[i].map) continue;
                    if (!next[m]) next[m] = near[e[i].map];
                    if (!next[e[i].map]) next[e[i].map] = near[m];
                }
            }
            memcpy(near, next, sizeof next);
        }
    }
    GdPlaceName(map, out);
    if (out[0]) return;
    if (!map) { strcpy(out, "World"); return; }
    if (map > 0 && map < GD_MAPS && near[map]) { char t[GD_NAME]; GdPlaceName(near[map], t); snprintf(out, GD_NAME, "by %.8s", t); }
    else snprintf(out, GD_NAME, "Place %d", map);
}

/* Which of the maps with this name it is, 1 up; 0 when it is the only one. Never changes, so gaps are rooms not found. */
static int RoomNumber(int map)
{
    static uint8 number[GD_MAPS];
    static int built;
    if (!built) {
        uint8 count[256] = { 0 };
        built = 1;
        for (int m = 0; m < GD_MAPS; m++) if (count[GdPlaceId(m)] < 255) number[m] = ++count[GdPlaceId(m)];
        for (int m = 0; m < GD_MAPS; m++) {
            char name[GD_NAME];
            GdPlaceName(m, name);
            if (count[GdPlaceId(m)] < 2 || !name[0]) number[m] = 0;
        }
    }
    return map > 0 && map < GD_MAPS ? number[map] : 0;
}

typedef struct Place { uint16 map; uint8 x, y; char name[GD_NAME]; int been; } Place;
static int Places(Place *out, int max)   /* the world map's entrances that have been seen, one for each spot */
{
    GdExit exits[128];
    const int all = GdExits(0, exits, 128);
    int n = 0;
    for (int i = 0; i < all && n < max; i++) {
        if (!FgSeen(0, exits[i].x, exits[i].y)) continue;
        int near = 0;
        for (int k = 0; k < n; k++)
            near |= out[k].map == exits[i].map && abs(out[k].x - exits[i].x) < 5 && abs(out[k].y - exits[i].y) < 5;
        if (near) continue;
        Place *p = &out[n++];
        *p = (Place){ .map = exits[i].map, .x = exits[i].x, .y = exits[i].y, .been = FgEntered(exits[i].map) };
        if (p->been) AreaName(p->map, p->name);
        else snprintf(p->name, sizeof p->name, "? ? ?");
    }
    return n;
}

/* The tile the view turns around: the party, a chosen place, or the middle of what was seen. */
static void Centre(int map, int *x, int *y)
{
    int here, hx, hy, box[4];
    const int known = FgHere(&here, &hx, &hy);
    if (known && here == map) { *x = hx; *y = hy; }
    else if (FgBounds(map, box)) { *x = (box[0] + box[2]) / 2; *y = (box[1] + box[3]) / 2; }
    else *x = *y = 128;
}

static int ScreenX(int tile) { return s_box.x + s_box.w / 2 + (tile - s_box.cx) * s_box.size; }
static int ScreenY(int tile) { return s_box.y + s_box.h / 2 + (tile - s_box.cy) * s_box.size; }
static int Inside(int x, int y) { return x > s_box.x + 5 && x < s_box.x + s_box.w - 6 && y > s_box.y + 8 && y < s_box.y + s_box.h - 6; }

static void DrawPicture(int map)
{
    const GdMap *m = GdMapLoad(map, FgLook(map));
    const int size = s_box.size;
    GdFill(&C, s_box.x, s_box.y, s_box.w, s_box.h, 0xFF08060Eu);
    for (int y = s_box.y + 4; y < s_box.y + s_box.h; y += 8)
        for (int x = s_box.x + 4; x < s_box.x + s_box.w; x += 8) C.px[y * C.w + x] = 0xFF241C38u;
    if (!m) return;
    const int left = s_box.cx - s_box.w / 2 / size - 1, top = s_box.cy - s_box.h / 2 / size - 1;
    for (int ty = top; ty <= top + s_box.h / size + 2; ty++) {
        for (int tx = left; tx <= left + s_box.w / size + 2; tx++) {
            if (!FgSeen(map, tx, ty)) continue;
            const uint32 *p = GdMapTile(m, tx, ty, size);
            const int px = ScreenX(tx), py = ScreenY(ty);
            const int l = !FgSeen(map, tx - 1, ty), r = !FgSeen(map, tx + 1, ty), u = !FgSeen(map, tx, ty - 1), d = !FgSeen(map, tx, ty + 1);
            for (int v = 0; v < size; v++) {
                if (py + v < s_box.y || py + v >= s_box.y + s_box.h) continue;
                for (int h = 0; h < size; h++) {
                    if (px + h < s_box.x || px + h >= s_box.x + s_box.w) continue;
                    uint32 c = p[v * size + h];
                    if ((l && !h) || (r && h == size - 1) || (u && !v) || (d && v == size - 1)) c = (c >> 1 & 0x7F7F7F) | 0xFF000000u;
                    C.px[(py + v) * C.w + px + h] = c;
                }
            }
        }
    }
}

static void Label(int x, int y, const char *name, uint32 colour)
{
    const int w = 8 * (int)strlen(name);
    x -= w / 2;
    if (x < s_box.x + 2) x = s_box.x + 2;
    if (x + w > s_box.x + s_box.w - 2) x = s_box.x + s_box.w - 2 - w;
    if (y < s_box.y + 2 || y + 16 > s_box.y + s_box.h) return;
    GdBlend(&C, x - 2, y + 1, w + 4, 15, 0xA0100818u);
    Text(x, y, colour, "%s", name);
}

static void DrawParty(int map)
{
    int here, x, y;
    if (!FgHere(&here, &x, &y) || here != map) return;
    const int sx = ScreenX(x) + s_box.size / 2, sy = ScreenY(y) + s_box.size / 2, big = (s_ms / 350) & 1;
    if (!Inside(sx, sy)) return;
    for (int r = 6 + big, k = 0; r > 0; r -= k ? 2 : 1, k = 1) {
        const uint32 c = k == 0 ? 0xFF100818u : r > 3 ? 0xFFFFFFFFu : 0xFFE83830u;
        for (int v = -r; v <= r; v++) GdFill(&C, sx - (r - abs(v)), sy + v, 2 * (r - abs(v)) + 1, 1, c);
    }
}

static void DrawMapPage(int world)
{
    char name[GD_NAME];
    uint16 areas[GD_MAPS];
    Place places[96];
    const int spoil = g_bof2_opt[OPT_GUIDE_SPOIL];
    const int count = world ? Places(places, 96) : Areas(areas, GD_MAPS);
    int *sel = &V->sel[V->page];
    int here, hx, hy;
    const int known = FgHere(&here, &hx, &hy);
    if (!world && !V->list) {   /* not choosing: the place shown is the chosen one */
        for (int i = 0; i < count; i++) if (areas[i] == V->area) *sel = i;
    }
    const int side = C.w - kSide, x = side + 12, w = kSide - 24;
    const int list_y = world ? 146 : 212, rows = (kBottom - 10 - list_y) / kRow;
    Follow(V->page, count, rows);
    if (!world && V->list && count) V->area = areas[*sel];
    const int map = world ? 0 : V->area;

    GdWindow(&C, 0, kTop, side, kBottom - kTop, 0);
    s_box.x = 7; s_box.y = kTop + 7; s_box.w = side - 14; s_box.h = kBottom - kTop - 14;
    s_box.size = kSize[world ? 1 + V->zoom[1] : V->zoom[0]];
    Centre(map, &s_box.cx, &s_box.cy);
    if (world && V->list && count) { s_box.cx = places[*sel].x; s_box.cy = places[*sel].y; }
    s_box.cx += V->pan_x; s_box.cy += V->pan_y;
    if (s_box.cx < 0) { V->pan_x -= s_box.cx; s_box.cx = 0; }
    if (s_box.cy < 0) { V->pan_y -= s_box.cy; s_box.cy = 0; }
    if (s_box.cx > 255) { V->pan_x -= s_box.cx - 255; s_box.cx = 255; }
    if (s_box.cy > 255) { V->pan_y -= s_box.cy - 255; s_box.cy = 255; }
    DrawPicture(map);

    GdWindow(&C, side, kTop, kSide, kBottom - kTop, 0);
    AreaName(map, name);
    const int half = s_box.size / 2;
    if (world) {
        int been = 0;
        for (int i = 0; i < count; i++) {
            const int px = ScreenX(places[i].x) + half, py = ScreenY(places[i].y) + half;
            been += places[i].been;
            if (!Inside(px, py)) continue;
            ExitIcon(px, py, places[i].been);
        }
        /* Names, the chosen one first; one that would cover another is left out. */
        int lx[96], ly[96], lw[96], shown = 0;
        for (int k = -1; k < count; k++) {
            const int i = k < 0 ? *sel : k, chosen = V->list && i == *sel;
            if (i >= count || (k < 0) != chosen || (!chosen && (!places[i].been || s_box.size < 4))) continue;
            const int px = ScreenX(places[i].x) + half, py = ScreenY(places[i].y) + half, lwide = 8 * (int)strlen(places[i].name) + 6;
            int hit = !Inside(px, py);
            for (int j = 0; j < shown; j++) hit |= abs(lx[j] - px) * 2 < lw[j] + lwide && abs(ly[j] - py) < 17;
            if (hit) continue;
            lx[shown] = px; ly[shown] = py; lw[shown++] = lwide;
            Label(px, py + 6, places[i].name, GdInk(chosen ? GD_GOLD : GD_WHITE));
        }
        GdText(&C, x, 48, "World", GdInk(GD_GOLD), 2);
        Row(x, 84, w, "Visited", GdInk(GD_WHITE), "%d", been);
        Row(x, 84 + kRow, w, "Seen", GdInk(GD_WHITE), "%d", count);
    } else {
        GdExit exits[256];
        GdChest chests[64];
        const int nexits = GdExits(map, exits, 256);
        int nchests = GdChests(map, chests, 64), opened = 0, shut = 0, spots = 0;
        for (int i = 0; i < nexits; i++) {
            const int px = ScreenX(exits[i].x) + half, py = ScreenY(exits[i].y) + half;
            if (FgSeen(map, exits[i].x, exits[i].y) && Inside(px, py)) ExitIcon(px, py, FgEntered(exits[i].map));
        }
        for (int i = 0; i < nchests; i++) {
            const int px = ScreenX(chests[i].x) + half, py = ScreenY(chests[i].y) + half, open = FgFlag('C', chests[i].index);
            if (!FgSeen(map, chests[i].x, chests[i].y) && !spoil) continue;
            if (open) opened++; else shut++;
            if (Inside(px, py)) ChestIcon(px, py, open);
        }
        if (spoil) {
            nchests = GdSearchSpots(map, chests, 64);
            for (int i = 0; i < nchests; i++) {
                const int px = ScreenX(chests[i].x) + half, py = ScreenY(chests[i].y) + half;
                if (FgFlag('D', chests[i].index)) continue;
                spots++;
                if (Inside(px, py)) Icon(px - 3, py - 3, kSpot, 7, 0xFF60E0A0u, 0);
            }
        }
        GdText(&C, x, strlen(name) > 10 ? 56 : 48, name, GdInk(GD_GOLD), strlen(name) > 10 ? 1 : 2);
        ChestIcon(x + 5, 92, 0); Row(x + 18, 84, w - 18, "Unopened", GdInk(shut ? GD_WHITE : GD_GREY), "%d", shut);
        ChestIcon(x + 5, 92 + kRow, 1); Row(x + 18, 84 + kRow, w - 18, "Opened", GdInk(GD_WHITE), "%d", opened);
        ExitIcon(x + 5, 92 + 2 * kRow, 0); Text(x + 18, 84 + 2 * kRow, GdInk(GD_GREY), "New way");
        ExitIcon(x + 5, 92 + 3 * kRow, 1); Text(x + 18, 84 + 3 * kRow, GdInk(GD_GREY), "Known way");
        if (spoil) { Icon(x + 2, 89 + 4 * kRow, kSpot, 7, 0xFF60E0A0u, 0); Row(x + 18, 84 + 4 * kRow, w - 18, "Hidden", GdInk(GD_WHITE), "%d", spots); }
        else { NoteIcon(x + 3, 98 + 4 * kRow); Text(x + 18, 84 + 4 * kRow, GdInk(GD_GREY), "Your notes"); }
    }
    for (int i = 0; i < FgNoteCount(); i++) {
        const FgNote *n = FgNoteAt(i);
        const int px = ScreenX(n->x) + half, py = ScreenY(n->y) + half;
        if (n->map == map && Inside(px, py)) NoteIcon(px, py);
    }
    DrawParty(map);
    if (V->pan_x || V->pan_y) {   /* where X puts a note */
        const int px = s_box.x + s_box.w / 2 + half, py = s_box.y + s_box.h / 2 + half;
        for (int k = 0; k < 4; k++) {
            const int dx = k < 2 ? (k ? 6 : -10) : -1, dy = k < 2 ? -1 : (k == 3 ? 6 : -10);
            GdFill(&C, px + dx - 1, py + dy - 1, k < 2 ? 7 : 4, k < 2 ? 4 : 7, 0xFF100818u);
            GdFill(&C, px + dx, py + dy, k < 2 ? 5 : 2, k < 2 ? 2 : 5, 0xFFFFFFFFu);
        }
    }
    Line(x, list_y - 6, w);
    Text(x, list_y - 24, GdInk(V->list ? GD_GOLD : GD_GREY), world ? "Places seen" : "Been to");
    for (int r = 0; r < rows && V->top[V->page] + r < count; r++) {
        const int i = V->top[V->page] + r, y = list_y + r * kRow;
        if (i == *sel && (V->list || !world)) { if (V->list) Cursor(x - 4, y, w + 4); else GdBlend(&C, x - 4, y - 1, w + 4, kRow, 0x20FFFFFFu); }
        if (world) Text(x, y, GdInk(places[i].been ? GD_WHITE : GD_GREY), "%s", places[i].name);
        else {
            AreaName(areas[i], name);
            Text(x, y, GdInk(GD_WHITE), "%s", name);
            if (RoomNumber(areas[i])) Text(x + 104, y, GdInk(GD_GREY), "%2d", RoomNumber(areas[i]));
            if (known && areas[i] == here) Text(x + w - 16, y, GdInk(GD_GREEN), "*");
        }
    }
    ScrollBar(side + kSide - 13, list_y, rows * kRow, V->top[V->page], rows, count);
    if (!count) Text(x, list_y, GdInk(GD_GREY), "Nothing yet");
}

/* ================================================================================ Monsters */

static int s_enemies[GD_ENEMIES];
static int Enemies(void)
{
    int n = 0;
    for (int i = 0; i < GD_ENEMIES; i++) if (GdEnemyInfo(i)->name[0] && GdEnemyInfo(i)->hp) s_enemies[n++] = i;
    return n;
}

static int Kinds(int x, int y, int w, const char *label, uint32 colour, int bits)
{
    static const char *const kElement[6] = { "holy", "fire", "thunder", "ice", "wind", "earthquake" };
    char line[80] = "";
    if (!bits) return y;
    for (int i = 0; i < 6; i++) if (bits >> i & 1) { if (line[0]) strcat(line, ", "); strcat(line, kElement[i]); }
    Text(x, y, GdInk(GD_GREY), "%s", label);
    return Wrap(x + 96, y, w - 96, colour, line);
}

/* The places you know that are nearest to the parts of the world, among those you have seen, where it lives. */
static int WorldNear(const GdEnemy *e, uint16 *out, int max)
{
    static Place place[96];
    const int count = Places(place, 96);
    int n = 0;
    for (int s = 0; s < 256; s++) {
        const int x = (s & 15) * 16 + 8, y = (s >> 4) * 16 + 8;
        int best = -1, far = 40, have = 0;
        if (!(e->world_at[s >> 3] >> (s & 7) & 1) || !FgSeen(0, x, y)) continue;
        for (int i = 0; i < count; i++) {
            const int d = abs(place[i].x - x) + abs(place[i].y - y);
            if (place[i].been && d < far) { far = d; best = i; }
        }
        for (int k = 0; best >= 0 && k < n; k++) have |= GdPlaceId(out[k]) == GdPlaceId(place[best].map);
        if (best >= 0 && !have && n < max) out[n++] = place[best].map;
    }
    return n;
}

static void DrawMonsters(void)
{
    const int count = Enemies(), left = 208, rows = 20, y0 = 60;
    int met = 0, beaten = 0;
    char name[GD_NAME];
    for (int i = 0; i < count; i++) { met += FgMet(s_enemies[i]); beaten += FgBeaten(s_enemies[i]); }
    Follow(kMonsters, count, rows);
    GdWindow(&C, 0, kTop, left, kBottom - kTop, 0);
    Text(14, 41, GdInk(GD_GREY), "Met %d  Beaten %d", met, beaten);
    for (int r = 0; r < rows && V->top[kMonsters] + r < count; r++) {
        const int i = V->top[kMonsters] + r, id = s_enemies[i], y = y0 + r * kRow - 1;
        if (i == V->sel[kMonsters]) Cursor(10, y, left - 26);
        Text(14, y, GdInk(GD_GREY), "%3d", i + 1);
        Text(48, y, GdInk(FgMet(id) ? GD_WHITE : GD_GREY), "%s", FgMet(id) ? GdEnemyInfo(id)->name : "? ? ?");
        if (FgKills(id)) Text(left - 20 - 8 * snprintf(NULL, 0, "%d", FgKills(id)), y, GdInk(GD_GREEN), "%d", FgKills(id));
    }
    ScrollBar(left - 13, y0, rows * kRow, V->top[kMonsters], rows, count);

    const int x = left + 14, w = (C.w - left > 340 ? 340 : C.w - left) - 28;
    GdWindow(&C, left, kTop, C.w - left, kBottom - kTop, 0);
    if (!count) return;
    const int id = s_enemies[V->sel[kMonsters]];
    const GdEnemy *e = GdEnemyInfo(id);
    if (!FgMet(id)) {
        GdText(&C, x, 48, "? ? ?", GdInk(GD_GREY), 2);
        Text(x, 88, GdInk(GD_GREY), "You have not met this one.");
        return;
    }
    GdText(&C, x, 48, e->name, GdInk(GD_GOLD), 2);
    int y = 86;
    if (!FgBeaten(id) && !g_bof2_opt[OPT_GUIDE_BESTIARY]) {
        y = Wrap(x, y, w, GdInk(GD_WHITE), "Met, but not beaten yet. Beat it once to learn about it.");
    } else {
        const int col = (w - 20) / 2;
        Row(x, y, col, "HP", GdInk(GD_WHITE), "%d", e->hp);       Row(x + col + 20, y, col, "Attack", GdInk(GD_WHITE), "%d", e->atk); y += kRow;
        Row(x, y, col, "AP", GdInk(GD_WHITE), "%d", e->ap);       Row(x + col + 20, y, col, "Defense", GdInk(GD_WHITE), "%d", e->def); y += kRow;
        Row(x, y, col, "EXP", GdInk(GD_WHITE), "%d", e->exp);     Row(x + col + 20, y, col, "Agility", GdInk(GD_WHITE), "%d", e->agi); y += kRow;
        Row(x, y, col, strcmp(Bof2LangCode(), "en") ? "Money" : "Zenny" /* the Spanish font has another letter for Z */, GdInk(GD_WHITE), "%d", e->zenny); Row(x + col + 20, y, col, "Wisdom", GdInk(GD_WHITE), "%d", e->wis); y += kRow + 5;
        Line(x, y, w); y += 6;
        /* The element rules at $C2:4DF3, in the game's order: half before double. */
        static const struct { uint8 half, twice, none; } kRule[6] = {
            { 0, GD_T_SPIRIT | GD_T_UNDEAD, 0 },                                            /* holy */
            { GD_T_SPIRIT | GD_T_FIRE | GD_T_WATER, GD_T_ICE | GD_T_UNDEAD, 0 },            /* fire */
            { GD_T_SPIRIT, GD_T_WATER, 0 },                                                 /* thunder */
            { GD_T_SPIRIT | GD_T_ICE, GD_T_FIRE, 0 },                                       /* ice */
            { GD_T_SPIRIT, GD_T_WING, 0 },                                                  /* wind */
            { GD_T_SPIRIT, 0, GD_T_WING },                                                  /* earthquake */
        };
        int weak = 0, half = 0, none = 0;
        for (int i = 0; i < 6; i++) {
            if (e->type & kRule[i].half) half |= 1 << i;
            else if (e->type & kRule[i].twice) weak |= 1 << i;
            else if (e->type & kRule[i].none) none |= 1 << i;
        }
        if (!(weak | half | none)) { Text(x, y, GdInk(GD_GREY), "No weak spot"); y += kRow; }
        y = Kinds(x, y, w, "Weak to", GdInk(GD_GREEN), weak);
        y = Kinds(x, y, w, "Half from", GdInk(GD_WHITE), half);
        y = Kinds(x, y, w, "None from", GdInk(GD_RED), none);
        y += 4; Line(x, y, w); y += 6;
        /* $C0:E21C: a random byte under the limit drops something, and the rare one when its low two bits are 0. */
        const int rare = (e->drop_256 + 3) / 4, usual = e->drop_256 - rare, same = e->drop_common == e->drop_rare;
        const struct { uint8 item; int of256; } drop[2] = { { e->drop_common, same ? e->drop_256 : usual }, { e->drop_rare, same ? 0 : rare } };
        if (e->drop_256 && (e->drop_common || e->drop_rare)) {
            for (int i = 0, first = 1; i < 2; i++) {
                GdItemName(drop[i].item, name);
                if (!drop[i].of256 || !name[0]) continue;
                Text(x, y, GdInk(GD_GREY), "%s", first ? "Drops" : "or"); Text(x + 96, y, GdInk(GD_WHITE), "%s", name);
                Text(x + w - 48, y, GdInk(GD_GREY), "%5.1f%%", drop[i].of256 * 100 / 256.0); y += kRow;
                first = 0;
            }
        } else { Text(x, y, GdInk(GD_GREY), "Drops nothing"); y += kRow; }
    }
    y += 4; Line(x, y, w); y += 6;
    Text(x, y, GdInk(GD_GREY), "Found"); 
    int more = 0, ids[24], n = 0;
    if (e->world) {
        uint16 near[3];
        const int places = WorldNear(e, near, 3);
        Text(x + 96, y, GdInk(GD_WHITE), "World map"); y += kRow;
        for (int i = 0; i < places; i++) { AreaName(near[i], name); Text(x + 96, y, GdInk(GD_GREY), "near %s", name); y += kRow; }
    }
    for (int i = 0; i < e->nmaps; i++) {
        const int place = GdPlaceId(e->maps[i]);
        int have = 0;
        if (!FgEntered(e->maps[i]) && !g_bof2_opt[OPT_GUIDE_SPOIL]) { more = 1; continue; }
        for (int k = 0; k < n; k++) have |= ids[k] == place;
        if (have) continue;
        ids[n++] = place;
        if (y > kBottom - 10 - 2 * kRow) { more = 1; continue; }
        AreaName(e->maps[i], name);
        Text(x + 96, y, GdInk(GD_WHITE), "%s", name); y += kRow;
    }
    if (e->story) { Text(x + 96, y, GdInk(GD_WHITE), "Story battle"); y += kRow; }
    if (more && y < kBottom - 24) Text(x + 96, y, GdInk(GD_GREY), "and elsewhere");
}

/* ================================================================================ Shamans */

enum { kPairs = 21 };
static struct Pair { uint8 mask, index, form; } s_pair[kPairs];

static const uint8 *Member(int i) { return g_ram + 0x51E0 + 0x40 * i; }
static int MemberId(int i) { return i >= 0 && i < 9 && Member(i)[0] ? Member(i)[6] & 15 : -1; }

/* The pairs that change this person, out of the shamans the player has. */
static int Pairs(int who)
{
    const uint8 owned = g_ram[0x5695] & 0x3F;
    int n = 0;
    if (who < 1 || who > 7) return 0;
    for (int a = 0; a < 6; a++)
        for (int b = a; b < 6; b++) {
            const uint8 mask = (uint8)(1u << a | 1u << b);
            const uint8 index = GdRom(0x58A30u + mask);
            if ((mask & owned) != mask || !index || index > kPairs) continue;
            const uint8 form = GdRom(0x58A61u + (uint32)who * 21 + index - 1);
            if (form) s_pair[n++] = (struct Pair){ mask, (uint8)(index - 1), form };
        }
    return n;
}

static void PairName(uint8 mask, char *out, size_t cap)
{
    char one[GD_NAME];
    out[0] = 0;
    for (int s = 0; s < 6; s++) {
        if (!(mask >> s & 1)) continue;
        GdShamanName(s, one);
        snprintf(out + strlen(out), cap - strlen(out), "%s%s", out[0] ? " + " : "", one);
    }
}

static const char *Looks(uint8 form)
{
    const uint8 look = GdRom(0x58B0Fu + 8u * form);
    return look < 0x16 ? "Same looks" : look < 0x28 ? "New form" : "New body";
}

/* $C3:E40D: a form's first byte says which bonuses are losses; then a share of 256 of the stat for each. The game adds
 * the AP bonus to the record itself, so what the present union gave is taken off first. */
static const struct { const char *name; uint8 at, wide; uint16 cap; } kStat[6] = {
    { "Power", 0x11, 0, 511 }, { "Guts", 0x12, 0, 511 }, { "Speed", 0x13, 1, 511 }, { "Wisdom", 0x2C, 0, 255 },
    { "Luck", 0x2D, 0, 255 }, { "Max AP", 0x0E, 1, 511 },
};
static void ShamanStat(const uint8 *member, int form, int i, int *base, int *up)
{
    const uint32 row = 0x58B08u + 8u * (uint32)form;
    const uint8 *had = g_ram + 0x5540 + 16 * (member[6] & 15) + 10;
    *base = member[kStat[i].at] | (kStat[i].wide ? member[kStat[i].at + 1] << 8 : 0);
    if (i == 5) *base -= had[0] | had[1] << 8;
    *up = *base * GdRom(row + 1 + (uint32)i) >> 8;
    if (GdRom(row) >> (7 - i) & 1) *up = -*up;
}

static void DrawShamans(void)
{
    char name[40], one[GD_NAME];
    const int left = 208;
    int members = 0;
    for (int i = 0; i < 9; i++) members += MemberId(i) >= 0;
    if (V->who >= members) V->who = 0;
    const uint8 *m = Member(V->who);
    const int who = MemberId(V->who), count = Pairs(who);
    const uint8 owned = g_ram[0x5695] & 0x3F;
    Follow(kShamans, count, 15);

    GdWindow(&C, 0, kTop, left, kBottom - kTop, 0);
    memcpy(name, m, 4); name[4] = 0;
    for (int i = 0; i < 4; i++) if ((uint8)name[i] == 0xFF) name[i] = 0;
    if (members > 1) { Text(12, 54, GdInk(GD_WHITE), "<"); Text(left - 20, 54, GdInk(GD_WHITE), ">"); }
    GdText(&C, left / 2 - 8 * (int)strlen(name), 46, name, GdInk(GD_GOLD), 2);
    int now = 0;
    for (int s = 0; s < 6; s++) if ((owned >> s & 1) && g_ram[0x5696 + s] == who && who > 0) now |= 1 << s;
    PairName((uint8)now, name, sizeof name);
    Text(14, 82, GdInk(GD_GREY), "Now: %s", now ? name : "nobody");
    Line(14, 102, left - 28);
    for (int r = 0; r < 15 && V->top[kShamans] + r < count; r++) {
        const int i = V->top[kShamans] + r, y = 110 + r * kRow;
        PairName(s_pair[i].mask, name, sizeof name);
        if (i == V->sel[kShamans]) Cursor(10, y, left - 24);
        Text(14, y, GdInk(s_pair[i].mask == now ? GD_GREEN : GD_WHITE), "%s", name);
        if (!strcmp(Looks(s_pair[i].form), "New form")) Text(left - 28, y, GdInk(GD_GOLD), "*");
    }
    if (!count) Wrap(14, 110, left - 28, GdInk(GD_GREY), who < 1 || who > 7 ? "This one cannot unite with shamans." : "None of your shamans change this one.");
    int have = 0;
    for (int s = 0; s < 6; s++) have += owned >> s & 1;
    Text(14, kBottom - 28, GdInk(GD_GREY), "You have %d of 6", have);

    const int x = left + 14, w = (C.w - left > 340 ? 340 : C.w - left) - 28;
    GdWindow(&C, left, kTop, C.w - left, kBottom - kTop, 0);
    if (!count) return;
    const struct Pair *p = &s_pair[V->sel[kShamans]];
    PairName(p->mask, name, sizeof name);
    GdText(&C, x, 48, name, GdInk(GD_GOLD), 2);
    int y = 86;
    Text(x, y, GdInk(GD_WHITE), "%s", Looks(p->form));
    const uint8 *tried = g_ram + 0x5680 + 3 * (who - 1);
    const char *note = p->mask == now ? "United now" : tried[p->index >> 3] >> (p->index & 7) & 1 ? "Tried before" : "Not tried yet";
    Text(x + w - 8 * (int)strlen(note), y, GdInk(p->mask == now ? GD_GREEN : GD_GREY), "%s", note);
    y += kRow + 5; Line(x, y, w); y += 8;
    int more = 0;
    for (int i = 0; i < 6; i++, y += kRow) {
        int base, up;
        ShamanStat(m, p->form, i, &base, &up);
        if (p->mask == now) {   /* fixed when they united: levels gained since do not count */
            const uint8 *has = g_ram + 0x5540 + 16 * who + 2 * i;
            const int had = (int16)(has[0] | has[1] << 8);
            if (up > had) more = 1;
            up = had;
        }
        if (base + up > kStat[i].cap) up = kStat[i].cap - base;   /* the sum stops there */
        const int off = i == 4 && up && !g_bof2_opt[OPT_SHAMAN_LUCK];
        Text(x, y, GdInk(GD_GREY), "%s", kStat[i].name);
        Text(x + 88, y, GdInk(GD_WHITE), "%3d", base);
        if (off) Text(x + 128, y, GdInk(GD_GREY), "bonus lost (bug)");
        else if (up) {
            const uint32 ink = GdInk(up > 0 ? GD_GREEN : GD_RED);
            Text(x + 128, y, GdInk(GD_GREY), ">");
            Text(x + 152, y, ink, "%3d", base + up);
            Text(x + w - 8 * snprintf(NULL, 0, "%+d", up), y, ink, "%+d", up);
        }
    }
    y += 4; Line(x, y, w); y += 8;
    for (int s = 0; s < 6; s++) {
        const int user = g_ram[0x5696 + s];
        if (!(p->mask >> s & 1) || !user || user == 8 || user == who) continue;
        for (int i = 0; i < 9; i++) {
            if (MemberId(i) != user) continue;
            char other[5];
            memcpy(other, Member(i), 4); other[4] = 0;
            for (int k = 0; k < 4; k++) if ((uint8)other[k] == 0xFF) other[k] = 0;
            GdShamanName(s, one);
            snprintf(name, sizeof name, "%s would leave %s.", one, other);
            Text(x, y, GdInk(GD_WHITE), "%s", name); y += kRow;
        }
    }
    if (more) y = Wrap(x, y, w, GdInk(GD_WHITE), "Unite them again for more: the bonus was set at an earlier level.");
    if (GdRom(0x58B08u + 8u * p->form + 5) && !g_bof2_opt[OPT_SHAMAN_LUCK])
        Wrap(x, kBottom - 14 - 3 * kRow, w, GdInk(GD_GREY), "The game forgets the luck bonus. \"Shamans change luck\" on the Fixes page gives it back.");
}

/* ================================================================================ Township */

static int TownKnown(int i)   /* may the guide name this person */
{
    return g_bof2_opt[OPT_GUIDE_SPOIL] || FgFlag('N', kTown[i].flag) || (TownFounded() && FgEntered(kTown[i].map));
}

static void DrawTown(void)
{
    const int left = 208, rows = 21, count = TOWN_PEOPLE + TOWN_HOUSES;
    char name[GD_NAME];
    GdWindow(&C, 0, kTop, left, kBottom - kTop, 0);
    GdWindow(&C, left, kTop, C.w - left, kBottom - kTop, 0);
    const int x = left + 14, w = (C.w - left > 420 ? 420 : C.w - left) - 28;
    if (!TownFounded() && !g_bof2_opt[OPT_GUIDE_SPOIL]) {
        Text(14, 48, GdInk(GD_GREY), "Nothing here yet");
        Wrap(x, 48, w, GdInk(GD_GREY), "This page fills in later in the story.");
        return;
    }
    Follow(kTownPage, count, rows);
    int row = 0, person = -1, house = 0;
    for (int h = 0, i = 0; h < TOWN_HOUSES; h++) {
        const int tenant = TownTenant(h);
        for (int first = 1; first || (i < TOWN_PEOPLE && kTown[i].house == h); row++) {
            const int y = 44 + (row - V->top[kTownPage]) * kRow, show = row >= V->top[kTownPage] && row < V->top[kTownPage] + rows;
            if (row == V->sel[kTownPage]) { house = h; person = first ? -1 : i; if (show) Cursor(10, y, left - 26); }
            if (first) {
                first = 0;
                if (show) { Text(14, y, GdInk(GD_GOLD), "House %d", h + 1); Text(left - 60, y, GdInk(GD_GREY), "%s", tenant >= 0 ? "taken" : " free"); }
                continue;
            }
            if (show) {
                TownName(i, name);
                Text(30, y, GdInk(tenant == i ? GD_GREEN : (TownKnown(i) && tenant < 0) || row == V->sel[kTownPage] ? GD_WHITE : GD_GREY), "%s", TownKnown(i) ? name : "? ? ?");
            }
            i++;
        }
    }
    ScrollBar(left - 13, 44, rows * kRow, V->top[kTownPage], rows, count);

    const int tenant = TownTenant(house);
    int y = 86;
    if (person < 0) {
        snprintf(name, sizeof name, "House %d", house + 1);
        GdText(&C, x, 48, name, GdInk(GD_GOLD), 2);
        int others = 0;
        for (int i = 0; i < TOWN_PEOPLE; i++) others += kTown[i].house == house;
        if (tenant >= 0) { TownName(tenant, name); Text(x, y, GdInk(GD_WHITE), "%s lives here.", name); y += kRow; }
        else { Text(x, y, GdInk(GD_WHITE), "Free. %d people would like it.", others); y += kRow; }
        Wrap(x, y + 6, w, GdInk(GD_GREY), "A house takes one person, for good. The others stay where they are.");
        return;
    }
    const TownPerson *p = &kTown[person];
    TownName(person, name);
    if (!TownKnown(person)) {
        GdText(&C, x, 48, "? ? ?", GdInk(GD_GREY), 2);
        Wrap(x, y, w, GdInk(GD_GREY), "Someone in a place you have not been to.");
        return;
    }
    GdText(&C, x, 48, name, GdInk(GD_GOLD), 2);
    Text(x, y, tenant == person ? GdInk(GD_GREEN) : GdInk(GD_WHITE), "%s", tenant == person ? "Lives in your town" : tenant >= 0 ? "The house is taken" :
         TownWaiting(person) ? "Can move in" : "Not yet");
    y += kRow + 5; Line(x, y, w); y += 8;
    if (tenant != person) {
        AreaName(p->map, name);
        Text(x, y, GdInk(GD_GREY), "Where"); Text(x + 64, y, GdInk(GD_WHITE), "%s", name); y += kRow;
        if (p->late) y = Wrap(x + 64, y, w - 64, GdInk(GD_GREY), "after the town has grown");
    }
    if (!g_bof2_opt[OPT_GUIDE_SPOIL] && tenant != person) {
        Wrap(x, y + 6, w, GdInk(GD_GREY), "What this person does shows after moving in, or with Spoilers on.");
        return;
    }
    Text(x, y, GdInk(GD_GREY), "Gives");
    y = Wrap(x + 64, y, w - 64, GdInk(GD_WHITE), p->gives) + 4;
    if (p->shops) {
        int col = 0;
        const int cols = w / 144 > 1 ? w / 144 : 1;
        for (int s = 0; s < p->shops; s++) {
            uint8 item[12];
            const int n = GdShop(p->shop + s, item, 12);
            for (int k = 0; k < n && y < kBottom - 20 - 4 * kRow; k++) {
                GdItemName(item[k], name);
                Text(x + col * 144, y, GdInk(GD_WHITE), "%s", name);
                Text(x + col * 144 + 72, y, GdInk(GD_GREY), "%6d", GdItemPrice(item[k]));
                if (++col == cols) { col = 0; y += kRow; }
            }
        }
        if (col) y += kRow;
    }
    if (tenant >= 0) return;
    char line[160] = "";
    for (int i = 0; i < TOWN_PEOPLE; i++) {
        if (kTown[i].house != house || i == person) continue;
        TownName(i, name);
        snprintf(line + strlen(line), sizeof line - strlen(line), "%s%s", line[0] ? ", " : "", TownKnown(i) ? name : "?");
    }
    y += 4; Line(x, y, w); y += 8;
    Text(x, y, GdInk(GD_RED), "Then you cannot have"); y += kRow;
    Wrap(x, y, w, GdInk(GD_WHITE), line);
}

/* ================================================================================ Notes */

static void DrawNotes(void)
{
    char name[GD_NAME];
    const int count = FgNoteCount(), rows = 20;
    Follow(kNotes, count, rows);
    GdWindow(&C, 0, kTop, C.w, kBottom - kTop, 0);
    if (!count) {
        GdText(&C, 20, 48, "No notes yet", GdInk(GD_GREY), 2);
        Wrap(20, 90, C.w - 40, GdInk(GD_WHITE), "Press X on the Map or World page to put a flag where you stand, or under the cross after you move the map. "
             "It stays on the map until you take it away.");
        return;
    }
    for (int r = 0; r < rows && V->top[kNotes] + r < count; r++) {
        const int i = V->top[kNotes] + r, y = 50 + r * kRow, chosen = i == V->sel[kNotes];
        const FgNote *n = FgNoteAt(i);
        if (chosen) Cursor(12, y, C.w - 28);
        NoteIcon(24, y + 13);
        AreaName(n->map, name);
        Text(44, y, GdInk(GD_WHITE), "%s", name);
        Text(150, y, chosen && V->sure ? GdInk(GD_RED) : GdInk(GD_WHITE), "%s", chosen && V->sure ? "Delete? X again: yes" : kFgNoteKinds[n->kind]);
        if (chosen && !V->sure) { Text(136, y, GdInk(GD_GOLD), "<"); Text(150 + 8 * (int)strlen(kFgNoteKinds[n->kind]) + 4, y, GdInk(GD_GOLD), ">"); }
    }
    ScrollBar(C.w - 13, 50, rows * kRow, V->top[kNotes], rows, count);
}

/* ================================================================================ the whole panel */

static const char *Hint(void)
{
    if (V == &s_win) return "Tab: page   Arrows: move   Y: zoom   Home: follow";
    switch (V->page) {
    case kMap: case kWorld:
        return V->list ? "Up Down: choose   Y: zoom   A or B: back to the map"
                       : V->page == kMap ? "Pad: look   A: places   Y: zoom   X: note   B: close" : "Pad: look   A: places   Y: zoom   X: note   B: close";
    case kMonsters: return "Up Down: choose   Left Right: a page   B: close";
    case kShamans: return "Up Down: shamans   Left Right: who   B: close";
    case kTownPage: return "Up Down: choose   Left Right: a page   B: close";
    default: return FgNoteCount() ? "A: show   Left Right: what   X: delete   B: close" : "B: close";
    }
}

static void Draw(void)
{
    s_ms = SDL_GetTicks();
    for (int i = 0; i < C.w * C.h; i++) C.px[i] = 0xF00A0612u;
    GdWindow(&C, 0, 0, C.w, 36, 0);
    int width = 0;
    for (int i = 0; i < kPages; i++) width += 8 * (int)strlen(kTab[i]);
    const int gap = (C.w - 72 - width) / kPages;
    if (V != &s_win) { Text(12, 10, GdInk(GD_GREY), "L"); Text(C.w - 20, 10, GdInk(GD_GREY), "R"); }
    for (int i = 0, x = 36 + gap / 2; i < kPages; i++) {
        const int w = 8 * (int)strlen(kTab[i]);
        s_tab_x[i] = x - gap / 2; s_tab_w[i] = w + gap;
        if (i == V->page) GdBlend(&C, x - 6, 8, w + 12, 20, 0x60FFFFFFu);
        Text(x, 10, GdInk(i == V->page ? GD_GOLD : GD_WHITE), "%s", kTab[i]);
        x += w + gap;
    }
    switch (V->page) {
    case kMap: DrawMapPage(0); break;
    case kWorld: DrawMapPage(1); break;
    case kMonsters: DrawMonsters(); break;
    case kShamans: DrawShamans(); break;
    case kTownPage: DrawTown(); break;
    default: DrawNotes(); break;
    }
    GdWindow(&C, 0, kBottom, C.w, kH - kBottom, 0);
    const char *hint = Hint();
    Text((C.w - 8 * (int)strlen(hint)) / 2, kBottom + 8, GdInk(GD_WHITE), "%s", hint);
}

static void Page(int d)
{
    V->page = (V->page + kPages + d) % kPages;
    V->pan_x = V->pan_y = V->list = V->sure = 0;
}

static void ShowHere(View *v)
{
    int map, x, y;
    v->area = FgLastArea();
    if (FgHere(&map, &x, &y)) { v->page = map ? kMap : kWorld; if (map) v->area = map; }
    v->pan_x = v->pan_y = v->list = v->sure = 0;
}

static void Move(int dx, int dy)
{
    int *sel = &V->sel[V->page];
    switch (V->page) {
    case kMap: case kWorld:
        if (V->list) { *sel += dy + dx * 10; V->pan_x = V->pan_y = 0; if (*sel < 0) *sel = 0; }
        else { const int step = V->page == kWorld ? 8 : 3; V->pan_x += dx * step; V->pan_y += dy * step; }
        break;
    case kShamans: {
        if (dx) {
            int members = 0;
            for (int i = 0; i < 9; i++) members += MemberId(i) >= 0;
            if (members) V->who = (V->who + dx + members) % members;
            *sel = 0;
        } else *sel += dy;
        break;
    }
    case kNotes: {
        FgNote *n = FgNoteAt(*sel);
        V->sure = 0;
        if (dx && n) n->kind = (uint8)((n->kind + dx + FG_NOTE_KINDS) % FG_NOTE_KINDS);
        *sel += dy;
        break;
    }
    default: *sel += dy + dx * 20; break;
    }
    if (*sel < 0) *sel = 0;
}

static void Zoom(int d)   /* 0: the next one round */
{
    if (V->page > kWorld) return;
    int *z = &V->zoom[V->page];
    *z = d ? *z - d : (*z + 1) % 3;
    if (*z < 0) *z = 0;
    if (*z > 2) *z = 2;
}

static void Confirm(void)
{
    if (V->page <= kWorld) { V->list = !V->list; V->pan_x = V->pan_y = 0; return; }
    const FgNote *n = V->page == kNotes ? FgNoteAt(V->sel[kNotes]) : NULL;
    if (!n) return;
    int x, y;
    V->page = n->map ? kMap : kWorld;
    if (n->map) V->area = n->map;
    V->list = V->sure = 0;
    Centre(n->map, &x, &y);
    V->pan_x = n->x - x; V->pan_y = n->y - y;
}

static void Mark(void)   /* X: a note here, or away with the chosen one */
{
    if (V->page == kNotes) {
        if (!FgNoteCount()) return;
        if (V->sure) FgNoteRemove(V->sel[kNotes]);
        V->sure = !V->sure && FgNoteCount();
        return;
    }
    if (V->page > kWorld) return;
    const int map = V->page == kWorld ? 0 : V->area;
    for (int i = 0; i < FgNoteCount(); i++) {   /* on a flag already there: take it away */
        const FgNote *n = FgNoteAt(i);
        if (n->map == map && abs(n->x - s_box.cx) < 2 && abs(n->y - s_box.cy) < 2) { FgNoteRemove(i); return; }
    }
    if (FgNoteAdd(map, s_box.cx, s_box.cy, 0)) return;
}

/* ---- panel callbacks */

static int s_request;
void FgUiOpen(void) { if (s_id >= 0) { s_request = 1; } }

static int Requested(void)
{
    if (!s_request) return 0;
    s_request = 0;
    s_open = 1;
    s_prev_pad = ~0u;   /* what opened it is not a press on it */
    s_drag = 0;
    ShowHere(&s_view);
    if (!FgMet(s_view.sel[kMonsters] < Enemies() ? s_enemies[s_view.sel[kMonsters]] : 0))
        for (int i = Enemies() - 1; i >= 0; i--) if (FgMet(s_enemies[i])) s_view.sel[kMonsters] = i;
    return 1;
}
static int IsOpen(void) { return s_open; }
int FgUiIsOpen(void) { return s_open; }
static void Close(void) { s_open = 0; s_request = 0; }

static int Image(const uint32_t **px, int *w, int *h)
{
    Bof2PlaytestPanelPump("field guide");
    V = &s_view;
    C = (GdCanvas){ s_px, s_width, kH };
    Draw();
    *px = s_px; *w = C.w; *h = kH;
    return 1;
}

static void Pad(uint32_t pad, uint32_t ms)
{
    const uint32 dirs = SNES_PAD_UP | SNES_PAD_DOWN | SNES_PAD_LEFT | SNES_PAD_RIGHT;
    if (s_prev_pad == ~0u) { s_prev_pad = pad; return; }
    const uint32 press = pad & ~s_prev_pad;
    uint32 act = press;
    if (press & dirs) s_repeat = ms + SNES_OVL_REPEAT_DELAY;
    else if ((pad & dirs) && (int32_t)(ms - s_repeat) >= 0) {
        act |= pad & dirs;
        s_repeat = ms + (s_view.page <= kWorld && !s_view.list ? 40u : SNES_OVL_REPEAT_RATE);
    }
    s_prev_pad = pad;
    V = &s_view;
    if (act & SNES_PAD_B) {
        if (V->sure) V->sure = 0;
        else if (V->list) V->list = 0;
        else s_open = 0;
        return;
    }
    if (act & (SNES_PAD_START | SNES_PAD_SELECT)) { s_open = 0; return; }
    if (act & SNES_PAD_L) Page(-1);
    if (act & SNES_PAD_R) Page(1);
    if (act & SNES_PAD_A) Confirm();
    if (act & SNES_PAD_Y) Zoom(0);
    if (act & SNES_PAD_X) Mark();
    const int dx = !!(act & SNES_PAD_RIGHT) - !!(act & SNES_PAD_LEFT), dy = !!(act & SNES_PAD_DOWN) - !!(act & SNES_PAD_UP);
    if (dx || dy) Move(dx, dy);
}

static void Key(int key, int repeat)
{
    const int own = g_bof2_opt[OPT_GUIDE_KEY];
    if (repeat) return;
    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE || (own < 5 && key == kBof2GuideKeys[own][0] + 32)) s_open = 0;
    else if (key == SDLK_TAB) { V = &s_view; Page(1); }
}

static void Mouse(const SnesOverlayMouse *m)
{
    V = &s_view;
    if (!m->inside) { s_drag = 0; return; }
    const int in_map = V->page <= kWorld && m->x >= s_box.x && m->x < s_box.x + s_box.w && m->y >= s_box.y && m->y < s_box.y + s_box.h;
    if (m->event == kSnesOverlayMouse_Down && m->button == 3) { s_open = 0; return; }
    if (m->event == kSnesOverlayMouse_Down && m->button == 1) {
        if (m->y < kTop) {
            for (int p = 0; p < kPages; p++) if (m->x >= s_tab_x[p] && m->x < s_tab_x[p] + s_tab_w[p]) Page(p - V->page);
            return;
        }
        if (in_map) { s_drag = 1; s_drag_x = m->x; s_drag_y = m->y; return; }
        static const int kFirst[kPages] = { 212, 146, 60, 110, 44, 50 };
        const int list = V->page <= kWorld ? m->x >= C.w - kSide : V->page == kNotes || m->x < 208, row = (m->y - kFirst[V->page]) / kRow;
        if (list && m->y >= kFirst[V->page]) { if (V->page <= kWorld) V->list = 1; V->sel[V->page] = V->top[V->page] + row; V->sure = 0; }
    } else if (m->event == kSnesOverlayMouse_Up) s_drag = 0;
    else if (m->event == kSnesOverlayMouse_Move && s_drag && (m->buttons & 1)) {
        const int dx = (s_drag_x - m->x) / s_box.size, dy = (s_drag_y - m->y) / s_box.size;
        V->pan_x += dx; V->pan_y += dy;
        s_drag_x -= dx * s_box.size; s_drag_y -= dy * s_box.size;
    } else if (m->event == kSnesOverlayMouse_Wheel && m->wheel_y) {
        if (in_map) Zoom(m->wheel_y > 0 ? 1 : -1);
        else if (V->page > kWorld || V->list) Move(0, m->wheel_y > 0 ? -3 : 3);
    }
}

void FgUiRegister(void)
{
    s_id = snes_overlay_panel_register(&(SnesOverlayPanel){ .name = "field guide", .open_requested = Requested, .is_open = IsOpen,
        .close = Close, .poll_nav = Pad, .handle_key = Key, .handle_mouse = Mouse, .image = Image, .after_shader = 1 });
    if (s_id < 0) fprintf(stderr, "[guide] the panel could not be registered\n");
}

/* ================================================================================ the map window */

static int s_win_dirty = 1, s_win_follow = 1;

static void WindowEvent(unsigned index, const union SDL_Event *ev)
{
    (void)index;
    if (ev->type != SDL_KEYDOWN) return;
    View *const before = V;
    V = &s_win;
    s_win_dirty = 1;
    switch ((int)SNESRECOMP_SDL_EVENT_KEY(*ev)) {
    case SDLK_TAB: Page(1); s_win_follow = 0; break;
    case 'z': case 'y': Zoom(0); break;
    case SDLK_LEFT: Move(-1, 0); break;
    case SDLK_RIGHT: Move(1, 0); break;
    case SDLK_UP: Move(0, -1); break;
    case SDLK_DOWN: Move(0, 1); break;
    case SDLK_HOME: s_win_follow = 1; break;
    default: break;
    }
    V = before;
}

int Bof2GuideSecondaryView(const uint8_t *field, int width, int height, unsigned index, int dw, int dh, SnesSecondaryView *out)
{
    static int age;
    (void)field; (void)width; (void)height;
    if (index || !g_bof2_opt[OPT_GUIDE] || !g_bof2_opt[OPT_GUIDE_WINDOW]) return 0;
    out->title = "Breath of Fire II - Field Guide";
    out->initial_width = 512; out->initial_height = kH;
    out->flags = kSnesSecondaryView_NoArrange | kSnesSecondaryView_PresentFrozen;
    out->handle_event = WindowEvent;
    if (dw <= 0 || dh <= 0) return 1;
    if (s_win_dirty || ++age >= 10) {   /* the record grows as the player walks */
        const GdCanvas before = C;
        int map, x, y;
        if (FgHere(&map, &x, &y)) {   /* a new place: show it, unless the player turned to another page */
            if (map && s_win.page == kMap && !s_win.list) s_win.area = map;
            if (s_win_follow && s_win.page <= kWorld) s_win.page = map ? kMap : kWorld;
        }
        V = &s_win;
        C = (GdCanvas){ s_win_px, 512, kH };
        Draw();
        for (int i = 0; i < 512 * kH; i++) s_win_px[i] |= 0xFF000000u;
        V = &s_view;
        C = before;
        age = s_win_dirty = 0;
    }
    out->view.surface.pixels = s_win_px;
    out->view.surface.pitch = 512 * 4;
    out->view.surface.width = 512; out->view.surface.height = kH;
    out->view.source = (SnesViewRect){ 0, 0, 512, kH };
    int scale = dw / 512 < dh / kH ? dw / 512 : dh / kH, w = 512 * scale, h = kH * scale;
    if (!scale) { w = dw; h = dw * kH / 512; if (h > dh) { h = dh; w = dh * 512 / kH; } }
    out->view.destination = (SnesViewRect){ (dw - w) / 2, (dh - h) / 2, w, h };
    return 1;
}

#if BOF2_TEST_TOOLS
/* What the page says the present union of party record i gives, for comparing with the game's own sum. */
void FgUiShaman(int i, char *out, size_t cap)
{
    int now = 0;
    const int who = MemberId(i), n = Pairs(who);
    for (int s = 0; s < 6; s++) if (g_ram[0x5696 + s] == who && who > 0) now |= 1 << s;
    snprintf(out, cap, "%d", who);
    for (int k = 0; k < n; k++)
        for (int stat = 0; s_pair[k].mask == now && stat < 6; stat++) {
            int base, up;
            ShamanStat(Member(i), s_pair[k].form, stat, &base, &up);
            snprintf(out + strlen(out), cap - strlen(out), " %d", up);
        }
}

/* "WIDTH BUTTONS PATH": opens the panel on paper, presses the buttons (u d l r L R A B X Y, . for nothing) and writes
 * its picture as a PPM; width 0 writes the map window. The host's own loop is tested with SNESRECOMP_PANEL_SCRIPT. */
void FgUiTest(const char *args)
{
    static const char kKeys[] = "BY..udlrAXLR";
    char keys[256], path[600];
    int width;
    const int before = s_width;
    if (sscanf(args, "%d %255s %599[^\n]", &width, keys, path) != 3) return;
    if (!width) {   /* the map window's picture instead */
        SnesSecondaryView v = { 0 };
        FILE *f = NULL;
        s_win_dirty = 1;
        if (Bof2GuideSecondaryView(NULL, 0, 0, 0, 512, kH, &v) && v.view.surface.pixels && (f = fopen(path, "wb")) != NULL) {
            fprintf(f, "P6\n512 %d\n255\n", kH);
            for (int i = 0; i < 512 * kH; i++) { fputc(s_win_px[i] >> 16 & 255, f); fputc(s_win_px[i] >> 8 & 255, f); fputc(s_win_px[i] & 255, f); }
            fclose(f);
        }
        return;
    }
    s_width = width;
    s_request = 1;
    Requested();
    const uint32_t *px;
    int w, h;
    uint32 ms = 0;
    Pad(0, 0);
    Image(&px, &w, &h);
    for (const char *k = keys; *k; k++) {
        const char *at = *k == '.' ? NULL : strchr(kKeys, *k);
        if (!at) continue;
        Pad(1u << (at - kKeys), ms += 16);
        Pad(0, ms += 16);
        Image(&px, &w, &h);
    }
    FILE *f = fopen(path, "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", w, h);
        for (int i = 0; i < w * h; i++) { fputc(px[i] >> 16 & 255, f); fputc(px[i] >> 8 & 255, f); fputc(px[i] & 255, f); }
        fclose(f);
    }
    Close();
    s_width = before;
}
#endif
