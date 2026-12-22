/* Side art for battle grounds, made ahead of time (make_sides.py runs this). One side at a time; the caller mirrors the
 * picture for the left one. Every side cell takes a picture cell a constant step away, from the picture or from its
 * mirror image; exact passes down the columns and along the rows pick the steps whose joins show least.
 * After the idea of snesrecomp runner/src/snes/ws_picture_extend.c. What is different: mirrored sources, slopes that
 * leave the picture hold its edge row, pixels that touch count as well as whole tiles, dark colours count for more,
 * and a hard cut costs more than many soft ones. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
enum { C = 32, R = 20, N = C * R, T = 2 * N, MAXL = 400 };
static float *Dm; static int uniq; static int tof[T]; static float *Ea, *Ed; /* edge differences */
static float g_pow, g_edge;
#define D(a,b) Dm[(size_t)tof[a]*uniq+tof[b]]
static float cost(float v) { return v + v * v * g_pow; }
/* what the eye sees of b beside / below a: how far from a join the picture (or its mirror) has, or how badly the
 * touching pixels differ */
static float across(int a, int b) {
    float v = g_edge + Ea[(size_t)tof[a] * uniq + tof[b]];
    if (a % C < C - 1) v = fminf(v, D(a + 1, b));
    if (b % C) v = fminf(v, D(a, b - 1));
    return v;
}
static float below(int a, int b) {
    float v = g_edge + Ed[(size_t)tof[a] * uniq + tof[b]];
    if (a % N < N - C) v = fminf(v, D(a + C, b));
    if (b % N >= C) v = fminf(v, D(a, b - C));
    return v;
}
/* pix: T cells * 192 floats (picture then its mirror image); ban: T bytes, cells never used; */
__declspec(dllexport) int solve(const float *pix, const uint8_t *ban, int side, int want, int flips, float pw, float edge,
                                float hold, float flipcost, int16_t *out, float *seam) {
    g_pow = pw; g_edge = edge;
    uniq = 0; int *rep = malloc(sizeof(int) * T);
    for (int c = 0; c < T; c++) {
        int u = 0; while (u < uniq && memcmp(pix + (size_t)rep[u] * 192, pix + (size_t)c * 192, 768)) u++;
        if (u == uniq) rep[uniq++] = c;
        tof[c] = u;
    }
    size_t UU = (size_t)uniq * uniq;
    Dm = malloc(UU * 4); Ea = malloc(UU * 4); Ed = malloc(UU * 4);
    for (int a = 0; a < uniq; a++) for (int b = 0; b < uniq; b++) {
        const float *p = pix + (size_t)rep[a] * 192, *q = pix + (size_t)rep[b] * 192; float s = 0, h = 0, v = 0;
        if (b >= a) { for (int i = 0; i < 192; i++) s += (p[i] - q[i]) * (p[i] - q[i]); Dm[a * (size_t)uniq + b] = Dm[b * (size_t)uniq + a] = sqrtf(s / 192); }
        for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) {
            float d = p[(i * 8 + 7) * 3 + k] - q[i * 8 * 3 + k]; h += d * d;
            d = p[(56 + i) * 3 + k] - q[i * 3 + k]; v += d * d; }
        Ea[a * (size_t)uniq + b] = sqrtf(h / 24); Ed[a * (size_t)uniq + b] = sqrtf(v / 24);
    }
    /* labels: a step (dx,dy) into the picture or into its mirror image */
    int cnt = 0, cap = 2 * C * (2 * 16 + 1); int8_t *lx = malloc(cap), *ly = malloc(cap), *lf = malloc(cap);
    float *fit = malloc(sizeof(float) * cap * R), *whole = malloc(sizeof(float) * cap), *band = malloc(sizeof(float) * cap);
    for (int f = 0; f <= flips; f++) for (int dx = 1; dx <= C - !f; dx++) for (int dy = -16; dy <= 16; dy++) {
        lx[cnt] = dx; ly[cnt] = dy; lf[cnt] = f; float sum = 0; int dep = f ? 1 : C - dx < 3 ? C - dx : 3;
        for (int y = 0; y < R; y++) {
            int fy = y - dy; float m = 0; if (fy < 0 || fy >= R) { fit[cnt * R + y] = -1; sum += 40; continue; }
            if (f) m = across(y * C + C - 1, N + fy * C + C - dx) ;
            else { for (int j = 0; j < dep; j++) m += D(y * C + C - 1 - j, fy * C + C - 1 - j - dx); m /= dep; }
            fit[cnt * R + y] = m; sum += m;
        }
        whole[cnt++] = sum;
    }
    uint8_t *pick = calloc(cnt, 1), *used = malloc(cnt); int n = 0;
#define TAKE(keep, arr) do { memset(used, 0, cnt); for (int k = 0; k < (keep) && n < want; k++) { int b = -1; float bv = FLT_MAX; \
    for (int i = 0; i < cnt; i++) if (!used[i] && arr[i] < bv) { bv = arr[i]; b = i; } if (b < 0) break; used[b] = 1; if (!pick[b]) { pick[b] = 1; n++; } } } while (0)
    TAKE(want / 4, whole);
    for (int f = 1; f <= flips; f++) { for (int i = 0; i < cnt; i++) band[i] = lf[i] ? whole[i] : FLT_MAX; TAKE(8, band); }
    static const int H[4] = {6, 4, 2, 1}, K[4] = {5, 5, 3, 3};
    for (int b = 0; b < 4; b++) for (int y0 = 0; y0 + H[b] <= R; y0 += (H[b] + 1) / 2) {
        for (int i = 0; i < cnt; i++) { band[i] = 0; for (int y = y0; y < y0 + H[b]; y++) { float v = fit[i * R + y]; if (v < 0) { band[i] = FLT_MAX; break; } band[i] += v; } }
        TAKE(K[b], band);
    }
    int *sel = malloc(sizeof(int) * n), L = 0; for (int i = 0; i < cnt; i++) if (pick[i]) sel[L++] = i;
    int *src = malloc(sizeof(int) * side * R * L); float *own = calloc((size_t)side * R * L, 4);
#define SRC(x,y,l) src[((x)*R+(y))*L+(l)]
#define OWN(x,y,l) own[((x)*R+(y))*L+(l)]
    for (int x = 0; x < side; x++) for (int y = 0; y < R; y++) for (int l = 0; l < L; l++) {
        int dx = lx[sel[l]], dy = ly[sel[l]], k = x / dx + 1, fy = y - dy * k, fx = C + x - dx * k; float o = lf[sel[l]] ? flipcost : 0;
        /* a slope that leaves the picture holds its last row: right for what is flat there, dear for anything else */
        if (fy < 0) { o += hold * (fy < -4 ? 2 : 1); fy = 0; } if (fy >= R) { o += hold * (fy > R + 4 ? 2 : 1); fy = R - 1; }
        int c = fy * C + fx + (lf[sel[l]] ? N : 0); SRC(x, y, l) = c; if (ban[c]) o += 400; OWN(x, y, l) = o;
    }
    int16_t *lab = malloc(sizeof(int16_t) * side * R);
#define LAB(x,y) lab[(x)*R+(y)]
#define CELL(x,y) ((x) < 0 ? (y)*C+C+(x) : SRC(x,y,LAB(x,y)))
    float *best = malloc(4 * L), *next = malloc(4 * L); int16_t *back = malloc(2 * L * 64);
    float *dn = malloc((size_t)4 * side * R * L * L);
#pragma omp parallel for
    for (int x = 0; x < side; x++) for (int y = 1; y < R; y++) { float *d = dn + ((size_t)x * R + y) * L * L;
        for (int a = 0; a < L; a++) for (int b = 0; b < L; b++) *d++ = cost(below(SRC(x, y - 1, a), SRC(x, y, b))); }
    for (int sweep = 0; sweep < 14; sweep++) {
        int changed = 0;
        for (int xx = 0; xx < side; xx++) { int x = sweep & 1 ? side - 1 - xx : xx;
            for (int y = 0; y < R; y++) {
                int le = CELL(x - 1, y), ri = sweep && x + 1 < side ? CELL(x + 1, y) : -1; float *d = y ? dn + ((size_t)x * R + y) * L * L : 0;
                if (!y) memset(best, 0, 4 * L); else { for (int l = 0; l < L; l++) next[l] = FLT_MAX;
                    for (int a = 0; a < L; a++, d += L) for (int l = 0; l < L; l++) if (best[a] + d[l] < next[l]) { next[l] = best[a] + d[l]; back[y * L + l] = a; }
                    float *t = best; best = next; next = t; }
                for (int l = 0; l < L; l++) { int c = SRC(x, y, l); best[l] += OWN(x, y, l) + cost(across(le, c)) + (ri >= 0 ? cost(across(c, ri)) : 0); }
            }
            int l = 0; for (int i = 1; i < L; i++) if (best[i] < best[l]) l = i;
            for (int y = R - 1; y >= 0; y--) { changed += LAB(x, y) != l; LAB(x, y) = l; if (y) l = back[y * L + l]; }
        }
        /* rows, each exactly with the rows above and below as they are */
        for (int y = 0; y < R; y++) {
            static int16_t bk[64][MAXL];
            for (int x = 0; x < side; x++) {
                if (!x) for (int l = 0; l < L; l++) best[l] = cost(across(y * C + C - 1, SRC(0, y, l)));
                else { for (int l = 0; l < L; l++) { next[l] = FLT_MAX; }
                    for (int a = 0; a < L; a++) { int ca = SRC(x - 1, y, a); for (int l = 0; l < L; l++) { if (best[a] >= next[l]) continue; float v = best[a] + cost(across(ca, SRC(x, y, l))); if (v < next[l]) { next[l] = v; bk[x][l] = a; } } }
                    float *t = best; best = next; next = t; }
                for (int l = 0; l < L; l++) { best[l] += OWN(x, y, l);
                    if (y) best[l] += dn[((size_t)x * R + y) * L * L + (size_t)LAB(x, y - 1) * L + l];
                    if (y + 1 < R) best[l] += dn[((size_t)x * R + y + 1) * L * L + (size_t)l * L + LAB(x, y + 1)]; }
            }
            int l = 0; for (int i = 1; i < L; i++) if (best[i] < best[l]) l = i;
            for (int x = side - 1; x >= 0; x--) { changed += LAB(x, y) != l; LAB(x, y) = l; if (x) l = bk[x][l]; }
        }
        if (!changed) break;
    }
    for (int x = 0; x < side; x++) for (int y = 0; y < R; y++) { int c = CELL(x, y); out[y * side + x] = c;
        seam[y * side + x] = fmaxf(across(CELL(x - 1, y), c), y ? below(CELL(x, y - 1), c) : 0); }
    free(rep); free(Dm); free(Ea); free(Ed); free(lx); free(ly); free(lf); free(fit); free(whole); free(band); free(pick); free(used); free(sel);
    free(src); free(own); free(lab); free(best); free(next); free(back); free(dn);
    return L;
}
