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
    kShake = 64,             /* a hit or a falling rock moves the picture less than this, px */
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

static int MapOpen(void)
{
    s_map.flags = g_ram[0x0D20];
    for (int layer = 0; layer < 2; layer++) {
        uint16_t count[256] = {0};
        for (unsigned i = 0; i < 256; i++) count[g_ram[0xE000 + (layer << 8) + i]]++;
        s_map.fill[layer] = 0;
        for (unsigned i = 1; i < 256; i++) if (count[i] > count[s_map.fill[layer]]) s_map.fill[layer] = (uint8_t)i;
    }
    s_map.world = W(0x0C99) == 0;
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
                s_rooms.have = n >= 128;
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

static WsShadowSource EmptyProvide(void *context, uint32_t tx, uint32_t ty, uint16_t *entry)
{
    (void)context; (void)tx; (void)ty;
    *entry = s_empty_entry;
    return kWsShadowMarginOverride;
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
    int empty = 0, drawn = 0;
    for (unsigned i = 0; i < 1024; i++) {
        const int c = Flat(ppu, 1, (uint16_t)(ppu->vram[(base + i) & 0x7FFF] & 0x1FFF));
        if (Dark(c)) { empty++; s_empty_entry = ppu->vram[(base + i) & 0x7FFF]; }
        drawn += c == -1;
    }
    return drawn >= 64 && empty >= 256;
}

/* On these maps the ground itself (grass, water, sky, forest, rock) stops in one straight line at the last listed
 * block, where the console's camera never comes. Past it the last four columns go on. Found by looking at every map;
 * no rule tells such an edge from a town wall that really ends there. */
static int RunsOn(int layer)
{
    static const struct { uint16_t map; uint8_t layers; } kMaps[] = {
        {0x00F, 3}, {0x011, 3}, {0x01E, 3}, {0x01F, 2}, {0x021, 3}, {0x062, 2}, {0x06D, 3}, {0x186, 3}, {0x187, 3}, {0x1C1, 1}};
    const unsigned map = W(0x0C99);
    for (unsigned i = 0; i < sizeof kMaps / sizeof *kMaps; i++) if (kMaps[i].map == map) return kMaps[i].layers >> layer & 1;
    return 0;
}

/* s_ends[layer][right][row of blocks]: the last listed block's column where something goes on past it, else kNoEnd. */
enum { kNoEnd = 99 };
static int8_t s_ends[2][2][16];
static uint8_t s_far[2][16];       /* for a far view: the block that goes on, [right][row] */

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

static void EndsUpdate(int layer)
{
    const int side = g_ppu->extraLeftRight, parallax = Parallax(layer);
    memset(s_ends[layer], kNoEnd, sizeof s_ends[layer]);
    if (s_map.world || !(parallax || RunsOn(layer))) return;
    const unsigned fill = s_map.fill[layer];
    for (int k = 0; k <= 1; k++) {
        const unsigned by = (unsigned)(s_cam[layer][1] + k * 223) >> 8 & 15;
        for (int right = 0; right <= 1; right++) {
            const int step = right ? 1 : -1, far = (right ? s_cam[layer][0] + 255 + side : s_cam[layer][0] - side) >> 8;
            int bx = (right ? s_cam[layer][0] + 255 : s_cam[layer][0]) >> 8;
            if (bx > 15 || BlockAt(layer, bx, by) == fill) continue;   /* the console shows the fill itself */
            while (bx != far + step && bx + step >= 0 && bx + step <= 15 && BlockAt(layer, bx + step, by) != fill) bx += step;
            const unsigned block = BlockAt(layer, bx, by);
            s_ends[layer][right][by] = (int8_t)bx;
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
        const int bx = tx >> 5, l = s_ends[layer][0][y >> 5], r = s_ends[layer][1][y >> 5];
        const int west = l != kNoEnd && bx < l, east = r != kNoEnd && bx > r;
        if (west || east) {
            /* A far view goes on with a whole block, the ground with its last four columns. */
            *entry = Parallax(layer) ? Word(MetaIn(s_far[east][y >> 5], (x >> 1) & 15, (y >> 1) & 15), x, y)
                                     : Entry(layer, (unsigned)(west ? l * 32 : r * 32 + 24) + (x & 7), y);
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
    if (!Patch(layer, x, y, entry)) *entry = Entry(layer, x, y);
    return kWsShadowExact;
}

/* The layer's camera for this picture: work RAM's, moved to the phase of the scroll the picture really has (work
 * RAM can already be the next frame's). Only the last three bits compare: where a map's column 0 lies in the
 * tilemap ring depends on where the map was entered. */
static struct { uint32_t scene; int known, x, y; } s_ring[2];   /* camera minus scroll, of the last proven picture */

static void Camera(const Ppu *ppu, int layer, uint32_t scene)
{
    const unsigned at = 0x0D34 + 8u * (unsigned)layer, off = 0x0E57 + 4u * (unsigned)layer;
    const int x = ((W(at) >> 4) - 0x78 + W(off)) & kMapMask, y = ((W(at + 2) >> 4) - 0x68 + W(off + 2)) & kMapMask;
    s_cam[layer][0] = (x + ((((int)ppu->hScroll[layer] - x) + 4) & 7) - 4) & kMapMask;
    s_cam[layer][1] = (y + ((((int)ppu->vScroll[layer] - y) + 4) & 7) - 4) & kMapMask;
    /* A shaking screen moves the scroll by 8 pixels or more without the camera, and then the last three bits point to the
     * wrong tile. Within one stay on a map the camera and the scroll keep their distance, so that one decides. */
    if (!s_ring[layer].known || s_ring[layer].scene != scene) return;
    const int dx = (((int)ppu->hScroll[layer] + s_ring[layer].x - x + 256) & 511) - 256;
    const int dy = (((int)ppu->vScroll[layer] + s_ring[layer].y - y + 128) & 255) - 128;
    if (dx < -kShake || dx > kShake || dy < -kShake || dy > kShake) return;
    s_cam[layer][0] = (x + dx) & kMapMask;
    s_cam[layer][1] = (y + dy) & kMapMask;
}

static void CameraProven(const Ppu *ppu, int layer, uint32_t scene, int proven)
{
    s_ring[layer].scene = scene;
    s_ring[layer].known = proven;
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
        if (b && field && (t < -32 || t > 255) && HiddenRoom(t + 8, (g_ppu->oam[2 * s] >> 8) + 8)) t = -1024;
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

static void FieldPolicy(const Ppu *ppu)
{
    const unsigned on = ppu->screenEnabled[0] | ppu->screenEnabled[1];
    if ((ppu->inidisp & 0x80) || !(ppu->inidisp & 15)) { s_rooms.dark = 1; s_pic.why = "black"; return; }
    if (InBattle()) { s_pic.why = "battle"; return; }
    if ((ppu->bgmode & 7) != 1 || ppu->bgXsc[0] != 0x4D || !(on & 1)) { s_pic.why = "not a map picture"; return; }
    if (g_ram[0x0D20] & 8) { s_pic.why = "one-screen picture"; return; }
    if (!MapOpen()) { s_pic.why = "no map data"; return; }
    if (!s_guard[0]) for (int i = 0; i < 2; i++) if (!(s_guard[i] = WsGuardCreate(&(WsGuardConfig){23, 46, 1, false}))) return;
    const uint32_t scene = W(0x0D96) | (uint32_t)W(0x0C99) << 16;
    const int second = (on & 2) && ppu->bgXsc[1] == 0x55 && (s_map.flags & 6) == 2;   /* BG2 is map too */
    int proof[2] = {0, 0};
    WsGuardStats st;
    Camera(ppu, 0, scene);
    if (second) Camera(ppu, 1, scene);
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
    if (!proof[0]) { s_pic.why = "picture differs from the map"; return; }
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
        WsShadowSetWorldProvider(layer, WsGuardProvide, s_guard[layer], false);
        WsShadowSetBlankTile(layer, -1);
    }
    if (s_pic.second == kBg2_Room) {
        WsShadowSetWorld(1, ppu->hScroll[1] + kBias, ppu->vScroll[1] + kBias);
        WsShadowSetScroll(1, ppu->hScroll[1], ppu->vScroll[1]);
        WsShadowSetWorldProvider(1, EmptyProvide, NULL, false);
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

static int GroundLine(const Ppu *ppu)
{
    return (ppu->bgmode & 7) == 1 && !(ppu->inidisp & 0x80) && (ppu->bgXsc[0] & 0xFC) == 0x4C &&
           ((ppu->screenEnabled[0] | ppu->screenEnabled[1]) & 1);
}

/* The sides of this ground, from the table made ahead of time (bof2_battle_sides.c), or else from the toolkit's solver,
 * which draws a ground the table does not know (a hack's) well enough most of the time. */
static uint16_t s_side[2][kBattleSideMaxRows][kWsPictureMaxSide];   /* [left, right][row][columns from the picture out] */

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
 * of the picture row they are a copy of (walls repeat), or of the nearest one. */
static int s_side_row[64], s_side_rows;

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
    }
}

static WsShadowSource BattleProvide(void *context, uint32_t tx, uint32_t ty, uint16_t *entry)
{
    (void)context;
    /* Override, not MarginOverride: when a hit shakes the ground, the tile across the edge is a side tile. */
    const int x = (int)tx - (kBias >> 3), out = x < 0 ? -1 - x : x - 32;
    if (out < 0 || out >= kBattleSideCols) return kWsShadowMiss;
    const int y = s_side_row[((int)ty - (kBias >> 3)) & (s_side_rows - 1)];
    *entry = s_side[x >= 0][y][out];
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
    const int high = GroundRows(ppu) * 8, scroll = ppu->vScroll[0] & (high - 1);
    int y = ((scroll - first * 8 + high / 2) & (high - 1)) - high / 2;
    if (!key || (!whole && (y < -16 || y > 16)) || GroundMap(ppu, first) != key) {
        first = ((scroll + 4) >> 3) & (GroundRows(ppu) - 1);
        uint64_t map = GroundMap(ppu, first);
        const Bof2BattleSides *made = FindSides(ppu, &first, &map);
        key = 0;
        score[0] = score[1] = 0;
        if (made) ReadSides(ppu, made);
        else {
            if (!WsPictureExtendLayer(ppu, 0, 4, 0, first, 32, kBattleSideRows, kBattleSideCols, &s_ext)) return;
            for (int r = 0; r < kBattleSideRows; r++) for (int c = 0; c < kBattleSideCols; c++) {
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
    const int x = ((ppu->hScroll[0] + 256) & 511) - 256;
    WsShadowSetWorld(0, (uint32_t)(x + kBias), (uint32_t)(y + kBias));
    WsShadowSetScroll(0, ppu->hScroll[0], ppu->vScroll[0]);
    WsShadowSetWorldProvider(0, BattleProvide, NULL, true);
    WsShadowSetBlankTile(0, -1);
    WsShadowFrame(g_ppu);
    PpuSetExtraSideSpace(g_ppu, s_pic.left, s_pic.right, 0);
    PpuSetWidescreenLayerClamp(g_ppu, 0x0E);
    SpriteSides(s_pic.right, 0);
}

/* After the picture is drawn: the sides that have no art, beside the ground only. The box below stays on black. */
static void BattleSides(void)
{
    if (!InBattle()) { s_band[0] = s_band[1] = 0; return; }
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

/* A translation with its own code may show the ground behind a see-through battle window and cover the lines below it in
 * black, but only as wide as the original screen. Those lines are black at the sides too. */
static void BlackBelow(void)
{
    if (Bof2StockCode() || !InBattle() || !(s_pic.left || s_pic.right)) return;
    const size_t side = g_ppu->extraLeftRight;
    for (int y = 223; y > 160; y--) {
        uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[(size_t)y * g_ppu->renderPitch];
        for (int x = 0; x < 256; x++) if (row[side + x] & 0xFFFFFF) return;
        memset(row, 0, sizeof *row * side);
        memset(row + side + 256, 0, sizeof *row * side);
    }
}

/* ---- the frame ---------------------------------------------------------------------------------------------- */

/* The translations with their own code tint the picture blue on the lines of a text window, and only there. The window is
 * as wide as the original screen, so the sides go without the tint: such a line is drawn again without it and the middle
 * put back. */
static void WindowTint(unsigned line)
{
    static int whole;              /* the first line has it too: then it is the picture's, not a window's */
    const int tint = !g_ppu->cgwsel && (g_ppu->cgadsub & 0xE3) == 0x23 && (g_ppu->fixedColor & 0x7C00) && !(g_ppu->fixedColor & 0x3FF);
    if (line == 1) whole = tint;
    if (!tint || whole || Bof2StockCode() || line > 224 || !(s_pic.left || s_pic.right)) return;
    uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[(size_t)(line - 1) * g_ppu->renderPitch] + g_ppu->extraLeftRight, middle[256];
    const uint8_t math = g_ppu->cgadsub;
    memcpy(middle, row, sizeof middle);
    g_ppu->cgadsub = 0;
    ppu_renderRasterLine(g_ppu, (int)line);
    g_ppu->cgadsub = math;
    memcpy(row, middle, sizeof middle);
}

/* The driver calls this after it has drawn the line. Once the first line decides to widen, it is drawn again with
 * its sides, from the same registers. */
static void Observe(const Ppu *ppu, unsigned line, void *context)
{
    Bof2PanelRecord(ppu, line, context);
    if (line >= 1 && line <= 224) s_ground[line - 1] = (uint8_t)GroundLine(ppu);
    WindowTint(line);
    if (line != kObserveLine) return;
    FieldPolicy(ppu);
    BattlePolicy(ppu);
    if (s_pic.left || s_pic.right) ppu_renderRasterLine(g_ppu, (int)line);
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
    const size_t budget = g_ppu->extraLeftRight;
    for (int y = 0; y < 224; y++) {
        uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[(size_t)y * g_ppu->renderPitch];
        memset(row, 0, sizeof *row * budget);
        memset(row + budget + 256, 0, sizeof *row * budget);
    }
    memset(s_ground, 0, sizeof s_ground);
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
