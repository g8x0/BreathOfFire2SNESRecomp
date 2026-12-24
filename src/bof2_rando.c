/* The randomizer: settings, the seed's own save folder, and putting the shuffled tables into the cartridge image.
 * What moves and how is in src/bof2_rando_gen.c; docs/RANDOMIZER.md is the player's page.
 *
 * randomizer.ini [Randomizer], written by the launcher and by the Esc menu, read when the game starts:
 *   Enabled=off|on  Seed=<text>  NewSeed=keep|new  Preset=standard|chests|everything|custom
 *   Hidden=on|off  Fishing=off|on (Custom only)  Shops=off|on  Drops=off|on  Spoiler=off|on
 * For tests, never saved: BOF2_RANDO="Enabled=on,Seed=x,Shops=on".
 *
 * A seed with its options has its own folder, saves/rando/<hash>/: battery save, save states, seed.json with the whole
 * placement. The next start reads seed.json instead of shuffling again, so neither a changed setting nor a newer
 * version can touch a game that has begun. */
#include "bof2_rando.h"
#include "bof2_ap.h"
#include "bof2_ini.h"
#include "bof2_lang.h"
#include "bof2_rando_gen.h"
#include "bof2_romedit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "achievements/snes_ra.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "desktop/sdl_compat.h"
#include "host_paths.h"
#include "snes/snes.h"
#include "snes_osd.h"
#include "snes_settings_menu.h"

static const char kFile[] = "randomizer.ini", kSection[] = "Randomizer";

typedef struct Row { const char *key, *label; const char *const *words, *const *choices; uint8 count, normal; const char *help; } Row;

static const char *const kOffOn[] = { "off", "on" }, *const kOFFON[] = { "OFF", "ON" };
static const char *const kPresetWords[] = { "standard", "chests", "everything", "custom" };
static const char *const kPresets[] = { "STANDARD", "CHESTS ONLY", "EVERYTHING", "CUSTOM" };
static const char *const kSeedWords[] = { "keep", "new" }, *const kSeeds[] = { "THIS SEED", "NEW SEED" };

enum { ENABLED, NEWSEED, PRESET, HIDDEN, FISHING, SHOPS, DROPS, SPOILER, ROWS };
static const Row kRows[ROWS] = {
    [ENABLED] = { "Enabled", "RANDOMIZER", kOffOn, kOFFON, 2, 0,
        "Shuffles where the items are, for a new game. Each seed has its own saves." },
    [NEWSEED] = { "NewSeed", "NEXT START", kSeedWords, kSeeds, 2, 0,
        "NEW SEED picks a fresh one when the game next starts. To play a friend's seed, type it in the launcher." },
    [PRESET] = { "Preset", "WHAT MOVES", kPresetWords, kPresets, 4, 0,
        "STANDARD: chests and dressers. EVERYTHING adds the sunken chests you fish up. CUSTOM uses the two rows below." },
    [HIDDEN] = { "Hidden", "DRESSERS", kOffOn, kOFFON, 2, 1, "Custom only: items in dressers and hidden walls." },
    [FISHING] = { "Fishing", "SUNKEN CHESTS", kOffOn, kOFFON, 2, 0, "Custom only: the chests you fish up on the world map." },
    [SHOPS] = { "Shops", "SHOPS", kOffOn, kOFFON, 2, 0, "Shuffles what the shops sell. Each thing keeps its price." },
    [DROPS] = { "Drops", "ENEMY DROPS", kOffOn, kOFFON, 2, 0, "Shuffles what enemies leave behind." },
    [SPOILER] = { "Spoiler", "SPOILER FILE", kOffOn, kOFFON, 2, 0, "Writes spoiler.txt, with every place and its item, into the seed's save folder." },
};
static uint8 s_set[ROWS], s_run[ROWS];   /* as chosen; as this session started */
static char s_seed[65];

static int s_on, s_n, s_part, s_loaded;
static Bof2RandoOptions s_opt;
static char s_hash[9], s_root[256];
static Bof2Loc s_locs[kBof2MostLocs];
static uint8 s_items[kBof2MostLocs], s_shops[kBof2ShopBytes], s_drops[kBof2DropBytes];

int Bof2RandoOn(void) { return s_on; }

/* ---- settings */

static void CleanSeed(const char *in, char *out, size_t cap)
{
    size_t n = 0;
    for (; *in && n + 1 < cap; in++) if (*in >= 0x20 && *in < 0x7F && (n || *in != ' ')) out[n++] = *in;
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
}

static void SetWord(const char *key, const char *word)
{
    if (!strcmp(key, "Seed")) CleanSeed(word, s_seed, sizeof s_seed);
    for (int i = 0; i < ROWS; i++)
        for (int c = 0; c < kRows[i].count; c++)
            if (!strcmp(key, kRows[i].key) && !SDL_strcasecmp(word, kRows[i].words[c])) s_set[i] = (uint8)c;
}

static void ReadSettings(void)
{
    char word[256];
    for (int i = 0; i < ROWS; i++) {
        s_set[i] = kRows[i].normal;
        if (Bof2IniGet(kFile, kSection, kRows[i].key, word, sizeof word)) SetWord(kRows[i].key, word);
    }
    if (Bof2IniGet(kFile, kSection, "Seed", word, sizeof word)) SetWord("Seed", word);
#if BOF2_TEST_TOOLS
    const char *e = getenv("BOF2_RANDO");
    snprintf(word, sizeof word, "%s", e ? e : "");
    for (char *p = strtok(word, ","); p; p = strtok(NULL, ",")) {
        char *eq = strchr(p, '=');
        if (eq) { *eq = 0; SetWord(p, eq + 1); }
    }
#endif
}

/* ---- the seed's folder */

static FILE *Open(const char *name, const char *how)
{
    char leaf[300], path[1024];
    snprintf(leaf, sizeof leaf, "%s/%s", s_root, name);
    return snesrecomp_exe_dir_path(leaf, path, sizeof path) ? fopen(path, how) : NULL;
}

static void WriteHex(FILE *f, const char *name, const uint8 *p, int n, const char *end)
{
    fprintf(f, "  \"%s\": \"", name);
    while (n--) fprintf(f, "%02X", *p++);
    fprintf(f, "\"%s\n", end);
}

static void WriteSeed(void)
{
    static const char *const kKinds[] = { "chest", "dresser", "sunken", "key" };
    FILE *f = Open("seed.json", "wb");
    if (!f) { fprintf(stderr, "[rando] ERROR: cannot write %s/seed.json\n", s_root); return; }
    fprintf(f, "{\n  \"generator\": \"%s\",\n  \"seed\": \"", BOF2_RANDO_GENERATOR);
    for (const char *p = s_seed; *p; p++) fprintf(f, *p == '"' || *p == '\\' ? "\\%c" : "%c", *p);
    fprintf(f, "\",\n  \"options\": { \"hidden\": %d, \"fishing\": %d, \"shops\": %d, \"drops\": %d },\n",
            s_opt.hidden, s_opt.fishing, s_opt.shops, s_opt.drops);
    WriteHex(f, "shop_lists", s_shops, kBof2ShopBytes, ",");
    WriteHex(f, "enemy_drops", s_drops, kBof2DropBytes, ",");
    fprintf(f, "  \"items\": [\n");
    int first = 1;
    for (int i = 0; i < s_n; i++) {
        if (!Bof2RandoTakesPart(&s_locs[i], &s_opt)) continue;
        fprintf(f, "%s    { \"kind\": \"%s\", \"number\": %d, \"item\": \"%02X\" }", first ? "" : ",\n", kKinds[s_locs[i].kind], s_locs[i].number, s_items[i]);
        first = 0;
    }
    fprintf(f, "\n  ]\n}\n");
    fclose(f);
}

static int ReadHex(const char *line, const char *name, uint8 *out, int n)
{
    const char *p = strstr(line, name);
    if (!p || !(p = strchr(p, ':')) || !(p = strchr(p, '"'))) return 0;
    for (p++; n--; p += 2) { unsigned v; if (sscanf(p, "%2x", &v) != 1) return 0; *out++ = (uint8)v; }
    return 1;
}

static int SameThings(const uint8 *a, const uint8 *b, int n)
{
    int c[256] = { 0 };
    for (int i = 0; i < n; i++) { c[a[i]]++; c[b[i]]--; }
    for (int i = 0; i < 256; i++) if (c[i]) return 0;
    return 1;
}

/* The placement the seed's game began with. Only one that is whole counts: every place once, no item lost or doubled. */
static int ReadSeed(const uint8 *rom)
{
    static char line[4096];
    uint8 items[kBof2MostLocs], was[kBof2MostLocs], shops[kBof2ShopBytes], drops[kBof2DropBytes];
    int got = 0;
    FILE *f = Open("seed.json", "rb");
    if (!f) return 0;
    for (int i = 0; i < s_n; i++) items[i] = was[i] = s_locs[i].item;
    int seen[kBof2MostLocs] = { 0 };
    while (fgets(line, sizeof line, f)) {
        char kind[16];
        int number;
        unsigned item;
        if (sscanf(line, " { \"kind\": \"%15[a-z]\", \"number\": %d, \"item\": \"%x\"", kind, &number, &item) == 3) {
            const int k = !strcmp(kind, "chest") ? kBof2Chest : !strcmp(kind, "dresser") ? kBof2Hidden : kBof2Sunken;
            for (int i = 0; i < s_n; i++)
                if (s_locs[i].kind == k && s_locs[i].number == number && Bof2RandoTakesPart(&s_locs[i], &s_opt) && !seen[i]++)
                    items[i] = (uint8)item;
        }
        got |= ReadHex(line, "\"shop_lists\"", shops, kBof2ShopBytes) | ReadHex(line, "\"enemy_drops\"", drops, kBof2DropBytes) << 1;
    }
    fclose(f);
    int ok = got == 3;
    for (int i = 0; i < s_n; i++) ok &= seen[i] == Bof2RandoTakesPart(&s_locs[i], &s_opt) && !(s_locs[i].kind == kBof2Sunken && Bof2RandoIsMoney(items[i]));
    if (!ok || !SameThings(items, was, s_n) || !SameThings(shops, rom + kBof2ShopAt, kBof2ShopBytes) || !SameThings(drops, rom + kBof2DropAt, kBof2DropBytes)) {
        fprintf(stderr, "[rando] %s/seed.json is damaged; the seed gives the same game again\n", s_root);
        return 0;
    }
    memcpy(s_items, items, sizeof items);
    memcpy(s_shops, shops, sizeof shops);
    memcpy(s_drops, drops, sizeof drops);
    return 1;
}

static const char *Name(const uint8 *rom, size_t size, uint8 item, char out[24])
{
    Bof2RandoItemName(rom, size, item, out, 24);
    for (char *p = out; *p; p++) if (*p == '<') *p = '\'';   /* the font's apostrophe */
    return out;
}

static void WriteSpoiler(const uint8 *rom, size_t size)
{
    char now[24], was[24];
    FILE *f = Open("spoiler.txt", "wb");
    if (!f) return;
    fprintf(f, "Breath of Fire II randomizer, seed %s\n\nPlace, its item, and what the original game has there:\n\n", s_seed);
    for (int i = 0; i < s_n; i++) {
        if (!Bof2RandoTakesPart(&s_locs[i], &s_opt)) continue;
        char place[96];
        snprintf(place, sizeof place, "%s: %s", s_locs[i].place, s_locs[i].spot);
        fprintf(f, "%-58s %-9s (%s)\n", place, Name(rom, size, s_items[i], now), Name(rom, size, s_locs[i].item, was));
    }
    if (s_opt.shops) {
        fprintf(f, "\nShops, in the game's own order:\n");
        for (int i = 0, list = 0, first = 1; i < kBof2ShopBytes; i++) {
            if (!s_shops[i]) { if (!first) fprintf(f, "\n"); list++; first = 1; continue; }
            Name(rom, size, s_shops[i], now);
            if (first) fprintf(f, "%2d: %s", list + 1, now); else fprintf(f, ", %s", now);
            first = 0;
        }
    }
    fclose(f);
}

/* ---- the image */

static void Fill(uint8 *rom, uint32 size)
{
    (void)size;
    for (int i = 0; i < s_n; i++)
        if (Bof2RandoTakesPart(&s_locs[i], &s_opt))
            for (int k = 0; k < s_locs[i].spots; k++) rom[s_locs[i].at[k]] = s_items[i];
    if (s_opt.shops) memcpy(rom + kBof2ShopAt, s_shops, kBof2ShopBytes);
    if (s_opt.drops) memcpy(rom + kBof2DropAt, s_drops, kBof2DropBytes);
}

static void MenuRows(void);

void Bof2RandoOnMachineReady(void)
{
    ReadSettings();
    MenuRows();
    if (s_set[ENABLED] && (s_set[NEWSEED] || !s_seed[0])) {
        Bof2RandomLetters(s_seed, 10);
        s_set[NEWSEED] = 0;
        if (!Bof2IniSet(kFile, kSection, "Seed", s_seed) || !Bof2IniSet(kFile, kSection, "NewSeed", "keep"))
            fprintf(stderr, "[rando] ERROR: cannot write %s\n", kFile);
    }
    memcpy(s_run, s_set, sizeof s_run);
    if (!s_set[ENABLED]) return;
    if (Bof2ApOn()) { fprintf(stderr, "[rando] off: Archipelago places the items\n"); return; }
    if (Bof2LangDefinitive()) {   /* the translations keep the places, shops and drops where the original has them */
        fprintf(stderr, "[rando] off: the Definitive Edition has shops and treasure of its own\n");
        snes_osd_push("Randomizer is off: the Definitive Edition has its own shops and treasure", 8000);
        return;
    }
    const uint8 *rom = g_snes->cart->rom;
    const size_t size = g_snes->cart->romImageSize;
    s_n = Bof2RandoLocate(rom, size, s_locs, kBof2MostLocs);
    if (s_n < 0) {
        fprintf(stderr, "[rando] off: this game keeps its items elsewhere\n");
        snes_osd_push("Randomizer is off: it needs the original English game or a translation of it", 8000);
        return;
    }
    s_opt = (Bof2RandoOptions){ .hidden = s_set[PRESET] == 3 ? s_set[HIDDEN] : s_set[PRESET] != 1,
                                .fishing = s_set[PRESET] == 3 ? s_set[FISHING] : s_set[PRESET] == 2,
                                .shops = s_set[SHOPS], .drops = s_set[DROPS] };
    const uint64 key = Bof2RandoKey(s_seed, &s_opt);
    Bof2RandoHash(key, s_hash);
    snprintf(s_root, sizeof s_root, "%s/rando/%s", RtlSaveBaseRoot(), s_hash);
    Bof2MakeFolders(s_root);
    s_loaded = ReadSeed(rom);
    if (!s_loaded) {
        Bof2RandoItems(s_locs, s_n, &s_opt, key, s_items);
        if (Bof2RandoShops(rom, size, &s_opt, key, s_shops) < 0) { fprintf(stderr, "[rando] off: the shops are not the original's\n"); return; }
        Bof2RandoDrops(rom, size, &s_opt, key, s_drops);
        WriteSeed();
    }
    for (int i = 0; i < s_n; i++) s_part += Bof2RandoTakesPart(&s_locs[i], &s_opt);
    if (s_set[SPOILER]) WriteSpoiler(rom, size);
    if (!RtlSetSaveBaseRoot(s_root)) { fprintf(stderr, "[rando] ERROR: cannot use %s for saves\n", s_root); return; }
    SnesRa_SetBlocked("Achievements are off in a randomized game");
    Bof2RomEditAdd(Fill);
    s_on = 1;
    fprintf(stderr, "[rando] seed %s, folder %s: %d places, %s\n", s_seed, s_root, s_part, s_loaded ? "read from seed.json" : "shuffled");
}

/* ---- the Esc menu */

static int Get(void *ud) { return s_set[(intptr_t)ud]; }
static int Running(void *ud) { return s_run[(intptr_t)ud]; }
static int Zero(void *ud) { (void)ud; return 0; }
/* Why the whole page rests: the language, or Archipelago, which places the items itself. launcher/Conflicts.cs says the same. */
static const char *Resting(void)
{
    if (Bof2LangDefinitive()) return "Off in the Definitive Edition, which has its own shops and treasure.";
    return Bof2ApOn() ? "Off while Archipelago is on: its room places the items." : NULL;
}
static int Dimmed(void *ud) { const int i = (int)(intptr_t)ud; return Resting() || (i && !s_set[ENABLED]) || ((i == HIDDEN || i == FISHING) && s_set[PRESET] != 3); }

static void Set(void *ud, int v)
{
    const int i = (int)(intptr_t)ud;
    if (v < 0 || v >= kRows[i].count || Resting()) return;
    s_set[i] = (uint8)v;
    if (!Bof2IniSet(kFile, kSection, kRows[i].key, kRows[i].words[v])) snes_osd_push("Setting could not be saved", 4000);
}

static void SeedText(void *ud, int v, char *out, size_t cap)
{
    (void)ud; (void)v;
    snprintf(out, cap, "%.24s", s_on ? s_seed : "NONE");
}

static void MenuRows(void)
{
    const int before = snes_settings_menu_count(), page = snes_settings_menu_new_page();
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Page, .label = "RANDOMIZER", .target = page,
        .help = "Shuffles the items for a new game. Changes count from the next start." });
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Info, .label = "PLAYING SEED", .get = Zero, .value_text = SeedText, .page = page });
    for (int i = 0; i < ROWS; i++)
        snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Choice, .label = kRows[i].label, .choices = kRows[i].choices,
            .count = kRows[i].count, .get = Get, .set = Set, .running = Running, .dimmed = Dimmed, .restart = 1,
            .indent = i == HIDDEN || i == FISHING, .ud = (void *)(intptr_t)i, .help = Resting() ? Resting() : kRows[i].help, .page = page });
    const int added = snes_settings_menu_count() - before;
    fprintf(stderr, "[rando] menu rows %d of %d\n", added, ROWS + 2);
}
