/* borders.c -- see borders.h */
#include "borders.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define SEP "\\"
#else
#include <dirent.h>
#define SEP "/"
#endif

int nhl_border;
static struct { char *name, *path; } s_b[BORDER_MAX];
static int s_n;
static char s_ini[1024];

static int ieq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}
static int by_name(const void *a, const void *b)
{
    const char *x = *(char *const *)a, *y = *(char *const *)b;      /* the struct's first member */
    for (; *x && tolower((unsigned char)*x) == tolower((unsigned char)*y); x++, y++) { }
    return tolower((unsigned char)*x) - tolower((unsigned char)*y);
}
static void add(const char *dir, const char *file)
{
    size_t n = strlen(file), d = strlen(dir);
    int i;
    char *name, *path;
    if (s_n >= BORDER_MAX || n < 5 || file[0] == '.' || !ieq(file + n - 4, ".png")) return;
    if (!(name = malloc(n - 3)) || !(path = malloc(d + n + 2))) return;
    memcpy(name, file, n - 4); name[n - 4] = 0;
    sprintf(path, "%s" SEP "%s", dir, file);
    for (i = 0; i < s_n && !ieq(s_b[i].name, name); i++) { }
    if (i < s_n) { free(s_b[i].name); free(s_b[i].path); }          /* the player's own of that name */
    s_b[i].name = name; s_b[i].path = path;
    if (i == s_n) s_n++;
}
static void scan(const char *dir)
{
#ifdef _WIN32
    WIN32_FIND_DATAA f;
    char pat[1100];
    HANDLE h;
    snprintf(pat, sizeof pat, "%s\\*.png", dir);
    if ((h = FindFirstFileA(pat, &f)) == INVALID_HANDLE_VALUE) return;
    do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) add(dir, f.cFileName); while (FindNextFileA(h, &f));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d))) add(dir, e->d_name);
    if (d) closedir(d);
#endif
}

void nhl_border_init(const char *dir, const char *more, const char *ini)
{
    char want[260] = "";
    int i;
    for (i = 0; i < s_n; i++) { free(s_b[i].name); free(s_b[i].path); }
    s_n = 0; nhl_border = 0;
    snprintf(s_ini, sizeof s_ini, "%s", ini ? ini : "");
    if (dir) scan(dir);
    if (more) scan(more);
    qsort(s_b, (size_t)s_n, sizeof s_b[0], by_name);
    if (!nhl_ini_get(s_ini, "display", "border", want, sizeof want)) { nhl_border = s_n > 0; return; }  /* new: the first */
    for (i = 0; i < s_n; i++) if (ieq(s_b[i].name, want)) nhl_border = i + 1;
}
int nhl_border_count(void) { return s_n + 1; }
const char *nhl_border_name(int i) { return i > 0 && i <= s_n ? s_b[i - 1].name : "Off"; }
const char *nhl_border_path(int i) { return i > 0 && i <= s_n ? s_b[i - 1].path : NULL; }
void nhl_border_set(int i)
{
    nhl_border = i < 0 || i > s_n ? 0 : i;
    nhl_ini_put(s_ini, "display", "border", nhl_border_name(nhl_border));
}
void nhl_border_cover(int bw, int bh, int w, int h, float *x0, float *y0, float *x1, float *y1)
{
    float sw = (float)bw, sh = (float)bh;
    if ((float)bw * (float)h > (float)bh * (float)w) sw = (float)bh * (float)w / (float)h;
    else sh = (float)bw * (float)h / (float)w;
    *x0 = ((float)bw - sw) / 2; *x1 = *x0 + sw;
    *y0 = ((float)bh - sh) / 2; *y1 = *y0 + sh;
}

static char *trim(char *s)
{
    size_t n;
    while (*s == ' ' || *s == '\t') s++;
    n = strlen(s);
    while (n && strchr(" \t\r\n", s[n - 1])) s[--n] = 0;
    return s;
}
/* 1 when this line is [something]; *in then says whether it is the section wanted */
static int section(const char *line, const char *sec, int *in)
{
    char b[512], *s, *e;
    snprintf(b, sizeof b, "%s", line);
    s = trim(b);
    if (*s != '[') return 0;
    if ((e = strchr(s, ']'))) *e = 0;
    *in = ieq(trim(s + 1), sec);
    return 1;
}
static int keyed(const char *line, const char *key, char *val, size_t n)
{
    char b[512], *s, *e;
    snprintf(b, sizeof b, "%s", line);
    s = trim(b);
    if (*s == ';' || !(e = strchr(s, '='))) return 0;
    *e = 0;
    if (!ieq(trim(s), key)) return 0;
    if (val) snprintf(val, n, "%s", trim(e + 1));
    return 1;
}
int nhl_ini_get(const char *file, const char *sec, const char *key, char *out, size_t n)
{
    FILE *f = fopen(file, "r");
    char line[512];
    int in = 0, got = 0;
    if (!f) return 0;
    while (!got && fgets(line, sizeof line, f))
        if (!section(line, sec, &in) && in) got = keyed(line, key, out, n);
    fclose(f);
    return got;
}
int nhl_ini_put(const char *file, const char *sec, const char *key, const char *val)
{
    FILE *f = fopen(file, "r"), *o;
    char line[512], tmp[1100];
    int in = 0, done = 0, nl = 1;
    snprintf(tmp, sizeof tmp, "%s.new", file);
    if (!(o = fopen(tmp, "w"))) { if (f) fclose(f); return 0; }
    while (f && fgets(line, sizeof line, f)) {
        int was = in;
        if (section(line, sec, &in)) { if (was && !done) { fprintf(o, "%s=%s\n", key, val); done = 1; } }
        else if (in && keyed(line, key, NULL, 0)) { if (!done) fprintf(o, "%s=%s\n", key, val); done = 1; continue; }
        fputs(line, o);
        nl = line[0] && line[strlen(line) - 1] == '\n';
    }
    if (f) fclose(f);
    if (!done) fprintf(o, in ? "%s%s%s=%s\n" : "%s[%s]\n%s=%s\n", nl ? "" : "\n", in ? "" : sec, key, val);
    if (fclose(o)) return 0;
#ifdef _WIN32
    return MoveFileExA(tmp, file, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(tmp, file) == 0;
#endif
}

void nhl_border_compose(const uint32_t *b, int bw, int bh, int w, int h, int vw, int vh, uint32_t *out)
{
    float x0, y0, x1, y1;
    int x, y, px0 = (w - vw) / 2, py0 = (h - vh) / 2, sh = h / 80 + 1;
    nhl_border_cover(bw, bh, w, h, &x0, &y0, &x1, &y1);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            int dx = x < px0 ? px0 - x : x >= px0 + vw ? x - px0 - vw + 1 : 0;
            int dy = y < py0 ? py0 - y : y >= py0 + vh ? y - py0 - vh + 1 : 0, i, d = dx > dy ? dx : dy;
            unsigned c[3] = { 0, 0, 0 };
            if (!d) { x = px0 + vw - 1; continue; }            /* under the picture */
            for (i = 0; i < 4; i++) {                          /* 2 x 2 samples, each between its four neighbours */
                float u = x0 + (x + .25f + .5f * (i & 1)) * (x1 - x0) / w - .5f, v = y0 + (y + .25f + .5f * (i >> 1)) * (y1 - y0) / h - .5f;
                int u0 = u < 0 ? 0 : (int)u, v0 = v < 0 ? 0 : (int)v, k, ch;
                int fu = u < 0 ? 0 : (int)((u - u0) * 16), fv = v < 0 ? 0 : (int)((v - v0) * 16);
                if (u0 > bw - 1) u0 = bw - 1;
                if (v0 > bh - 1) v0 = bh - 1;
                for (k = 0; k < 4; k++) {
                    int uu = u0 + (k & 1) < bw ? u0 + (k & 1) : bw - 1, vv = v0 + (k >> 1) < bh ? v0 + (k >> 1) : bh - 1;
                    uint32_t p = b[(size_t)vv * bw + uu];
                    unsigned f = (unsigned)(((k & 1) ? fu : 16 - fu) * ((k >> 1) ? fv : 16 - fv)) * (p >> 24) / 255;
                    for (ch = 0; ch < 3; ch++) c[ch] += f * ((p >> (8 * ch)) & 255);
                }
            }
            {
                unsigned f = d < sh ? 90u + 166u * (unsigned)d / (unsigned)sh : 256u;
                out[(size_t)y * w + x] = 0xFF000000u | (c[0] / 1024 * f >> 8) | (c[1] / 1024 * f >> 8) << 8 | (c[2] / 1024 * f >> 8) << 16;
            }
        }
}
