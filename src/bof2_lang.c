/* Languages from the player's own translation patch. Adapted from Breath of Fire 1's bof_lang.c.
 *
 * Nothing translated ships with the game. The player's patch file (.ips or .bps) lies in languages/, in the data folder
 * or beside the program. At start, before the machine exists, it is applied to the ROM image in memory, for a ROM
 * without and with a 512-byte copier header, and counts only when the result has the pinned SHA-256: a file is
 * recognised by what it makes, never by its name.
 *
 * Two kinds:
 *   text only   Spanish. Every changed byte is text, a table or the font, so the compiled code all stays in use and every
 *               option works as in English.
 *   own code    Translations with their own text engine, on a 4 MB image. They change the start and interrupt addresses,
 *               so the whole game runs in snesrecomp's interpreter. A hook is armed only where the bytes around it are
 *               still the original's (Bof2Arm), and an option only when it is in kProven below: it was played and
 *               checked there. New options are therefore off in these languages until somebody proves them.
 *
 * The language is config.ini [Language] Language. Without a matching patch the game plays in English and says so. */
#include "bof2_lang.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#endif

#include "achievements/snes_ra.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "content_pack.h"
#include "host_main.h"
#include "host_paths.h"
#include "sha256.h"
#include "desktop/config.h"
#include "snes/snes.h"
#include "snes_osd.h"
#include "snes_settings_menu.h"

typedef struct Lang {
    const char *code, *name, *label;   /* label: capitals the menu font has */
    const char *sha256;                /* the patched image, without a copier header */
    uint8_t headered;                  /* the release is made for a ROM with a copier header: tried first */
    uint8_t own_code;
    uint8_t checks_rom;                /* adds up the whole ROM once, at its first start */
} Lang;

static const Lang kLangs[] = {
    { "es", "Spanish", "ESPANOL", "d03323f1f496d62a29c4e9a71b2779ebe92d736df2bdef067d6681424270665e", 1, 0 },
    { "en-ryusui", "English (Ryusui)", "ENGLISH (RYUSUI)",
      "30e2983cc3c53780009793ca69ef7ba03160e2240cfd012895c8794f747c36e5", 0, 1, 1 },
    { "en-definitive", "English (Definitive Edition)", "ENGLISH (DEFINITIVE)",
      "405c0dbd1b0f4e1be89995367cef763f79b2891affac8d1f4ba35a7f1a94e377", 0, 1, 1 },   /* a whole hack, on top of Ryusui's */
    { "pt-BR", "Portuguese (Brazil)", "PORTUGUES (BRASIL)",
      "257624e3263acbebd9ac9980b26bebc77fd7aa2e6f7809bdac01aff3ab436167", 0, 1 },
    { "de", "German", "DEUTSCH", "60c4565e3369b9eb5ebc1ed1066c6bfae3c73660fa04122ba518c91fab2d45c2", 1, 1, 1 },
};
enum { kLangCount = sizeof kLangs / sizeof kLangs[0], kHeader = 0x200, kMaxPatch = 16 << 20 };

/* Options proven in the translations (and the hack) with their own code (docs/LANGUAGES.md has the checks). */
static const char *const kProven[] = {
    "TextSpeed", "RandomBattles", "ScarfCollar", "ExpRate", "ZennyRate", "MaxStats", "ConfirmButton", "ReduceFlashing", "WaveEffects", "Widescreen",
    "SmoothBattles", "FixCrashes", "FixAgilityUp", "FixShamanLuck", "FixKuwadora", "FixBabaruku", "FixEnemyMagic",
    "OriginalMusic", "PackVolume", "AfterBattle", "FastForwardMusic",
    "BattleSpeed", "SharedExp", "PartyChange", "UncapDamage", "UncapStats", "EnemyHp", "SortBag", "Stats", "Timer", "TimerStart", "TimerSplits", "TimerCorner", "SmoothMotion",
    "FieldGuide", "GuideKey", "GuideMonsters", "GuideSpoilers", "MissableNotices", "GuideWindow",
    "DeEnemies", "DeItems", "DeSpells", "DeLearn", "DeStart", "DeLevels", "DeDrops", "DeShops", "DeWisdom",
    "DeStatus", "DeElements", "DeGear", "DeSkills", "DeFusion", "DeSmoke", "DeWarp", "DeBoombada", "DeEnding",
};

static const Lang *s_lang;         /* playing now; NULL: English */
static uint8_t *s_stock;           /* the original image, kept only for a translation with its own code */
static size_t s_stock_size;
static char s_problem[160];

const char *Bof2LangCode(void) { return s_lang ? s_lang->code : "en"; }
int Bof2StockCode(void) { return !s_lang || !s_lang->own_code; }
/* Ryusui's leaves this mark in the save memory as soon as it has passed; the starting party is read from the data soon
 * after. Should another translation mark it elsewhere, the first screen number (title program, loaded save state) ends
 * the wait: there is none yet while Ryusui's check runs. */
int Bof2LangCheckingRom(void)
{
    enum { MARK = 0x1FF2, PASSED = 0xAB, SCREEN = 0x0D96 };
    return s_lang && s_lang->checks_rom && !(g_sram_size > MARK && g_sram[MARK] == PASSED) && !g_ram[SCREEN] && !g_ram[SCREEN + 1];
}
int Bof2LangDefinitive(void) { return s_lang && !strcmp(s_lang->code, "en-definitive"); }

int Bof2LangSameBytes(uint32_t pc24)
{
    enum { AROUND = 16 };
    if (Bof2StockCode()) return 1;
    const size_t at = pc24 & 0x3FFFFF;   /* HiROM */
    /* The Definitive Edition's smoke has other code just before the end of the question about random battles; the end, and
     * the count it goes back to, are the original's. */
    if (pc24 == 0xC3279E && !strcmp(s_lang->code, "en-definitive")) return 1;
    /* Looked at one by one: the translations changed something just beside these (a table's address, a call), nothing the
     * hooks use. The bytes at the hook itself still have to be the original's. */
    static const uint32_t kBeside[] = { 0xC399FA, 0xC3A5CA, 0xC3B496, 0xC024A3 };
    for (unsigned i = 0; i < sizeof kBeside / sizeof kBeside[0]; i++)
        if (pc24 == kBeside[i] && g_snes && g_snes->cart) return !memcmp(s_stock + at, g_snes->cart->rom + at, 8);
    if (at < AROUND || at + AROUND > s_stock_size || !g_snes || !g_snes->cart) return 0;
    return !memcmp(s_stock + at - AROUND, g_snes->cart->rom + at - AROUND, 2 * AROUND);
}

uint8_t Bof2LangStockByte(uint32_t offset)
{
    if (!Bof2StockCode() && s_stock) return offset < s_stock_size ? s_stock[offset] : 0;
    return g_snes && g_snes->cart && offset < g_snes->cart->romSize ? g_snes->cart->rom[offset] : 0;
}

/* What the Definitive Edition does by itself, so there is nothing to switch: the rows of the Definitive page and two fixes. */
int Bof2LangBuiltIn(const char *key)
{
    static const char *const kIn[] = { "FixAgilityUp", "FixShamanLuck", "SharedExp", "PartyChange", "UncapDamage", "UncapStats" };
    if (!s_lang || strcmp(s_lang->code, "en-definitive")) return 0;
    for (unsigned i = 0; i < sizeof kIn / sizeof kIn[0]; i++) if (!strcmp(key, kIn[i])) return 1;
    return key[0] == 'D' && key[1] == 'e';
}

int Bof2LangOptionWorks(const char *key)
{
    if (Bof2LangBuiltIn(key)) return 0;
    /* The letters read aloud are those of the English font; no other language's font is mapped yet. */
    if (s_lang && (!strcmp(key, "ReadAloud") || !strcmp(key, "Captions"))) return 0;
    if (Bof2StockCode()) return 1;
#if BOF2_TEST_TOOLS
    if (getenv("BOF2_LANG_ALL")) return 1;   /* to try the ones that are not proven yet */
#endif
    if (Bof2LangDefinitive() && !strcmp(key, "ScarfCollar")) return 0;   /* the hack wrote the look at them anew */
    for (unsigned i = 0; i < sizeof kProven / sizeof kProven[0]; i++)
        if (!strcmp(kProven[i], key)) return 1;
    return 0;
}

/* The value is read again where it is needed (Wanted); this makes the section one the host accepts. */
static char s_key[32] = "en";
int Bof2LangBindings(SnesConfigBinding *out)
{
    out[0] = (SnesConfigBinding){ .section = "Language", .key = "Language", .type = SNES_CONFIG_STRING, .data = s_key, .capacity = sizeof s_key };
    return 1;
}

/* ---- finding and applying the patch ------------------------------------------------------------------------------ */

static int Wanted(void)   /* 0 English, 1.. kLangs */
{
    char text[32] = "";
#if BOF2_TEST_TOOLS
    const char *e = getenv("BOF2_LANG");
    if (e) snprintf(text, sizeof text, "%s", e);
    else
#endif
    if (!snesrecomp_desktop_config_get("Language", "Language", text, sizeof text)) return 0;
    for (int i = 0; i < kLangCount; i++) if (!strcmp(text, kLangs[i].code)) return i + 1;
    return 0;
}

static uint8_t *ReadPatch(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = n > 0 && n < kMaxPatch ? malloc((size_t)n) : NULL;
    if (data && fread(data, 1, (size_t)n, f) != (size_t)n) { free(data); data = NULL; }
    fclose(f);
    *size = data ? (size_t)n : 0;
    return data;
}

/* The patched image, without the header, if it is this language's. */
static uint8_t *Apply(const Lang *lang, int headered, const uint8_t *rom, size_t rom_size, const uint8_t *patch,
                      size_t patch_size, size_t *out_size)
{
    const size_t head = headered ? kHeader : 0;
    uint8_t *source = calloc(1, rom_size + head), *out = NULL;
    size_t size = 0;
    char error[160];
    if (!source) return NULL;
    memcpy(source + head, rom, rom_size);
    const int ok = cp_patch_apply(source, rom_size + head, patch, patch_size, &out, &size, error, sizeof error);
    free(source);
    if (!ok) return NULL;
    uint8_t digest[32], want[32];
    if (size > head) {
        size -= head;
        memmove(out, out + head, size);
        sha256_compute(out, size, digest);
        if (cp_hash_parse(lang->sha256, want) && !memcmp(digest, want, 32)) { *out_size = size; return out; }
    }
    free(out);
    return NULL;
}

static uint8_t *TryFile(const Lang *lang, const char *path, const uint8_t *rom, size_t rom_size, size_t *out_size)
{
    size_t n = 0;
    uint8_t *patch = ReadPatch(path, &n);
    if (!patch) return NULL;
    uint8_t *out = Apply(lang, lang->headered, rom, rom_size, patch, n, out_size);
    if (!out) out = Apply(lang, !lang->headered, rom, rom_size, patch, n, out_size);
    free(patch);
    return out;
}

static int IsPatchName(const char *name)
{
    const size_t n = strlen(name);
    if (n < 5 || name[n - 4] != '.' || (name[n - 1] | 32) != 's' || (name[n - 2] | 32) != 'p') return 0;
    return (name[n - 3] | 32) == 'i' || (name[n - 3] | 32) == 'b';
}

static uint8_t *TryFolder(const Lang *lang, const char *dir, const uint8_t *rom, size_t rom_size, size_t *out_size)
{
    uint8_t *found = NULL;
    char path[1400];
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    snprintf(path, sizeof path, "%s\\*", dir);
    HANDLE h = FindFirstFileA(path, &fd);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    do {
        if (!IsPatchName(fd.cFileName)) continue;
        snprintf(path, sizeof path, "%s\\%s", dir, fd.cFileName);
        found = TryFile(lang, path, rom, rom_size, out_size);
    } while (!found && FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d) return NULL;
    for (struct dirent *e; !found && (e = readdir(d)) != NULL; ) {
        if (!IsPatchName(e->d_name)) continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        found = TryFile(lang, path, rom, rom_size, out_size);
    }
    closedir(d);
#endif
    return found;
}

void Bof2LangPrepareRom(uint8_t **rom, size_t *size)
{
    const int wanted = Wanted();
    if (!wanted) return;
    const Lang *lang = &kLangs[wanted - 1];
    char dir[1024], beside[1024];
    size_t n = 0;
    uint8_t *image = NULL;
    if (snesrecomp_exe_dir_path("languages", dir, sizeof dir)) image = TryFolder(lang, dir, *rom, *size, &n);
    if (!image && snesrecomp_install_dir_path("languages", beside, sizeof beside) && strcmp(dir, beside))
        image = TryFolder(lang, beside, *rom, *size, &n);
    if (!image) {
        snprintf(s_problem, sizeof s_problem, "No patch for %s in the languages folder. Playing in English", lang->name);
        fprintf(stderr, "[lang] %s\n", s_problem);
        return;
    }
    s_lang = lang;
    if (lang->own_code) { s_stock = *rom; s_stock_size = *size; }
    else free(*rom);
    *rom = image;
    *size = n;
    fprintf(stderr, "[lang] %s, %zu bytes%s\n", lang->code, n, lang->own_code ? ", own code: interpreted" : "");
}

/* ---- the running machine ----------------------------------------------------------------------------------------- */

extern void MkDir(const char *path);   /* desktop host */

void Bof2LangOnMachineReady(void)
{
    if (s_problem[0]) snes_osd_push(s_problem, 10000);
    if (!s_lang) return;
    /* A translation has its own letters, so names in a save only read right in the language they were made in. English
     * stays in saves/. The host reads the battery save after this. */
    char root[64];
    static char reason[128];
    snprintf(root, sizeof root, "saves/%s", s_lang->code);
    MkDir("saves");
    MkDir(root);
    if (!RtlSetSaveBaseRoot(root)) fprintf(stderr, "[lang] ERROR: cannot use %s for saves\n", root);
    /* Achievements read the original's memory and text. */
    snprintf(reason, sizeof reason, "Only in the original English game");
    SnesRa_SetBlocked(reason);
}

static const char *s_choices[1 + kLangCount];
static int Get(void *ud) { (void)ud; return Wanted(); }
static int Running(void *ud) { (void)ud; return s_lang ? (int)(s_lang - kLangs) + 1 : 0; }
static void Set(void *ud, int v)
{
    (void)ud;
    if (v < 0 || v > kLangCount) return;
    if (snesrecomp_desktop_config_set("Language", "Language", v ? kLangs[v - 1].code : "en") < 0)
        snes_osd_push("Setting could not be saved", 4000);
}

void Bof2LangMenuRows(void)
{
    s_choices[0] = "ENGLISH";
    for (int i = 0; i < kLangCount; i++) s_choices[i + 1] = kLangs[i].label;
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Choice, .label = "LANGUAGE", .choices = s_choices,
        .count = 1 + kLangCount, .get = Get, .set = Set, .running = Running, .restart = 1,
        .help = "Ryusui's English is installed; the Companion adds the others. Each has its own saves." });
}
