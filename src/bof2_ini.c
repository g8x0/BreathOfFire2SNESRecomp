/* See bof2_ini.h. */
#include "bof2_ini.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "desktop/sdl_compat.h"
#include "host_paths.h"

extern void MkDir(const char *path);   /* desktop host */

int Bof2IniOn(const char *v) { return !strcmp(v, "on") || !strcmp(v, "1") || !strcmp(v, "true") || !strcmp(v, "yes"); }

static char *Read(const char *file, char *path, size_t cap)
{
    FILE *f = snesrecomp_exe_dir_path(file, path, cap) ? fopen(path, "rb") : NULL;
    char *text = calloc(1, 1 << 16);
    if (f) {
        if (text) text[fread(text, 1, (1 << 16) - 1, f)] = 0;
        fclose(f);
    }
    return text;
}

/* One line without its end, blanks around it cut. Returns the next line. */
static const char *Line(const char *p, char *out, size_t cap)
{
    const char *end = p + strcspn(p, "\n");
    const char *a = p, *b = end;
    while (a < b && (*a == ' ' || *a == '\t')) a++;
    while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r')) b--;
    snprintf(out, cap, "%.*s", (int)(b - a), a);
    return *end ? end + 1 : end;
}

/* The value when `line` sets `key`, else NULL. */
static const char *Value(const char *line, const char *key)
{
    const size_t n = strlen(key);
    if (strncmp(line, key, n)) return NULL;
    line += n + strspn(line + n, " \t");
    return *line == '=' ? line + 1 + strspn(line + 1, " \t") : NULL;
}

static int IsSection(const char *line, const char *section)
{
    const size_t n = strlen(section);
    return line[0] == '[' && !strncmp(line + 1, section, n) && line[n + 1] == ']';
}

int Bof2IniGet(const char *file, const char *section, const char *key, char *out, size_t cap)
{
    char path[1024], line[1024];
    char *text = Read(file, path, sizeof path);
    int in = 0, found = 0;
    for (const char *p = text; p && *p && !found;) {
        p = Line(p, line, sizeof line);
        if (line[0] == '[') { in = IsSection(line, section); continue; }
        const char *v = in ? Value(line, key) : NULL;
        if (v) { snprintf(out, cap, "%s", v); found = 1; }
    }
    free(text);
    return found;
}

int Bof2IniSet(const char *file, const char *section, const char *key, const char *value)
{
    char path[1024], temp[1032], line[1024];
    char *text = Read(file, path, sizeof path);
    snprintf(temp, sizeof temp, "%s.new", path);
    FILE *f = text ? fopen(temp, "wb") : NULL;
    int in = 0, done = 0;
    if (!f) { free(text); return 0; }
    for (const char *p = text; *p;) {
        p = Line(p, line, sizeof line);
        if (line[0] == '[') {
            if (in && !done) { fprintf(f, "%s=%s\n", key, value); done = 1; }
            in = IsSection(line, section);
        }
        if (in && Value(line, key)) {
            if (!done) fprintf(f, "%s=%s\n", key, value);
            done = 1;
        } else fprintf(f, "%s\n", line);
    }
    if (!in && !done) fprintf(f, "[%s]\n", section);
    if (!done) fprintf(f, "%s=%s\n", key, value);
    const int ok = !ferror(f);
    fclose(f);
    free(text);
    if (!ok) { remove(temp); return 0; }
    remove(path);
    return !rename(temp, path);
}

void Bof2MakeFolders(const char *path)
{
    char part[512], full[1024];
    for (size_t i = 1; path[i - 1]; i++) {
        if (path[i] && path[i] != '/') continue;
        snprintf(part, sizeof part, "%.*s", (int)i, path);
        if (snesrecomp_exe_dir_path(part, full, sizeof full)) MkDir(full);
    }
}

void Bof2RandomLetters(char *out, int n)
{
    uint64_t x = (uint64_t)time(NULL) ^ SDL_GetPerformanceCounter() * 0x9E3779B97F4A7C15ull;
    for (int i = 0; i < n; i++) {
        x ^= x >> 33; x *= 0xFF51AFD7ED558CCDull; x ^= x >> 33;
        out[i] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[x >> 59];
    }
    out[n] = 0;
}
