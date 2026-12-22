/* GBA portraits, from the player's own files (docs/GBA.md).
 *
 * SNES side. Row 60 of the picture table at $DC:7800 is the sheet of 18 faces ($1D:AD7E, 9213 bytes packed, $2400
 * unpacked); row 88 is the young hero, not packed. The unpacker is $C0:4E40: two escape bytes, then for every 16 bytes
 * either "escape 1 and 16 plain bytes" or "a common byte, a 16-bit mask, and the bytes that differ". A face is 4x4
 * tiles in two halves of 4x2, sixteen tiles to a row. Each face has a palette of its own; the young hero borrows the
 * grown one's, and four half-changed members have one of theirs over an unchanged face.
 *
 * GBA side (USA ROM): 24 faces of 32x32 from $384DB0, 4 bits a pixel, and their 24 palettes from $387DB0, in the order
 * of the SNES game's own table of forms at $81:8EE5. That gives each face its partner; GoodLuckTrying's portrait patch
 * for the SNES game (with Zarby89 and abyssonym) uses the same ones, and showed which places in the SNES ROM to fill.
 *
 * Everything goes into the loaded cartridge image (bof2_romedit.h), so the game itself draws the faces everywhere. */
#include "bof2_gba.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif

#include "bof2_lang.h"
#include "bof2_options.h"
#include "bof2_romedit.h"
#include "host_main.h"
#include "sha256.h"
#include "snes_settings_menu.h"

/* stb_image, built into the engine for its shaders: plain inflate, for a patch still in its zip. */
extern int stbi_zlib_decode_noheader_buffer(char *out, int out_size, const char *in, int in_size);

enum {
    GBA_SIZE = 4194304, FACES = 24, GBA_FACES = 0x384DB0, GBA_PALETTES = 0x387DB0,
    SHEET = 0x1DAD7E, SHEET_ROOM = 9213, SHEET_SIZE = 0x2400, SHEET_FACES = 18,
    YOUNG = 0x1E2B38, YOUNG_SLOT = 9, PATCH_MOST = 65536, PATCH_CRC = 0xD9872A08
};
typedef enum { NOT_SET, GOOD, MISSING, WRONG } State;

/* Which GBA face each of the sheet's places gets, and where its palette is. */
static const uint8 kSlot[SHEET_FACES] = { 0, 1, 2, 3, 4, 6, 5, 7, 8, 17, 18, 13, 19, 16, 15, 12, 11, 14 };
static uint32 PaletteAt(int face) { return face < 4 ? 0x86F80 + 32 * face : 0x874E0 + 32 * (face - 4); }
enum { HALF_PALETTES = 0x88E60, HALF_SLOT = 20, HALVES = 4 };

/* What the original has in these places, so that another ROM (a translation with its own faces) is left alone. */
static const struct { uint32 at, size, crc; } kPlace[] = {
    { 0x86F80, 0x80, 0x5933D8E7 }, { 0x874E0, 0x1C0, 0x6FF0B890 }, { HALF_PALETTES, 0x80, 0x77242FF9 },
    { SHEET, SHEET_ROOM, 0x6B8FB452 }, { YOUNG, 0x300, 0x0D4AFC83 } };

static uint8 s_faces[FACES][512], *s_patch;
static uint16 s_palette[FACES][16];
static uint32 s_patch_size;
static State s_rom_state, s_patch_state;

static uint16 W(const uint8 *p) { return (uint16)(p[0] | p[1] << 8); }
static uint32 L(const uint8 *p) { return W(p) | (uint32)W(p + 2) << 16; }
static void Put(uint8 *p, unsigned v) { p[0] = (uint8)v; p[1] = (uint8)(v >> 8); }

static uint32 Crc(const uint8 *p, size_t n)
{
    uint32 c = ~0u;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); }
    return ~c;
}

/* ---- colours ---- */

/* "Corrected": the GBA screen's colours, the sRGB profile of libretro's gba-color shader (Pokefan531 and hunterk, public
 * domain), as in Breath of Fire 1's src/bof_gbaui.c. The art was made for that dark screen and is glaring on ours. */
uint16 Bof2GbaColor(uint16 c)
{
    static const double kMix[3][3] = { { 0.905, 0.195, -0.10 }, { 0.10, 0.65, 0.25 }, { 0.1575, 0.1425, 0.70 } };
    double in[3];
    unsigned out = 0;
    if (!g_bof2_opt[OPT_GBA_COLORS]) return c & 0x7FFF;
    for (int i = 0; i < 3; i++) in[i] = pow((c >> 5 * i & 31) / 31.0, 2.2);
    for (int i = 0; i < 3; i++) {
        double v = (kMix[i][0] * in[0] + kMix[i][1] * in[1] + kMix[i][2] * in[2]) * 0.91;
        v = v < 0 ? 0 : v > 1 ? 1 : v;
        out |= (unsigned)(pow(v, 1 / 2.2) * 31 + 0.5) << 5 * i;
    }
    return (uint16)out;
}

/* ---- the two files ---- */

static uint8 *ReadFile8(const char *path, uint32 most, uint32 *size)
{
#ifdef _WIN32
    wchar_t w[1024];
    FILE *f = MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1024) > 0 ? _wfopen(w, L"rb") : NULL;
#else
    FILE *f = fopen(path, "rb");
#endif
    if (!f) return NULL;
    uint8 *p = malloc(most + 1);
    *size = p ? (uint32)fread(p, 1, most + 1, f) : 0;
    fclose(f);
    return p;
}

static State LoadRom(const char *path)
{
    static const uint8 kSha[32] = { 0xEA, 0x3B, 0x2E, 0x4C, 0x8D, 0x0D, 0x8B, 0xC9, 0xFF, 0x2F, 0x3E, 0xFF, 0x7B, 0x62, 0xCC, 0x94,
        0xD9, 0x14, 0x76, 0x4E, 0x5D, 0xE3, 0xA3, 0x25, 0x6A, 0x93, 0x36, 0x6A, 0x59, 0x70, 0xA8, 0x21 };
    uint8 sha[32];
    uint32 size;
    Bof2GbaUiLoad(NULL);
    if (!*path) return NOT_SET;
    uint8 *rom = ReadFile8(path, GBA_SIZE, &size);
    if (!rom) return MISSING;
    State st = WRONG;
    if (size == GBA_SIZE && !memcmp(rom + 0xAC, "AB2E", 4)) {
        sha256_compute(rom, GBA_SIZE, sha);
        if (!memcmp(sha, kSha, 32)) st = GOOD;
    }
    if (st == GOOD) {
        memcpy(s_faces, rom + GBA_FACES, sizeof s_faces);
        for (int f = 0; f < FACES; f++)
            for (int c = 0; c < 16; c++) s_palette[f][c] = W(rom + GBA_PALETTES + 32 * f + 2 * c) & 0x7FFF;
    }
    Bof2GbaUiLoad(st == GOOD ? rom : NULL);
    free(rom);
    return st;
}

/* The patch itself, or the zip it comes in: the member with the USA patch's CRC. */
static uint8 *FindPatch(uint8 *file, uint32 size)
{
    if (size < PATCH_MOST && Crc(file, size) == PATCH_CRC) { s_patch_size = size; return file; }
    uint8 *found = NULL;
    for (uint32 i = 0; i + 46 <= size && !found; i++) {
        const uint8 *d = file + i;
        if (memcmp(d, "PK\1\2", 4) || L(d + 16) != PATCH_CRC) continue;
        const uint32 packed = L(d + 20), plain = L(d + 24), head = L(d + 42);
        if (plain >= PATCH_MOST || head > size - 30 || memcmp(file + head, "PK\3\4", 4)) continue;
        const uint32 at = head + 30 + W(file + head + 26) + W(file + head + 28);
        if (at > size || packed > size - at || !(found = malloc(plain))) continue;
        /* The reader wants a zlib checksum after the data; the zip's next bytes do as well, the CRC below decides. */
        const uint32 in = packed + 8 < size - at ? packed + 8 : size - at;
        int n = -1;
        if (W(d + 10) == 8) n = stbi_zlib_decode_noheader_buffer((char *)found, (int)plain, (const char *)file + at, (int)in);
        else if (W(d + 10) == 0 && packed == plain) { memcpy(found, file + at, plain); n = (int)plain; }
        if (n != (int)plain || Crc(found, plain) != PATCH_CRC) { free(found); found = NULL; }
        s_patch_size = plain;
    }
    free(file);
    return found;
}

static State LoadPatch(const char *path)
{
    uint32 size;
    if (!*path) return NOT_SET;
    uint8 *file = ReadFile8(path, 4 << 20, &size);
    if (!file) return MISSING;
    uint8 *patch = FindPatch(file, size);
    if (!patch) return WRONG;
    free(s_patch);
    s_patch = patch;
    return GOOD;
}

/* ---- the pictures ---- */

/* Pack the sheet the way $C0:4E40 unpacks it. 0 if it does not fit. */
static uint32 Pack(const uint8 *in, uint32 size, uint8 *out, uint32 room)
{
    uint8 used[256] = { 0 }, common[SHEET_SIZE / 16], esc[2];
    uint32 n = 2;
    for (uint32 b = 0; b < size / 16; b++) {
        int best = 0;
        for (int i = 0; i < 16; i++) {
            int same = 0;
            for (int k = 0; k < 16; k++) same += in[16 * b + k] == in[16 * b + i];
            if (same > best) { best = same; common[b] = in[16 * b + i]; }
        }
        used[common[b]] = 1;
    }
    for (int v = 0, k = 0; k < 2; v++) {
        if (v == 256) return 0;
        if (!used[v]) esc[k++] = (uint8)v;
    }
    memcpy(out, esc, 2);
    for (uint32 b = 0; b < size / 16; b++, in += 16) {
        unsigned mask = 0, differ = 0;
        for (int i = 0; i < 16; i++) if (in[i] != common[b]) { mask |= 0x8000u >> i; differ++; }
        if (n + 19 > room) return 0;
        if (differ > 14) { out[n++] = esc[0]; memcpy(out + n, in, 16); n += 16; continue; }
        out[n++] = common[b]; out[n++] = (uint8)(mask >> 8); out[n++] = (uint8)mask;
        for (int i = 0; i < 16; i++) if (in[i] != common[b]) out[n++] = in[i];
    }
    return n;
}

/* One face as SNES tiles, into a sheet sixteen tiles wide. */
static void Draw(uint8 *sheet, int first, int slot, const uint8 swap[16])
{
    for (int t = 0; t < 16; t++) {
        const int row = t / 4, tile = first + row / 2 * 4 + t % 4 + 16 * (row % 2);
        const uint8 *g = s_faces[slot] + 32 * t;
        uint8 *o = sheet + 32 * tile;
        memset(o, 0, 32);
        for (int i = 0; i < 64; i++) {
            const uint8 v = swap[g[i / 2] >> 4 * (i & 1) & 15];
            for (int p = 0; p < 4; p++) if (v >> p & 1) o[p / 2 * 16 + i / 8 * 2 + (p & 1)] |= 0x80 >> i % 8;
        }
    }
}

static void PutPalette(uint8 *rom, uint32 at, int slot)
{
    for (int c = 1; c < 16; c++) Put(rom + at + 2 * c, Bof2GbaColor(s_palette[slot][c]));   /* colour 0 is see-through */
}

static void FromRom(uint8 *rom)
{
    static uint8 sheet[SHEET_SIZE], packed[SHEET_ROOM];
    uint8 same[16], close[16];
    for (int i = 0; i < 16; i++) same[i] = (uint8)i;
    for (int f = 0; f < SHEET_FACES; f++) Draw(sheet, f / 2 * 32 + f % 2 * 8, kSlot[f], same);
    const uint32 n = Pack(sheet, SHEET_SIZE, packed, SHEET_ROOM);
    if (!n) { fprintf(stderr, "[gba] ERROR: the faces do not fit\n"); return; }
    memcpy(rom + SHEET, packed, n);
    for (int f = 0; f < SHEET_FACES; f++) PutPalette(rom, PaletteAt(f), kSlot[f]);
    for (int h = 0; h < HALVES; h++) PutPalette(rom, HALF_PALETTES + 32 * h, HALF_SLOT + h);
    /* The young hero wears the grown one's palette here: the nearest of its colours. */
    close[0] = 0;
    for (int i = 1; i < 16; i++) {
        int best = 1 << 30;
        for (int k = 1; k < 16; k++) {
            int d = 0;
            for (int s = 0; s < 15; s += 5) {
                const int e = (s_palette[YOUNG_SLOT][i] >> s & 31) - (s_palette[0][k] >> s & 31);
                d += e * e;
            }
            if (d < best) { best = d; close[i] = (uint8)k; }
        }
    }
    Draw(rom + YOUNG, 0, YOUNG_SLOT, close);
}

static void FromPatch(uint8 *rom, uint32 size)
{
    const uint8 *p = s_patch + 5, *end = s_patch + s_patch_size;
    while (p + 5 <= end && memcmp(p, "EOF", 3)) {
        const uint32 at = (uint32)p[0] << 16 | p[1] << 8 | p[2];
        uint32 n = p[3] << 8 | p[4];
        const int run = !n;
        p += 5;
        if (run) { if (p + 3 > end) return; n = p[0] << 8 | p[1]; p += 2; }
        if (at + n > size || p + (run ? 1 : n) > end) return;
        if (run) memset(rom + at, *p, n); else memcpy(rom + at, p, n);
        p += run ? 1 : n;
    }
}

static int Stock(const uint8 *rom)
{
    for (int i = 0; i < (int)(sizeof kPlace / sizeof kPlace[0]); i++)
        if (Crc(rom + kPlace[i].at, kPlace[i].size) != kPlace[i].crc) return 0;
    return 1;
}

static void Fill(uint8 *rom, uint32 size)
{
    if (!g_bof2_opt[OPT_PORTRAITS] || !Bof2StockCode()) return;
    if (s_rom_state != GOOD && s_patch_state != GOOD) {
        fprintf(stderr, "[gba] portraits: no GBA ROM or patch, the SNES ones stay\n");
        return;
    }
    if (size < 0x1E3000 || !Stock(rom)) { fprintf(stderr, "[gba] portraits: this ROM has other faces, left alone\n"); return; }
    if (s_rom_state == GOOD) FromRom(rom); else FromPatch(rom, size);
    fprintf(stderr, "[gba] portraits: from the %s\n", s_rom_state == GOOD ? "GBA ROM" : "patch");
}

/* ---- settings ---- */

static const char *const kState[] = { "NOT SET", "VERIFIED", "NOT FOUND", "NOT THE USA ONE" };
static char s_label[2][48];

static void Label(void)
{
    snprintf(s_label[0], sizeof s_label[0], "GBA ROM: %s", kState[s_rom_state]);
    snprintf(s_label[1], sizeof s_label[1], "PORTRAIT PATCH: %s", kState[s_patch_state]);
}

static void Use(int patch, const char *path)
{
    if (patch) s_patch_state = LoadPatch(path); else s_rom_state = LoadRom(path);
    const State st = patch ? s_patch_state : s_rom_state;
    if (st != NOT_SET) fprintf(stderr, "[gba] %s: %s\n", patch ? "portrait patch" : "GBA ROM", kState[st]);
    Label();
}

static const char *const kKey[2] = { "GbaRom", "PortraitPatch" };

void Bof2GbaStart(void)
{
    char path[1024];
    for (int i = 0; i < 2; i++)
        Use(i, snesrecomp_desktop_config_get("Gameplay", kKey[i], path, sizeof path) ? path : "");
    Bof2RomEditAdd(Fill);
}

int Bof2GbaVerified(void) { return s_rom_state == GOOD; }

#ifdef _WIN32
static void Choose(void *ud)
{
    const int patch = (int)(intptr_t)ud;
    wchar_t file[1024] = L"";
    char path[1024];
    OPENFILENAMEW o = { .lStructSize = sizeof o, .lpstrFile = file, .nMaxFile = 1024,
        .lpstrFilter = patch ? L"Portrait patch (*.ips, *.zip)\0*.ips;*.zip\0" : L"GBA ROM (*.gba)\0*.gba\0",
        .lpstrTitle = patch ? L"Your copy of the GBA Portraits patch" : L"Your Breath of Fire II (USA) GBA ROM",
        .Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR };
    if (!GetOpenFileNameW(&o) || WideCharToMultiByte(CP_UTF8, 0, file, -1, path, sizeof path, NULL, NULL) <= 0) return;
    Use(patch, path);
    if ((patch ? s_patch_state : s_rom_state) == GOOD) snesrecomp_desktop_config_set("Gameplay", kKey[patch], path);
    Bof2RomEditRequest();
}
#endif

int Bof2GbaRows(int page)
{
#ifdef _WIN32
    static const char *const kHelp[2] = {
        "Your own Breath of Fire II (USA) for Game Boy Advance. Read each time, never copied.",
        "Instead of the ROM: your copy of GBA Portraits 1.2 by GoodLuckTrying, the USA .ips or its zip." };
    for (int i = 0; i < 2; i++)
        snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Action, .label = s_label[i], .action = Choose,
            .ud = (void *)(intptr_t)i, .help = kHelp[i], .page = page });
    return 2;
#else
    (void)page;
    return 0;
#endif
}

#if BOF2_TEST_TOOLS
int Bof2GbaTest(const char *args, char *out, size_t cap)
{
    if (!strncmp(args, "rom ", 4) || !strncmp(args, "patch ", 6)) {
        const int patch = *args == 'p';
        const char *path = args + (patch ? 6 : 4);
        Use(patch, strcmp(path, "-") ? path : "");
        Bof2RomEditRequest();
    }
    snprintf(out, cap, "%s, %s", s_label[0], s_label[1]);
    return 1;
}
#endif
