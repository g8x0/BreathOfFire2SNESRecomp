/* See bof2_toast.h. Up to four messages, the newest at the bottom, five seconds each, in the overlay's Latin-1 letters:
 * mixed case and whole names. A long one wraps, up to three lines; past that it ends in "...". */
#include "bof2_toast.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "desktop/sdl_compat.h"
#include "snes_hud.h"
#include "snes_overlay_draw.h"

enum { TOASTS = 4, SHOWN_MS = 5000, SCALE = 2, PAD = 12, WORDS = 48, LINES = 3 };

static struct { char text[240]; uint64_t until; } s_toast[TOASTS];
static int s_ready;

void Bof2Toast(const char *fmt, ...)
{
    char text[240], plain[240];
    size_t n = 0;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    for (const char *p = text; *p; p++) if ((unsigned char)*p > 4) plain[n++] = *p;
    plain[n] = 0;
    fprintf(stderr, "[toast] frame %d: %s\n", snes_frame_counter, plain);
    fflush(stderr);   /* the tests wait for it */
    if (!s_ready) return;
    memmove(&s_toast[0], &s_toast[1], sizeof s_toast[0] * (TOASTS - 1));
    memcpy(s_toast[TOASTS - 1].text, text, sizeof text);
    s_toast[TOASTS - 1].until = SDL_GetTicks() + SHOWN_MS;
}

/* The game's message window: a light line between two dim ones, corners cut, deep violet inside. */
static void Window(uint32_t *px, int stride, int h, int x, int y, int w, int bh)
{
    static uint32_t rim[49];
    if (!rim[24]) {
        static const char kRim[7][8] = { ".aaaaa.", "abbbbba", "abaaaba", "aba#aba", "abaaaba", "abbbbba", ".aaaaa." };
        for (int i = 0; i < 49; i++) {
            const char c = kRim[i / 7][i % 7];
            rim[i] = c == 'a' ? 0xFF636373u : c == 'b' ? 0xFFD6C6E7u : c == '#' ? 0xF0210052u : 0;
        }
    }
    const SnesOvlNineSlice src = { rim, 7, 7, 7, 3, 3, 3, 3, 0 };
    snes_ovl_draw_9slice(px, stride, h, x, y, w, bh, &src, 2);
}

typedef struct Word { char text[72]; uint32_t colour; int w, line; } Word;

static uint32_t Colour(char code)
{
    static const uint32_t k[5] = { 0, 0xFFFFD65Au, 0xFF8CDEFFu, 0xFFF0E8F8u, 0xFFFF8470u };
    return k[(unsigned char)code];
}

static int Width(const char *s) { return snes_ovl_font_text_width(s, SCALE); }

static int Layout(const char *p, int most, Word *word, int *lines, int line_w[LINES])
{
    uint32_t colour = Colour(3);
    int n = 0, line = 0, x = 0;
    while (*p && n < WORDS) {
        Word *w = &word[n];
        size_t k = 0;
        for (; *p == ' ' || (*p && (unsigned char)*p <= 4); p++) if (*p != ' ') colour = Colour(*p);
        if (!*p) break;
        w->colour = colour;
        for (; *p && *p != ' '; p++) {
            if ((unsigned char)*p <= 4) colour = Colour(*p);
            else if (k + 4 < sizeof w->text) w->text[k++] = *p;
        }
        w->text[k] = 0;
        w->w = Width(w->text);
        if (x && x + Width(" ") + w->w > most) {
            if (line == LINES - 1) {           /* no room: the word before ends in dots */
                Word *last = w - 1;
                size_t len = strlen(last->text);
                while (len > 1 && x - last->w + Width(last->text) + Width("...") > most) last->text[--len] = 0;
                strcat(last->text, "...");
                line_w[line] = x - last->w + Width(last->text);
                last->w = Width(last->text);
                break;
            }
            line++;
            x = 0;
        }
        x += (x ? Width(" ") : 0) + w->w;
        w->line = line;
        line_w[line] = x;
        n++;
    }
    *lines = line + 1;
    return n;
}

static int Draw(uint32_t *px, int stride, int w, int h)
{
    const uint64_t now = SDL_GetTicks();
    const SnesOvlFont *before = snes_ovl_get_font();
    int drew = 0, y = 12;
    snes_ovl_set_font(snes_ovl_font_latin1());
    const int lh = snes_ovl_font_line_height(SCALE);
    for (int i = 0; i < TOASTS; i++) {
        Word word[WORDS];
        int lines, line_w[LINES] = { 0 }, line = -1, x = 0;
        if (!s_toast[i].text[0] || s_toast[i].until < now) continue;
        const int n = Layout(s_toast[i].text, 488 - 2 * PAD, word, &lines, line_w);
        int widest = 0;
        for (int k = 0; k < lines; k++) if (line_w[k] > widest) widest = line_w[k];
        const int bw = widest + 2 * PAD, bh = lines * lh + 2 * PAD - 4;
        Window(px, stride, h, (w - bw) / 2, y, bw, bh);
        for (int k = 0; k < n; k++) {
            if (word[k].line != line) { line = word[k].line; x = (w - line_w[line]) / 2; }
            else x += Width(" ");
            snes_ovl_font_draw_text(px, stride, h, x, y + PAD - 2 + line * lh, word[k].text, word[k].colour, SCALE);
            x += word[k].w;
        }
        y += bh + 4;
        drew = 1;
    }
    snes_ovl_set_font(before);
    return drew;
}

void Bof2ToastStart(void)
{
    if (s_ready) return;
    s_ready = 1;
    snes_hud_register_draw(Draw);
}
