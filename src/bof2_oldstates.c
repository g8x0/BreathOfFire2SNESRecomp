/* Save states made by version 0.2.2 and earlier.
 *
 * snesrecomp loads only the state layout it writes. Its layout 20 differs from the 19 of version 0.2.2 in two places:
 *   - after the PPU's ports comes a DMA transfer that was asked for but has not started yet: one byte with the
 *     channels and four 64-bit clocks. Layout 19 started a transfer at once, so none was ever waiting: all zero.
 *   - the ports hold two counters of the vertical mosaic, in bytes that layout 19 left empty (zero), and the
 *     execution record's version went from 10 to 11 for them. The game sets both counters again on the next line
 *     that draws a mosaic.
 * So an old state is made whole by putting 33 zero bytes in and raising the two version numbers.
 *
 * When the game starts, before it resumes or loads anything, each slot's file in the current saves folder is looked
 * at once. An old one is replaced by the converted file, and the original is kept beside it as "<name>.old". A file
 * that does not look exactly as expected is left alone. */
#include "bof2_oldstates.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <sys/utime.h>
#else
#include <utime.h>
#endif

#include "beam_frame_driver.h"
#include "common_rtl.h"
#include "save_state_slots.h"
#include "snapshot_guard.h"
#include "snes/saveload.h"
#include "snes/snes.h"

extern Snes *g_snes;

enum { kOldLayout = 19, kNewLayout = 20, kOldRecord = 10, kNewRecord = 11, kDmaBytes = 1 + 4 * 8, kMaxFile = 16 << 20 };
#define EXECUTION_MAGIC 0x53524252u /* 'RBRS' */

/* Where the DMA bytes stand: the serializer is run without a file, and says so. */
typedef struct { SaveLoadInfo base; size_t at, previous, dma; } Finder;

static void Find(SaveLoadInfo *info, void *data, size_t size)
{
    Finder *f = (Finder *)info;
    if (data == (void *)&g_snes->dmaGrantClock) f->dma = f->previous;   /* the channels' byte comes just before */
    f->previous = f->at;
    f->at += size;
}

static size_t DmaPlace(void)
{
    Finder f = { { &Find, NULL }, 8, 0, 0 };
    const bool e = g_snes->cpu->e;      /* the serializer clears this one, also when it only counts */
    snes_saveload(g_snes, &f.base);
    g_snes->cpu->e = e;
    return f.dma;
}

static uint32_t Word(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

/* The converted file, or NULL when this is not a state of the old layout. */
static uint8_t *Convert(const uint8_t *file, size_t size, size_t *out_size)
{
    const char *identity = snes_beam_frame_driver_state_identity();
    const void *payload;
    size_t length;
    if (!snes_snapshot_guard_open(file, size, identity, &payload, &length)) return NULL;
    const uint8_t *old = payload;
    const size_t dma = DmaPlace(), guest = RtlSnapshotGuestSize(NULL);
    if (length < 16 || Word(old + 4) != kOldLayout || !dma || guest < dma + kDmaBytes || length + kDmaBytes < guest + 16)
        return NULL;
    /* Behind the console's part: the beam driver's record (magic, size), then the execution record. */
    const size_t beam = guest - kDmaBytes, beam_size = Word(old + beam + 4);
    if (beam_size > 256 || length < beam + beam_size + 12) return NULL;
    const size_t record = beam + beam_size + 4;
    if (Word(old + record) != EXECUTION_MAGIC || Word(old + record + 4) != kOldRecord) return NULL;

    const size_t total = length + kDmaBytes + SNES_SNAPSHOT_GUARD_OVERHEAD;
    uint8_t *made = calloc(1, total);
    if (!made) return NULL;
    uint8_t *body = made + SNES_SNAPSHOT_GUARD_PREFIX;
    const uint32_t layout = kNewLayout, version = kNewRecord;
    memcpy(body, old, dma);
    memcpy(body + dma + kDmaBytes, old + dma, length - dma);
    memcpy(body + 4, &layout, 4);
    memcpy(body + kDmaBytes + record + 4, &version, 4);
    *out_size = snes_snapshot_guard_finish(made, total, length + kDmaBytes, identity);
    if (*out_size) return made;
    free(made);
    return NULL;
}

static uint8_t *ReadAll(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t *bytes = NULL;
    long end = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
    if (end > 0 && end <= kMaxFile && !fseek(f, 0, SEEK_SET) && (bytes = malloc((size_t)end)) != NULL
        && fread(bytes, 1, (size_t)end, f) != (size_t)end) { free(bytes); bytes = NULL; }
    fclose(f);
    *size = bytes ? (size_t)end : 0;
    return bytes;
}

static bool WriteAll(const char *path, const uint8_t *bytes, size_t size)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    const bool ok = fwrite(bytes, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

static void ConvertFile(const char *path)
{
    char old[1100], made[1100];
    size_t size, new_size = 0;
    struct stat info;
    uint8_t *file = ReadAll(path, &size);
    uint8_t *converted = file ? Convert(file, size, &new_size) : NULL;
    free(file);
    if (!converted) return;
    snprintf(old, sizeof old, "%s.old", path);
    snprintf(made, sizeof made, "%s.new", path);
    const bool dated = stat(path, &info) == 0;
    bool ok = WriteAll(made, converted, new_size);
    free(converted);
    if (ok) {
        remove(old);
        ok = rename(path, old) == 0;
        if (ok && rename(made, path) != 0) { rename(old, path); ok = false; }
    }
    if (!ok) remove(made);
    else if (dated) {                   /* the list shows when a state was made */
        struct utimbuf times = { info.st_atime, info.st_mtime };
        utime(path, &times);
    }
    fprintf(stderr, ok ? "[saves] %s is from an earlier version: converted, the original is %s\n"
                       : "[saves] %s is from an earlier version and could not be converted (%s)\n", path, old);
}

void Bof2OldStatesConvert(void)
{
    char path[1024];
    if (!g_snes) return;
    for (int slot = 0; slot < SNES_SAVESTATE_MAX_SLOTS; slot++) {
        path[0] = 0;
        RtlSaveSlotPath(slot, path, sizeof path);
        if (path[0]) ConvertFile(path);
    }
}
