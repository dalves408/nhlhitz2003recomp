/* borders.c: the .ini text values, the folder's list and the part of a picture that fills a window. */
#undef NDEBUG
#include "../src/borders.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(p, m) _mkdir(p)
#else
#include <sys/stat.h>
#endif
static void put(const char *p, const char *t) { FILE *f = fopen(p, "w"); assert(f); fputs(t, f); fclose(f); }
int main(void)
{
    char v[64], all[512];
    float a, b, c, d;
    FILE *f;
    size_t n;
    mkdir("bt", 0755); mkdir("bt/borders", 0755);
    put("bt/borders/2 Fire.png", ""); put("bt/borders/1 Ice.PNG", ""); put("bt/borders/README.txt", "");
    put("bt/s.ini", "; mine\n[display]\nvsync=1\n[extras]\nborder=7");       /* no line end at the end */
    nhl_border_init("bt/borders", "bt/none", "bt/s.ini");
    assert(nhl_border_count() == 3 && nhl_border == 1 && !strcmp(nhl_border_name(1), "1 Ice") && !strcmp(nhl_border_name(0), "Off"));
    nhl_border_set(2);
    assert(nhl_ini_get("bt/s.ini", "DISPLAY", "Border", v, sizeof v) && !strcmp(v, "2 Fire"));
    assert(nhl_ini_put("bt/s.ini", "net", "name", "Ann B"));
    nhl_border_init("bt/borders", NULL, "bt/s.ini");
    assert(nhl_border == 2);
    nhl_border_set(0);
    nhl_border_init("bt/borders", NULL, "bt/s.ini");
    assert(nhl_border == 0 && !nhl_border_path(0));
    f = fopen("bt/s.ini", "r"); n = fread(all, 1, sizeof all - 1, f); all[n] = 0; fclose(f);
    assert(!strcmp(all, "; mine\n[display]\nvsync=1\nborder=Off\n[extras]\nborder=7\n[net]\nname=Ann B\n"));
    nhl_border_cover(1600, 900, 1920, 1200, &a, &b, &c, &d);    /* 16:10 window: the sides go */
    assert(a == 80 && b == 0 && c == 1520 && d == 900);
    nhl_border_cover(1600, 900, 2100, 900, &a, &b, &c, &d);
    assert(a == 0 && c == 1600 && b > 107 && d < 793);
    puts("borders: ok");
    return 0;
}
