/* Palette packs: recolours of characters and enemies made by people, in the picture only. docs/PALETTE_PACKS.md.
 *
 * A pack is a text file in the data folder's packs/ folder. Each line replaces one 16-colour palette: the slot it is in
 * (0-7 backgrounds, 8-15 sprites, or "any" sprite slot, since the game puts a character where there is room) and a hash
 * of the ORIGINAL 16 colours, so a line only ever recolours the palette it was made from.
 *
 * Display only, through the toolkit's display palette (PpuSetPictureLinePalette): just before a line is drawn, a slot that
 * holds the hashed palette gets the pack's colours for that line's draw. The game's own colour memory, saves, rewind and
 * run-ahead never see them. The hook is set only while a pack with lines is chosen.
 *
 * SAVE PALETTES writes packs/palettes-<n>.txt for makers: every palette on screen as a commented line, with what is drawn
 * with it. */
#include "bof2_palette.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define SameName(a, b) (_stricmp(a, b) == 0)
#else
#include <dirent.h>
#include <strings.h>
#define SameName(a, b) (strcasecmp(a, b) == 0)
#endif

#include "bof2_options.h"
#include "bof2_lang.h"
#include "bof2_lifetime.h"
#include "common_rtl.h"
#include "desktop/config.h"
#include "host_main.h"
#include "host_paths.h"
#include "snes/ppu.h"
#include "snes_osd.h"
#include "snes_settings_menu.h"

extern Ppu *g_ppu;
extern void MkDir(const char *path);   /* desktop host */

enum { kMaxLines = 512, kMaxPacks = 64, kAny = 16, kName = 64 };

typedef struct Line { uint8_t slot; uint32_t hash; uint16_t colour[16], keep; } Line;   /* keep: bit i = the game's own */
static Line s_lines[kMaxLines];
static int s_count, s_matched;
static uint16_t s_slots;                                 /* slots any line can be for */
static struct { uint16_t from[16]; const Line *line; uint8_t known; } s_seen[16];

static char s_name[kMaxPacks][kName], s_label[kMaxPacks][40];
static const char *s_choice[kMaxPacks];
static int s_packs = 1, s_pick;
static char s_key[kName] = "off";                        /* config.ini */

static uint32_t Hash(const uint16_t *pal)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < 16; i++) {
        h = (h ^ (pal[i] & 0xFF)) * 16777619u;
        h = (h ^ (pal[i] >> 8 & 0x7F)) * 16777619u;
    }
    return h;
}

static int LinePalette(const Ppu *ppu, int line, uint16_t cgram[256], void *context)
{
    (void)ppu; (void)line; (void)context;
    int changed = 0;
    for (int s = 0; s < 16; s++) {
        if (!(s_slots >> s & 1)) continue;
        uint16_t *pal = &cgram[s * 16];
        if (!s_seen[s].known || memcmp(s_seen[s].from, pal, sizeof s_seen[s].from)) {
            memcpy(s_seen[s].from, pal, sizeof s_seen[s].from);
            s_seen[s].known = 1;
            s_seen[s].line = NULL;
            const uint32_t h = Hash(pal);
            for (int i = 0; i < s_count && !s_seen[s].line; i++)
                if (s_lines[i].hash == h && (s_lines[i].slot == s || (s_lines[i].slot == kAny && s >= 8))) s_seen[s].line = &s_lines[i];
            s_matched += s_seen[s].line != NULL;
        }
        const Line *l = s_seen[s].line;
        if (!l) continue;
        for (int c = 0; c < 16; c++) if (!(l->keep >> c & 1)) pal[c] = l->colour[c];
        changed = 1;
    }
    return changed;
}

/* ---- packs ------------------------------------------------------------------------------------------------------- */

/* "slot 9 1A2B3C4D 0000 7FFF - ..." 1: read, 0: nothing on the line, -1: not understood. */
static int ReadLine(char *p, Line *l)
{
    memset(l, 0, sizeof *l);
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || strchr("#\r\n", *p) || !strncmp(p, "name:", 5) || !strncmp(p, "author:", 7)) return 0;
    char slot[8];
    unsigned hash;
    int used = 0;
    if (sscanf(p, "slot %7s %8x%n", slot, &hash, &used) < 2) return -1;
    char *end;
    const unsigned long n = strtoul(slot, &end, 10);
    if (!strcmp(slot, "any")) l->slot = kAny;
    else if (*end || end == slot || n > 15) return -1;
    else l->slot = (uint8_t)n;
    l->hash = hash;
    p += used;
    for (int c = 0; c < 16; c++) {
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '-') { l->keep |= (uint16_t)(1u << c); p++; continue; }
        const unsigned long v = strtoul(p, &end, 16);
        if (end == p || v > 0x7FFF) return -1;
        l->colour[c] = (uint16_t)v;
        p = end;
    }
    return 1;
}

static void Load(int pick)
{
    char leaf[kName + 16];
    int bad = 0;
    s_pick = pick;
    s_count = s_matched = 0;
    s_slots = 0;
    memset(s_seen, 0, sizeof s_seen);
    PpuSetPictureLinePalette(NULL, NULL);
    if (pick <= 0) return;
    snprintf(leaf, sizeof leaf, "packs/%s.txt", s_name[pick]);
    char *text = Bof2ReadText(leaf);
    for (char *p = text; p && *p && s_count < kMaxLines;) {
        char *next = strchr(p, '\n');
        if (next) *next++ = 0;
        const int got = ReadLine(p, &s_lines[s_count]);
        if (got > 0) { s_slots |= s_lines[s_count].slot == kAny ? 0xFF00 : (uint16_t)(1u << s_lines[s_count].slot); s_count++; }
        bad += got < 0;
        p = next;
    }
    free(text);
    if (s_count) PpuSetPictureLinePalette(LinePalette, NULL);
    else snes_osd_push("This palette pack has no palettes the game can read", 5000);
    fprintf(stderr, "[palette] %s: %d palettes, %d lines not understood\n", s_name[pick], s_count, bad);
}

static void Found(const char *file)
{
    const size_t n = strlen(file);
    if (n < 5 || n - 4 >= kName || s_packs >= kMaxPacks || !SameName(file + n - 4, ".txt")) return;
    if (!strncmp(file, "palettes-", 9)) return;   /* written by SAVE PALETTES */
    memcpy(s_name[s_packs], file, n - 4);
    s_name[s_packs++][n - 4] = 0;
}

static int ByName(const void *a, const void *b) { return strcmp(a, b); }

static void FindPacks(void)
{
    char dir[1100];
    snprintf(s_name[0], kName, "off");
    if (!snesrecomp_exe_dir_path("packs", dir, sizeof dir - 8)) return;
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    strcat(dir, "\\*.txt");
    HANDLE h = FindFirstFileA(dir, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) Found(fd.cFileName); while (FindNextFileA(h, &fd));
        FindClose(h);
    }
#else
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d)) != NULL;) Found(e->d_name);
    if (d) closedir(d);
#endif
    qsort(s_name[1], (size_t)(s_packs - 1), kName, ByName);
}

/* ---- for makers -------------------------------------------------------------------------------------------------- */

/* What the sprites of a slot draw: in battle the fighter nearest to the middle of them, elsewhere where they are. */
static void Describe(int slot, char *out, size_t cap)
{
    int n = 0, sx = 0, sy = 0;
    for (int s = 0; s < 128; s++) {
        const int x = (g_ppu->oam[2 * s] & 0xFF) | (g_ppu->highOam[s >> 2] >> (s & 3) * 2 & 1) << 8, y = g_ppu->oam[2 * s] >> 8;
        if (y >= 0xE0 || x >= 256 || (g_ppu->oam[2 * s + 1] >> 9 & 7) != slot - 8) continue;
        n++; sx += x + 8; sy += y + 8;
    }
    out[0] = 0;
    if (!n) return;
    sx /= n; sy /= n;
    int best = 1 << 30, who = -1;
    for (int i = 0; i < 10 && g_ram[0x0C80] == 8 && Bof2StockCode(); i++) {
        const unsigned f = i < 4 ? 0x1000 + 0xA0 * i : 0x1400 + 0x80 * (i - 4);
        if (!(g_ram[f] & 0x80)) continue;
        const int dx = sx - (int16_t)(g_ram[f + 6] | g_ram[f + 7] << 8), dy = sy + 20 - (int16_t)(g_ram[f + 9] | g_ram[f + 10] << 8);
        if (abs(dx) + abs(dy) < best) { best = abs(dx) + abs(dy); who = i; }
    }
    char name[40] = "";
    if (who >= 4 && best < 48) Bof2EnemyName(g_ram[0x1400 + 0x80 * (who - 4) + 0x0E], name, sizeof name);
    else if (who >= 0 && best < 48) snprintf(name, sizeof name, "fighter %d of the party", who + 1);
    snprintf(out, cap, "%s%s%d sprites around %d,%d", name, name[0] ? ", " : "", n, sx, sy);
}

static void SavePalettes(void *ud)
{
    (void)ud;
    static char text[6000];
    char leaf[64], note[120], dir[1100];
    int number = 1;
    if (!g_ppu || !snesrecomp_exe_dir_path("packs", dir, sizeof dir)) return;
    MkDir(dir);
    for (; number < 10000; number++) {
        snprintf(leaf, sizeof leaf, "packs/palettes-%d.txt", number);
        char *old = Bof2ReadText(leaf);
        if (!old) break;
        free(old);
    }
    size_t n = (size_t)snprintf(text, sizeof text,
        "# The palettes on screen when this was saved. To make a pack, copy the lines you want into a new .txt file,\n"
        "# take away the '#', and change the colours (docs/PALETTE_PACKS.md). \"slot any\" finds a sprite palette in every\n"
        "# sprite slot; the game does not always use the same one.\n");
    for (int s = 0; s < 16; s++) {
        const uint16_t *pal = &g_ppu->cgram[s * 16];
        if (s >= 8) Describe(s, note, sizeof note); else snprintf(note, sizeof note, "background");
        char number[8] = "any";
        if (s < 8) snprintf(number, sizeof number, "%d", s);
        n += (size_t)snprintf(text + n, sizeof text - n, "\n# slot %d: %s\n#slot %s %08X ", s, note[0] ? note : "nothing on screen",
                              number, (unsigned)Hash(pal));
        for (int c = 0; c < 16; c++) n += (size_t)snprintf(text + n, sizeof text - n, " %04X", pal[c] & 0x7FFF);
        n += (size_t)snprintf(text + n, sizeof text - n, "\n");
    }
    snprintf(note, sizeof note, Bof2WriteText(leaf, text, 0) ? "Saved %s" : "%s could not be written", leaf);
    snes_osd_push(note, 5000);
    fprintf(stderr, "[palette] %s\n", note);
}

/* ---- the option --------------------------------------------------------------------------------------------------- */

int Bof2PaletteBindings(SnesConfigBinding *out)
{
    out[0] = (SnesConfigBinding){ .section = "Gameplay", .key = "PalettePack", .type = SNES_CONFIG_STRING, .data = s_key, .capacity = sizeof s_key };
    return 1;
}

/* Not tried yet in translations with their own code (kProven in bof2_lang.c). */
static int Held(void *ud) { (void)ud; return !Bof2LangOptionWorks("PalettePack"); }
static int Get(void *ud) { (void)ud; return s_pick; }
static void Set(void *ud, int v)
{
    (void)ud;
    if (v < 0 || v >= s_packs || Held(NULL)) return;
    Load(v);
    snprintf(s_key, sizeof s_key, "%s", s_name[v]);
    if (snesrecomp_desktop_config_set("Gameplay", "PalettePack", s_name[v]) < 0) snes_osd_push("Setting could not be saved", 4000);
}

static int Find(const char *name)
{
    for (int i = 1; i < s_packs; i++) if (SameName(s_name[i], name)) return i;
    return 0;
}

void Bof2PaletteOnMachineReady(void)
{
    FindPacks();
    for (int i = 0; i < s_packs; i++) {
        size_t k = 0;
        for (; s_name[i][k] && k + 1 < sizeof s_label[i]; k++) {
            const char c = s_name[i][k];
            s_label[i][k] = c == '_' ? ' ' : c >= 'a' && c <= 'z' ? (char)(c - 32) : c;
        }
        s_choice[i] = s_label[i];
    }
    const int pick = Find(s_key);
    if (!pick && s_key[0] && !SameName(s_key, "off")) fprintf(stderr, "[palette] no pack %s in packs/\n", s_key);
    if (pick && !Held(NULL)) Load(pick);
    Bof2OptionsExtraRow(&(SnesSettingItem){ .kind = kSnesSetting_Choice, .label = "PALETTE PACK", .choices = s_choice, .count = s_packs,
        .get = Get, .set = Set, .dimmed = Held, .page = Bof2OptionsPage(PAGE_PICTURE),
        .help = s_packs > 1 ? "Other colours for characters and enemies, made by people. Only the picture changes."
                            : "Other colours for characters and enemies. Add packs in the Companion, page Display. None comes with the game." });
    Bof2OptionsExtraRow(&(SnesSettingItem){ .kind = kSnesSetting_Action, .label = "SAVE PALETTES", .action = SavePalettes, .page = Bof2OptionsPage(PAGE_PICTURE),
        .help = "For making a pack: writes the colours on screen to a text file in the packs folder." });
}

int Bof2PaletteTest(const char *args)
{
    if (!strncmp(args, "use ", 4)) { Load(Find(args + 4)); return s_count; }
    if (!strcmp(args, "save")) { SavePalettes(NULL); return 1; }
    return s_matched;
}
