/* The Field Guide's record: what the player has seen, met and written down, and where that is kept.
 *
 * Recorded once per real frame, never in a run-ahead frame:
 *   - tiles: the 16x16 tiles whose middle is inside the 256x224 picture (BG1's corner is $0E53/$0E55), whatever shape
 *     the window has, so the map is a fact about the playthrough and not about the display;
 *   - maps entered, enemies met and beaten (the battle's six enemy blocks at $7E:1400), and the player's own notes.
 *
 * Kept in three places, like the game's own progress: live here; in "<save file>.fieldguide", one record per save slot,
 * tied to the slot's content by its SHA-256; and in save states and rewind, as a chunk after the frame driver's.
 * Nothing is written to the game's memory. Off: no hook, no recording, no chunk in a save state. */
#include "bof2_fieldguide.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "beam_frame_driver.h"
#include "bof2_lang.h"
#include "bof2_options.h"
#include "bof2_saveslots.h"
#include "common_rtl.h"
#include "desktop/config.h"
#include "desktop/sdl_compat.h"
#include "host_main.h"
#include "host_paths.h"
#include "runner_input.h"
#include "sha256.h"
#include "snes/ppu.h"
#include "snes/saveload.h"
#include "snes_osd.h"
#include "snes_overlay_draw.h"
#include "snes_settings_menu.h"

static uint16 W(uint32 a) { return (uint16)(g_ram[a] | g_ram[a + 1] << 8); }
static int On(void) { return g_bof2_opt[OPT_GUIDE]; }

/* ================================================================================ the record */

const char *const kFgNoteKinds[FG_NOTE_KINDS] = {
    "Come back later", "Closed door", "Chest out of reach", "Someone to see", "Store", "Hunting or fishing",
    "Strong enemy", "Look around here",
};

typedef struct Block { uint16 map; uint8 at; uint8 bits[32]; int next; } Block;   /* 16x16 tiles of one map */
typedef struct Record {
    uint8 entered[GD_MAPS / 8 + 1], met[GD_ENEMIES / 8], beaten[GD_ENEMIES / 8];
    uint8 look[GD_MAPS][4];    /* the screen registers there: how its layers are mixed */
    uint8 chests[32];          /* the game's chest flags when this was last touched: which playthrough it is */
    uint16 kills[GD_ENEMIES];
    uint16 last_area;
    FgNote note[FG_NOTES];
    int notes;
    Block *block;
    int blocks, room;
    int first[GD_MAPS];        /* 1 + index into block */
} Record;
static Record s_live;

static void Clear(Record *r) { free(r->block); memset(r, 0, sizeof *r); }

static int Bit(const uint8 *b, int i) { return b[i >> 3] >> (i & 7) & 1; }
static void SetBit(uint8 *b, int i) { b[i >> 3] |= (uint8)(1u << (i & 7)); }

static Block *Find(Record *r, int map, int at, int make)
{
    if (map < 0 || map >= GD_MAPS) return NULL;
    for (int i = r->first[map]; i; i = r->block[i - 1].next) if (r->block[i - 1].at == at) return &r->block[i - 1];
    if (!make || r->blocks == 0xFFFF) return NULL;   /* the record counts them in 16 bits */
    if (r->blocks == r->room) {
        const int room = r->room ? r->room * 2 : 64;
        Block *more = (Block *)realloc(r->block, (size_t)room * sizeof(Block));
        if (!more) return NULL;
        r->block = more; r->room = room;
    }
    Block *b = &r->block[r->blocks++];
    memset(b, 0, sizeof *b);
    b->map = (uint16)map; b->at = (uint8)at; b->next = r->first[map];
    r->first[map] = r->blocks;
    return b;
}

int FgSeen(int map, int x, int y)
{
    if (x < 0 || y < 0 || x > 255 || y > 255) return 0;
    const Block *b = Find(&s_live, map, (y >> 4) * 16 + (x >> 4), 0);
    return b && Bit(b->bits, (y & 15) * 16 + (x & 15));
}

static int See(int map, int x, int y)
{
    if (x < 0 || y < 0 || x > 255 || y > 255) return 0;
    Block *b = Find(&s_live, map, (y >> 4) * 16 + (x >> 4), 1);
    const int i = (y & 15) * 16 + (x & 15);
    if (!b || Bit(b->bits, i)) return 0;
    SetBit(b->bits, i);
    return 1;
}

int FgBounds(int map, int box[4])
{
    int any = 0;
    box[0] = box[1] = 255; box[2] = box[3] = 0;
    if (map < 0 || map >= GD_MAPS) return 0;
    for (int i = s_live.first[map]; i; i = s_live.block[i - 1].next) {
        const Block *b = &s_live.block[i - 1];
        for (int k = 0; k < 256; k++) {
            if (!Bit(b->bits, k)) continue;
            const int x = (b->at & 15) * 16 + (k & 15), y = (b->at >> 4) * 16 + (k >> 4);
            if (x < box[0]) box[0] = x;
            if (x > box[2]) box[2] = x;
            if (y < box[1]) box[1] = y;
            if (y > box[3]) box[3] = y;
            any = 1;
        }
    }
    return any;
}

int FgEntered(int map) { return map >= 0 && map < GD_MAPS && Bit(s_live.entered, map); }
const uint8 *FgLook(int map) { return map >= 0 && map < GD_MAPS ? s_live.look[map] : NULL; }
int FgMet(int e) { return e >= 0 && e < GD_ENEMIES && Bit(s_live.met, e); }
int FgBeaten(int e) { return e >= 0 && e < GD_ENEMIES && Bit(s_live.beaten, e); }
int FgKills(int e) { return e >= 0 && e < GD_ENEMIES ? s_live.kills[e] : 0; }
int FgLastArea(void) { return s_live.last_area; }

int FgNoteCount(void) { return s_live.notes; }
FgNote *FgNoteAt(int i) { return i >= 0 && i < s_live.notes ? &s_live.note[i] : NULL; }
int FgNoteAdd(int map, int x, int y, int kind)
{
    if (s_live.notes == FG_NOTES) return 0;
    s_live.note[s_live.notes++] = (FgNote){ (uint16)map, (uint8)x, (uint8)y, (uint8)kind };
    return 1;
}
void FgNoteRemove(int i)
{
    if (i < 0 || i >= s_live.notes) return;
    memmove(&s_live.note[i], &s_live.note[i + 1], (size_t)(s_live.notes - i - 1) * sizeof(FgNote));
    s_live.notes--;
}

int FgFlag(char set, int n)
{
    const uint32 at = set == 'S' ? 0x55C0 : set == 'N' ? 0x55E0 : set == 'C' ? 0x5630 : 0x5650;
    return Bit(g_ram + at, n & 255);
}

/* ---- the game's state */
enum { MODE = 0x0C80, FIELD = 2, BATTLE = 8 };

int FgFree(void)
{
    return g_ram[MODE] == FIELD && !g_ram[0x0C81] && !g_ram[0x0C86] && g_ram[0x0046] == 10;
}
int FgHere(int *map, int *x, int *y)
{
    *map = W(0x0C99); *x = g_ram[0x0E50]; *y = g_ram[0x0E51];
    return g_ram[MODE] == FIELD && *map < GD_MAPS;
}

/* ================================================================================ one format for file and state */

typedef struct Buf { uint8 *p; size_t n, cap; int bad; } Buf;
static void Put(Buf *b, const void *src, size_t n)
{
    if (b->bad) return;
    if (b->n + n > b->cap) {
        const size_t cap = (b->n + n) * 2 + 1024;
        uint8 *more = (uint8 *)realloc(b->p, cap);
        if (!more) { b->bad = 1; return; }
        b->p = more; b->cap = cap;
    }
    memcpy(b->p + b->n, src, n);
    b->n += n;
}
static void Put16(Buf *b, unsigned v) { const uint8 t[2] = { (uint8)v, (uint8)(v >> 8) }; Put(b, t, 2); }
static void Put32(Buf *b, uint32 v) { Put16(b, v & 0xFFFF); Put16(b, v >> 16); }

typedef struct Rdr { const uint8 *p; size_t n, at; int bad; } Rdr;
static const uint8 *Take(Rdr *r, size_t n)
{
    if (r->bad || n > r->n - r->at) { r->bad = 1; return NULL; }
    r->at += n;
    return r->p + r->at - n;
}
static unsigned Get16(Rdr *r) { const uint8 *q = Take(r, 2); return q ? (unsigned)(q[0] | q[1] << 8) : 0; }
static uint32 Get32(Rdr *r) { const uint32 lo = Get16(r); return lo | (uint32)Get16(r) << 16; }
static void GetTo(Rdr *r, void *out, size_t n) { const uint8 *q = Take(r, n); if (q) memcpy(out, q, n); }

enum { kRecordMagic = 0x31474632 /* "2FG1" */ };

static void Write(Buf *b, const Record *r)
{
    Put32(b, kRecordMagic);
    Put(b, r->entered, sizeof r->entered);
    for (int i = 0; i < GD_MAPS; i++) if (Bit(r->entered, i)) Put(b, r->look[i], 4);
    Put(b, r->met, sizeof r->met);
    Put(b, r->beaten, sizeof r->beaten);
    Put(b, r->chests, sizeof r->chests);
    for (int i = 0; i < GD_ENEMIES; i++) Put16(b, r->kills[i]);
    Put16(b, r->last_area);
    Put16(b, (unsigned)r->notes);
    for (int i = 0; i < r->notes; i++) {
        const uint8 t[3] = { r->note[i].x, r->note[i].y, r->note[i].kind };
        Put16(b, r->note[i].map); Put(b, t, 3);
    }
    Put16(b, (unsigned)r->blocks);
    for (int i = 0; i < r->blocks; i++) { Put16(b, r->block[i].map); Put(b, &r->block[i].at, 1); Put(b, r->block[i].bits, 32); }
}

/* Replaces *out only when every byte makes sense. */
static int Read(Record *out, const uint8 *p, size_t n)
{
    Rdr r = { p, n, 0, 0 };
    Record *t = (Record *)calloc(1, sizeof *t);
    if (!t) return 0;
    int ok = Get32(&r) == kRecordMagic;
    GetTo(&r, t->entered, sizeof t->entered);
    for (int i = 0; i < GD_MAPS; i++) if (Bit(t->entered, i)) GetTo(&r, t->look[i], 4);
    GetTo(&r, t->met, sizeof t->met);
    GetTo(&r, t->beaten, sizeof t->beaten);
    GetTo(&r, t->chests, sizeof t->chests);
    for (int i = 0; i < GD_ENEMIES; i++) t->kills[i] = (uint16)Get16(&r);
    t->last_area = (uint16)Get16(&r);
    const int notes = (int)Get16(&r);
    ok = ok && !r.bad && notes <= FG_NOTES && t->last_area < GD_MAPS;
    for (int i = 0; ok && i < notes; i++) {
        FgNote *q = &t->note[i];
        q->map = (uint16)Get16(&r);
        const uint8 *b = Take(&r, 3);
        if (b) { q->x = b[0]; q->y = b[1]; q->kind = b[2]; }
        ok = b && q->map < GD_MAPS && q->kind < FG_NOTE_KINDS;
        t->notes = i + 1;
    }
    const int blocks = ok ? (int)Get16(&r) : 0;
    for (int i = 0; ok && i < blocks; i++) {
        const int map = (int)Get16(&r);
        const uint8 *at = Take(&r, 1), *bits = Take(&r, 32);
        ok = at && bits && map < GD_MAPS && !Find(t, map, *at, 0);
        Block *b = ok ? Find(t, map, *at, 1) : NULL;
        if (b) memcpy(b->bits, bits, 32);
        ok = b != NULL;
    }
    ok = ok && !r.bad && r.at == r.n;
    if (ok) { free(out->block); *out = *t; }
    else free(t->block);
    free(t);
    return ok;
}

/* ================================================================================ the file beside the save */

enum { kSlots = 3, kSlotSize = 0xAA0, kFileMagic = 0x46474232 /* "2BGF" */, kFileVersion = 1 };
typedef struct Slot { int present; uint8 digest[32]; uint8 *blob; size_t len; } Slot;
static Slot s_slot[kSlots];
static char s_file_from[1024];   /* the save file whose records s_slot holds */

static int Digest(int slot, uint8 out[32])
{
    if (!g_sram || g_sram_size < (slot + 1) * kSlotSize) return 0;
    sha256_compute(g_sram + slot * kSlotSize, kSlotSize, out);
    return 1;
}

static int FilePath(char *out, size_t cap, const char *tail)
{
    char sram[1024];
    RtlSramFilePath(sram, sizeof sram);
    if (!sram[0]) return 0;
    snprintf(out, cap, "%s.fieldguide%s", sram, tail);
    return 1;
}

static int Replace(const char *from, const char *to)
{
#ifdef _WIN32
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(from, to) == 0;
#endif
}

static void DropSlot(Slot *s) { free(s->blob); memset(s, 0, sizeof *s); }

static int ParseFile(const uint8 *p, size_t n)
{
    uint8 sum[32];
    if (n < 32) return 0;
    n -= 32;   /* the last 32 bytes are the SHA-256 of the rest */
    sha256_compute(p, n, sum);
    if (memcmp(sum, p + n, 32)) return 0;
    Rdr r = { p, n, 0, 0 };
    Slot got[kSlots] = { 0 };
    int ok = Get32(&r) == kFileMagic && Get16(&r) == kFileVersion;
    const unsigned count = Get16(&r);
    ok = ok && count <= kSlots;
    for (unsigned i = 0; ok && i < count; i++) {
        const unsigned slot = Get16(&r);
        const uint8 *digest = Take(&r, 32);
        const uint32 len = Get32(&r);
        const uint8 *blob = Take(&r, len);
        Record probe = { 0 };
        ok = digest && blob && slot < kSlots && !got[slot].present && Read(&probe, blob, len);
        Clear(&probe);
        if (!ok) break;
        got[slot].blob = (uint8 *)malloc(len);
        ok = got[slot].blob != NULL;
        if (!ok) break;
        memcpy(got[slot].blob, blob, len);
        memcpy(got[slot].digest, digest, 32);
        got[slot].len = len;
        got[slot].present = 1;
    }
    ok = ok && !r.bad && r.at == r.n;
    for (int i = 0; i < kSlots; i++) {
        if (ok) { DropSlot(&s_slot[i]); s_slot[i] = got[i]; }
        else DropSlot(&got[i]);
    }
    return ok;
}

static uint8 *ReadAll(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    *len = 0;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8 *p = n >= 0 && n < 1 << 24 ? (uint8 *)malloc((size_t)n + 1) : NULL;
    if (p && fread(p, 1, (size_t)n, f) != (size_t)n) { free(p); p = NULL; }
    fclose(f);
    if (p) *len = (size_t)n;
    return p;
}

static int s_file_damaged;   /* the main file was: it must not replace the good copy */

static void ReadFile_(void)
{
    char path[1100];
    size_t n;
    int existed = 0;
    RtlSramFilePath(s_file_from, sizeof s_file_from);
    s_file_damaged = 0;
    for (int i = 0; i < kSlots; i++) DropSlot(&s_slot[i]);
    for (int backup = 0; backup < 2; backup++) {
        if (!FilePath(path, sizeof path, backup ? ".bak" : "")) return;
        uint8 *p = ReadAll(path, &n);
        const int ok = p && ParseFile(p, n);
        existed |= p != NULL;
        if (!backup) s_file_damaged = p && !ok;
        free(p);
        if (!ok) continue;
        if (backup && existed) snes_osd_push("Field Guide: file damaged, using the copy", 4000);
        return;
    }
    if (existed) snes_osd_push("Field Guide: file damaged, starting a new one", 4000);
}

/* Again when the save folder is another one: the randomizer and Archipelago choose theirs after the options are applied. */
static void FileOfThisSave(void)
{
    char sram[1024];
    RtlSramFilePath(sram, sizeof sram);
    if (strcmp(sram, s_file_from)) ReadFile_();
}

static int WriteFile_(void)
{
    char path[1100], tmp[1100], bak[1100];
    if (!FilePath(path, sizeof path, "") || !FilePath(tmp, sizeof tmp, ".tmp") || !FilePath(bak, sizeof bak, ".bak")) return 0;
    Buf b = { 0 };
    unsigned count = 0;
    for (int i = 0; i < kSlots; i++) count += s_slot[i].present != 0;
    Put32(&b, kFileMagic); Put16(&b, kFileVersion); Put16(&b, count);
    for (int i = 0; i < kSlots; i++) {
        if (!s_slot[i].present) continue;
        Put16(&b, (unsigned)i); Put(&b, s_slot[i].digest, 32);
        Put32(&b, (uint32)s_slot[i].len); Put(&b, s_slot[i].blob, s_slot[i].len);
    }
    if (!b.bad) {
        uint8 sum[32];
        sha256_compute(b.p, b.n, sum);
        Put(&b, sum, 32);
    }
    FILE *f = b.bad ? NULL : fopen(tmp, "wb");
    int ok = f && fwrite(b.p, 1, b.n, f) == b.n && fflush(f) == 0;
    if (f) ok = fclose(f) == 0 && ok;
    if (ok) {   /* read back before it replaces anything */
        size_t n;
        uint8 *back = ReadAll(tmp, &n);
        ok = back && n == b.n && !memcmp(back, b.p, n);
        free(back);
    }
    free(b.p);
    if (!ok) { remove(tmp); fprintf(stderr, "[guide] could not write %s\n", tmp); return 0; }
    FILE *old = fopen(path, "rb");
    if (old) { fclose(old); if (!s_file_damaged) Replace(path, bak); }
    s_file_damaged = 0;
    return Replace(tmp, path);
}

static int ChestsIn(const uint8 *some, const uint8 *all)
{
    for (int i = 0; i < 32; i++) if (some[i] & ~all[i]) return 0;
    return 1;
}
static int ChestCount(const uint8 *c) { int n = 0; for (int i = 0; i < 256; i++) n += Bit(c, i); return n; }

/* The record that fits these chest flags best: used when no digest matches, because the game was saved while the
 * guide was off. Chests never close again, so a record with one that is still closed is another playthrough's. */
static int BestFit(const uint8 *chests)
{
    int best = -1, most = 0;
    for (int i = 0; i < kSlots; i++) {
        Record r = { 0 };
        if (s_slot[i].present && Read(&r, s_slot[i].blob, s_slot[i].len) && ChestsIn(r.chests, chests) &&
            ChestCount(r.chests) > most) { best = i; most = ChestCount(r.chests); }
        Clear(&r);
    }
    return best;
}

static void StoreSlot(int slot)
{
    uint8 digest[32];
    if (slot < 0 || slot >= kSlots || !Digest(slot, digest)) return;
    FileOfThisSave();
    Buf b = { 0 };
    Write(&b, &s_live);
    if (b.bad) { free(b.p); return; }
    DropSlot(&s_slot[slot]);
    s_slot[slot].present = 1; s_slot[slot].blob = b.p; s_slot[slot].len = b.n;
    memcpy(s_slot[slot].digest, digest, 32);
    const int ok = WriteFile_();
    fprintf(stderr, "[guide] slot %d saved, %u bytes%s\n", slot + 1, (unsigned)b.n, ok ? "" : ", NOT WRITTEN");
}

static void LoadSlot(int slot)
{
    uint8 digest[32];
    int from = -1;
    if (slot < 0 || slot >= kSlots || !Digest(slot, digest)) return;
    FileOfThisSave();
    for (int i = 0; i < kSlots; i++)
        if (s_slot[i].present && !memcmp(s_slot[i].digest, digest, 32) && (from < 0 || i == slot)) from = i;
    const int exact = from >= 0;
    if (!exact) from = BestFit(g_sram + slot * kSlotSize + 0x630);
    if (from < 0 || !Read(&s_live, s_slot[from].blob, s_slot[from].len)) Clear(&s_live);
    fprintf(stderr, "[guide] slot %d loaded: %s\n", slot + 1, from < 0 ? "nothing recorded yet" : exact ? "its record" : "an older record");
}

/* ================================================================================ the game's saves (hooks) */

typedef struct Event { uint8 kind, slot, wait; } Event;   /* 'L', 'S', 'N' */
static Event s_event[16];
static int s_events;

static void Queue(uint8 kind, int slot)
{
    if (RtlSpeculativeFrame() || s_events == 16) return;
    s_event[s_events++] = (Event){ kind, (uint8)slot, 3 };   /* the copy itself may run into the next frame */
}
uint32 Bof2GuideSlotLoaded(CpuState *cpu, uint32 pc24) { (void)cpu; (void)pc24; Queue('L', g_ram[0x1D75] >> 1); return 0; }
uint32 Bof2GuideSlotSaved(CpuState *cpu, uint32 pc24)
{
    (void)cpu; (void)pc24;
    if (!(g_ram[0xEF] & 0x80)) Queue('S', g_ram[0x1D75] >> 1);
    return 0;
}
uint32 Bof2GuideNewGame(CpuState *cpu, uint32 pc24) { (void)cpu; (void)pc24; Queue('N', 0); return 0; }

static void RunEvents(void)
{
    while (s_events) {
        if (s_event[0].wait) { s_event[0].wait--; return; }
        const Event e = s_event[0];
        memmove(s_event, s_event + 1, (size_t)--s_events * sizeof(Event));
        if (e.kind == 'L') LoadSlot(e.slot);
        else if (e.kind == 'S') StoreSlot(e.slot);
        else Clear(&s_live);
    }
}

/* ================================================================================ recording */

static int s_cam = -1, s_map = -1;
static struct { int id; uint16 hp; int frames, counted; } s_foe[6];

static void WatchBattle(void)
{
    for (int i = 0; i < 6; i++) {
        const uint8 *b = g_ram + 0x1400 + 0x80 * i;
        const int id = b[0x0E];
        const uint16 hp = (uint16)(b[0x48] | b[0x49] << 8);
        if (b[0] == 0x81 && id < GD_ENEMIES && hp && id == s_foe[i].id) {
            /* A block holds other things for a moment while the battle is set up. */
            if (!s_foe[i].counted && (++s_foe[i].frames > 60 || (hp == GdEnemyInfo(id)->hp && s_foe[i].frames > 4))) {
                s_foe[i].counted = 1;
                SetBit(s_live.met, id);
            }
            s_foe[i].hp = hp;
        } else if (s_foe[i].counted && id == s_foe[i].id && !hp && s_foe[i].hp) {
            SetBit(s_live.beaten, id);
            if (s_live.kills[id] < 0xFFFF) s_live.kills[id]++;
            s_foe[i].counted = s_foe[i].frames = 0; s_foe[i].hp = 0;
        } else if (id != s_foe[i].id) {
            s_foe[i].id = id; s_foe[i].hp = 0; s_foe[i].frames = s_foe[i].counted = 0;
        }
    }
}

static void WatchField(void)
{
    const int map = W(0x0C99);
    if (map >= GD_MAPS || PPU_forcedBlank(g_ppu) || PPU_brightness(g_ppu) < 8) return;
    const int cam_x = W(0x0E53) & 0xFFF, cam_y = W(0x0E55) & 0xFFF, cam = cam_x | cam_y << 12;
    if (PPU_brightness(g_ppu) == 15 && FgFree()) {
        const uint8 look[4] = { g_ppu->screenEnabled[0], g_ppu->screenEnabled[1], g_ppu->cgwsel, g_ppu->cgadsub };
        memcpy(s_live.look[map], look, 4);
    }
    if (map == s_map && cam == s_cam) return;
    if (map != s_map) {
        SetBit(s_live.entered, map);
        if (map) s_live.last_area = (uint16)map;
    }
    s_map = map; s_cam = cam;
    for (int y = (cam_y + 7) >> 4; y * 16 + 8 < cam_y + 224; y++)
        for (int x = (cam_x + 7) >> 4; x * 16 + 8 < cam_x + 256; x++) See(map, x & 255, y & 255);
    memcpy(s_live.chests, g_ram + 0x5630, sizeof s_live.chests);
}

/* Missable: each house takes one person for good. Said once a visit, where someone who could still move in waits. */
static void WatchMissable(void)
{
    static int said = -1;
    const int map = W(0x0C99);
    if (map != said && said >= 0) said = -1;
    if (!g_bof2_opt[OPT_GUIDE_MISSABLE] || map == said || !FgFree()) return;
    for (int i = 0; i < TOWN_PEOPLE; i++)
        if (kTown[i].map == map && TownWaiting(i)) {
            said = map;
            snes_osd_push(g_bof2_opt[OPT_GUIDE_SPOIL] ? "Someone here can join Township"
                                                      : "Someone here wants a new home", 5000);
            return;
        }
}

void Bof2GuideAfterFrame(void)
{
    if (RtlSpeculativeFrame()) return;
    WatchMissable();
    if (!On()) return;
    RunEvents();
    if (g_ram[MODE] == BATTLE) WatchBattle();
    else memset(s_foe, 0, sizeof s_foe);
    if (g_ram[MODE] == FIELD) WatchField();
}

/* The live record may be another playthrough's: the guide was off, or a state from before it was loaded. */
static void Settle(void)
{
    if (g_ram[MODE] != FIELD && g_ram[MODE] != BATTLE) return;
    if (ChestsIn(s_live.chests, g_ram + 0x5630) && s_live.blocks) return;
    FileOfThisSave();
    const int fit = BestFit(g_ram + 0x5630);
    if (fit < 0 || !Read(&s_live, s_slot[fit].blob, s_slot[fit].len)) Clear(&s_live);
}

static int s_own_record;   /* the state just loaded brought its record */

void Bof2GuideOnStateLoaded(void)
{
    s_events = 0;
    s_cam = s_map = -1;
    memset(s_foe, 0, sizeof s_foe);
    if (On() && !s_own_record) Settle();
    s_own_record = 0;
}

/* ================================================================================ save states and rewind */

enum { kStateHead = 0x53474632 /* "2FGS" */, kStateTail = 0x45474632 /* "2FGE" */ };

void Bof2GuideStateSave(struct SaveLoadInfo *sli)
{
    snes_beam_frame_driver_state_save(sli);
    if (!On() || RtlIsRollbackSave()) return;
    Buf b = { 0 };
    Write(&b, &s_live);
    if (b.bad) { free(b.p); RtlStateStreamFail(sli); return; }
    uint32_t head[2] = { kStateHead, (uint32_t)b.n }, tail[2] = { (uint32_t)b.n, kStateTail };
    sli->func(sli, head, sizeof head);
    sli->func(sli, b.p, b.n);
    sli->func(sli, tail, sizeof tail);
    free(b.p);
}

void Bof2GuideStateLoad(struct SaveLoadInfo *sli, uint32_t version)
{
    snes_beam_frame_driver_state_load(sli, version);
    const size_t left = RtlStateBytesRemaining(sli);
    uint32_t head[2] = { 0, 0 }, tail[2] = { 0, 0 };
    if (left == SIZE_MAX || left < 16) return;   /* made without the guide: keep the record */
    if (sli->peek && (!sli->peek(sli, 0, head, sizeof head) || head[0] != kStateHead)) return;
    sli->func(sli, head, sizeof head);
    if (head[0] != kStateHead || head[1] > left - 16) { RtlStateStreamFail(sli); return; }
    uint8 *p = (uint8 *)malloc(head[1] + 1u);
    if (!p) { RtlStateStreamFail(sli); return; }
    sli->func(sli, p, head[1]);
    sli->func(sli, tail, sizeof tail);
    if (tail[0] != head[1] || tail[1] != kStateTail) { free(p); RtlStateStreamFail(sli); return; }
    if (!RtlIsRollbackLoad()) s_own_record = Read(&s_live, p, head[1]);
    free(p);
}

bool Bof2GuideStatePreflight(const void *data, size_t size)
{
    if (snes_beam_frame_driver_state_preflight(data, size)) return true;
    if (!data || size < 24) return false;
    uint32_t tail[2], head[2];
    memcpy(tail, (const uint8 *)data + size - 8, 8);
    if (tail[1] != kStateTail || tail[0] > size - 24) return false;
    const size_t base = size - 16 - tail[0];
    memcpy(head, (const uint8 *)data + base, 8);
    if (head[0] != kStateHead || head[1] != tail[0] || !snes_beam_frame_driver_state_preflight(data, base)) return false;
    Record probe = { 0 };
    const int ok = Read(&probe, (const uint8 *)data + base + 8, tail[0]);
    Clear(&probe);
    return ok != 0;
}

/* ================================================================================ options, key and button */

const char *const kBof2GuideKeys[6] = { "M", "N", "G", "J", "K", "OFF" };

void Bof2GuideApply(void)
{
    static int was;
    Bof2SaveSlotsApply();
    Bof2Arm(0xC00286, On());
    if (On() && !was) {
        FileOfThisSave();
        s_events = 0;
        s_cam = s_map = -1;
        Settle();
    }
    was = On();
}

static void Open(void)
{
    if (!On() || !FgFree()) return;
    FgUiOpen();
}

void Bof2GuideOpenAction(void *ud)
{
    (void)ud;
    if (!On()) { snes_osd_push("Turn the Field Guide on first", 2500); return; }
    if (!FgFree()) { snes_osd_push("Field Guide: only while walking", 2500); return; }
    snes_settings_menu_close();
    Open();
}

int Bof2GuideHandleEvent(const union SDL_Event *ev)
{
    const int key = g_bof2_opt[OPT_GUIDE_KEY];
    if (ev->type != SDL_KEYDOWN || key >= 5 || !On() || SNESRECOMP_SDL_EVENT_REPEAT(*ev)) return 0;
    if (SNESRECOMP_SDL_EVENT_MOD(*ev) & (KMOD_CTRL | KMOD_ALT | KMOD_SHIFT | KMOD_GUI)) return 0;
    if ((int)SNESRECOMP_SDL_EVENT_KEY(*ev) != kBof2GuideKeys[key][0] + 32 || !FgFree()) return 0;
    Open();
    return 1;
}

/* Title action 1: the key or button bound to "Field guide". With Select held, R3 is rewind. */
uint32_t Bof2GuideTitleInputs(uint32_t human)
{
    static int held;
    const int now = (SnesInputSeat(human, 0) & 0x1000) != 0;
    if (now && !held && !(human & SNES_PAD_SELECT)) Open();
    held = now;
    return 0;
}

/* The right stick, pressed, unless the player's config.ini says something else about action 1. */
void Bof2GuideAfterConfig(void)
{
    char path[1100];
    size_t n;
    if (!snesrecomp_exe_dir_path("config.ini", path, sizeof path)) return;
    char *text = (char *)ReadAll(path, &n);
    if (text) text[n] = 0;
    const char *at = text ? strstr(text, "Action1Pad") : NULL;
    const int named = at && (at == text || at[-1] == '\n');
    free(text);
    if (!named && !g_config.input_action_pad[0]) g_config.input_action_pad[0] = 9;   /* SDL's right stick button, plus 1 */
}

void Bof2GuideOnMachineReady(void) { FgUiRegister(); }

#if BOF2_TEST_TOOLS
/* Test builds: "count MAP", "seen MAP X Y", "met ID", "note", "save SLOT", "load SLOT", "reload", "clear", "digest". */
void Bof2GuideTest(const char *args, char *out, size_t cap)
{
    int a = 0, b = 0, c = 0;
    out[0] = 0;
    if (sscanf(args, "count %x", (unsigned *)&a) == 1) {
        int n = 0;
        for (int i = 0; i < 65536; i++) n += FgSeen(a, i & 255, i >> 8);
        snprintf(out, cap, "%d", n);
    } else if (sscanf(args, "seen %x %d %d", (unsigned *)&a, &b, &c) == 3) snprintf(out, cap, "%d", FgSeen(a, b, c));
    else if (sscanf(args, "met %d", &a) == 1) snprintf(out, cap, "%d %d %d", FgMet(a), FgBeaten(a), FgKills(a));
    else if (sscanf(args, "all %d", &a) == 1) {   /* everything seen, for pictures */
        for (int m = 0; m < 0x1AD; m++) {
            SetBit(s_live.entered, m);
            for (int i = 0; i < 65536; i++) if (m == 0 || (i & 255) < a) See(m, i & 255, i >> 8);
        }
        for (int i = 0; i < GD_ENEMIES; i++) { SetBit(s_live.met, i); if (i % 5) { SetBit(s_live.beaten, i); s_live.kills[i] = (uint16)(i * 3 % 40 + 1); } }
    } else if (!strncmp(args, "panel ", 6)) FgUiTest(args + 6);
    else if (sscanf(args, "shaman %d", &a) == 1) FgUiShaman(a, out, cap);
    else if (sscanf(args, "tenant %d", &a) == 1) snprintf(out, cap, "%d", TownTenant(a));
    else if (sscanf(args, "chests %x", (unsigned *)&a) == 1 || sscanf(args, "spots %x", (unsigned *)&a) == 1) {
        GdChest list[64];
        const int spots = args[0] == 's', n = spots ? GdSearchSpots(a, list, 64) : GdChests(a, list, 64);
        for (int i = 0; i < n; i++)
            snprintf(out + strlen(out), cap - strlen(out), "%d %d %d %d ", list[i].x, list[i].y, list[i].item, FgFlag(spots ? 'D' : 'C', list[i].index));
    } else if (sscanf(args, "waiting %d", &a) == 1) snprintf(out, cap, "%d", TownWaiting(a));
    else if (!strcmp(args, "note")) snprintf(out, cap, "%d", FgNoteCount());
    else if (!strcmp(args, "clear")) Clear(&s_live);
    else if (!strcmp(args, "reload")) ReadFile_();
    else if (sscanf(args, "save %d", &a) == 1) StoreSlot(a);
    else if (sscanf(args, "load %d", &a) == 1) LoadSlot(a);
    else if (!strcmp(args, "digest")) {
        Buf w = { 0 };
        uint8 d[32];
        Write(&w, &s_live);
        sha256_compute(w.p, w.n, d);
        snprintf(out, cap, "%02x%02x%02x%02x %u", d[0], d[1], d[2], d[3], (unsigned)w.n);
        free(w.p);
    } else if (!strcmp(args, "people")) {
        for (int i = 0; i < TOWN_PEOPLE; i++) { char n[GD_NAME]; TownName(i, n); snprintf(out + strlen(out), cap - strlen(out), "%s|", n); }
    } else if (!strcmp(args, "ram")) {   /* all the game's memory in one number */
        uint8 d[2][32];
        sha256_compute(g_ram, 0x20000, d[0]);
        sha256_compute((const uint8 *)g_ppu->vram, 0x10000, d[1]);
        snprintf(out, cap, "%02x%02x%02x%02x %02x%02x%02x%02x", d[0][0], d[0][1], d[0][2], d[0][3], d[1][0], d[1][1], d[1][2], d[1][3]);
    } else if (!strncmp(args, "file", 4)) FilePath(out, cap, "");
}
#endif
