/* The sound options: one table for config.ini [Sound], the launcher (launcher/NativeConfig.cs) and the Esc menu. The
 * features are in bof2_music.c, bof2_ffaudio.c, bof2_tts.c and bof2_jukebox.c. */
#include "bof2_sound.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bof2_ffaudio.h"
#include "bof2_jukebox.h"
#include "bof2_lang.h"
#include "bof2_music.h"
#include "bof2_tts.h"
#include "host_main.h"
#include "snes_settings_menu.h"

typedef struct Row {
    const char *key, *label, *const *choices;
    uint8 count, normal, indent;
    void (*apply)(void);
    const char *help;
} Row;

static const char *const kOnOff[] = { "OFF", "ON" };
static const char *const kPercent[] = { "100%", "90%", "80%", "70%", "60%", "50%", "40%", "30%", "20%", "10%" };
static const char *const kAfter[] = { "GO ON", "START AGAIN" };
static const char *const kFast[] = { "NORMAL TEMPO", "SPED UP", "MUTE" };
static const char *const kSpeed[] = { "SLOW", "NORMAL", "FAST", "FASTEST" };

static const Row kRows[SND_COUNT] = {
    [SND_ORIGINAL] = { "OriginalMusic", "USE ORIGINAL MUSIC", kOnOff, 2, 0, 0, Bof2MusicApply,
        "Plays the game's own music and leaves your music pack where it is." },
    [SND_PACK_VOLUME] = { "PackVolume", "PACK VOLUME", kPercent, 10, 0, 1, Bof2MusicApply,
        "How loud the pack's tracks are beside the sound effects." },
    [SND_AFTER_BATTLE] = { "AfterBattle", "AFTER A BATTLE", kAfter, 2, 0, 1, NULL,
        "The pack's field music goes on where the battle interrupted it, or starts again as in the original." },
    [SND_FAST_FORWARD] = { "FastForwardMusic", "FAST-FORWARD MUSIC", kFast, 3, 0, 0, Bof2FfAudioApply,
        "Normal tempo keeps music and sounds at their own speed while you hold fast-forward." },
    [SND_READ] = { "ReadAloud", "READ TEXT ALOUD", kOnOff, 2, 0, 0, Bof2TtsApply,
        "A Windows voice reads each page of dialogue, battle messages and shop talk." },
    [SND_SPEED] = { "VoiceSpeed", "VOICE SPEED", kSpeed, 4, 1, 1, Bof2TtsApply, "How fast the voice reads." },
    [SND_VOICE_VOLUME] = { "VoiceVolume", "VOICE VOLUME", kPercent, 10, 0, 1, Bof2TtsApply, "How loud the voice is." },
    [SND_CAPTIONS] = { "Captions", "CAPTIONS", kOnOff, 2, 0, 0, Bof2TtsApply,
        "Shows each finished page of text in large plain letters at the top of the picture." },
};

uint8 g_bof2_sound[SND_COUNT];
char g_bof2_voice[128];

int Bof2SoundPackVolume(void) { return 100 - 10 * g_bof2_sound[SND_PACK_VOLUME]; }
int Bof2SoundVoiceVolume(void) { return 100 - 10 * g_bof2_sound[SND_VOICE_VOLUME]; }

static int Parse(void *data, const char *value)
{
    char *end;
    const long v = strtol(value, &end, 10);
    while (*end == ' ' || *end == '\t') end++;
    if (end == value || (*end && *end != '#' && *end != ';')) return 0;
    if (v < 0 || v >= kRows[(uint8 *)data - g_bof2_sound].count) return 0;
    *(uint8 *)data = (uint8)v;
    return 1;
}

int Bof2SoundBindings(SnesConfigBinding *out)
{
    for (int i = 0; i < SND_COUNT; i++) {
        g_bof2_sound[i] = kRows[i].normal;
        out[i] = (SnesConfigBinding){ .section = "Sound", .key = kRows[i].key, .type = SNES_CONFIG_U8,
                                      .data = &g_bof2_sound[i], .parse = Parse };
    }
    out[SND_COUNT] = (SnesConfigBinding){ .section = "Sound", .key = "Voice", .type = SNES_CONFIG_STRING,
                                          .data = g_bof2_voice, .capacity = sizeof g_bof2_voice };
    return SND_COUNT + 1;
}

#if BOF2_TEST_TOOLS
int Bof2SoundTest(const char *args)
{
    const char *eq = strchr(args, '=');
    const size_t n = eq ? (size_t)(eq - args) : strlen(args);
    if (eq && n == 5 && !strncmp(args, "Voice", 5)) { snprintf(g_bof2_voice, sizeof g_bof2_voice, "%s", eq + 1); Bof2TtsApply(); return 0; }
    for (int i = 0; i < SND_COUNT; i++) {
        if (strlen(kRows[i].key) != n || strncmp(args, kRows[i].key, n)) continue;
        if (eq && !Parse(&g_bof2_sound[i], eq + 1)) return -1;
        if (eq && kRows[i].apply) kRows[i].apply();
        return g_bof2_sound[i];
    }
    return -1;
}
#endif

static int Blocked(int i) { return !Bof2LangOptionWorks(kRows[i].key); }

static int OnGet(void *ud) { return g_bof2_sound[(intptr_t)ud]; }
static void OnSet(void *ud, int v)
{
    const int i = (int)(intptr_t)ud;
    char text[8];
    if (v < 0 || v >= kRows[i].count || Blocked(i)) return;
    g_bof2_sound[i] = (uint8)v;
    snprintf(text, sizeof text, "%d", v);
    snesrecomp_desktop_config_set("Sound", kRows[i].key, text);
    if (kRows[i].apply) kRows[i].apply();
}
static int NotHere(void *ud) { return Blocked((int)(intptr_t)ud); }
static int NoPack(void *ud) { (void)ud; return Blocked(SND_ORIGINAL) || !Bof2MusicFound(); }
static int NoPackPlays(void *ud) { (void)ud; return !Bof2MusicFound() || g_bof2_sound[SND_ORIGINAL]; }
static int NoVoice(void *ud) { (void)ud; return !g_bof2_sound[SND_READ]; }
static void PackText(void *ud, int v, char *out, size_t cap)
{
    (void)ud; (void)v;
    if (Bof2MusicFound()) snprintf(out, cap, "%d OF 47 SONGS", Bof2MusicFound());
    else snprintf(out, cap, "NONE");
}

static int s_wanted;
static void Add(SnesSettingItem item) { s_wanted++; snes_settings_menu_add(&item); }
static void AddRow(int i, int page)
{
    Add((SnesSettingItem){ .kind = kSnesSetting_Choice, .label = kRows[i].label, .choices = kRows[i].choices,
        .count = kRows[i].count, .indent = kRows[i].indent, .get = OnGet, .set = OnSet, .ud = (void *)(intptr_t)i,
        .help = !Blocked(i) ? kRows[i].help : i == SND_READ || i == SND_CAPTIONS
            ? "English only for now: this language's letters are not known to it. Your setting is kept."
            : "Not in this language: the translation has its own code here. Your setting is kept for the others.", .page = page,
        .dimmed = i == SND_ORIGINAL ? NoPack : i == SND_PACK_VOLUME || i == SND_AFTER_BATTLE ? NoPackPlays
                : i == SND_SPEED || i == SND_VOICE_VOLUME ? NoVoice : NotHere });
}

void Bof2SoundOnMachineReady(void)
{
    /* What the language playing cannot have is held at the original here; config.ini keeps the player's own. */
    if (Blocked(SND_ORIGINAL)) g_bof2_sound[SND_ORIGINAL] = 1;
    if (Blocked(SND_FAST_FORWARD)) g_bof2_sound[SND_FAST_FORWARD] = 1;   /* sped up, as the console would */
    if (Blocked(SND_READ)) g_bof2_sound[SND_READ] = 0;
    if (Blocked(SND_CAPTIONS)) g_bof2_sound[SND_CAPTIONS] = 0;
#ifndef _WIN32
    g_bof2_sound[SND_READ] = 0;
#endif
    Bof2MusicOnMachineReady();
    Bof2FfAudioOnMachineReady();
    Bof2TtsOnMachineReady();

    const int before = snes_settings_menu_count();
    const int page = snes_settings_menu_new_page();
    Add((SnesSettingItem){ .kind = kSnesSetting_Header, .label = "SOUND" });
    Add((SnesSettingItem){ .kind = kSnesSetting_Page, .label = "MUSIC AND VOICES", .target = page,
        .help = "Your music pack, music while fast-forwarding, text read aloud and captions." });
    Add((SnesSettingItem){ .kind = kSnesSetting_Header, .label = "MUSIC", .page = page });
    Add((SnesSettingItem){ .kind = kSnesSetting_Info, .label = "MUSIC PACK", .value_text = PackText, .page = page });
    for (int i = SND_ORIGINAL; i <= SND_FAST_FORWARD; i++) AddRow(i, page);
    Add((SnesSettingItem){ .kind = kSnesSetting_Header, .label = "READING", .page = page });
#ifdef _WIN32   /* the voices are Windows' own */
    AddRow(SND_READ, page);
    const char *const *voices;
    const int count = Bof2TtsVoices(&voices);
    Add((SnesSettingItem){ .kind = kSnesSetting_Choice, .label = "VOICE", .choices = voices, .count = count, .indent = 1,
        .get = Bof2TtsVoiceGet, .set = Bof2TtsVoiceSet, .dimmed = NoVoice, .page = page,
        .help = "The voices installed in Windows. More can be added in Windows Settings, under Speech." });
    AddRow(SND_SPEED, page);
    AddRow(SND_VOICE_VOLUME, page);
#else
    (void)NoVoice;
#endif
    AddRow(SND_CAPTIONS, page);
    s_wanted += Bof2JukeboxOnMachineReady();

    const int added = snes_settings_menu_count() - before;
    fprintf(stderr, "[sound] menu rows %d of %d\n", added, s_wanted);
    if (added != s_wanted) fprintf(stderr, "[sound] ERROR: the settings menu is full, rows are missing\n");
}
