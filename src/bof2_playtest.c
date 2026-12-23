/*
 * Playtest diagnostics, after Breath of Fire's src/bof_playtest.c.
 *
 * Off unless a file "diagnostics/on.txt" exists beside the exe. No release has that file or folder
 * (scripts/check_release.py refuses them), nothing in the game or the launcher makes it, and scripts/test_release.py
 * checks that a player's copy stays without. BOF2_DIAG_DIR names another folder, for the tests. When on:
 *
 *   B          a bug mark: mark-<id>.sav (a save state of this moment), mark-<id>.bmp (the picture),
 *              mark-<id>-motion/f000.png ... (the 3 s before it, every second frame) and a MARK line in the
 *              session log. "MARK 3" shows for 1.5 s; play is not paused. Works while the Field Guide or the
 *              settings menu is open too.
 *   N          after a mark: a one-line note box; the text is saved as mark-<id>.txt.
 *   , (comma)  "copy for agent": mark-<id>-prompt.md for the latest mark, also on the clipboard.
 *
 *   session-<t>.txt   the build, the settings, then a line per map change, battle, mark, resume and checkpoint
 *   start-<t>.srm     saves/save.srm as it was at launch
 *   inputs-<t>.txt    player 1's buttons in --input-script form, from power-on. After a rewind, a state load or a
 *                     reset: resume-<t>-<frame>.sav and inputs-<t>-from-<frame>.txt, counted from that load
 *   hashes-<t>.txt    a hash of work RAM once a second, to see where a replay goes another way
 *   check-<t>-<frame>.sav   every 10 minutes of play
 *
 * The keys are read before anything else sees them, so they never reach the game while this is on.
 */
#include "bof2_playtest.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#include <wincrypt.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0755)
#endif
#include "desktop/sdl_compat.h"

#include "common_rtl.h"
#include "host_paths.h"
#include "snes/ppu.h"
#include "snes/snes.h"

extern Ppu *g_ppu;
extern Snes *g_snes;

static unsigned Word(unsigned a) { return g_ram[a] | (unsigned)g_ram[a + 1] << 8; }
static unsigned Map(void) { return Word(0x0C99); }
static unsigned HereX(void) { return g_ram[0x0E50]; }
static unsigned HereY(void) { return g_ram[0x0E51]; }
static int InBattle(void) { return g_ram[0x0C80] == 8; }

static int s_on;
static char s_dir[1100];
static long long s_session;
static FILE *s_log;

static void DiagPath(char *out, size_t n, const char *leaf) { snprintf(out, n, "%s/%s", s_dir, leaf); }

/* ---- input recording ------------------------------------------------ */

static FILE *s_inputs;
static FILE *s_hashes; /* WRAM hash once a second */
static int s_jumping;  /* inside a rewind / state load: log nothing */

static void InputsOpen(void) {
    char path[1200], leaf[64];
    snprintf(leaf, sizeof leaf, "inputs-%lld.txt", s_session);
    DiagPath(path, sizeof path, leaf);
    s_inputs = fopen(path, "w");
    if (s_inputs)
        fprintf(s_inputs, "# player 1 buttons, --input-script format; replay from power-on\n"
                          "# with start-%lld.srm (the SRAM this session started from) as saves/save.srm\n", s_session);
}

static void InputsWrite(FILE *f, uint32_t label, uint16_t w) {
    static const char *const kNames[12] = {"B", "Y", "SELECT", "START", "UP", "DOWN",
                                           "LEFT", "RIGHT", "A", "X", "L", "R"};
    fprintf(f, "%u ", label);
    if (!w) fputc('-', f);
    for (int i = 0, first = 1; i < 12; i++)
        if (w & (1u << i)) { fprintf(f, "%s%s", first ? "" : "+", kNames[i]); first = 0; }
    fputc('\n', f);
}

/* After a rewind, state load or reset the power-on replay is broken, so the
 * first normal frame after one saves resume-<t>-<frame>.sav (this moment)
 * and starts inputs-<t>-from-<frame>.txt, whose frames count from that
 * load: script `loadstate` of the .sav, then that file as --input-script.
 * A rewind jumps every frame while F12 is held; only the point where play
 * carries on is saved. */
static FILE *s_seg;
static uint32_t s_seg_base;

static void InputsResume(uint32_t frame, uint32_t from) {
    char path[1200], sav[96], seg[96];
    snprintf(sav, sizeof sav, "resume-%lld-%u.sav", s_session, frame);
    snprintf(seg, sizeof seg, "inputs-%lld-from-%u.txt", s_session, frame);
    DiagPath(path, sizeof path, sav);
    RtlSaveSnapshot(path);
    if (s_seg) fclose(s_seg);
    DiagPath(path, sizeof path, seg);
    s_seg = fopen(path, "w");
    s_seg_base = frame;
    if (s_seg)
        fprintf(s_seg, "# player 1 buttons from frame %u, counted from the load:\n"
                       "# script `loadstate` of %s, then this file as --input-script\n", frame, sav);
    fprintf(s_inputs, "# JUMP %u -> %u (rewind, state load or reset); continued in %s from %s\n",
            from, frame, seg, sav);
    if (s_log) { fprintf(s_log, "%u RESUME from %u %s %s\n", frame, from, sav, seg); fflush(s_log); }
}

/* Called before each frame: the pad word the engine latched for the frame
 * that just ran is still in input1_currentState. The script numbers that
 * frame snes_frame_counter + 1 (checked: record, replay, identical WRAM). */
static void InputsRecord(void) {
    static int have_last, jumped;
    static uint16_t last;
    static uint32_t last_frame, jump_from;
    if (!s_inputs || !g_snes) return;
    const uint32_t frame = (uint32_t)snes_frame_counter;
    if (frame == 0) return;
    if (last_frame && frame != last_frame + 1) {
        if (!jumped) jump_from = last_frame;
        jumped = 1;
        have_last = 0;
    } else if (jumped) {
        jumped = 0;
        InputsResume(frame, jump_from);
    }
    last_frame = frame;
    s_jumping = jumped;
    if (jumped) return;
    const uint16_t w = (uint16_t)(g_snes->input1_currentState & 0xFFF);
    if (have_last && w == last) return;
    have_last = 1;
    last = w;
    InputsWrite(s_inputs, frame + 1, w);  /* the script counts that frame as counter + 1 */
    if (s_seg) InputsWrite(s_seg, frame + 1 - s_seg_base, w);
    static unsigned lines;
    if ((++lines & 63) == 0) { fflush(s_inputs); if (s_seg) fflush(s_seg); }
}

static void InputsClose(void) {
    if (s_hashes) { fclose(s_hashes); s_hashes = NULL; }
    if (s_seg) { fclose(s_seg); s_seg = NULL; }
    if (s_inputs) { fflush(s_inputs); fclose(s_inputs); s_inputs = NULL; }
}

/* ---- hashes and checkpoints ------------------------------------------- */

static uint32_t WramHash(void) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < 0x20000; i++) h = (h ^ g_ram[i]) * 16777619u;
    return h;
}

static void HashesAndChecks(void) {
    static int last_hash = -1, last_check = -1;
    const int f = snes_frame_counter;
    if (s_jumping || f <= 0) return;
    if (last_hash < 0 || f < last_hash) last_hash = f - (f % 60);
    if (last_check < 0 || f < last_check) last_check = f;
    if (s_hashes && f - last_hash >= 60) {
        last_hash = f - (f % 60);
        fprintf(s_hashes, "%d %08X %03X %02X %02X\n", f, WramHash(), Map(), HereX(), HereY());
    }
    static int every; /* BOF2_DIAG_CHECK_EVERY=frames, for tests of this path */
    if (!every) { const char *e = getenv("BOF2_DIAG_CHECK_EVERY"); every = e && atoi(e) > 0 ? atoi(e) : 36000; }
    if (f - last_check >= every) { /* 10 minutes */
        last_check = f;
        char path[1200], leaf[96];
        snprintf(leaf, sizeof leaf, "check-%lld-%d.sav", s_session, f);
        DiagPath(path, sizeof path, leaf);
        RtlSaveSnapshot(path);
        if (s_log) { fprintf(s_log, "%d CHECK %03X %02X %02X %s\n", f, Map(), HereX(), HereY(), leaf); fflush(s_log); }
    }
}

#ifdef _WIN32
static int FileMd5(const char *path, char out[33]) {
    HCRYPTPROV prov = 0; HCRYPTHASH hash = 0; int ok = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (CryptAcquireContextA(&prov, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(prov, CALG_MD5, 0, 0, &hash)) {
        static unsigned char buf[1 << 16];
        size_t n;
        ok = 1;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0)
            if (!CryptHashData(hash, buf, (DWORD)n, 0)) { ok = 0; break; }
        unsigned char d[16]; DWORD dl = 16;
        if (ok && CryptGetHashParam(hash, HP_HASHVAL, d, &dl, 0))
            for (int i = 0; i < 16; i++) snprintf(out + i * 2, 3, "%02x", d[i]);
        else ok = 0;
    }
    if (hash) CryptDestroyHash(hash);
    if (prov) CryptReleaseContext(prov, 0);
    fclose(f);
    return ok;
}
#else
static int FileMd5(const char *path, char out[33]) { (void)path; (void)out; return 0; }
#endif

static long CopyFileBytes(const char *from, const char *to) {
    FILE *a = fopen(from, "rb");
    if (!a) return -1;
    FILE *b = fopen(to, "wb");
    long total = 0;
    if (b) {
        char buf[8192]; size_t n;
        while ((n = fread(buf, 1, sizeof buf, a)) > 0) { fwrite(buf, 1, n, b); total += (long)n; }
        fclose(b);
    }
    fclose(a);
    return b ? total : -1;
}

static long s_start_srm = -2; /* bytes copied, -1 none */

static void StartSramCopy(void) {
    char from[1100], to[1200], leaf[64];
    snprintf(leaf, sizeof leaf, "start-%lld.srm", s_session);
    DiagPath(to, sizeof to, leaf);
    s_start_srm = snesrecomp_exe_dir_path("saves/save.srm", from, sizeof from) ? CopyFileBytes(from, to) : -1;
}

static void HeaderFile(const char *leaf) {
    char path[1100];
    if (!snesrecomp_exe_dir_path(leaf, path, sizeof path)) return;
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(s_log, "# %s: none\n", leaf); return; }
    char line[512];
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = 0;
        if (!n || line[0] == '#' || line[0] == ';') continue;
        fprintf(s_log, "# %s: %s\n", leaf, line);
    }
    fclose(f);
}

/* Written at the first frame, once the run button and config are read. */
static void SessionHeader(void) {
    if (!s_log) return;
    time_t now = (time_t)s_session;
    char when[64]; strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime(&now));
    fprintf(s_log, "# session %lld, started %s\n", s_session, when);
#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif
    char exe[1100] = "", md5[33] = "?";
#ifdef _WIN32
    GetModuleFileNameA(NULL, exe, sizeof exe);
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (exe[0] && GetFileAttributesExA(exe, GetFileExInfoStandard, &fa)) {
        SYSTEMTIME st; FileTimeToSystemTime(&fa.ftLastWriteTime, &st);
        FileMd5(exe, md5);
        fprintf(s_log, "# build %s, exe %lu bytes, written %04u-%02u-%02u %02u:%02u:%02u UTC, md5 %s\n", SNES_GAME_VERSION,
                (unsigned long)fa.nFileSizeLow, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, md5);
    } else
#endif
        fprintf(s_log, "# build %s\n", SNES_GAME_VERSION);
    if (s_start_srm >= 0) fprintf(s_log, "# start SRAM: start-%lld.srm (%ld bytes, saves/save.srm at launch)\n", s_session, s_start_srm);
    else fprintf(s_log, "# start SRAM: none (no saves/save.srm at launch)\n");
    HeaderFile("config.ini");
    fprintf(s_log, "# frame event map x y - [files] [#mark] (map $0C99, x $0E50, y $0E51)\n");
    fflush(s_log);
}

/* ---- marks ------------------------------------------------------------ */

static int s_mark_pending;
static unsigned s_mark_id;
static unsigned s_mark_n; /* 1, 2, 3 ... in this session */
static int s_mark_where[4]; /* frame, map, x, y */
static int s_title_frames;
static char s_title[256];

static void WriteBmp(const char *path) {
    if (!g_ppu || !g_ppu->renderBuffer) return;
    const int w = 256 + g_ppu->extraFrameLeft + g_ppu->extraFrameRight, h = 224;
    const uint32_t row = (uint32_t)w * 3u, pad = (4u - row % 4u) % 4u, img = (row + pad) * (uint32_t)h;
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint8_t hd[54] = {'B', 'M'};
    const uint32_t fsz = 54 + img;
    memcpy(hd + 2, &fsz, 4);
    hd[10] = 54; hd[14] = 40;
    memcpy(hd + 18, &w, 4);
    memcpy(hd + 22, &h, 4);
    hd[26] = 1; hd[28] = 24;
    memcpy(hd + 34, &img, 4);
    fwrite(hd, 1, 54, f);
    uint8_t *line = malloc(row + pad);
    if (line) {
        memset(line, 0, row + pad);
        for (int y = h - 1; y >= 0; y--) {
            const uint8_t *src = g_ppu->renderBuffer + (size_t)y * g_ppu->renderPitch;
            for (int x = 0; x < w; x++) { /* BGRX in memory -> BGR */
                line[x * 3 + 0] = src[x * 4 + 0];
                line[x * 3 + 1] = src[x * 4 + 1];
                line[x * 3 + 2] = src[x * 4 + 2];
            }
            fwrite(line, 1, row + pad, f);
        }
        free(line);
    }
    fclose(f);
}

static void SetTitle(const char *text) {
    SDL_Window *win = SDL_GetKeyboardFocus();
    if (!win) return;
    if (!s_title[0]) snprintf(s_title, sizeof s_title, "%s", SDL_GetWindowTitle(win));
    SDL_SetWindowTitle(win, text ? text : s_title);
}

/* On-screen confirmation: "MARK n" in a yellow-bordered box at the top of
 * the picture for 1.5 s (the window title is invisible in fullscreen). Drawn
 * into the frame after the screenshot is taken, so the screenshot is clean. */
static int s_banner;
static unsigned s_banner_n;
static const uint8_t kGlyphs[14][7] = { /* 5x7: M A R K, then 0-9 */
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}};
static void Px(int x, int y, uint32_t c) {
    const int w = 256 + g_ppu->extraFrameLeft + g_ppu->extraFrameRight;
    if (x < 0 || y < 0 || x >= w || y >= 224) return;
    memcpy(g_ppu->renderBuffer + (size_t)y * g_ppu->renderPitch + (size_t)x * 4, &c, 4);
}
static void DrawBanner(void) {
    if (!g_ppu || !g_ppu->renderBuffer) return;
    int text[16], len = 0; /* glyph indexes; -1 is a space */
    for (int i = 0; i < 4; i++) text[len++] = i;
    text[len++] = -1;
    char digits[12];
    snprintf(digits, sizeof digits, "%u", s_banner_n);
    for (const char *d = digits; *d && len < 16; d++) text[len++] = 4 + (*d - '0');
    const int scale = 2, bw = len * 6 * scale + 10, bh = 7 * scale + 10;
    const int x0 = (256 + g_ppu->extraFrameLeft + g_ppu->extraFrameRight - bw) / 2, y0 = 6;
    const uint32_t yellow = 0x00FFD400, dark = 0x00101010;
    for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++)
            Px(x0 + x, y0 + y, (x < 2 || y < 2 || x >= bw - 2 || y >= bh - 2) ? yellow : dark);
    for (int g = 0; g < len; g++) {
        if (text[g] < 0) continue;
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 5; c++)
                if (kGlyphs[text[g]][r] & (0x10 >> c))
                    for (int dy = 0; dy < scale; dy++)
                        for (int dx = 0; dx < scale; dx++)
                            Px(x0 + 5 + (g * 6 + c) * scale + dx, y0 + 5 + r * scale + dy, yellow);
    }
}

/* Motion: a mark also keeps the 3 s before it. Every second shown frame goes
 * into a ring (RGB, ~36 MB at 21:9); on a mark the ring is copied and a
 * background thread writes diagnostics/mark-<id>-motion/fNNN.png, oldest
 * first, so play does not hitch. A still cannot show flicker, pop-in or a
 * margin that snaps as the camera moves (2026-12-08: Carl's marks). The PNGs
 * use a small built-in deflate (fixed Huffman, LZ77): pixel art packs to a
 * few tens of KB a frame, so a mark's clip is a few MB, not 36. */
enum { kMotionFrames = 90, kMotionStep = 2 };
typedef struct { uint8_t *rgb; int w; } MotionFrame;
static MotionFrame s_motion[kMotionFrames];
static int s_motion_head, s_motion_count, s_motion_tick;

typedef struct { uint8_t *out; size_t n, cap; uint32_t bits; int nbits; } BitW;
static void BwPut(BitW *b, uint32_t v, int n) {
    b->bits |= v << b->nbits; b->nbits += n;
    while (b->nbits >= 8) {
        if (b->n < b->cap) b->out[b->n] = (uint8_t)b->bits;
        b->n++; b->bits >>= 8; b->nbits -= 8;
    }
}
static void BwHuff(BitW *b, uint32_t code, int len) { /* Huffman codes go MSB first */
    uint32_t r = 0;
    for (int i = 0; i < len; i++) r |= ((code >> i) & 1u) << (len - 1 - i);
    BwPut(b, r, len);
}
static void BwLit(BitW *b, int v) {
    if (v < 144) BwHuff(b, 0x30 + v, 8);
    else if (v < 256) BwHuff(b, 0x190 + v - 144, 9);
    else if (v < 280) BwHuff(b, v - 256, 7);
    else BwHuff(b, 0xC0 + v - 280, 8);
}
static const uint16_t kLBase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t kLExt[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t kDBase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint8_t kDExt[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
static void BwMatch(BitW *b, int len, int dist) {
    int i = 28;
    while (kLBase[i] > len) i--;
    BwLit(b, 257 + i);
    if (kLExt[i]) BwPut(b, (uint32_t)(len - kLBase[i]), kLExt[i]);
    int d = 29;
    while (kDBase[d] > dist) d--;
    BwHuff(b, (uint32_t)d, 5);
    if (kDExt[d]) BwPut(b, (uint32_t)(dist - kDBase[d]), kDExt[d]);
}
/* zlib stream of src into out (cap bytes); returns the length, 0 if it did not fit. */
static size_t Deflate(const uint8_t *src, size_t n, uint8_t *out, size_t cap) {
    enum { kHash = 1 << 15, kWin = 32768, kChain = 24 };
    int32_t *head = malloc(sizeof(int32_t) * kHash), *prev = malloc(sizeof(int32_t) * kWin);
    if (!head || !prev) { free(head); free(prev); return 0; }
    for (int i = 0; i < kHash; i++) head[i] = -1;
    BitW b = {out, 0, cap, 0, 0};
    BwPut(&b, 0x78, 8); BwPut(&b, 0x01, 8);
    BwPut(&b, 1, 1); BwPut(&b, 1, 2);   /* final block, fixed Huffman */
    size_t i = 0;
    while (i < n) {
        int best = 0, dist = 0;
        if (i + 3 <= n) {
            const unsigned h = ((src[i] << 10) ^ (src[i + 1] << 5) ^ src[i + 2]) & (kHash - 1);
            int32_t c = head[h];
            const size_t maxl = n - i < 258 ? n - i : 258;
            for (int k = 0; k < kChain && c >= 0 && i - (size_t)c <= kWin - 1; k++) {
                size_t l = 0;
                while (l < maxl && src[c + l] == src[i + l]) l++;
                if ((int)l > best) { best = (int)l; dist = (int)(i - (size_t)c); if (l == maxl) break; }
                c = prev[c & (kWin - 1)];
            }
        }
        const size_t step = best >= 3 ? (size_t)best : 1;
        if (best >= 3) BwMatch(&b, best, dist); else BwLit(&b, src[i]);
        for (size_t k = 0; k < step; k++, i++)
            if (i + 3 <= n) {
                const unsigned h = ((src[i] << 10) ^ (src[i + 1] << 5) ^ src[i + 2]) & (kHash - 1);
                prev[i & (kWin - 1)] = head[h]; head[h] = (int32_t)i;
            }
    }
    BwLit(&b, 256);
    if (b.nbits) BwPut(&b, 0, 8 - b.nbits);
    uint32_t a = 1, s = 0;
    for (size_t k = 0; k < n; k++) { a = (a + src[k]) % 65521u; s = (s + a) % 65521u; }
    const uint32_t ad = s << 16 | a;
    for (int k = 3; k >= 0; k--) BwPut(&b, (ad >> (8 * k)) & 0xFF, 8);
    free(head); free(prev);
    return b.n <= cap ? b.n : 0;
}
static uint32_t Crc32(uint32_t crc, const uint8_t *p, size_t n) {
    crc = ~crc;
    while (n--) { crc ^= *p++; for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (0xEDB88320u & (0u - (crc & 1))); }
    return ~crc;
}
static void PngChunk(FILE *f, const char *type, const uint8_t *d, size_t n) {
    uint8_t h[8] = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
    memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (n) fwrite(d, 1, n, f);
    uint32_t c = Crc32(Crc32(0, (const uint8_t *)type, 4), d, n);
    const uint8_t t[4] = {(uint8_t)(c >> 24), (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c};
    fwrite(t, 1, 4, f);
}
static void WritePng(const char *path, const uint8_t *rgb, int w, int h) {
    const size_t row = (size_t)w * 3 + 1, raw_n = row * (size_t)h;
    uint8_t *raw = malloc(raw_n), *z = malloc(raw_n + raw_n / 2 + 64);
    FILE *f = raw && z ? fopen(path, "wb") : NULL;
    if (f) {
        for (int y = 0; y < h; y++) {   /* filter "Up": unchanged rows become zeros */
            uint8_t *o = raw + (size_t)y * row;
            const uint8_t *cur = rgb + (size_t)y * w * 3, *up = y ? cur - (size_t)w * 3 : NULL;
            o[0] = 2;
            for (int x = 0; x < w * 3; x++) o[1 + x] = (uint8_t)(cur[x] - (up ? up[x] : 0));
        }
        const size_t zn = Deflate(raw, raw_n, z, raw_n + raw_n / 2 + 64);
        static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
        uint8_t ih[13] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
                          (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h, 8, 2, 0, 0, 0};
        fwrite(sig, 1, 8, f);
        PngChunk(f, "IHDR", ih, 13);
        PngChunk(f, "IDAT", z, zn);
        PngChunk(f, "IEND", NULL, 0);
        fclose(f);
    }
    free(raw); free(z);
}

static void MotionCapture(int force) {
    if (++s_motion_tick % kMotionStep && !force) return;
    const int w = 256 + g_ppu->extraFrameLeft + g_ppu->extraFrameRight;
    MotionFrame *m = &s_motion[s_motion_head];
    if (m->w != w) { free(m->rgb); m->rgb = malloc((size_t)w * 224 * 3); m->w = m->rgb ? w : 0; }
    if (!m->rgb) return;
    for (int y = 0; y < 224; y++) {
        const uint8_t *src = g_ppu->renderBuffer + (size_t)y * g_ppu->renderPitch;
        uint8_t *o = m->rgb + (size_t)y * w * 3;
        for (int x = 0; x < w; x++) { o[3 * x] = src[4 * x + 2]; o[3 * x + 1] = src[4 * x + 1]; o[3 * x + 2] = src[4 * x]; }
    }
    s_motion_head = (s_motion_head + 1) % kMotionFrames;
    if (s_motion_count < kMotionFrames) s_motion_count++;
}
typedef struct { char dir[1200]; int n; MotionFrame f[kMotionFrames]; } MotionJob;
static int MotionThread(void *p) {
    MotionJob *j = p;
    for (int i = 0; i < j->n; i++) {
        char path[1300];
        snprintf(path, sizeof path, "%s/f%03d.png", j->dir, i);
        WritePng(path, j->f[i].rgb, j->f[i].w, 224);
        free(j->f[i].rgb);
    }
    free(j);
    return 0;
}
static void MotionSave(unsigned id) {
    MotionJob *j = calloc(1, sizeof *j);
    if (!j) return;
    char leaf[64];
    snprintf(leaf, sizeof leaf, "mark-%u-motion", id);
    DiagPath(j->dir, sizeof j->dir, leaf);
    make_dir(j->dir);
    for (int i = 0; i < s_motion_count; i++) {
        const MotionFrame *m = &s_motion[(s_motion_head - s_motion_count + i + kMotionFrames) % kMotionFrames];
        uint8_t *c = m->rgb ? malloc((size_t)m->w * 224 * 3) : NULL;
        if (!c) continue;
        memcpy(c, m->rgb, (size_t)m->w * 224 * 3);
        j->f[j->n].rgb = c; j->f[j->n].w = m->w; j->n++;
    }
    SDL_Thread *t = SDL_CreateThread(MotionThread, "bof2-motion", j);
    if (t) SDL_DetachThread(t); else MotionThread(j);
}

/* ---- the three keys ----------------------------------------------------- */

static void Picture(void)   /* the screenshot, the clip and "MARK n" */
{
    char path[1200], leaf[64];
    s_mark_pending = 0;
    snprintf(leaf, sizeof leaf, "mark-%u.bmp", s_mark_id);
    DiagPath(path, sizeof path, leaf);
    WriteBmp(path);
    MotionSave(s_mark_id);
    s_banner = 90;
    s_banner_n = s_mark_n;
}

/* `panel`: what is open over the game, NULL for none. No frame is drawn under a panel, so its picture is the last one. */
static void DoMark(const char *panel)
{
    unsigned id = (unsigned)time(NULL);
    if (id <= s_mark_id) id = s_mark_id + 1;
    s_mark_id = id;
    s_mark_n++;
    s_mark_where[0] = snes_frame_counter; s_mark_where[1] = (int)Map(); s_mark_where[2] = (int)HereX(); s_mark_where[3] = (int)HereY();
    char path[1200], leaf[64], t[96];
    snprintf(leaf, sizeof leaf, "mark-%u.sav", id);
    DiagPath(path, sizeof path, leaf);
    RtlSaveSnapshot(path);
    if (s_log) {
        fprintf(s_log, "%d MARK %03X %02X %02X mark-%u.sav mark-%u.bmp #%u%s%s%s\n", snes_frame_counter, Map(), HereX(), HereY(),
                id, id, s_mark_n, InBattle() ? " battle" : "", panel ? " panel=" : "", panel ? panel : "");
        fflush(s_log);
    }
    if (s_inputs) fflush(s_inputs);
    if (s_hashes) fflush(s_hashes);
    snprintf(t, sizeof t, "Breath of Fire II - MARK %u (map %03X)", s_mark_n, Map());
    SetTitle(t);
    s_title_frames = 120;
    s_mark_pending = 1;     /* the picture is the next one drawn */
    if (panel) Picture();
}

static void DoNote(void)
{
    char path[1200], leaf[64];
    if (!s_mark_id) return;
    snprintf(leaf, sizeof leaf, "mark-%u.txt", s_mark_id);
    DiagPath(path, sizeof path, leaf);
    const char *test = getenv("BOF2_DIAG_NOTE");   /* the tests' note, without the box */
    if (test) {
        FILE *f = fopen(path, "w");
        if (f) { fprintf(f, "%s\n", test); fclose(f); }
    } else {
#ifdef _WIN32
        char q[2600], cmd[4000];
        size_t o = 0;   /* PowerShell single-quoted: ' doubles */
        for (const char *c = path; *c && o + 2 < sizeof q; c++) { if (*c == '\'') q[o++] = '\''; q[o++] = *c; }
        q[o] = 0;
        snprintf(cmd, sizeof cmd,
                 "powershell.exe -NoProfile -WindowStyle Hidden -Command \"Add-Type -AssemblyName Microsoft.VisualBasic; "
                 "$t = [Microsoft.VisualBasic.Interaction]::InputBox('What is wrong at MARK %u?', 'Breath of Fire II mark note'); "
                 "if ($t) { Set-Content -LiteralPath '%s' -Value $t -Encoding UTF8 }\"", s_mark_n, q);
        STARTUPINFOA si = {sizeof si};
        PROCESS_INFORMATION pi;
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
#endif
    }
    if (s_log) { fprintf(s_log, "%d NOTE mark-%u.txt #%u\n", snes_frame_counter, s_mark_id, s_mark_n); fflush(s_log); }
}

static void DoPrompt(void)
{
    char leaf[64], path[1200], note[600] = "", txt[6000];
    const unsigned id = s_mark_id;
    if (!id) return;
    snprintf(leaf, sizeof leaf, "mark-%u.txt", id);
    DiagPath(path, sizeof path, leaf);
    FILE *f = fopen(path, "rb");
    if (f) {
        note[fread(note, 1, sizeof note - 1, f)] = 0;
        fclose(f);
        if (!memcmp(note, "\xEF\xBB\xBF", 3)) memmove(note, note + 3, strlen(note + 3) + 1);
        for (char *e = note + strlen(note); e > note && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ');) *--e = 0;
    }
    snprintf(txt, sizeof txt,
             "Breath of Fire II recomp bug report: MARK %u (session %lld)\n\n"
             "What's wrong: %s\n\n"
             "Where: frame %d, map $%03X, x %d, y %d\n\n"
             "Files (in %s):\n"
             "- mark-%u.sav: save state of the moment\n"
             "- mark-%u.bmp: screenshot\n"
             "- mark-%u-motion/f000.png ... : the 3 s before the mark, every second frame, the last one is the marked frame\n"
             "- session-%lld.txt: build, settings and the MARK line (#%u)\n"
             "- inputs-%lld.txt (+ inputs-%lld-from-*.txt after loads) with start-%lld.srm: replays the session from power-on\n\n"
             "Please: load the save state headless, render it like the screenshot and compare with 4:3 and the clip, find the cause, fix it, and re-render this mark to prove the fix.\n",
             s_mark_n, s_session, note[0] ? note : "(no note: see the screenshot and the clip)",
             s_mark_where[0], s_mark_where[1], s_mark_where[2], s_mark_where[3],
             s_dir, id, id, id, s_session, s_mark_n, s_session, s_session, s_session);
    snprintf(leaf, sizeof leaf, "mark-%u-prompt.md", id);
    DiagPath(path, sizeof path, leaf);
    f = fopen(path, "w");
    if (f) { fputs(txt, f); fclose(f); }
    if (!getenv("BOF2_DIAG_NOTE")) SDL_SetClipboardText(txt);   /* a test leaves the person's clipboard alone */
    char t[96];
    snprintf(t, sizeof t, "Breath of Fire II - MARK %u copied for the agent", s_mark_n);
    SetTitle(t);
    s_title_frames = 180;
    if (s_log) { fprintf(s_log, "%d PROMPT mark-%u-prompt.md #%u\n", snes_frame_counter, id, s_mark_n); fflush(s_log); }
}

int Bof2PlaytestEvent(const SDL_Event *ev)
{
    if (!s_on || (ev->type != SDL_KEYDOWN && ev->type != SDL_KEYUP)) return 0;
    const int key = (int)SNESRECOMP_SDL_EVENT_KEY(*ev);
    if ((key != SDLK_b && key != SDLK_n && key != SDLK_COMMA) || (SNESRECOMP_SDL_EVENT_MOD(*ev) & (KMOD_CTRL | KMOD_ALT))) return 0;
    if (ev->type == SDL_KEYUP || ev->key.repeat) return 1;
    if (key == SDLK_b) DoMark(NULL);
    else if (key == SDLK_n) DoNote();
    else DoPrompt();
    return 1;
}

/* The host keeps the keys to itself while the settings menu or a panel is open, so there B is looked at on every pump. */
void Bof2PlaytestPanelPump(const char *panel)
{
    static int held, test = -1;
    if (!s_on) return;
#if SNESRECOMP_SDL3
    const bool *keys = SDL_GetKeyboardState(NULL);
#else
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
#endif
    int down = keys && keys[SDL_SCANCODE_B];
    if (test < 0) test = getenv("BOF2_DIAG_PANEL_MARK") != NULL;   /* the tests' key press, on the first pump */
    if (test) { test = 0; down = 1; held = 0; }
    if (down && !held) DoMark(panel);
    held = down;
}

/* ---- public ------------------------------------------------------------- */

static void Close(void) { InputsClose(); if (s_log) { fclose(s_log); s_log = NULL; } }

void Bof2PlaytestStart(void)
{
    const char *env = getenv("BOF2_DIAG_DIR");
    if (env && *env) {
        snprintf(s_dir, sizeof s_dir, "%s", env);
        make_dir(s_dir);
        s_on = 1;
    } else {
        char on[1100];
        FILE *probe = snesrecomp_exe_dir_path("diagnostics/on.txt", on, sizeof on) ? fopen(on, "r") : NULL;
        if (probe) {
            fclose(probe);
            s_on = snesrecomp_exe_dir_path("diagnostics", s_dir, sizeof s_dir);
        }
    }
    if (!s_on) return;
    s_session = (long long)time(NULL);
    char path[1200], leaf[64];
    snprintf(leaf, sizeof leaf, "session-%lld.txt", s_session);
    DiagPath(path, sizeof path, leaf);
    s_log = fopen(path, "w");
    StartSramCopy();
    InputsOpen();
    snprintf(leaf, sizeof leaf, "hashes-%lld.txt", s_session);
    DiagPath(path, sizeof path, leaf);
    s_hashes = fopen(path, "w");
    if (s_hashes) fprintf(s_hashes, "# frame fnv1a32(WRAM 128 KiB) map x y, once a second\n");
    atexit(Close);
    fprintf(stderr, "[playtest] diagnostics on: %s\n", s_dir);
}

void Bof2PlaytestBeforeFrame(void)
{
    static int header, map = -1, battle, last_flush;
    if (!s_on) return;
    if (!header) { header = 1; SessionHeader(); }
    InputsRecord();
    HashesAndChecks();
    if ((int)Map() != map || InBattle() != battle) {
        const int was = battle;
        map = (int)Map();
        battle = InBattle();
        if (s_log) {
            fprintf(s_log, "%d %s %03X %02X %02X", snes_frame_counter, battle ? "BATTLE" : was ? "BATTLE-END" : "MAP", map, HereX(), HereY());
            if (battle) fprintf(s_log, " formation %02X", g_ram[0x0CA7]);
            fputc('\n', s_log);
            fflush(s_log);
        }
    }
    if (s_banner > 0) s_banner--;
    if (s_title_frames && --s_title_frames == 0) SetTitle(NULL);
    if (snes_frame_counter - last_flush >= 1800 || snes_frame_counter < last_flush) {
        last_flush = snes_frame_counter;
        if (s_inputs) fflush(s_inputs);
        if (s_hashes) fflush(s_hashes);
    }
}

/* Every picture that is shown; with run-ahead that is the speculative frame's. */
void Bof2PlaytestAfterDraw(void)
{
    if (!s_on || !g_ppu || !g_ppu->renderBuffer || !PpuPixelsRequested()) return;
    MotionCapture(s_mark_pending);
    if (s_mark_pending) Picture();   /* before the banner is drawn, so the picture is clean */
    if (s_banner > 0) DrawBanner();
}
