/* Text read aloud, and captions (accessibility). Off by default.
 *
 * One text engine writes all dialogue, battle messages and shop talk (src/bof2_text.c). Every letter it draws passes
 * $C0:75CD with its code in A (the text itself, dictionary words, and names and numbers put into it), whatever the
 * text speed; codes below $13 go through $C0:7581: 02 new line, 04 wait for a button
 * (end of a page), 01 end of the message. A question's end is seen in the engine's state. The hooks copy each page into a host buffer and never change the game. When
 * a page is complete its plain text goes to a worker thread, which owns the voice and speaks it, cutting off the page
 * before; the game never waits for speech.
 *
 * Letters (USA): $41-$5A A-Z, $61-$7A a-z, $30-$39 digits, $FF space; the signs are the game's own (kSigns, read from
 * its font). Unknown codes are left out (each is logged once).
 *
 * Voices: SAPI 5 lists only its own registry key (Speech\Voices\Tokens: the "Desktop" voices), while the voices
 * added in Windows Settings are OneCore voices (Speech_OneCore\Voices\Tokens). SAPI speaks with a OneCore token when
 * it is given the token's full path, so both keys are listed; a name in both is listed once. config.ini holds the
 * token's name, the last part of its path.
 *
 * Tests: BOF2_TTS_LOG=<file> writes each page as a line, and then no voice is made at all; with BOF2_TTS_WAV=<file> the
 * voice goes into a WAV file. With SDL_AUDIODRIVER=dummy nothing is ever spoken aloud. */
#include "bof2_tts.h"
#include "bof2_icons.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "host_paths.h"
#include "snes_settings_menu.h"
#include "desktop/host_api.h"
#include "host_main.h"
#include "snes_overlay_draw.h"
#include "bof2_options.h"
#include "bof2_sound.h"
#include "snes_hud.h"
#include "snes/ppu.h"

extern Ppu *g_ppu;

#ifdef _WIN32
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sapi.h>
#endif

enum { kGlyphHook = 0xC075CDu, kCodeHook = 0xC07581u, kLineCap = 1024, kQueue = 32, kMaxVoices = 64 };

static const int kRateValue[] = { -3, 0, 3, 6 };
static int s_on, s_captions, s_rate = 1, s_volume = 100, s_voice;
static char s_caption[kLineCap];
static int s_caption_frame = -1;   /* s_voice: 0 = default, else index + 1 into s_voice_ids */
static char s_voice_ids[kMaxVoices][256];    /* full token path, for ISpObjectToken_SetId */
static const char *s_voice_names[kMaxVoices]; /* the last part of the path: what tts_voice.txt holds */
static unsigned s_voice_langs[kMaxVoices];    /* the token's first Language attribute (an LCID), 0 if none */
static char s_voice_labels[kMaxVoices + 1][64];
static const char *s_voice_choices[kMaxVoices + 1];
static int s_voice_count;
static char s_line[kLineCap];
static int s_len;
static unsigned char s_unknown_logged[256];

/* ---------------------------------------------------------------- character map */

/* Drawn next to words in the game's own font. */
static const struct { uint8_t code; const char *text; } kSigns[] = {
    { 0x29, "-" }, { 0x2A, "\"" }, { 0x2B, "\"" }, { 0x2D, "." }, { 0x2E, ":" }, { 0x3B, "," }, { 0x3C, "'" },
    { 0x3D, "." }, { 0x3E, "!" }, { 0x3F, "?" },
};

static int same_ci(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        const int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y) return 0;
    }
    return *a == *b;
}

static const char *s_kind;   /* the sign in front of a piece of gear: read after its name, "Bowie dagger" */

static void end_kind(void)
{
    if (!s_kind) return;
    const char *kind = s_kind;
    const int n = (int)strlen(kind), k = s_len - n;
    s_kind = NULL;
    if (k >= 0 && !_strnicmp(s_line + k, kind, (size_t)n)) return;   /* "Whip" is not a whip whip */
    if (s_len + n + 1 < kLineCap) s_len += snprintf(s_line + s_len, kLineCap - (size_t)s_len, " %s", kind);
}

static void put(int ch)
{
    if (s_kind && !(ch >= '0' && ch <= '9') && !(ch >= 'A' && ch <= 'Z') && !(ch >= 'a' && ch <= 'z') && ch != '-') end_kind();
    if (ch == ' ' && (s_len == 0 || s_line[s_len - 1] == ' ')) return;
    if (s_len < kLineCap - 1) s_line[s_len++] = (char)ch;
}

static void put_text(const char *t)
{
    if (strcmp(t, "-")) end_kind();
    const size_t n = strlen(t);
    if (s_len + n < kLineCap) { memcpy(s_line + s_len, t, n); s_len += (int)n; }
}

/* One letter. Returns 0 when the code is not known. */
static int put_glyph(unsigned c)
{
    if (Bof2IconWord((uint8)c)) { end_kind(); s_kind = Bof2IconWord((uint8)c); return 1; }
    if (c == 0xFF || c == 0x7E || c == 0x0D) { put(' '); return 1; }   /* 7E joins two words of a choice */
    if (c == 0x3D && s_len >= 3 && !memcmp(s_line + s_len - 3, "...", 3)) return 1;   /* a long row of dots */
    if (c == 0x3A) {                                /* the opening mark: after the speaker's name, or first of all */
        while (s_len && s_line[s_len - 1] == ' ') s_len--;
        if (s_len) put_text(": ");
        return 1;
    }
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) { put((int)c); return 1; }
    for (size_t i = 0; i < sizeof kSigns / sizeof kSigns[0]; i++) if (kSigns[i].code == c) { put_text(kSigns[i].text); return 1; }
    return 0;
}

/* ---------------------------------------------------------------- worker */

#ifdef _WIN32
/* SPDFID_WaveFormatEx ({C31ADBAE-527F-4ff5-A230-F62BB61FF70C}, SpeechAudioFormatGUIDWave in sapi.h): declared by
 * sapi.h but not in sapi.lib for this toolchain. */
static const GUID kWaveFormatExId = { 0xC31ADBAE, 0x527F, 0x4FF5, { 0xA2, 0x30, 0xF6, 0x2B, 0xB6, 0x1F, 0xF7, 0x0C } };

static CRITICAL_SECTION s_lock;
static HANDLE s_wake, s_thread;
static char s_queue[kQueue][kLineCap];
static int s_head, s_tail;
static volatile LONG s_quit, s_settings_gen;
static char s_log_path[1024], s_wav_path[1024];

static void apply_voice(ISpVoice *v)
{
    if (s_voice <= 0 || s_voice > s_voice_count) { ISpVoice_SetVoice(v, NULL); return; }
    WCHAR id[256];
    MultiByteToWideChar(CP_UTF8, 0, s_voice_ids[s_voice - 1], -1, id, 256);
    ISpObjectToken *token = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_SpObjectToken, NULL, CLSCTX_ALL, &IID_ISpObjectToken, (void **)&token))) {
        if (SUCCEEDED(ISpObjectToken_SetId(token, NULL, id, FALSE))) ISpVoice_SetVoice(v, token);
        ISpObjectToken_Release(token);
    }
}

/* No sound card in this session (tests): nothing may be heard. */
static int quiet(void)
{
    const char *d = getenv("SDL_AUDIODRIVER");
    return d && !strcmp(d, "dummy");
}

static DWORD WINAPI worker(LPVOID arg)
{
    (void)arg;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    ISpVoice *voice = NULL;
    ISpStream *stream = NULL;
    const int to_wav = s_wav_path[0] != 0, log_only = !to_wav && (s_log_path[0] || quiet());
    if (!log_only && SUCCEEDED(CoCreateInstance(&CLSID_SpVoice, NULL, CLSCTX_ALL, &IID_ISpVoice, (void **)&voice)) && to_wav) {
        WAVEFORMATEX wfx = { WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0 };
        WCHAR wpath[1024];
        MultiByteToWideChar(CP_UTF8, 0, s_wav_path, -1, wpath, 1024);
        if (SUCCEEDED(CoCreateInstance(&CLSID_SpStream, NULL, CLSCTX_ALL, &IID_ISpStream, (void **)&stream)) &&
            SUCCEEDED(ISpStream_BindToFile(stream, wpath, SPFM_CREATE_ALWAYS, &kWaveFormatExId, &wfx, 0)))
            ISpVoice_SetOutput(voice, (IUnknown *)stream, TRUE);
        else {
            fprintf(stderr, "[tts] cannot open %s for the voice; not speaking\n", s_wav_path);
            if (stream) { ISpStream_Release(stream); stream = NULL; }
            ISpVoice_Release(voice); voice = NULL;
        }
    }
    if (!log_only && !voice) fprintf(stderr, "[tts] no SAPI voice; dialogue is not read aloud\n");
    LONG gen = -1;
    char page[kLineCap];
    while (!s_quit) {
        WaitForSingleObject(s_wake, INFINITE);
        for (;;) {
            EnterCriticalSection(&s_lock);
            const int have = s_head != s_tail;
            if (have) { memcpy(page, s_queue[s_tail], kLineCap); s_tail = (s_tail + 1) % kQueue; }
            LeaveCriticalSection(&s_lock);
            if (!have) break;
            if (s_log_path[0]) {
                FILE *f = fopen(s_log_path, "ab");
                if (f) { fprintf(f, "%s\n", page); fclose(f); }
            }
            if (!voice) continue;
            if (gen != s_settings_gen) { gen = s_settings_gen; ISpVoice_SetRate(voice, kRateValue[s_rate]); ISpVoice_SetVolume(voice, (USHORT)s_volume); apply_voice(voice); }
            WCHAR w[kLineCap];
            MultiByteToWideChar(CP_UTF8, 0, page, -1, w, kLineCap);
            /* WAV: every page in full, one after another. Speakers: the newest page cuts off the one before. */
            ISpVoice_Speak(voice, w, to_wav ? SPF_IS_NOT_XML : SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, NULL);
        }
    }
    if (voice) {
        if (!to_wav) ISpVoice_Speak(voice, L"", SPF_ASYNC | SPF_PURGEBEFORESPEAK, NULL);
        ISpVoice_Release(voice);
    }
    if (stream) { ISpStream_Close(stream); ISpStream_Release(stream); }
    CoUninitialize();
    return 0;
}

static void start_worker(void)
{
    if (s_thread) return;
    InitializeCriticalSection(&s_lock);
    s_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    s_thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
}

static void enqueue(const char *text)
{
    if (!s_thread) start_worker();
    EnterCriticalSection(&s_lock);
    snprintf(s_queue[s_head], kLineCap, "%s", text);
    s_head = (s_head + 1) % kQueue;
    if (s_head == s_tail) s_tail = (s_tail + 1) % kQueue;   /* full: drop the oldest */
    LeaveCriticalSection(&s_lock);
    SetEvent(s_wake);
}

/* Latin-1 letters with marks, folded to plain capitals for the menu font (A-Z, digits, punctuation). */
static char fold_upper(unsigned c)
{
    static const char kLatin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsAAAAAAACEEEEIIIIDNOOOOO/OUUUUYTY";
    if (c >= 0xC0) c = (unsigned char)kLatin1[c - 0xC0];
    if (c >= 'a' && c <= 'z') c -= 32;
    return c >= 32 && c <= 90 ? (char)c : c >= 0x80 ? '?' : ' ';
}

/* "Maria" + "Portuguese (Brazil)" -> "MARIA (PORTUGUESE, BRAZIL)". */
static void make_label(char *out, size_t cap, const WCHAR *name, const WCHAR *lang)
{
    WCHAR w[160];
    if (lang[0]) {
        WCHAR l[96];
        size_t k = 0;
        for (const WCHAR *p = lang; *p && k < 95; p++) {
            if (p[0] == ' ' && p[1] == '(') { l[k++] = ','; continue; }
            if (*p == '(' || *p == ')') continue;
            l[k++] = *p;
        }
        l[k] = 0;
        _snwprintf(w, 160, L"%ls (%ls)", name, l);
    } else
        _snwprintf(w, 160, L"%ls", name);
    w[159] = 0;
    size_t k = 0;
    for (const WCHAR *p = w; *p && k < cap - 1; p++) out[k++] = fold_upper(*p <= 0xFF ? *p : 0x80);
    out[k] = 0;
}

/* One key of voice tokens: `root` is the path SetId takes, `sub` the same key under HKEY_LOCAL_MACHINE. */
static void enumerate_key(const char *root, const char *sub)
{
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, sub, 0, KEY_READ, &key) != ERROR_SUCCESS) return;
    for (DWORD i = 0; s_voice_count < kMaxVoices; i++) {
        char name[128];
        DWORD n = sizeof name;
        if (RegEnumKeyExA(key, i, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        int seen = 0;
        for (int j = 0; j < s_voice_count && !seen; j++) seen = same_ci(s_voice_names[j], name);
        if (seen) continue;
        /* The token's description is "Microsoft Maria - Portuguese (Brazil)"; Attributes\Name is "Microsoft Maria". */
        WCHAR desc[160] = L"", attr_name[96] = L"", lang[32] = L"", wname[128];
        MultiByteToWideChar(CP_UTF8, 0, name, -1, wname, 128);
        DWORD dn = sizeof desc;
        RegGetValueW(key, wname, NULL, RRF_RT_REG_SZ, NULL, desc, &dn);
        WCHAR attrs[160];
        _snwprintf(attrs, 160, L"%ls\\Attributes", wname);
        attrs[159] = 0;
        dn = sizeof attr_name;
        RegGetValueW(key, attrs, L"Name", RRF_RT_REG_SZ, NULL, attr_name, &dn);
        dn = sizeof lang;
        RegGetValueW(key, attrs, L"Language", RRF_RT_REG_SZ, NULL, lang, &dn);   /* hex LCIDs: "416", "409;9" */
        const WCHAR *dash = wcsstr(desc, L" - ");
        WCHAR shown[96];
        if (attr_name[0]) _snwprintf(shown, 96, L"%ls", attr_name);
        else if (dash) _snwprintf(shown, 96, L"%.*ls", (int)(dash - desc), desc);
        else _snwprintf(shown, 96, L"%ls", desc[0] ? desc : wname);
        shown[95] = 0;
        const WCHAR *nm = wcsncmp(shown, L"Microsoft ", 10) ? shown : shown + 10;

        const int v = s_voice_count;
        snprintf(s_voice_ids[v], sizeof s_voice_ids[0], "%s\\%s", root, name);
        s_voice_names[v] = strrchr(s_voice_ids[v], '\\') + 1;
        s_voice_langs[v] = (unsigned)wcstoul(lang, NULL, 16);
        make_label(s_voice_labels[v + 1], sizeof s_voice_labels[0], nm, dash ? dash + 3 : L"");
        s_voice_count++;
    }
    RegCloseKey(key);
}

static void enumerate_voices(void)
{
    enumerate_key("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens", "SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens");
    enumerate_key("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech_OneCore\\Voices\\Tokens",
                  "SOFTWARE\\Microsoft\\Speech_OneCore\\Voices\\Tokens");
}

#else
static void enqueue(const char *text) { (void)text; }
static void enumerate_voices(void) {}
#endif

/* ---------------------------------------------------------------- hooks */

static char s_said[kLineCap];                                   /* the last page, for the test tools */
static unsigned s_pages;
const char *Bof2TtsSaid(unsigned *pages) { *pages = s_pages; return s_said; }

static void flush_page(void)
{
    end_kind();
    while (s_len && s_line[s_len - 1] == ' ') s_len--;
    s_line[s_len] = 0;
    if (s_len && s_on) {
        enqueue(s_line);
        snprintf(s_said, sizeof s_said, "%s", s_line);
        s_pages++;
    }
    if (s_len && s_captions) { snprintf(s_caption, sizeof s_caption, "%s", s_line); s_caption_frame = snes_frame_counter; }
    s_len = 0;
}

uint32 Bof2TtsGlyph(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (!(s_on || s_captions) || !snesrecomp_host_frame_is_live()) return 0;
    const unsigned c = cpu->A & 0xFF;
    if (!put_glyph(c) && !s_unknown_logged[c]) { s_unknown_logged[c] = 1; fprintf(stderr, "[tts] character code %02X is not mapped; left out\n", c); }
    return 0;
}

/* A question ends in a choice, not in a page or message end: the engine then waits in state $0C ($7E:1C80). */
void Bof2TtsAfterFrame(void)
{
    if (s_len && !RtlSpeculativeFrame() && g_ram[0x1C80] == 0x0C) flush_page();
}

uint32 Bof2TtsCode(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (!(s_on || s_captions) || !snesrecomp_host_frame_is_live()) return 0;
    switch (cpu->A & 0xFF) {
    case 0x02: put(' '); break;                 /* new line */
    case 0x01: case 0x04: flush_page(); break;  /* end of message, end of page */
    default: break;
    }
    return 0;
}

/* ---------------------------------------------------------------- captions */

/* The last complete page, word-wrapped at 30 characters, in a box at the top of the picture: shown for 2 s plus
 * 1/15 s a character of emulated time, or until the next page. */
static int draw_page(uint32_t *px, int stride, int w, int h)
{
    if (!s_captions || s_caption_frame < 0 || !g_ppu || PPU_forcedBlank(g_ppu) || PPU_brightness(g_ppu) != 15) return 0;
    const int len = (int)strlen(s_caption), age = snes_frame_counter - s_caption_frame;
    if (age < 0 || age > 120 + 4 * len) return 0;
    enum { kCols = 30, kRows = 5 };
    char lines[kRows][kCols + 1];
    int n = 0;
    const char *p = s_caption;
    while (*p && n < kRows) {
        while (*p == ' ') p++;
        int take = (int)strlen(p);
        if (take > kCols) { take = kCols; while (take > 0 && p[take] != ' ') take--; if (!take) take = kCols; }
        for (int i = 0; i < take; i++) {
            char c = p[i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 32);
            if (c < 32 || c > 90) c = ' ';
            lines[n][i] = c;
        }
        lines[n][take] = 0;
        n++;
        p += take;
    }
    if (!n) return 0;
    const int bw = 16 * kCols + 16, bh = 20 * n + 12, x = (w - bw) / 2, y = 16;
    snes_ovl_fill_rect(px, stride, h, x, y, bw, bh, 0xD0000000u);
    snes_ovl_stroke_rect(px, stride, h, x, y, bw, bh, 0xFFC8D0E0u);
    for (int i = 0; i < n; i++) snes_ovl_draw_text(px, stride, h, x + 8, y + 8 + 20 * i, lines[i], 0xFFFFFFFFu, 2);
    return 1;
}

/* ---------------------------------------------------------------- options (rows: src/bof2_sound.c) */

static void arm(int on)
{
    Bof2Arm(kGlyphHook, on);
    Bof2Arm(kCodeHook, on);
    s_len = 0;
}

static void find_voice(void)
{
    s_voice = 0;
    for (int i = 0; i < s_voice_count && !s_voice; i++) if (same_ci(g_bof2_voice, s_voice_names[i])) s_voice = i + 1;
}

void Bof2TtsApply(void)
{
    const int was = s_on || s_captions;
    s_on = g_bof2_sound[SND_READ];
    s_captions = g_bof2_sound[SND_CAPTIONS];
    s_rate = g_bof2_sound[SND_SPEED];
    s_volume = Bof2SoundVoiceVolume();
    find_voice();
    if (!s_captions) s_caption_frame = -1;
    if (was != (s_on || s_captions)) arm(!was);
#ifdef _WIN32
    InterlockedIncrement(&s_settings_gen);
    if (!s_on && s_thread) enqueue("");                       /* stops the voice in the middle of a page */
#endif
}

int Bof2TtsVoices(const char *const **choices) { *choices = s_voice_choices; return s_voice_count + 1; }
int Bof2TtsVoiceGet(void *ud) { (void)ud; return s_voice; }
void Bof2TtsVoiceSet(void *ud, int v)
{
    (void)ud;
    if (v < 0 || v > s_voice_count) return;
    snprintf(g_bof2_voice, sizeof g_bof2_voice, "%s", v ? s_voice_names[v - 1] : "");
    snesrecomp_desktop_config_set("Sound", "Voice", g_bof2_voice);
    Bof2TtsApply();
}

void Bof2TtsOnMachineReady(void)
{
    enumerate_voices();
    snprintf(s_voice_labels[0], sizeof s_voice_labels[0], "DEFAULT");
    for (int i = 0; i <= s_voice_count; i++) s_voice_choices[i] = s_voice_labels[i];
#ifdef _WIN32
    const char *e = getenv("BOF2_TTS_LOG");
    if (e) snprintf(s_log_path, sizeof s_log_path, "%s", e);
    e = getenv("BOF2_TTS_WAV");
    if (e) snprintf(s_wav_path, sizeof s_wav_path, "%s", e);
#endif
    snes_hud_register_draw(draw_page);
    Bof2TtsApply();
}

void Bof2TtsOnShutdown(void)
{
#ifdef _WIN32
    if (!s_thread) return;
    s_quit = 1;
    SetEvent(s_wake);
    WaitForSingleObject(s_thread, 5000);
    CloseHandle(s_thread);
    s_thread = NULL;
#endif
}
