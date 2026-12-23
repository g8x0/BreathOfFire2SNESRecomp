/* Widescreen for the field, the world map and battles.
 *
 * The PPU draws lines wider than 256 columns; what the side areas show comes from the game's own map data.
 * docs/WIDESCREEN.md has the map format, what is widened, what is not, and why. In short:
 *
 *   map      256x256 blocks of 16x16 metatiles, 16x16 blocks to a map, coordinates modulo 4096 px. Entry() reads
 *            it the way the game's column builder ($C1:0B26 ff.) does; it was compared with VRAM on 315 maps.
 *   proof    snes/ws_guard.h compares every visible cell with VRAM on every drawn frame. A picture that is not
 *            the map (menus, story pictures, loading) is refused and stays 256 wide.
 *   rooms    many maps hold several rooms with dark empty cells between. The sides show only what is connected
 *            to the native picture (snes/ws_region.h); the rest is drawn as the empty cell.
 *   objects  the game forgets people more than 64 px off the 256-px screen ($C0:6200). While sides show, a
 *            mod_hook makes the same test with a wider window.
 *   battles  the ground is a finished 256-px picture with nothing past its edges. BATTLE SIDES continues it with
 *            its own tiles (snes/ws_picture_extend.h), blurs it, or leaves it black.
 *
 * Off (the default) runs none of this: no hook is armed, nothing is drawn wider. Nothing here writes game memory;
 * the wider object window is the one thing that changes what the game does, and only while sides show. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bof2_lang.h"
#include "bof2_options.h"
#include "bof2_widescreen.h"
#include "bof2_picture.h"
#include "bof2_panel.h"

#include "beam_frame_driver.h"
#include "blur_borders.h"
#include "common_rtl.h"
#include "config.h"
#include "host_main.h"
#include "snes/cart.h"
#include "snes/ppu.h"
#include "snes/snes.h"
#include "snes/ws_guard.h"
#include "snes/ws_picture_extend.h"
#include "bof2_battle_sides.h"
#include "snes/ws_region.h"
#include "snes/ws_shadow.h"
#include "snes_settings_menu.h"
#include "widescreen_mod.h"

extern Snes *g_snes;

enum {
    kMapPx = 4096,           /* a map is 4096x4096 px and its coordinates wrap there */
    kMapMask = kMapPx - 1,
    kBias = 0x20000,         /* added to world coordinates so they stay positive: a multiple of kMapPx */
    kObserveLine = 1,        /* the game's picture starts at the first line */
    kVoidMax = 24,           /* red + green + blue (0-31 each): darker than this is "nothing here" */
    kShake = 100,            /* px from one picture to the next; an earthquake on the world map swings it 40 to each side */
    kEvery = 1000,
    kUnlike = 200,           /* of the picture's 868 whole cells: this many wrong ones are not the map at that place */
    kCullPc = 0xC06202,      /* object window test */
    kPiecePc = 0xC05A47,     /* sprite piece about to be written, full X in A; and its twin for streamed sprites */
    kPiecePc2 = 0xC05B91,
};

static uint16_t W(uint32_t a) { return (uint16_t)(g_ram[a] | g_ram[a + 1] << 8); }
static uint32_t L(uint32_t a) { return W(a) | (uint32_t)g_ram[a + 2] << 16; }

/* ---- settings ----------------------------------------------------------------------------------------------- */

/* config.ini [Widescreen]: Enabled, Shape and BattleSides. Not [Graphics] Widescreen, because the host writes that as
 * 1 into every new config.ini, and here widescreen is off until the player asks for it. */
enum { kSet_Enabled, kSet_Shape, kSet_Sides, kSetCount };
enum { kSides_Art, kSides_Blur, kSides_Black, kSidesCount };
static const char *const kOnOff[2] = {"0", "1"};
static const char *const kShapes[4] = {"fit", "16:9", "21:9", "32:9"};   /* order of SnesWidescreenAspect */
static const char *const kSideNames[kSidesCount] = {"art", "blur", "black"};
static const char *const kSideChoices[kSidesCount] = {"ART", "BLUR", "BLACK"};
static const struct { const char *key, *const *words; int count; } kSet[kSetCount] = {
    {"Enabled", kOnOff, 2}, {"Shape", kShapes, 4}, {"BattleSides", kSideNames, kSidesCount},
};
static int s_set[kSetCount] = {0, SNES_WIDESCREEN_FIT, kSides_Art};

/* Held at the original picture in a translation it is not proven in (src/bof2_lang.c). The setting is kept. */
static int On(void) { return s_set[kSet_Enabled] && Bof2LangOptionWorks("Widescreen"); }

static int Parse(void *data, const char *value)
{
    const int k = (int)((int *)data - s_set);
    for (int i = 0; i < kSet[k].count; i++)
        if (!strcmp(kSet[k].words[i], value)) { s_set[k] = i; return 1; }
    return 0;
}

static int Format(const void *data, char *out, size_t cap)
{
    const int k = (int)((const int *)data - s_set);
    return snprintf(out, cap, "%s", kSet[k].words[s_set[k]]) < (int)cap;
}

static int Save(int k)
{
    return snesrecomp_desktop_config_set("Widescreen", kSet[k].key, kSet[k].words[s_set[k]]) > 0;
}

int Bof2WideBindings(SnesConfigBinding *out)
{
    for (int i = 0; i < kSetCount; i++)
        out[i] = (SnesConfigBinding){.section = "Widescreen", .key = kSet[i].key, .type = SNES_CONFIG_INT,
                                     .data = &s_set[i], .parse = Parse, .format = Format};
    return kSetCount;
}

void Bof2WideAfterConfig(void)
{
    /* For tests; never saved. BOF2_WS=0, 1 or a shape; BOF2_WS_BATTLE=art, blur or black. */
    const char *e = getenv("BOF2_WS");
    if (e && *e && !Parse(&s_set[kSet_Enabled], e) && Parse(&s_set[kSet_Shape], e)) s_set[kSet_Enabled] = 1;
    e = getenv("BOF2_WS_BATTLE");
    if (e && *e) Parse(&s_set[kSet_Sides], e);
    g_config.widescreen = s_set[kSet_Enabled] != 0;
}

static void ModGet(void *context, SnesWidescreenSettings *out)
{
    (void)context;
    out->enabled = On();
    out->aspect = s_set[kSet_Shape];
    out->hud_anchored = 0;
}

static int ModApply(void *context, const SnesWidescreenSettings *settings)
{
    (void)context;
    if (!Bof2LangOptionWorks("Widescreen")) return 0;   /* ModError says why */
    s_set[kSet_Enabled] = settings->enabled != 0;
    if (settings->aspect >= 0 && settings->aspect < 4) s_set[kSet_Shape] = settings->aspect;
    g_config.widescreen = s_set[kSet_Enabled] != 0;
    return 1;
}

static int ModSave(void *context)
{
    (void)context;
    return Save(kSet_Enabled) & Save(kSet_Shape);
}

static const char *ModError(void *context)
{
    (void)context;
    return Bof2LangOptionWorks("Widescreen") ? "The widescreen setting could not be saved"
                                             : "Widescreen does not work in this language";
}

const struct SnesWidescreenMod *Bof2WideMod(void)
{
    static const SnesWidescreenMod mod = {
        .package_id = "bof2", .feature_id = "widescreen",
        .get = ModGet, .apply = ModApply, .save = ModSave, .last_error = ModError,
    };
    return &mod;
}

static int SidesGet(void *ud) { (void)ud; return s_set[kSet_Sides]; }
static void SidesSet(void *ud, int value)
{
    (void)ud;
    if (value < 0 || value >= kSidesCount) return;
    s_set[kSet_Sides] = value;
    Save(kSet_Sides);
}

void Bof2WideOnMachineReady(void)
{
    SnesSettingItem it;
    memset(&it, 0, sizeof it);
    it.kind = kSnesSetting_Header;
    it.label = "BATTLES";
    snes_settings_menu_add(&it);
    it.kind = kSnesSetting_Choice;
    it.label = "BATTLE SIDES";
    it.choices = kSideChoices;
    it.count = kSidesCount;
    it.get = SidesGet;
    it.set = SidesSet;
    it.help = "For widescreen. Art carries the ground on with its own tiles, Blur is a soft copy, Black is empty.";
    snes_settings_menu_add(&it);
}

void Bof2WidePrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h)
{
    static const double kRatio[4] = {0, 16.0 / 9.0, 21.0 / 9.0, 32.0 / 9.0};
    *frame_h = 224;
    *frame_w = 256;
    if (!On()) return;
    double ratio = kRatio[s_set[kSet_Shape]];
    if (s_set[kSet_Shape] == SNES_WIDESCREEN_FIT)
        ratio = drawable_w > 0 && drawable_h > 0 ? (double)drawable_w / drawable_h : 4.0 / 3.0;
    if (ratio > 32.0 / 9.0) ratio = 32.0 / 9.0;
    if (ratio < 4.0 / 3.0) ratio = 4.0 / 3.0;
    *frame_w = SnesDisplayAspect_ComputeAdaptiveFrame(256, 224, kPpuMaxFrameWidth, ratio,
                                                      SnesDisplayAspect_Clamp(g_config.display_aspect)).width;
}

/* ---- the map ------------------------------------------------------------------------------------------------ */

/* This drawn frame's map: what the game's pointers name, looked up once. */
typedef struct {
    const uint8_t *meta_lo, *entries;   /* ROM: metatile low bytes [$80], tilemap words [$83] */
    uint32_t meta_len, entry_len;
    uint8_t flags;                      /* $0D20 */
    uint8_t fill[2];                    /* each layer's block for everywhere the map lists nothing: its commonest */
    uint8_t world;                      /* the world map: wraps, no rooms */
} Map;
static Map s_map;

static const uint8_t *Rom(uint32_t a, uint32_t *len)
{
    const uint32_t size = g_snes->cart->romSize, at = a & 0x3FFFFF;
    if (a < 0xC00000 || at >= size) return NULL;
    *len = size - at;
    return g_snes->cart->rom + at;
}

/* The map in the picture. While a story scene changes maps, 0C99 still names the old one; what is loaded is right then
 * too, but holds other numbers for menus, battles and names. */
static unsigned MapId(void) { return W(0x0D96) < 0x200 ? W(0x0D96) : W(0x0C99); }

static int MapOpen(void)
{
    s_map.flags = g_ram[0x0D20];
    for (int layer = 0; layer < 2; layer++) {
        uint16_t count[256] = {0};
        for (unsigned i = 0; i < 256; i++) count[g_ram[0xE000 + (layer << 8) + i]]++;
        s_map.fill[layer] = 0;
        for (unsigned i = 1; i < 256; i++) if (count[i] > count[s_map.fill[layer]]) s_map.fill[layer] = (uint8_t)i;
    }
    s_map.world = MapId() == 0;
    s_map.meta_lo = Rom(L(0x80), &s_map.meta_len);
    s_map.entries = Rom(L(0x83) & 0xFFFFF8u, &s_map.entry_len);   /* the builders bump it by 2 and 4 while they run */
    return s_map.meta_lo && s_map.entries;
}

/* Metatile at metatile column mx, row my (0-255) inside block b. */
static unsigned MetaIn(unsigned b, unsigned mx, unsigned my)
{
    const unsigned q = W(0x8000 + ((b * 64 + ((mx & 14) >> 1) + ((my & 14) << 2)) * 2 & 0x3FFE));
    const unsigned i = (q * 4 + (mx & 1) + ((my & 1) << 1)) & 0x3FFF;
    return (i < s_map.meta_len ? s_map.meta_lo[i] : 0) | (unsigned)g_ram[0xC000 + i] << 8;
}

static unsigned Block(int layer, unsigned mx, unsigned my)
{
    return g_ram[0xE000 + (layer << 8) + (my & 0xF0) + ((mx & 0xFF) >> 4)];
}

static uint16_t Word(unsigned meta, unsigned tx, unsigned ty)
{
    const uint32_t a = meta * 8u + (tx & 1) * 2 + (ty & 1) * 4;
    return a + 1 < s_map.entry_len ? (uint16_t)(s_map.entries[a] | s_map.entries[a + 1] << 8) : 0;
}

/* Tilemap entry at 8-px cell tx, ty (0-511) of the map. */
static uint16_t Entry(int layer, unsigned tx, unsigned ty)
{
    const unsigned mx = tx >> 1 & 0xFF, my = ty >> 1 & 0xFF;
    return Word(MetaIn(Block(layer, mx, my), mx, my), tx, ty);
}

/* Doors, grass, bridges: eight slots at $7E:1300 of small pictures laid over the map. The game draws them again
 * each time their cells are streamed in ($C1:5DFA), so past the screen edge they are only here. */
static int Patch(int layer, unsigned tx, unsigned ty, uint16_t *entry)
{
    int found = 0;
    for (unsigned s = 0x1300; s < 0x1400; s += 0x20) {
        if (!g_ram[s] || !(g_ram[s + 4] & 0x80) || (g_ram[s + 0x0D] != 0) != layer) continue;
        uint32_t len;
        const uint8_t *p = Rom(L(s + 0x0A), &len);
        const unsigned at = W(s + 3) & 0x7FFF;
        if (!p || at + 1 >= len) continue;
        const unsigned o = p[at] | p[at + 1] << 8;
        if (o + 1 >= len) continue;
        const unsigned w = p[o], h = p[o + 1];
        const unsigned dx = (tx - W(s + 5) - (W(0x0E57 + 4 * layer) >> 3)) & 511;
        const unsigned dy = (ty - W(s + 8) - (W(0x0E59 + 4 * layer) >> 3)) & 511;
        const unsigned e = o + 2 + (dy * w + dx) * 2;
        if (dx >= w || dy >= h || e + 1 >= len) continue;
        *entry = (uint16_t)(p[e] | p[e + 1] << 8);
        found = 1;
    }
    return found;
}

/* ---- rooms -------------------------------------------------------------------------------------------------- */

static struct {
    WsRegion *region;
    uint64_t key;
    int have;                    /* the map has empty cells between rooms */
    int dark;                    /* last picture was black: the next one is worked out afresh */
    uint32_t scene;
    unsigned void_mx, void_my;   /* an empty cell of the map */
    uint8_t filled[256 * 256 / 8];
} s_rooms;

/* The one colour a tile is made of, or -1. Transparent tiles give -2. */
static int Flat(const Ppu *ppu, int layer, uint16_t e)
{
    const unsigned base = PPU_bgTileAdr(ppu, layer) + (e & 0x3FF) * 16;
    unsigned c = 0;
    for (int plane = 0; plane < 4; plane++) {
        const unsigned shift = (plane & 1) * 8, all = ppu->vram[(base + (plane & 2) * 4) & 0x7FFF] >> shift & 0xFF;
        if (all != 0 && all != 0xFF) return -1;
        for (int y = 1; y < 8; y++)
            if ((ppu->vram[(base + (plane & 2) * 4 + y) & 0x7FFF] >> shift & 0xFF) != all) return -1;
        c |= (all & 1) << plane;
    }
    return c ? (int)(ppu->cgram[((e >> 10 & 7) * 16 + c) & 0xFF] & 0x7FFF) : -2;
}

/* The one colour a metatile cell shows, BG2 seen through BG1 where both move together; -1 for a picture. */
static int CellColour(const Ppu *ppu, const int16_t *colour, unsigned mx, unsigned my)
{
    int c = -1;
    for (int k = 0; k < 4; k++) {
        const unsigned tx = mx * 2 + (k & 1), ty = my * 2 + (k >> 1);
        uint16_t e = Entry(0, tx, ty);
        int v = colour[(e & 0x1FFF)];
        if (v == -2 && (s_map.flags & 6) == 2 && g_ram[0x0D22] == g_ram[0x0D24]) {
            e = Entry(1, tx, ty);
            v = colour[0x2000 + (e & 0x1FFF)];
        }
        if (v == -2) v = (s_map.flags & 2) && ((s_map.flags & 4) || g_ram[0x0D22] != g_ram[0x0D24]) ? -1 : ppu->cgram[0] & 0x7FFF;
        if (v < 0 || (k && v != c)) return -1;
        c = v;
    }
    return c;
}

static int Dark(int c) { return c >= 0 && (c & 31) + (c >> 5 & 31) + (c >> 10 & 31) <= kVoidMax; }

static uint64_t Mix(uint64_t h, uint32_t a, unsigned n)
{
    for (unsigned i = 0; i < n; i += 8) {
        uint64_t v;
        memcpy(&v, g_ram + a + i, 8);
        h = (h ^ v) * 0x9E3779B97F4A7C15u;
        h ^= h >> 29;
    }
    return h;
}

static bool Filled(void *context, int x, int y)
{
    (void)context;
    const unsigned i = (unsigned)y << 8 | (unsigned)x;
    return s_rooms.filled[i >> 3] >> (i & 7) & 1;
}

static void RoomsUpdate(const Ppu *ppu, const int cam[2])
{
    uint64_t key = Mix(W(0x0D96) * 0x10001u + s_map.flags, 0x8000, 0x6200);   /* blocks, metatiles, both grids */
    if (key != s_rooms.key || s_rooms.dark) {
        s_rooms.key = key;
        s_rooms.dark = 0;
        s_rooms.scene++;
        s_rooms.have = 0;
        static int16_t colour[0x4000];
        for (int i = 0; i < 0x4000; i++) colour[i] = (int16_t)Flat(ppu, i >> 13, (uint16_t)(i & 0x1FFF));
        if (!s_map.world) {
            /* The fill block's commonest colour. A picture there (grass, sky, forest) means the map is open country. */
            unsigned at = 0;
            while (g_ram[0xE000 + at] != s_map.fill[0]) at++;
            const unsigned fx = (at & 15) * 16, fy = at & 0xF0;
            int best = -1, count = 0;
            for (unsigned i = 0; i < 256; i++) {
                const int c = CellColour(ppu, colour, fx + (i & 15), fy + (i >> 4));
                if (c < 0) continue;
                if (c == best) { count++; continue; }
                if (count) { count--; continue; }
                best = c; count = 1;
                s_rooms.void_mx = fx + (i & 15); s_rooms.void_my = fy + (i >> 4);
            }
            if (Dark(best)) {
                int n = 0;
                for (unsigned i = 0; i < 256; i++)
                    n += CellColour(ppu, colour, fx + (i & 15), fy + (i >> 4)) == best;
                s_rooms.have = n >= 128 && MapId() != 0x01D;   /* a castle and a tower with a gap in the bridge: one place */
            }
            if (s_rooms.have) {
                memset(s_rooms.filled, 0, sizeof s_rooms.filled);
                for (unsigned i = 0; i < 65536; i++)
                    if (CellColour(ppu, colour, i & 0xFF, i >> 8) != best)
                        s_rooms.filled[i >> 3] |= (uint8_t)(1u << (i & 7));
            }
        }
    }
    if (!s_rooms.have) return;
    if (!s_rooms.region) s_rooms.region = WsRegionCreate(256, 256);
    if (!s_rooms.region) { s_rooms.have = 0; return; }
    WsRegionUpdate(s_rooms.region, s_rooms.scene, cam[0] >> 4, cam[1] >> 4, (cam[0] + 255) >> 4, (cam[1] + 223) >> 4,
                   Filled, NULL);
}

/* ---- the margin source -------------------------------------------------------------------------------------- */

static int s_cam[2][2];   /* each layer's screen left and top on the map, this drawn frame */

static int Parallax(int layer) { return layer == 1 && g_ram[0x0D22] != g_ram[0x0D24]; }

/* A small BG2 tilemap that holds one room and much empty floor around it, not a pattern: it would show a second room. */
static uint16_t s_empty_entry;

/* In a sliding room the end that moves is on BG2, beside a window that hides it elsewhere. Where it reaches the console's
 * left or right edge it goes on to its own end: the columns up to the next empty one. */
static int s_room_end[2];

static WsShadowSource EmptyProvide(void *context, uint32_t tx, uint32_t ty, uint16_t *entry)
{
    const Ppu *ppu = context;
    const int x = (int)tx - (kBias >> 3);
    *entry = x > s_room_end[0] && x < s_room_end[1] ? ppu->vram[(PPU_bgTilemapAdr(ppu, 1) + (ty & 31) * 32 + (tx & 31)) & 0x7FFF]
                                                    : s_empty_entry;
    return kWsShadowMarginOverride;
}

static void RoomEnds(const Ppu *ppu)
{
    const unsigned base = PPU_bgTilemapAdr(ppu, 1);
    const int first = ppu->hScroll[1] >> 3, last = (ppu->hScroll[1] + 255) >> 3;
    const int masked = (ppu->screenWindowed[0] & 2) && (ppu->windowsel >> 4 & 15) == 2 && ppu->window1left <= ppu->window1right;
    s_room_end[0] = first; s_room_end[1] = last + 1;
    for (int right = 0; masked && right < 2; right++) {
        if (right ? ppu->window1right >= 255 : ppu->window1left == 0) continue;
        for (int n = 0; n < 32; n++) {
            const int x = right ? last + n : first - n;
            int empty = 1;
            for (int y = 0; y < 32 && empty; y++) empty = ppu->vram[(base + y * 32 + (x & 31)) & 0x7FFF] == s_empty_entry;
            if (empty) break;
            s_room_end[right] = right ? x + 1 : x - 1;
        }
    }
}

static int RoomPicture(const Ppu *ppu)
{
    const unsigned base = PPU_bgTilemapAdr(ppu, 1);
    /* One shape in the middle of one plain colour, such as the light round the party in a dark cave: there is only one
     * of it, and the sides are more of the colour. */
    const uint16_t edge = ppu->vram[base & 0x7FFF];
    unsigned n = 0;
    while (n < 32 && ppu->vram[(base + n) & 0x7FFF] == edge && ppu->vram[(base + 992 + n) & 0x7FFF] == edge &&
           ppu->vram[(base + n * 32) & 0x7FFF] == edge && ppu->vram[(base + n * 32 + 31) & 0x7FFF] == edge) n++;
    if (n == 32 && Flat(ppu, 1, (uint16_t)(edge & 0x1FFF)) >= 0) { s_empty_entry = edge; return 1; }
    if (!s_rooms.have) return 0;
    /* A strip with nothing beside it, like the water in the whale's throat: the picture's own edges and at least half of
     * the columns are see-through. */
    uint32_t open = 0;
    int opens = 0;
    for (unsigned x = 0; x < 32; x++) {
        unsigned y = 0;
        while (y < 32 && Flat(ppu, 1, (uint16_t)(ppu->vram[(base + y * 32 + x) & 0x7FFF] & 0x1FFF)) == -2) y++;
        if (y < 32) continue;
        open |= 1u << x;
        opens++;
        s_empty_entry = ppu->vram[(base + x) & 0x7FFF];
    }
    if (opens >= 16 && opens < 32 && open >> (ppu->hScroll[1] >> 3 & 31) & 1 && open >> ((ppu->hScroll[1] + 255) >> 3 & 31) & 1) return 1;
    int empty = 0, drawn = 0;
    for (unsigned i = 0; i < 1024; i++) {
        const int c = Flat(ppu, 1, (uint16_t)(ppu->vram[(base + i) & 0x7FFF] & 0x1FFF));
        if (Dark(c)) { empty++; s_empty_entry = ppu->vram[(base + i) & 0x7FFF]; }
        drawn += c == -1;
    }
    return drawn >= 64 && empty >= 256;
}

/* On these maps the ground itself (grass, water, sky, forest, rock) stops in one straight line at the last listed
 * block, where the console's camera never comes. Past it the last columns go on. Found by looking at every map; no
 * rule tells such an edge from a town wall that really ends there. left and right (metatile columns, 0: none) are for
 * maps whose last block holds something only in part, or a second copy of the town that the console never shows.
 * kOuter: the empty block is forest or sky itself, so a row that ends before the widest one needs nothing.
 * kStray: and the map's own edge meets it well; only a stray piece past left or right has to go. */
enum { kOuter = 0x80, kStray = 0x40 };
typedef struct { uint16_t map; uint8_t layers, period, left, right; } OpenMap;   /* period: tile columns to repeat, 0: found by Period() */
static const OpenMap kOpen[] = {
    {0x001, 3 | kOuter, 0, 0, 58}, {0x004, 3}, {0x008, 3 | kStray, 0, 0, 47}, {0x00C, 3 | kStray, 0, 20, 0}, {0x00D, 3 | kStray, 0, 22, 63}, {0x00F, 3, 0, 0, 54}, {0x011, 3, 16, 0, 56}, {0x012, 3}, {0x014, 3, 2},
    {0x015, 3, 0, 0, 56}, {0x016, 3}, {0x017, 3, 2}, {0x01B, 3 | kOuter}, {0x01D, 3 | kStray, 0, 0, 80}, {0x01E, 2, 0, 0, 80}, {0x01F, 2}, {0x021, 3}, {0x02E, 3 | kOuter, 32},
    {0x02F, 3}, {0x03A, 3}, {0x047, 3}, {0x048, 3}, {0x05A, 1}, {0x05B, 1}, {0x062, 2}, {0x064, 1}, {0x06D, 3}, {0x06E, 3, 0, 32, 64}, {0x06F, 3},
    {0x180, 3}, {0x181, 1, 0, 28, 72}, {0x186, 3}, {0x187, 3}, {0x189, 3}, {0x1C1, 1}, {0x1CE, 3}, {0x268, 1}};

static const OpenMap *Open(void)
{
    const unsigned map = MapId();
    for (unsigned i = 0; i < sizeof kOpen / sizeof *kOpen; i++) if (kOpen[i].map == map) return &kOpen[i];
    return NULL;
}

/* s_ends[layer][right][row of blocks]: where something goes on past the map, else kNoEnd. Left: the first tile column
 * that counts; right: the first that does not. s_period: how many columns repeat past it. */
enum { kNoEnd = 9999 };
static int16_t s_ends[2][2][16];
static uint8_t s_period[2][2][16];
static uint8_t s_far[2][16];       /* for a far view: the block that goes on, [right][row] */
static uint8_t s_low[2][16];       /* its last line of tiles instead: a far view that ends just above the picture's end */

static unsigned BlockAt(int layer, int bx, unsigned by)
{
    return g_ram[0xE000 + (layer << 8) + by * 16 + (unsigned)bx];
}

static int DarkCells(unsigned block)
{
    int n = 0;
    for (unsigned i = 0; i < 256; i++) {
        const int c = Flat(g_ppu, 1, (uint16_t)(Word(MetaIn(block, i & 15, i >> 4), 0, 0) & 0x1FFF));
        n += Dark(c);
    }
    return n;
}

/* How many columns to repeat at an edge: the distance at which the ground looks the same again, so that trees and
 * bricks meet. Four, when no distance fits clearly better. */
static int Period(int edge, int right, unsigned by)
{
    static struct { uint32_t key; int period; } s_known[2][16];
    const int block = right ? (edge - 1) >> 5 : edge >> 5;
    const uint32_t key = 0x80000000u | (uint32_t)MapId() << 18 | (uint32_t)BlockAt(0, block, by) << 10 | (uint32_t)edge;
    if (s_known[right][by].key == key) return s_known[right][by].period;
    const int layers = (s_map.flags & 6) == 2 ? 2 : 1;
    int best = 4, same[33] = {0};
    for (int p = 4; p <= 28; p += 2) {
        for (int layer = 0; layer < layers; layer++)
            for (int c = 0; c < 4; c++) {
                const int x = right ? edge - 1 - c : edge + c, from = right ? x - p : x + p;
                for (unsigned y = by * 32; y < by * 32 + 32; y++) same[p] += Entry(layer, (unsigned)x & 511, y) == Entry(layer, (unsigned)from & 511, y);
            }
        if (same[p] > same[best] + 12 * layers) best = p;
    }
    s_known[right][by].key = key;
    return s_known[right][by].period = best;
}

static void EndsUpdate(int layer)
{
    const int side = g_ppu->extraLeftRight, parallax = Parallax(layer);
    const OpenMap *open = Open();
    for (int i = 0; i < 32; i++) s_ends[layer][i >> 4][i & 15] = kNoEnd;
    if (s_map.world || !(parallax || (open && open->layers >> layer & 1))) return;
    const unsigned fill = s_map.fill[layer];
    for (int k = 0; k <= 1; k++) {
        const unsigned by = (unsigned)(s_cam[layer][1] + k * 224) >> 8 & 15;   /* line n shows row scroll + n + 1 */
        if (!parallax && open->map == 0x014 && layer && by == 3) continue;   /* only a palm at the edge there; above and below it is sky and sea */
        for (int right = 0; right <= 1; right++) {
            const int step = right ? 1 : -1, far = (right ? s_cam[layer][0] + 255 + side : s_cam[layer][0] - side) >> 8;
            const int seen = right ? s_cam[layer][0] + 255 : s_cam[layer][0];   /* the console's own last pixel column */
            const int limit = parallax || !open ? 0 : (right ? open->right : open->left) * 2;
            if (!parallax && open->layers & kStray && !limit) continue;
            int bx = seen >> 8;
            const unsigned above = (by - 1) & 15;
            if (parallax) s_low[right][by] = 0;
            if (parallax && k && bx <= 15 && BlockAt(layer, bx, by) == fill && s_ends[layer][right][above] != kNoEnd) {
                s_ends[layer][right][by] = s_ends[layer][right][above];
                s_far[right][by] = s_far[right][above];
                s_low[right][by] = 1;
            }
            if (bx > 15 || BlockAt(layer, bx, by) == fill) continue;   /* the console shows the fill itself */
            while (bx != far + step && bx + step >= 0 && bx + step <= 15 && BlockAt(layer, bx + step, by) != fill) bx += step;
            const unsigned block = BlockAt(layer, bx, by);
            int end = right ? bx * 32 + 32 : bx * 32;
            if (!parallax && (open->layers & (kOuter | kStray))) {
                int wider = 0;
                for (int i = 0; i < 256 && !wider; i++) wider = (right ? (i & 15) > bx : (i & 15) < bx) && BlockAt(layer, i & 15, (unsigned)i >> 4) != fill;
                if (wider) continue;
            }
            if (limit && (right ? limit < end && seen < limit * 8 : limit > end && seen >= limit * 8)) end = limit;
            s_ends[layer][right][by] = (int16_t)end;
            if (!parallax)
                s_period[layer][right][by] = (uint8_t)(open->period ? open->period : open->map == 0x268 ? by < 6 ? 32 : 4   /* clouds that go round; the hill, without its cave */
                                                   : !(end & 31) && bx - step >= 0 && bx - step <= 15 && BlockAt(layer, bx - step, by) == block ? 32
                                                   : Period(end, right, by));
            s_far[right][by] = (uint8_t)block;
            if (parallax && bx - step >= 0 && bx - step <= 15) {
                /* Of the last two blocks the one with fewer holes: a block can have some where the ground hides it. */
                const unsigned inner = BlockAt(layer, bx - step, by);
                if (inner != fill && inner != block && DarkCells(inner) < DarkCells(block)) s_far[right][by] = (uint8_t)inner;
            }
        }
    }
}

static WsShadowSource Provide(void *context, uint32_t wtx, uint32_t wty, uint16_t *entry)
{
    const int layer = (int)(intptr_t)context;
    const int tx = (int)wtx - (kBias >> 3), ty = (int)wty - (kBias >> 3);   /* may lie outside 0..511 */
    const unsigned x = (unsigned)tx & 511, y = (unsigned)ty & 511;
    if (!s_map.world) {
        const unsigned by = y >> 5;
        const int l = s_ends[layer][0][by], r = s_ends[layer][1][by];
        const int west = l != kNoEnd && tx < l, east = r != kNoEnd && tx >= r;
        if (west || east) {
            /* A far view goes on with a whole block, the ground with its last columns. */
            const int p = s_period[layer][east][by];
            const unsigned fy = Parallax(layer) && s_low[east][by] ? 31 : y;
            *entry = Parallax(layer) ? Word(MetaIn(s_far[east][by], (x >> 1) & 15, (fy >> 1) & 15), x, fy)
                                     : Entry(layer, (unsigned)(west ? l + (p - 1 - (l - 1 - tx) % p) : r - p + (tx - r) % p) & 511, y);
            return kWsShadowMarginOverride;
        }
        /* Past the map's left and right edges there is nothing, unless the console's own picture reaches across. */
        const int out = tx < 0 || (tx > 511 && s_cam[layer][0] <= kMapPx - 256);
        if (s_rooms.have && !Parallax(layer)) {
            const int mx = (int)(x >> 1), my = (int)(y >> 1);
            if (out || (Filled(NULL, mx, my) && !WsRegionHas(s_rooms.region, mx, my))) {
                *entry = Entry(layer, s_rooms.void_mx * 2 + (x & 1), s_rooms.void_my * 2 + (y & 1));
                return kWsShadowMarginOverride;
            }
        } else if (out) {
            *entry = Word(MetaIn(s_map.fill[layer], x >> 1, y >> 1), x, y);
            return kWsShadowMarginOverride;
        }
    }
    /* The Colosseum's square has a hole beside the building, where the console never looks: paving, as right of it. */
    if (MapId() == 3 && x >= 114 && x < 128 && y >= 32 && y < 48 && s_cam[layer][0] + 256 <= 114 * 8) {
        *entry = Entry(layer, 128 + (x & 3), y);
        return kWsShadowMarginOverride;
    }
    if (!Patch(layer, x, y, entry)) *entry = Entry(layer, x, y);
    /* The edge of a roof, left standing in the forest beside the township. */
    if (MapId() == 0x0B && !layer && x == 59 && *entry == 0x3227) { *entry = 0; return kWsShadowMarginOverride; }
    return kWsShadowExact;
}

/* The layer's camera for this picture: work RAM's, moved to the phase of the scroll the picture really has (work
 * RAM can already be the next frame's). Only the last three bits compare: where a map's column 0 lies in the
 * tilemap ring depends on where the map was entered. */
static struct { uint32_t scene; int known, lost, x, y; } s_ring[2];   /* camera minus scroll, of the last proven picture */

/* Cells of the picture that are not the map's if the layer's camera is at cx, cy. Stops counting past limit. */
static int CameraMisses(const Ppu *ppu, int layer, int cx, int cy, int limit)
{
    const unsigned high = (ppu->bgXsc[layer] & 2) ? 63 : 31, wide = (ppu->bgXsc[layer] & 1) ? 63 : 31, base = (ppu->bgXsc[layer] & 0xFCu) << 8;
    const int sx = (ppu->hScroll[layer] - cx) >> 3, sy = (ppu->vScroll[layer] - cy) >> 3;
    int misses = 0;
    for (int y = (cy + 7) >> 3; y < (cy + 224) >> 3 && misses <= limit; y++)
        for (int x = (cx + 7) >> 3; x < (cx + 256) >> 3; x++) {
            const unsigned col = (unsigned)(x + sx) & wide, row = (unsigned)(y + sy) & high;
            const unsigned at = base + (row & 31) * 32 + (col & 31) + (col & 32 ? 0x400 : 0) + (row & 32 ? wide == 63 ? 0x800 : 0x400 : 0);
            uint16_t e;
            if (!Patch(layer, (unsigned)x & 511, (unsigned)y & 511, &e)) e = Entry(layer, (unsigned)x & 511, (unsigned)y & 511);
            misses += e != ppu->vram[at & 0x7FFF];
        }
    return misses;
}

/* Entered, or loaded, while the screen already shakes: no distance is known, so look for the place that fits. */
static void CameraSearch(const Ppu *ppu, int layer)
{
    const int bx = s_cam[layer][0], by = s_cam[layer][1];
    if (CameraMisses(ppu, layer, bx, by, kUnlike) <= kUnlike) return;
    for (int i = 1; i <= 2 * (kShake / 8); i++) {
        const int d = (i & 1 ? 1 : -1) * ((i + 1) / 2) * 8;
        for (int up = 0; up <= 1; up++) {
            const int cx = (bx + (up ? 0 : d)) & kMapMask, cy = (by + (up ? d : 0)) & kMapMask;
            if (CameraMisses(ppu, layer, cx, cy, kUnlike / 8) > kUnlike / 8) continue;
            s_cam[layer][0] = cx;
            s_cam[layer][1] = cy;
            return;
        }
    }
}

static void Camera(const Ppu *ppu, int layer, uint32_t scene)
{
    const unsigned at = 0x0D34 + 8u * (unsigned)layer, off = 0x0E57 + 4u * (unsigned)layer;
    const int x = ((W(at) >> 4) - 0x78 + W(off)) & kMapMask, y = ((W(at + 2) >> 4) - 0x68 + W(off + 2)) & kMapMask;
    s_cam[layer][0] = (x + ((((int)ppu->hScroll[layer] - x) + 4) & 7) - 4) & kMapMask;
    s_cam[layer][1] = (y + ((((int)ppu->vScroll[layer] - y) + 4) & 7) - 4) & kMapMask;
    /* A shaking screen moves the scroll by 8 pixels or more without the camera, and then the last three bits point to the
     * wrong tile. Within one stay on a map the camera and the scroll keep their distance, so that one decides. But a
     * battle, a menu or a door to the same map lays the tilemap out anew. In a cave that is mostly black the old distance
     * would still pass for proven, so when the two disagree the picture itself decides. */
    if (!s_ring[layer].known || s_ring[layer].scene != scene) { CameraSearch(ppu, layer); return; }
    const int dx = (((int)ppu->hScroll[layer] + s_ring[layer].x - x + 256) & 511) - 256;
    const int dy = (((int)ppu->vScroll[layer] + s_ring[layer].y - y + 128) & 255) - 128;
    if (dx < -kShake || dx > kShake || dy < -kShake || dy > kShake) { if (s_ring[layer].lost) CameraSearch(ppu, layer); return; }
    const int rx = (x + dx) & kMapMask, ry = (y + dy) & kMapMask;
    if ((rx != s_cam[layer][0] || ry != s_cam[layer][1])
        && CameraMisses(ppu, layer, s_cam[layer][0], s_cam[layer][1], kEvery) < CameraMisses(ppu, layer, rx, ry, kEvery)) { if (s_ring[layer].lost) CameraSearch(ppu, layer); return; }
    s_cam[layer][0] = rx;
    s_cam[layer][1] = ry;
    if (s_ring[layer].lost) CameraSearch(ppu, layer);
}

static void CameraProven(const Ppu *ppu, int layer, uint32_t scene, int proven)
{
    s_ring[layer].lost = !proven;
    if (!proven) return;   /* the old distance stays: Camera() asks the picture whether it still fits */
    s_ring[layer].scene = scene;
    s_ring[layer].known = 1;
    s_ring[layer].x = s_cam[layer][0] - ppu->hScroll[layer];
    s_ring[layer].y = s_cam[layer][1] - ppu->vScroll[layer];
}

/* ---- sprites ------------------------------------------------------------------------------------------------ */

/* A sprite's X has nine bits, too few to say which side a piece is on once the sides are wide. The game works out
 * all sixteen before it keeps nine, so they are noted there, and matched to the sprites a picture shows. */
typedef struct { uint8_t n, lo[128]; int16_t x[128]; } Build;
static Build s_builds[8];
static unsigned s_build;
static int s_hooks;          /* sprite hooks armed */
static int s_cull_side;      /* side width of the last drawn picture, 0: the game's own window */
static struct { int now, before; } s_native[3];   /* objects the original window keeps, per sprite list */

uint32 Bof2WidePiece(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const unsigned slot = 0x7Fu - g_ram[0xA9];
    if (slot > 127) return 0;
    if (slot == 0) {
        s_build = (s_build + 1) & 7;
        s_builds[s_build].n = 0;
        for (int i = 0; i < 3; i++) { s_native[i].before = s_native[i].now; s_native[i].now = 0; }
    }
    Build *b = &s_builds[s_build];
    const unsigned x = (cpu->A + 0x800u) & 0xFFFu;
    b->lo[slot] = (uint8_t)cpu->A;
    b->x[slot] = (int16_t)((int)x - 0x800);
    b->n = (uint8_t)(slot + 1);
    return 0;
}

static const Build *BuildShown(void)
{
    for (unsigned k = 0; k < 8; k++) {
        const Build *b = &s_builds[(s_build - k) & 7];
        unsigned i = 0;
        while (i < b->n && (uint8_t)g_ppu->oam[2 * i] == b->lo[i]) i++;
        if (b->n && i == b->n) return b;
    }
    return NULL;
}

/* Screen point over a room the sides leave out: its people must not stand on the empty floor drawn there. */
static int HiddenRoom(int x, int y)
{
    if (!s_rooms.have || !s_rooms.region || y > 224) return 0;
    const int mx = ((s_cam[0][0] + x) & kMapMask) >> 4, my = ((s_cam[0][1] + y) & kMapMask) >> 4;
    return Filled(NULL, mx, my) && !WsRegionHas(s_rooms.region, mx, my);
}

static void SpriteSides(int right, int field)
{
    uint8_t rh[16] = {0}, lh[16] = {0};
    const Build *b = BuildShown();
    for (unsigned s = 0; s < 128; s++) {
        const int x = (g_ppu->oam[2 * s] & 0xFF) | (g_ppu->highOam[s >> 2] >> ((s & 3) * 2) & 1) << 8;
        int t = b && s < b->n ? b->x[s] : x < 256 + right ? x : x - 512;
        /* Its middle decides. The new place keeps the low nine bits: the engine takes no other for this sprite. */
        const int half = g_ppu->highOam[s >> 2] >> ((s & 3) * 2 + 1) & 1 ? 8 : 4;
        if (b && field && (t < -32 || t > 255) && HiddenRoom(t + half, (g_ppu->oam[2 * s] >> 8) + half)) t = (t & 511) - 1024;
        PpuWsSetOamFullX(g_ppu, s, (int16_t)t);
        /* Hints count only for a sprite past an edge; smooth motion may put one there that is not yet. */
        if (t >= 128) rh[s >> 3] |= (uint8_t)(1u << (s & 7));
        else if (t > -512) lh[s >> 3] |= (uint8_t)(1u << (s & 7));
    }
    PpuWsEnableOamFullX(g_ppu, b != NULL);
    PpuWsSetOamRightHints(g_ppu, rh);
    PpuWsSetOamLeftHints(g_ppu, lh);
    g_ppu->wsOamMotionGraceOn = 0;
}

/* $C0:6202, D = the object: kept when 64 px or less past the 256-px screen both ways, else forgotten until it comes
 * back. The same test with the x window wider by the side width. The game has room for 16, 22 and 8 objects in its
 * three sprite lists: one that only the wider window keeps gives way when the lists would run short. */
uint32 Bof2WideCull(CpuState *cpu, uint32 pc24)
{
    const unsigned side = (unsigned)s_cull_side, d = cpu->D;
    if (!side) return 0;
    const unsigned x = (W(d + 6) - W(0x0E53) + 0x40u) & kMapMask, y = (W(d + 9) - W(0x0E55) + 0x40u) & kMapMask;
    const uint8_t kind = g_ram[d];
    const int list = kind & 2 ? 2 : kind & 0x10 ? 0 : 1;
    static const uint8_t kRoom[3] = {16, 22, 8}, kCount[3] = {0xA0, 0xA3, 0xA6};
    int on = 0;
    if (y < 0x180) {
        if (x < 0x180) {
            on = 1;
            s_native[list].now++;
        } else if (((x + side) & kMapMask) < 0x180 + 2 * side) {
            const int left = s_native[list].before - s_native[list].now;
            on = g_ram[kCount[list]] + (left > 0 ? left : 0) < kRoom[list];
        }
    }
    return (pc24 & 0xFF0000u) | (on ? 0x6226u : 0x6245u);
}

static void Hooks(int wide)
{
    if (wide == s_hooks) return;
    s_hooks = wide;
    if (!wide) s_cull_side = 0;
    Bof2Arm(kCullPc, wide != 0);
    Bof2Arm(kPiecePc, wide != 0);
    Bof2Arm(kPiecePc2, wide != 0);
}

/* ---- the field ---------------------------------------------------------------------------------------------- */

enum { kShow_Native, kShow_Field, kShow_Battle };
static struct {
    int show, left, right;       /* side widths really drawn */
    const char *why;             /* why it stayed native */
    int misses, second;          /* cells the map and VRAM disagree on; what BG2 is */
    float score[2];
} s_pic;
enum { kBg2_Off, kBg2_Map, kBg2_Repeat, kBg2_Room, kBg2_Clamped };
static WsGuard *s_guard[2];

static int InBattle(void) { return g_ram[0x0C80] == 8; }
extern int snes_frame_counter;
enum { kOpening = 64 };
static int s_battle_from;    /* the frame the battle began */

/* "THE END" stands on the sea in the lower left corner of the world map, hidden by a window outside the jewel. The map's
 * own objects still pass by beside it. */
static int TheEnd(const Ppu *ppu)
{
    return s_map.world && (ppu->screenWindowed[0] & 1) && s_cam[0][0] < 256 && s_cam[0][1] >= 3584 && s_cam[0][1] < 3840;
}

/* The township has come down (map 268): the game has drawn its underside into the ground's own tilemap, which so is no
 * longer the map. Those cells go round every 256 pixels, as they did while it flew; the ground goes on by itself. */
static WsShadowSource LandedProvide(void *context, uint32_t wtx, uint32_t wty, uint16_t *entry)
{
    const Ppu *ppu = (const Ppu *)context;
    const int tx = (int)wtx - (kBias >> 3), ty = (int)wty - (kBias >> 3), first = s_cam[0][0] >> 3;
    if (tx >= first && tx < first + 32) return kWsShadowMiss;
    const int x = first + ((tx - first) & 31), col = (x + ((ppu->hScroll[0] - s_cam[0][0]) >> 3)) & 63, row = (ty + ((ppu->vScroll[0] - s_cam[0][1]) >> 3)) & 31;
    const uint16_t shown = ppu->vram[(((ppu->bgXsc[0] & 0xFC) << 8) + (col & 32 ? 0x400 : 0) + row * 32 + (col & 31)) & 0x7FFF];
    if (shown == Entry(0, (unsigned)x & 511, (unsigned)ty & 511)) Provide(NULL, wtx, wty, entry);
    else *entry = shown;
    return kWsShadowMarginOverride;
}

static void FieldPolicy(const Ppu *ppu)
{
    const unsigned on = ppu->screenEnabled[0] | ppu->screenEnabled[1];
    if ((ppu->inidisp & 0x80) || !(ppu->inidisp & 15)) { s_rooms.dark = 1; s_pic.why = "black"; return; }
    if (InBattle()) { s_pic.why = "battle"; return; }
    if ((ppu->bgmode & 7) != 1 || ppu->bgXsc[0] != 0x4D || !(on & 3)) { s_pic.why = "not a map picture"; return; }
    if (g_ram[0x0D20] & 8) { s_pic.why = "one-screen picture"; return; }
    if (!MapOpen()) { s_pic.why = "no map data"; return; }
    if (!s_guard[0]) for (int i = 0; i < 2; i++) if (!(s_guard[i] = WsGuardCreate(&(WsGuardConfig){23, 46, 1, false}))) return;
    const uint32_t scene = W(0x0D96) | (uint32_t)W(0x0C99) << 16;
    const int second = (on & 2) && ppu->bgXsc[1] == 0x55 && (s_map.flags & 6) == 2;   /* BG2 is map too */
    int proof[2] = {0, 0};
    WsGuardStats st;
    Camera(ppu, 0, scene);
    if (second) Camera(ppu, 1, scene);
    if (TheEnd(ppu)) { s_pic.why = "the end"; return; }
    RoomsUpdate(ppu, s_cam[0]);
    for (int layer = 0; layer <= second; layer++) {
        EndsUpdate(layer);
        const bool ok = WsGuardCheck(s_guard[layer], ppu, layer, (uint32_t)(s_cam[layer][0] + kBias),
                                     (uint32_t)(s_cam[layer][1] + kBias), scene, Provide, (void *)(intptr_t)layer);
        WsGuardGetStats(s_guard[layer], &st);
        /* 2: proven. 1: every cell agrees, but the layer is one tile all over, which proves nothing by itself. */
        proof[layer] = ok ? 2 : st.misses == 0;
        CameraProven(ppu, layer, scene, ok);
        if (!layer) s_pic.misses = st.misses;
    }
    /* Late in the story the burnt fields show the second layer alone. */
    if (!(on & 1) && proof[1] != 2) { s_pic.why = "not a map picture"; return; }
    const int landed = !proof[0] && MapId() == 0x268 && !(on & 2) && s_pic.misses <= 448;
    if (!proof[0] && (on & 1) && !landed) { s_pic.why = "picture differs from the map"; return; }
    /* All one tile on every layer: an empty room, whose sides are empty too; elsewhere stay narrow. */
    if (proof[0] == 1 && proof[1] < 2 && !s_rooms.have) { s_pic.why = "empty picture"; return; }
    s_pic.second = !(on & 2) ? kBg2_Off
                 : second ? proof[1] ? kBg2_Map : kBg2_Clamped
                 : ppu->bgXsc[1] == 0x55 ? kBg2_Clamped
                 : RoomPicture(ppu) ? kBg2_Room
                 : kBg2_Repeat;   /* its own small tilemap: it repeats, as it does on the console */
    const int side = g_ppu->extraLeftRight;
    for (int layer = 0; layer < (s_pic.second == kBg2_Map ? 2 : 1); layer++) {
        WsShadowSetWorld(layer, (uint32_t)(s_cam[layer][0] + kBias), (uint32_t)(s_cam[layer][1] + kBias));
        WsShadowSetScroll(layer, ppu->hScroll[layer], ppu->vScroll[layer]);
        if (landed) WsShadowSetWorldProvider(layer, LandedProvide, (void *)ppu, false);
        else WsShadowSetWorldProvider(layer, WsGuardProvide, s_guard[layer], false);
        WsShadowSetBlankTile(layer, -1);
    }
    if (s_pic.second == kBg2_Room) {
        WsShadowSetWorld(1, ppu->hScroll[1] + kBias, ppu->vScroll[1] + kBias);
        WsShadowSetScroll(1, ppu->hScroll[1], ppu->vScroll[1]);
        RoomEnds(ppu);
        WsShadowSetWorldProvider(1, EmptyProvide, (void *)(uintptr_t)ppu, false);
        WsShadowSetBlankTile(1, -1);
    }
    WsShadowFrame(g_ppu);
    if (s_pic.second == kBg2_Repeat) WsShadowUseVram(1);
    PpuSetExtraSideSpace(g_ppu, side, side, 0);
    /* BG3 is the text and its windows. */
    PpuSetWidescreenLayerClamp(g_ppu, (uint8_t)(0x0C | (s_pic.second == kBg2_Clamped ? 2 : 0)));
    SpriteSides(side, 1);
    s_pic.show = kShow_Field;
    s_pic.left = s_pic.right = side;
    s_pic.why = "";
}

/* ---- battles ------------------------------------------------------------------------------------------------ */

static uint8_t s_ground[224];      /* lines of this picture that show the battle ground */
static int s_band[2];              /* first line of the ground and the line after its last, of the last picture that had one */
static WsPictureExtension s_ext;

/* Layers that show the battle ground: BG1, and BG2 while a spell shakes the ground with it. */
static unsigned GroundLayers(const Ppu *ppu)
{
    const unsigned on = ppu->screenEnabled[0] | ppu->screenEnabled[1];
    if ((ppu->bgmode & 7) != 1 || (ppu->inidisp & 0x80) || (ppu->bgXsc[0] & 0xFC) != 0x4C) return 0;
    return (on & 1) | (ppu->bgXsc[1] == ppu->bgXsc[0] ? on & 2 : 0);
}

static int GroundLine(const Ppu *ppu) { return GroundLayers(ppu) != 0; }

/* A spell's picture on BG2. Its tilemap repeats, and the game hides the repeats with a window, on its own screen only.
 * So the last picture tells which copy of each drawn part (columns with a gap of four round them) could be seen, and only
 * that one goes on past the edges. A picture without such a gap repeats all the way. */
enum { kEffectParts = 9 };
static struct {
    int on, cols, whole, at, next;      /* tilemap columns; no gap; the last picture's scroll and this one's, counted on without wrapping */
    uint16_t none;                      /* an empty tile */
    int8_t part[64];                    /* each column's part, -1 in a gap */
    int start[kEffectParts], width[kEffectParts];
    int edge_left, edge_right;          /* its first and last column there */
    int left, right;                    /* a part that ends right at the console's edge and is solid there: it goes on. -1: none */
    uint8_t seen[kEffectParts][8];      /* copy -4..3 of the part was on screen */
    uint8_t clear[1024];
} s_effect;
static int EffectCopy(int x, int part)
{
    return ((x - s_effect.start[part]) & ~(s_effect.cols - 1)) / s_effect.cols - ((s_effect.at >> 3) & ~(s_effect.cols - 1)) / s_effect.cols + 4;
}

static struct { uint16_t x, y; uint32_t open; } s_effect_line[28];   /* every eighth line: the scroll; tile columns the windows leave */

static unsigned EffectWord(const Ppu *ppu, int x, int y)
{
    const int wide = ppu->bgXsc[1] & 1, tall = ppu->bgXsc[1] & 2;
    return (((ppu->bgXsc[1] & 0xFCu) << 8) + (unsigned)(y & 31) * 32 + (unsigned)(x & 31) + (wide && (x & 32) ? 0x400 : 0) +
            (tall && (y & 32) ? wide ? 0x800 : 0x400 : 0)) & 0x7FFF;
}

static void EffectLine(const Ppu *ppu, unsigned line)
{
    if (line < 4 || line > 224 || (line & 7) != 4) return;
    uint32_t open = 0;
    if ((ppu->screenEnabled[0] | ppu->screenEnabled[1]) & 2 && ppu->bgXsc[1] != ppu->bgXsc[0]) {
        const unsigned sel = ppu->windowsel >> 4 & 15, logic = ppu->wbgobjlog >> 2 & 3;
        const int masked = (ppu->screenEnabled[0] & 2 ? ppu->screenWindowed[0] : ppu->screenWindowed[1]) & 2;
        for (int c = 0; c < 32; c++) {
            const int x = c * 8 + 4;
            const int one = (x >= ppu->window1left && x <= ppu->window1right) ^ (int)(sel & 1);
            const int two = (x >= ppu->window2left && x <= ppu->window2right) ^ (int)(sel >> 2 & 1);
            const int cut = !(sel & 10) ? 0 : !(sel & 8) ? one : !(sel & 2) ? two
                          : logic == 0 ? one | two : logic == 1 ? one & two : logic == 2 ? one ^ two : !(one ^ two);
            if (!masked || !cut) open |= 1u << c;
        }
    }
    s_effect_line[line >> 3].x = (uint16_t)ppu->hScroll[1];
    s_effect_line[line >> 3].y = (uint16_t)ppu->vScroll[1];
    s_effect_line[line >> 3].open = open;
}

static WsShadowSource EffectProvide(void *context, uint32_t wtx, uint32_t wty, uint16_t *entry)
{
    const Ppu *ppu = context;
    const int x = (int)wtx - (kBias >> 3), y = (int)wty - (kBias >> 3), part = s_effect.part[x & (s_effect.cols - 1)];
    int show = s_effect.whole;
    const int edge = s_effect.next >> 3, on = x < edge ? s_effect.left : x > edge + 31 ? s_effect.right : -1;
    if (on >= 0) {
        const int w = s_effect.width[on], in = (x - s_effect.start[on]) & (s_effect.cols - 1);
        /* Inside the part itself nothing changes; outside it its own columns repeat. */
        const int first = x < edge ? s_effect.edge_left : s_effect.edge_right - w + 1;
        *entry = ppu->vram[EffectWord(ppu, in < w && x >= first && x < first + w ? x : s_effect.start[on] + (((x - first) % w) + w) % w, y)];
        return kWsShadowMarginOverride;
    }
    if (!show && part >= 0) {
        const int copy = EffectCopy(x, part);
        show = copy >= 0 && copy < 8 && s_effect.seen[part][copy];
    }
    *entry = show ? ppu->vram[EffectWord(ppu, x, y)] : s_effect.none;
    return kWsShadowMarginOverride;
}

/* A breath or a beam fills the screen up to its edge and has nothing drawn past it: the part whose last column, solid from
 * top to bottom, is within two columns of column x, the console's last one. in: the way to the middle. */
static int EffectEdge(const Ppu *ppu, int x, int in, int *column)
{
    for (int i = -2; i <= 2; i++) {
        const int at = x + i, part = s_effect.part[at & (s_effect.cols - 1)];
        if (part < 0 || s_effect.part[(at - in) & (s_effect.cols - 1)] >= 0 || s_effect.width[part] < 8) continue;
        const int copy = EffectCopy(at, part);
        if (copy < 0 || copy > 7 || !s_effect.seen[part][copy]) continue;
        int solid = 0;
        for (int y = 0; y < 16; y++) {
            const unsigned tile = PPU_bgTileAdr(ppu, 1) + (ppu->vram[EffectWord(ppu, at, (ppu->vScroll[1] >> 3) + y)] & 0x3FF) * 16;
            unsigned all = 0xFF;
            for (unsigned row = 0; row < 8; row++) {
                const unsigned v = ppu->vram[(tile + row) & 0x7FFF] | ppu->vram[(tile + 8 + row) & 0x7FFF];
                all &= v | v >> 8;
            }
            solid += all == 0xFF;
        }
        if (solid >= 14) { *column = at; return part; }
    }
    return -1;
}

static int EffectOpen(const Ppu *ppu)
{
    const int cols = ppu->bgXsc[1] & 1 ? 64 : 32, rows = ppu->bgXsc[1] & 2 ? 64 : 32;
    const int known = s_effect.on && s_effect.cols == cols && s_effect.next > -kBias / 2 && s_effect.next < kBias / 2;
    int found = 0, last = -1, parts = 0;
    uint8_t drawn[64] = {0};
    for (unsigned t = 0; t < 1024; t++) s_effect.clear[t] = Flat(ppu, 1, (uint16_t)t) == -2;
    for (int x = 0; x < cols; x++)
        for (int y = 0; y < rows; y++) {
            const uint16_t e = ppu->vram[EffectWord(ppu, x, y)];
            if (s_effect.clear[e & 0x3FF]) { s_effect.none = e; found = 1; } else drawn[x] = 1;
        }
    s_effect.on = 1;
    if (!found) s_effect.none = 0;   /* drawn all over: no gap, and it repeats */
    s_effect.cols = cols;
    /* Parts, from the first column after a gap on. */
    int from = -1;
    for (int x = 0; x < cols && from < 0; x++)
        if (drawn[x] && !drawn[(x - 1) & (cols - 1)] && !drawn[(x - 2) & (cols - 1)] && !drawn[(x - 3) & (cols - 1)] && !drawn[(x - 4) & (cols - 1)]) from = x;
    memset(s_effect.part, -1, sizeof s_effect.part);
    s_effect.whole = from < 0;
    s_effect.left = s_effect.right = -1;
    for (int i = 0; from >= 0 && i < cols; i++) {
        const int x = (from + i) & (cols - 1);
        if (!drawn[x]) continue;
        if (last < 0 || i - last > 4) { if (parts == kEffectParts) { s_effect.whole = 1; break; } s_effect.start[parts++] = from + i; }
        s_effect.part[x] = (int8_t)(parts - 1);
        s_effect.width[parts - 1] = from + i - s_effect.start[parts - 1] + 1;
        last = i;
    }
    /* What the last picture showed, by the scroll it had. */
    const int now = ppu->hScroll[1] & 1023, before = known ? s_effect.next : now;
    s_effect.at = before;
    memset(s_effect.seen, 0, sizeof s_effect.seen);
    for (int i = 0; known && i < 28; i++) {
        const int shift = ((((int)s_effect_line[i].x - before) + 512) & 1023) - 512 + before;
        for (int c = 0; c < 32; c++) {
            if (!(s_effect_line[i].open >> c & 1)) continue;
            const int x = (shift + c * 8 + 4) >> 3, y = (s_effect_line[i].y + i * 8 + 4) >> 3, part = s_effect.part[x & (cols - 1)];
            if (part < 0 || s_effect.clear[ppu->vram[EffectWord(ppu, x, y)] & 0x3FF]) continue;
            const int copy = EffectCopy(x, part);
            if (copy >= 0 && copy < 8) s_effect.seen[part][copy] = 1;
        }
    }
    s_effect.next = ((now - before + 512) & 1023) - 512 + before;
    s_effect.left = EffectEdge(ppu, s_effect.next >> 3, 1, &s_effect.edge_left);
    s_effect.right = EffectEdge(ppu, (s_effect.next >> 3) + 31, -1, &s_effect.edge_right);
    WsShadowSetWorld(1, (uint32_t)(s_effect.next + kBias), (uint32_t)(ppu->vScroll[1] + kBias));
    WsShadowSetScroll(1, ppu->hScroll[1], ppu->vScroll[1]);
    WsShadowSetWorldProvider(1, EffectProvide, (void *)ppu, false);
    WsShadowSetBlankTile(1, -1);
    return 1;
}

/* The sides of this ground, from the table made ahead of time (bof2_battle_sides.c), or else from the toolkit's solver,
 * which draws a ground the table does not know (a hack's) well enough most of the time. */
static uint16_t s_side[2][kBattleSideMaxRows][kBattleSideCols];   /* [left, right][row][columns from the picture out] */
static int s_side_cols;   /* filled: all of them, or what the toolkit's extender can do (32) for a ground without a table */

static int GroundRows(const Ppu *ppu) { return (ppu->bgXsc[0] & 2) ? 64 : 32; }

static uint16_t GroundEntry(const Ppu *ppu, int col, int row)
{
    row &= GroundRows(ppu) - 1;
    return ppu->vram[(((ppu->bgXsc[0] & 0xFC) << 8) + row * 32 + col) & 0x7FFF];
}

static int Digit(char c) { return c <= '9' ? c - '0' : c <= 'Z' ? c - 'A' + 10 : c - 'a' + 36; }

static uint64_t GroundMap(const Ppu *ppu, int first)
{
    uint64_t map = 0xCBF29CE484222325ull;
    for (int y = 0; y < kBattleSideRows; y++) for (int x = 0; x < 32; x++) map = (map ^ GroundEntry(ppu, x, first + y)) * 0x100000001B3ull;
    return map;
}

/* The ground whose picture starts at or near map row *first (a hit may be shaking it), else anywhere in the map: one
 * ground, 2E0, scrolls through its whole map without end. */
static const Bof2BattleSides *FindSides(const Ppu *ppu, int *first, uint64_t *map)
{
    const int rows = GroundRows(ppu);
    for (int n = 0; n < rows; n++) {
        const int row = (*first + (n & 1 ? (n + 1) / 2 : -n / 2)) & (rows - 1);
        const uint64_t here = GroundMap(ppu, row);
        for (int i = 0; i < kBof2BattleSidesCount; i++)
            if (kBof2BattleSides[i].map == here && kBof2BattleSides[i].first == row) { *first = row; *map = here; return &kBof2BattleSides[i]; }
    }
    return NULL;
}

static void ReadSides(const Ppu *ppu, const Bof2BattleSides *from)
{
    for (int y = 0; y < from->rows; y++)
        for (int side = 0; side < 2; side++)
            for (int x = 0; x < kBattleSideCols; x++) {
                const char *p = from->row[y][side] + 2 * (side ? x : kBattleSideCols - 1 - x);
                const int cell = Digit(p[0]) * 36 + Digit(p[1]);
                s_side[side][y][x] = GroundEntry(ppu, cell & 31, from->first + (cell >> 5));
            }
}

/* The side row for every map row, counted from the picture's first. Rows past those the sides are made for use the side
 * of the picture row they are a copy of (walls repeat), or of the nearest one. A row of one tile only is empty, and so are
 * its sides: the raft battle's picture slides in from outside with such rows before it. */
enum { kEmptyRow = -1 };
static int s_side_row[64], s_side_rows;
static uint16_t s_side_empty[64];

static void ReadRows(const Ppu *ppu, int first, int made)
{
    s_side_rows = GroundRows(ppu);
    for (int y = 0; y < s_side_rows; y++) {
        s_side_row[y] = y < made ? y : y < (made + s_side_rows) / 2 ? made - 1 : 0;
        for (int r = 0; y >= made && r < made; r++) {
            int x = 0;
            while (x < 32 && GroundEntry(ppu, x, first + y) == GroundEntry(ppu, x, first + r)) x++;
            if (x == 32) { s_side_row[y] = r; break; }
        }
        if (y < made) continue;
        int same = 1;
        while (same < 32 && GroundEntry(ppu, same, first + y) == GroundEntry(ppu, 0, first + y)) same++;
        if (same == 32) { s_side_row[y] = kEmptyRow; s_side_empty[y] = GroundEntry(ppu, 0, first + y); }
    }
}

static WsShadowSource BattleProvide(void *context, uint32_t tx, uint32_t ty, uint16_t *entry)
{
    (void)context;
    /* Override, not MarginOverride: when a hit shakes the ground, the tile across the edge is a side tile. */
    const int x = (int)tx - (kBias >> 3), out = x < 0 ? -1 - x : x - 32;
    if (out < 0 || out >= s_side_cols) return kWsShadowMiss;
    const int row = ((int)ty - (kBias >> 3)) & (s_side_rows - 1), y = s_side_row[row];
    *entry = y == kEmptyRow ? s_side_empty[row] : s_side[x >= 0][y][out];
    return kWsShadowOverride;
}

/* The bridge before the last fight, 2BE: its map is two screens wide and Ryu runs along it, so any column of it can be at
 * the edge. Four columns on, the bridge is the same a row lower; the sides go on with that, from the columns at the edge. */
static struct { int on, x, y; } s_bridge;    /* the picture's scroll, in the 512 x 256 map */

static WsShadowSource BridgeProvide(void *context, uint32_t wtx, uint32_t wty, uint16_t *entry)
{
    const Ppu *ppu = (const Ppu *)context;
    int x = (int)wtx - (kBias >> 3), y = (int)wty - (kBias >> 3);
    const int first = s_bridge.x >> 3, last = (s_bridge.x + 255) >> 3, top = s_bridge.y >> 3;
    if (x >= first && x <= last) return kWsShadowMiss;
    if (x < first) while (x < (s_bridge.x + 7) >> 3) { x += 4; y++; }
    else while (x > first + 31) { x -= 4; y--; }
    if (y < top) y = top;                    /* sky; higher up in the map is the bridge's foot, which goes round */
    *entry = ppu->vram[(((ppu->bgXsc[0] & 0xFC) << 8) + (x & 32 ? 0x400 : 0) + (y & 31) * 32 + (x & 31)) & 0x7FFF];
    return kWsShadowOverride;
}

static void BattlePolicy(const Ppu *ppu)
{
    static uint64_t key;
    static int first;
    static float score[2];
    static int whole;                  /* the sides are made for the whole map: it may travel as far as it likes */
    const int budget = g_ppu->extraLeftRight;
    if (!InBattle() || s_set[kSet_Sides] != kSides_Art || !(ppu->inidisp & 15) || !(g_ram[0x0D20] & 8) || !GroundLine(ppu)) return;
    const unsigned layers = GroundLayers(ppu);
    const int main = layers & 1 ? 0 : 1;
    const int high = GroundRows(ppu) * 8, scroll = ppu->vScroll[main] & (high - 1);
    int y = ((scroll - first * 8 + high / 2) & (high - 1)) - high / 2;
    s_bridge.on = W(0x0CA8) == 0x2BE && (ppu->bgXsc[0] & 3) == 1;
    if (s_bridge.on) {
        key = 0;
        score[0] = score[1] = 0;
        s_bridge.x = ppu->hScroll[main] & 511;
        s_bridge.y = ppu->vScroll[main] & 255;
    } else if (((ppu->hScroll[main] + 16) & 511) > 32) {
        return;                              /* it travels sideways: sides made for the picture at rest would cover it */
    } else if (!key || (!whole && (y < -16 || y > 16)) || GroundMap(ppu, first) != key) {
        first = ((scroll + 4) >> 3) & (GroundRows(ppu) - 1);
        uint64_t map = GroundMap(ppu, first);
        const Bof2BattleSides *made = FindSides(ppu, &first, &map);
        key = 0;
        score[0] = score[1] = 0;
        s_side_cols = made || kBattleSideCols < kWsPictureMaxSide ? kBattleSideCols : kWsPictureMaxSide;
        if (made) ReadSides(ppu, made);
        else {
            if (!WsPictureExtendLayer(ppu, 0, 4, 0, first, 32, kBattleSideRows, s_side_cols, &s_ext)) return;
            for (int r = 0; r < kBattleSideRows; r++) for (int c = 0; c < s_side_cols; c++) {
                WsPictureExtensionEntry(&s_ext, -1 - c, r, &s_side[0][r][c]);
                WsPictureExtensionEntry(&s_ext, 32 + c, r, &s_side[1][r][c]);
            }
            score[0] = s_ext.score[0]; score[1] = s_ext.score[1];
        }
        whole = made && made->rows == GroundRows(ppu);
        ReadRows(ppu, first, made ? made->rows : kBattleSideRows);
        key = map;
        y = ((scroll - first * 8 + high / 2) & (high - 1)) - high / 2;
    }
    /* 2C4 is a boss as large as the picture: going on with it would draw it twice. */
    const float limit = W(0x0CA8) == 0x2C4 ? -1.0f : 8.0f;
    s_pic.score[0] = score[0]; s_pic.score[1] = score[1];
    s_pic.left = score[0] <= limit ? budget : 0;
    s_pic.right = score[1] <= limit ? budget : 0;
    if (!s_pic.left && !s_pic.right) return;
    for (int layer = 0; layer < 2; layer++) {
        if (!(layers >> layer & 1)) continue;
        const int x = ((ppu->hScroll[layer] + 256) & 511) - 256;
        const int down = ((((int)ppu->vScroll[layer] & (high - 1)) - first * 8 + high / 2) & (high - 1)) - high / 2;
        if (s_bridge.on) WsShadowSetWorld(layer, (uint32_t)(s_bridge.x + kBias), (uint32_t)(s_bridge.y + kBias));
        else WsShadowSetWorld(layer, (uint32_t)(x + kBias), (uint32_t)(down + kBias));
        WsShadowSetScroll(layer, ppu->hScroll[layer], ppu->vScroll[layer]);
        WsShadowSetWorldProvider(layer, s_bridge.on ? BridgeProvide : BattleProvide, s_bridge.on ? (void *)ppu : NULL, true);
        WsShadowSetBlankTile(layer, -1);
    }
    const int effect = !(layers & 2) && ((ppu->screenEnabled[0] | ppu->screenEnabled[1]) & 2) && EffectOpen(ppu);
    if (!effect) s_effect.on = 0;
    WsShadowFrame(g_ppu);
    if (effect) WsShadowUseVram(2);
    PpuSetExtraSideSpace(g_ppu, s_pic.left, s_pic.right, 0);
    PpuSetWidescreenLayerClamp(g_ppu, effect || (layers & 2) ? 0x0C : 0x0E);
    /* A battle opens with a wipe from both edges: here from the edges of the whole width. */
    const int opening = (unsigned)(snes_frame_counter - s_battle_from) < kOpening;
    PpuSetWidescreenWindowScale(g_ppu, opening ? 0x20 : 0, opening ? 3 : 0);   /* the brightening; WipeLine does the black */
    SpriteSides(s_pic.right, 0);
}

/* After the picture is drawn: the sides that have no art, beside the ground only. The box below stays on black. */
static void BattleSides(void)
{
    if (!InBattle()) { s_band[0] = s_band[1] = 0; s_battle_from = snes_frame_counter; return; }
    int first = -1, last = -1, n = 0;
    for (int y = 0; y < 224; y++) if (s_ground[y]) { if (first < 0) first = y; last = y; n++; }
    if (n >= 64 && last - first + 1 == n && last < 208) { s_band[0] = first; s_band[1] = last + 1; }
    s_pic.show = s_band[1] ? kShow_Battle : kShow_Native;
    s_pic.why = "";
    const int budget = g_ppu->extraLeftRight, h = s_band[1] - s_band[0], w = 256 + 2 * budget;
    if (s_set[kSet_Sides] == kSides_Black || !h || (g_ppu->inidisp & 0x80) || (s_pic.left && s_pic.right)) return;
    const int stride = (int)(g_ppu->renderPitch / 4);
    uint32_t *top = (uint32_t *)&g_ppu->renderBuffer[(size_t)s_band[0] * g_ppu->renderPitch];
    uint32_t small[kBlurH][kBlurW];
    static uint32_t big[224 * kPpuMaxFrameWidth];
    SnesBlurBorders_Compute(top + budget, stride, 256, h, small);
    SnesBlurBorders_Upsample(small, big, w, h);
    for (int y = 0; y < h; y++) {
        uint32_t *row = top + (size_t)y * (size_t)stride;
        const uint32_t *from = big + (size_t)y * (size_t)w;
        if (!s_pic.left) memcpy(row, from, sizeof *row * (size_t)budget);
        if (!s_pic.right) memcpy(row + budget + 256, from + budget + 256, sizeof *row * (size_t)budget);
    }
}

/* A translation with its own code may show the ground behind a see-through battle box and cover the lines below it in
 * black, but only as wide as the original screen. The ground is made to be seen above the box only, so beside the box and
 * below it the sides are black, as they are beside the original's box. */
enum { kBoxTop = 144 };          /* the box begins below this line; a window above it is a message */
static int s_box_line;           /* first line of the box in this picture, 0: none seen */

static void BlackBelow(void)
{
    if (Bof2StockCode() || !InBattle() || !(s_pic.left || s_pic.right)) return;
    const size_t side = g_ppu->extraLeftRight;
    for (int y = s_box_line - 1; s_box_line && y < 224; y++) {
        uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[(size_t)y * g_ppu->renderPitch];
        memset(row, 0, sizeof *row * side);
        memset(row + side + 256, 0, sizeof *row * side);
    }
    for (int y = 223; y > 160; y--) {
        uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[(size_t)y * g_ppu->renderPitch];
        for (int x = 0; x < 256; x++) if (row[side + x] & 0xFFFFFF) return;
        memset(row, 0, sizeof *row * side);
        memset(row + side + 256, 0, sizeof *row * side);
    }
}

/* ---- the frame ---------------------------------------------------------------------------------------------- */

/* The translations with their own code draw a text window's ground with colour math on its lines: the picture tinted blue,
 * or, with their "Opaque" window, no picture at all and the blue alone. The window is as wide as the original screen, but
 * both reach the sides. So such a line is drawn again as the last line without a window was, and the middle put back.
 * A battle's box lies below the ground, where the sides are black: there only the tint goes. */
static void WindowSides(unsigned line)
{
    static struct { uint8_t main, sub, cgwsel, cgadsub; uint16_t fixed; int have, whole, box; } plain;
    if (Bof2StockCode() || line < 1 || line > 224) return;
    Ppu *p = g_ppu;
    int window = (p->cgadsub & 0xE3) == 0x23 && !(p->fixedColor & 0x3FF)
        && (p->screenEnabled[0] == 4 || p->screenEnabled[1] == 4 || (!p->cgwsel && (p->fixedColor & 0x7C00)));
    if (line == 1) { plain.have = plain.box = 0; plain.whole = window; }   /* from the first line on it is the picture's, not a window's */
    /* The blue is taken off two lines after the rest: a map that has colour math of its own shows it there. */
    if (plain.box && plain.have && (p->fixedColor & 0x7C00) && !(p->fixedColor & 0x3FF) && p->fixedColor != plain.fixed) window = 1;
    plain.box = window;
    if (window && !s_box_line && line > kBoxTop && InBattle()) s_box_line = (int)line;
    if (!window) {
        plain.main = p->screenEnabled[0]; plain.sub = p->screenEnabled[1];
        plain.cgwsel = p->cgwsel; plain.cgadsub = p->cgadsub; plain.fixed = p->fixedColor;
        plain.have = 1;
        return;
    }
    if (plain.whole || (!plain.have && !InBattle()) || !(s_pic.left || s_pic.right)) return;
    uint32_t *row = (uint32_t *)&p->renderBuffer[(size_t)(line - 1) * p->renderPitch] + p->extraLeftRight, middle[256];
    const uint8_t main = p->screenEnabled[0], sub = p->screenEnabled[1], select = p->cgwsel, math = p->cgadsub;
    const uint16_t fixed = p->fixedColor;
    memcpy(middle, row, sizeof middle);
    p->cgadsub = 0;
    if (!InBattle()) {
        p->screenEnabled[0] = plain.main; p->screenEnabled[1] = plain.sub;
        p->cgwsel = plain.cgwsel; p->cgadsub = plain.cgadsub; p->fixedColor = plain.fixed;
    }
    ppu_renderRasterLine(p, (int)line);
    p->screenEnabled[0] = main; p->screenEnabled[1] = sub;
    p->cgwsel = select; p->cgadsub = math; p->fixedColor = fixed;
    memcpy(row, middle, sizeof middle);
}

/* A dragon's breath is a pattern all over the screen, on BG2 and BG3, that a window cuts to its shape, and the window begins one column in.
 * One that begins at the edge goes on in the sides, so these lines are drawn again that way, for the sides and that one
 * column. */
static void BreathLine(const Ppu *ppu, unsigned line)
{
    if (!s_effect.on || !(s_pic.left || s_pic.right) || line < 1 || line > 224 || !GroundLine(ppu)) return;
    if (!((ppu->screenWindowed[0] | ppu->screenWindowed[1]) & 2) || !(ppu->windowsel & 0x20)) return;
    const uint8_t l = ppu->window1left, w = ppu->window1right;
    if (l >= w || !(l == 1 || w == 254)) return;
    uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[(size_t)(line - 1) * g_ppu->renderPitch] + g_ppu->extraLeftRight, middle[256];
    memcpy(middle, row, sizeof middle);
    if (l == 1) g_ppu->window1left = 0;
    if (w == 254) g_ppu->window1right = 255;
    const int third = ppu->screenWindowed[1] & 4;
    PpuSetWidescreenLayerClamp(g_ppu, third ? 0x08 : 0x0C);
    PpuSetWidescreenBg3Widen(g_ppu, third ? 1 : 0);
    ppu_renderRasterLine(g_ppu, (int)line);
    PpuSetWidescreenLayerClamp(g_ppu, 0x0C);
    PpuSetWidescreenBg3Widen(g_ppu, 0);
    g_ppu->window1left = l;
    g_ppu->window1right = w;
    memcpy(row + (l == 1), middle + (l == 1), sizeof *row * (size_t)(256 - (l == 1) - (w == 254)));
}

/* The first half of a battle's opening wipe uncovers each line from one edge of the console's screen, with window 2. Here
 * it starts at the edge of the whole width, so until it is half way across some of what is drawn is still covered. */
static void WipeLine(const Ppu *ppu, unsigned line)
{
    if (!InBattle() || !(s_pic.left && s_pic.right) || (unsigned)(snes_frame_counter - s_battle_from) >= kOpening) return;
    if (line < 1 || line > 224 || !GroundLine(ppu) || !(ppu->windowsel & 8) || !(ppu->screenWindowed[0] & 1)) return;
    const int side = ppu->extraLeftRight, wide = 256 + 2 * side, l = ppu->window2left, r = ppu->window2right;
    uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[(size_t)(line - 1) * g_ppu->renderPitch];
    if (l == 0 && r < 128) {
        const int open = (r + 1) * wide / 256;
        memset(row + open, 0, sizeof *row * (size_t)(side + r + 1 - open));
    } else if (r == 255 && l >= 128) {
        const int open = (256 - l) * wide / 256;
        memset(row + side + l, 0, sizeof *row * (size_t)(wide - open - side - l));
    }
}

/* The driver calls this after it has drawn the line. Once the first line decides to widen, it is drawn again with
 * its sides, from the same registers. */
static void Observe(const Ppu *ppu, unsigned line, void *context)
{
    Bof2PanelRecord(ppu, line, context);
    if (line >= 1 && line <= 224) s_ground[line - 1] = (uint8_t)GroundLine(ppu);
    WindowSides(line);
    if (InBattle()) { EffectLine(ppu, line); if (line != kObserveLine) BreathLine(ppu, line); }
    if (line != kObserveLine) { WipeLine(ppu, line); return; }
    FieldPolicy(ppu);
    BattlePolicy(ppu);
    if (s_pic.left || s_pic.right) ppu_renderRasterLine(g_ppu, (int)line);
    if (InBattle()) BreathLine(ppu, line);
    WipeLine(ppu, line);
}

void Bof2WideDrawPpuFrame(void)
{
    if (!g_ppu || !g_ppu->extraLeftRight) {
        Hooks(0);
        s_pic.show = kShow_Native; s_pic.left = s_pic.right = 0; s_pic.why = "off";
        if (!Bof2PanelsWanted()) { Bof2PictureDraw(NULL, NULL); return; }
        Bof2PictureDraw(Bof2PanelRecord, NULL);
        Bof2PanelsDraw();
        return;
    }
    /* Frames run-ahead hides draw nothing and say nothing about the picture. */
    if (!PpuPixelsRequested() || !g_ppu->renderBuffer) { Bof2PictureDraw(NULL, NULL); return; }
    Hooks(1);
    memset(&s_pic, 0, sizeof s_pic);
    s_pic.why = "";
    WsShadowReset();
    PpuSetExtraSideSpace(g_ppu, 0, 0, 0);
    PpuWsSetOamRightHints(g_ppu, NULL);
    PpuWsSetOamLeftHints(g_ppu, NULL);
    PpuWsEnableOamFullX(g_ppu, false);
    PpuSetWidescreenWindowScale(g_ppu, 0, 0);
    const size_t budget = g_ppu->extraLeftRight;
    for (int y = 0; y < 224; y++) {
        uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[(size_t)y * g_ppu->renderPitch];
        memset(row, 0, sizeof *row * budget);
        memset(row + budget + 256, 0, sizeof *row * budget);
    }
    memset(s_ground, 0, sizeof s_ground);
    s_box_line = 0;
    Bof2PictureDraw(Observe, NULL);
    BattleSides();
    BlackBelow();
    Bof2PanelsDraw();
    s_cull_side = s_pic.show == kShow_Field ? (int)budget : 0;
}

void Bof2WideReport(char *out, size_t cap)
{
    static const char *const kShow[] = {"native", "field", "battle"}, *const kBg2[] = {"off", "map", "repeats", "room", "clamped"};
    snprintf(out, cap, "%s %d %d camera=%d,%d bg2=%s misses=%d rooms=%d score=%.1f/%.1f sprites=%d %s", kShow[s_pic.show], s_pic.left, s_pic.right, s_cam[0][0], s_cam[0][1],
             kBg2[s_pic.second], s_pic.misses, s_rooms.have, s_pic.score[0], s_pic.score[1], s_builds[s_build].n, s_pic.why);
}
