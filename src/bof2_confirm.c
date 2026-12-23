/* Confirm button: which face button is the SNES A, as in the Breath of Fire port (its src/bof_confirm.c).
 *
 * The game confirms with SNES A and cancels with SNES B. The pad map (config.ini [GamepadMap] Controls) puts SNES A on
 * the right face button and B on the bottom one, where a Nintendo pad prints them. On an Xbox pad those are labelled B
 * and A, so "A (Xbox)" makes the two change places, whatever the player bound them to.
 *
 * The swap lies on top of the player's bindings and is never written to config.ini: the host reads its pad map again
 * from a copy of [GamepadMap] with the two entries of each Controls line exchanged. The keyboard is not touched. */
#include "bof2_options.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "desktop/config.h"
#include "host_main.h"
#include "host_paths.h"

/* The host's default when config.ini has no Controls line (config.c kDefaultGamepadCmds). */
static const char kDefaultControls[] = "DpadUp, DpadDown, DpadLeft, DpadRight, Back, Start, B, A, Y, X, Lb, Rb";

static char *ReadText(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = n >= 0 ? (char *)malloc((size_t)n + 1) : NULL;
    if (s) s[fread(s, 1, (size_t)n, f)] = 0;
    fclose(f);
    return s;
}

/* "Controls = a, b, c, ..." with entries 7 and 8 (SNES A and B; the order is Up, Down, Left, Right, Select, Start,
 * A, B, X, Y, L, R) exchanged, appended to out. */
static void PutSwapped(FILE *out, const char *key, const char *value)
{
    const char *start[16], *end[16];
    int n = 0;
    for (const char *p = value; n < 16; n++) {
        start[n] = p;
        const char *c = strchr(p, ',');
        end[n] = c ? c : p + strlen(p);
        if (!c) { n++; break; }
        p = c + 1;
    }
    fprintf(out, "%s = ", key);
    for (int i = 0; i < n; i++) {
        const int j = i == 6 && n > 7 ? 7 : i == 7 ? 6 : i;
        fprintf(out, "%s%.*s", i ? "," : "", (int)(end[j] - start[j]), start[j]);
    }
    fputc('\n', out);
}

/* Rebuilds the host's pad map from config.ini, swapped or not. */
static void Rebuild(void)
{
    const char *config = snesrecomp_desktop_config_path();
    if (!g_bof2_opt[OPT_CONFIRM]) { ConfigReloadGamepadMap(config); return; }
    char tmp[1100] = "";
#ifdef _WIN32
    char dir[MAX_PATH];
    if (GetTempPathA(sizeof dir, dir)) snprintf(tmp, sizeof tmp, "%sbof2-padmap-%lu.ini", dir, (unsigned long)GetCurrentProcessId());
#elif defined(__ANDROID__)
    if (!snesrecomp_exe_dir_path("padmap.tmp", tmp, sizeof tmp)) tmp[0] = 0;   /* an app has no /tmp */
#else
    snprintf(tmp, sizeof tmp, "/tmp/bof2-padmap-%d.ini", (int)getpid());
#endif
    FILE *out = tmp[0] ? fopen(tmp, "w") : NULL;
    if (!out) { ConfigReloadGamepadMap(config); return; }
    fputs("[GamepadMap]\n", out);
    char *text = ReadText(config);
    int in_map = 0, seen[2] = { 0, 0 };
    for (char *line = text, *next; line && *line; line = next) {
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        size_t len = strlen(p);
        while (len && (p[len - 1] == '\r' || p[len - 1] == ' ' || p[len - 1] == '\t')) p[--len] = 0;
        if (*p == '[') { in_map = !_stricmp(p, "[GamepadMap]"); continue; }
        if (!in_map || *p == '#' || *p == ';' || !*p) continue;
        char *eq = strchr(p, '=');
        if (!eq) continue;
        char key[64];
        size_t k = (size_t)(eq - p);
        while (k && (p[k - 1] == ' ' || p[k - 1] == '\t')) k--;
        snprintf(key, sizeof key, "%.*s", (int)k, p);
        const char *value = eq + 1;
        while (*value == ' ' || *value == '\t') value++;
        char *hash = strchr(value, '#');   /* a comment after the value */
        if (hash) { *hash = 0; for (char *t = hash; t > value && (t[-1] == ' ' || t[-1] == '\t'); ) *--t = 0; }
        if (!_strnicmp(key, "Controls", 8)) {
            PutSwapped(out, key, value);
            if (!_stricmp(key, "Controls")) seen[0] = 1;
            if (!_stricmp(key, "ControlsP2")) seen[1] = 1;
        } else {
            fprintf(out, "%s = %s\n", key, value);
        }
    }
    free(text);
    if (!seen[0]) PutSwapped(out, "Controls", kDefaultControls);
    if (!seen[1]) PutSwapped(out, "ControlsP2", kDefaultControls);
    fclose(out);
    ConfigReloadGamepadMap(tmp);
    remove(tmp);
}

void Bof2ConfirmApply(void)
{
    static int s_swapped;
    if (s_swapped == g_bof2_opt[OPT_CONFIRM]) return;   /* at start the host has read the map already */
    s_swapped = g_bof2_opt[OPT_CONFIRM];
    Rebuild();
}
