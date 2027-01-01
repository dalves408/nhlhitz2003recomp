/* extras.c -- widescreen, skipped intros, picture extras and cheats: the parts that reach into the game.
 *
 * The functions here named sub_XXXXXXXX stand in front of the game's own; cmake/nhl_hooks.cmake renames the
 * translated ones to nhl_orig_XXXXXXXX, so nothing in the translation is edited by hand. A wrapper that has nothing
 * to do only calls the original. */
#include "extras.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif
#ifdef _WIN32
#define HITZ_TLS __declspec(thread)
#else
#define HITZ_TLS __thread
#endif
extern HITZ_TLS uint32_t g_eax, g_ecx, g_esp;
extern ptrdiff_t g_xbox_mem_offset;
extern int netplay_on(void);
#define G32(a) (*(volatile uint32_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(a)))
#define GF(a)  (*(volatile float *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(a)))
#define G8(a)  (*(volatile uint8_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(a)))

volatile int nhl_ex[EX_COUNT];
volatile int nhl_wide_on, nhl_wide_now, nhl_wide_rink;
float nhl_wide_squeeze = 1;
int nhl_wide_warp;
float nhl_wide_k = 1;
volatile int nhl_pic;
const int nhl_pic_order[PIC_COUNT] = { PIC_4_3, PIC_3_2, PIC_16_10, PIC_16_9, PIC_21_9, PIC_FILL, PIC_STRETCH };
const char *const nhl_pic_name[PIC_COUNT] = { "4:3 (original)", "16:9", "Stretched 4:3", "16:10", "21:9", "Whole screen", "3:2" };
static volatile int s_screen_w = 640, s_screen_h = 480;
static int s_pic_n = 4, s_pic_d = 3;            /* this frame's */
float nhl_ice_clear;

void nhl_ex_load(int (*get)(const char *, const char *, int))
{
    int i;
    for (i = 0; i < EX_COUNT; i++) {
        int v = get("extras", nhl_ex_option[i].key, 0);
#ifndef NHL_RELEASE
        char name[48];
        const char *e;
        snprintf(name, sizeof name, "NHL_EX_%s", nhl_ex_option[i].key);
        if ((e = getenv(name))) v = atoi(e);
#endif
        nhl_ex[i] = v < 0 || v >= nhl_ex_option[i].count ? 0 : v;
    }
}

int nhl_ex_locked(int i) { return i >= EX_FIRST_CHEAT && netplay_on(); }

int nhl_ex_step(int i, int dir, void (*put)(const char *, const char *, int))
{
    int n;
    if (i < 0 || i >= EX_COUNT || nhl_ex_locked(i)) return 0;
    n = nhl_ex_option[i].count;
    nhl_ex[i] = (nhl_ex[i] + (dir < 0 ? n - 1 : 1)) % n;
    put("extras", nhl_ex_option[i].key, nhl_ex[i]);
    fprintf(stderr, "[EXTRAS] %s = %d\n", nhl_ex_option[i].key, nhl_ex[i]);
    return 1;
}

int nhl_ex_on(int i)
{
    return i >= EX_FIRST_CHEAT && netplay_on() ? 0 : nhl_ex[i];
}

/* ---- the picture's shape and widescreen ------------------------------------------------------------------ */
int nhl_pic_place(int pic)
{
    int i;
    for (i = 0; i < PIC_COUNT; i++) if (nhl_pic_order[i] == pic) return i;
    return 0;
}
int nhl_pic_free(void) { return nhl_pic == PIC_STRETCH || nhl_pic == PIC_FILL; }
void nhl_pic_shape(int *n, int *d)
{
    static const unsigned char shape[PIC_COUNT][2] = { {4,3}, {16,9}, {4,3}, {16,10}, {21,9}, {4,3}, {3,2} };
    int w = s_screen_w, h = s_screen_h;
    *n = shape[nhl_pic][0]; *d = shape[nhl_pic][1];
    if (nhl_pic == PIC_FILL && w * 3 > h * 4) { *n = w; *d = h; }      /* never narrower than the game's own picture */
    if (*n * 9 > *d * 21) { *n = 21; *d = 9; }                         /* the menus' art stretches no further */
    if (netplay_on() && *n * 9 > *d * 16) { *n = 16; *d = 9; }
}
void nhl_pic_set(int pic)
{
    int n, d;
    nhl_pic = pic < 0 || pic >= PIC_COUNT ? PIC_4_3 : pic;
    nhl_pic_shape(&n, &d);
    nhl_wide_on = n * 3 > d * 4;
}
void nhl_pic_load(int (*get)(const char *, const char *, int), int def)
{
    int pic = get("display", "picture", get("display", "stretch", 0) ? PIC_STRETCH : def);      /* stretch: an older file's */
#ifndef NHL_RELEASE
    if (getenv("NHL_WIDE")) pic = atoi(getenv("NHL_WIDE"));
#endif
    nhl_pic_set(pic);
}
void nhl_pic_screen(int w, int h)
{
    if (w < 1 || h < 1 || (w == s_screen_w && h == s_screen_h)) return;
    s_screen_w = w; s_screen_h = h;
    nhl_pic_set(nhl_pic);
}
void nhl_pic_fit(int w, int h, int *vw, int *vh)
{
    *vw = w; *vh = h;
    if (nhl_pic == PIC_STRETCH) return;
    *vh = (int)(((int64_t)w * s_pic_d + s_pic_n / 2) / s_pic_n);
    if (*vh > h) { *vh = h; *vw = (int)(((int64_t)h * s_pic_n + s_pic_d / 2) / s_pic_d); }
}
/* On the ice: the match object and its arena are there. */
static int rink_scene(void)
{
    return g_xbox_mem_offset && G32(0x441014) && (G32(0x441B24) || G32(0x441B20));
}

void nhl_wide_frame(void)
{
    int n, d;
    nhl_pic_shape(&n, &d);
    s_pic_n = n; s_pic_d = d;
    nhl_wide_now = n * 3 > d * 4;
    nhl_wide_k = nhl_wide_now ? (float)(4 * d) / (float)(3 * n) : 1;
    nhl_wide_rink = rink_scene();
}

/* The game leaves out what its camera cannot see. sub_00037210 makes the camera's side planes from the view and
 * projection matrices at 0x359760 and 0x359720; with the projection's x made that much less for the call, the sides of the
 * wider picture count as visible too. The matrices themselves are put back.
 * Online, every player's game does this whatever its picture: the planes are part of what the games compare. */
extern void nhl_orig_00037210(void);
void sub_00037210(void)
{
    static const uint32_t at[2] = { 0x359720, 0x359760 };
    float keep[4];
    uint32_t m = 0;
    int i;
    if (nhl_wide_now || netplay_on())
        for (i = 0; i < 2; i++)                    /* the projection: w comes from the depth (and the game leaves a 1 at the end) */
            if (GF(at[i] + 0x2C) != 0.0f) m = at[i];
    if (!m) { nhl_orig_00037210(); return; }
    for (i = 0; i < 4; i++) { keep[i] = GF(m + 16 * i); GF(m + 16 * i) = keep[i] * (netplay_on() ? NHL_WIDE_ONLINE : NHL_WIDE_X); }
    nhl_orig_00037210();
    for (i = 0; i < 4; i++) GF(m + 16 * i) = keep[i];
}

/* ---- waiting for the GPU ---------------------------------------------------------------------------------- */
/* sub_0021B580(time, flag): D3D waits until the GPU has passed a fence. When the GPU is far behind, it writes a trap
 * into the commands and sleeps until the GPU's interrupt, which nothing here raises. That never came up while every
 * kick waited for its commands to be drawn; with RECOMP_PB_KICK_EARLY the GPU can be far behind, so this waits for the
 * fence itself. Device (0x2359A0): +0x30 the current time, +0x34 points at the GPU's. */
extern void nhl_orig_0021B580(void), sub_0021B4D0(void);
extern int nv2a_pb_kick_early(void);
void sub_0021B580(void)
{
    uint32_t dev = G32(0x2359A0), t = G32(g_esp + 4), i;
    if (!nv2a_pb_kick_early()) { nhl_orig_0021B580(); return; }
#define PASSED() (G32(dev + 0x30) - t >= G32(dev + 0x30) - G32(G32(dev + 0x34)))
    if (!PASSED() && t == G32(dev + 0x30)) {            /* not even sent: end the batch and kick it off */
        g_esp -= 4; G32(g_esp) = 0;
        g_esp -= 4; G32(g_esp) = 0x0021B5AFu;
        sub_0021B4D0();
    }
    for (i = 0; !PASSED(); i++)
        if (i > 200) {
#ifdef _WIN32
            SwitchToThread();
#else
            struct timespec ts = { 0, 30000 };
            nanosleep(&ts, NULL);
#endif
        }
#undef PASSED
#if defined(__GNUC__)
    __atomic_thread_fence(__ATOMIC_ACQUIRE);            /* the GPU's place in the ring is read after its fence */
#endif
    g_esp += 12;
}

/* ---- cheats: the game's own tuning values --------------------------------------------------------------- */
/* sub_0018DDE0 returns the tuning record (0x138 bytes) in use. Code of the match gets a copy with the chosen values
 * in it, so the player's own options and saved profile never change. The copy is in the unused end of the XBE
 * header's page. */
#define TUNING_COPY 0x00010B00u
#define TUNING_SIZE 0x138u
extern void nhl_orig_0018DDE0(void);
void sub_0018DDE0(void)
{
    uint32_t ret = G32(g_esp), rec;
    int i, any = 0;
    nhl_orig_0018DDE0();
    rec = g_eax;
    if (ret < 0x00050000u || ret >= 0x000B3000u || !rec || netplay_on()) return;
    for (i = EX_HEADS; i < EX_COUNT; i++) any |= nhl_ex[i];
    if (!any) return;
    memmove((void *)((uintptr_t)g_xbox_mem_offset + TUNING_COPY), (void *)((uintptr_t)g_xbox_mem_offset + rec), TUNING_SIZE);
    if (nhl_ex[EX_HEADS]) G32(TUNING_COPY + 0xD8) = G32(TUNING_COPY + 0xE0) = nhl_ex[EX_HEADS];   /* yours, the team's */
    if (nhl_ex[EX_BULLDOZER]) G32(TUNING_COPY + 0x114) = 1;
    if (nhl_ex[EX_FIGHTS]) G32(TUNING_COPY + 0xA8) = nhl_ex[EX_FIGHTS] == 1 ? 0 : 10;
    if (nhl_ex[EX_PUCK_SIZE]) G32(TUNING_COPY + 0xF0) = nhl_ex[EX_PUCK_SIZE] == 1 ? 3 : nhl_ex[EX_PUCK_SIZE] == 2 ? 6 : 10;
    if (nhl_ex[EX_PUCK_EFFECT]) G32(TUNING_COPY + 0xE8) = nhl_ex[EX_PUCK_EFFECT] - 1;
    if (nhl_ex[EX_PUCK_GLOW]) G32(TUNING_COPY + 0xEC) = nhl_ex[EX_PUCK_GLOW] - 1;
    if (nhl_ex[EX_PUCK_SHADOW]) G32(TUNING_COPY + 0x104) = nhl_ex[EX_PUCK_SHADOW] - 1;
    if (nhl_ex[EX_CROWD]) G32(TUNING_COPY + 0xF8) = 0;
    g_eax = TUNING_COPY;
}

/* sub_0018DDB0 returns the game's state; +0x68 holds one turbo meter (0..100) for each controller. The two callers
 * that spend turbo find them full. */
extern void nhl_orig_0018DDB0(void);
void sub_0018DDB0(void)
{
    uint32_t ret = G32(g_esp);
    nhl_orig_0018DDB0();
    if ((ret == 0x00067DA8u || ret == 0x0006D995u) && g_eax && nhl_ex_on(EX_TURBO)) {
        int i;
        for (i = 0; i < 6; i++) GF(g_eax + 0x68 + 4 * i) = 100.0f;
    }
}

/* ---- the players on the bench ---------------------------------------------------------------------------- */
/* A team has seven slots: three skaters, the goalie, then the reserves. Role 4 (+0x34A0) is sitting on the bench. */
static int benched(uint32_t player, int slot)
{
    return slot >= 4 && G32(player + 0x34A0) == 4;
}
static void each_player(uint32_t ret, int kind, void (*fn)(void))
{
    uint32_t list = G32(g_ecx), p;
    int i;
    for (i = 0; i < 7; i++) {
        if (!(p = G32(list + 4 * i)) || benched(p, i)) continue;
        if (kind == 0 && (G32(p + 0x180) & 0x100)) continue;
        if (kind == 2 && !G8(p + 0x188)) continue;
        g_ecx = p + 0x60;
        g_esp -= 4; G32(g_esp) = ret;
        fn();
    }
    g_esp += 4;
}
extern void sub_00088D90(void), sub_0008AC40(void), sub_0008ADF0(void);
extern void nhl_orig_0007D550(void), nhl_orig_0007D580(void), nhl_orig_0007D5B0(void);
void sub_0007D550(void) { if (nhl_ex_on(EX_BENCH)) each_player(0x0007D572u, 0, sub_00088D90); else nhl_orig_0007D550(); }
void sub_0007D580(void) { if (nhl_ex_on(EX_BENCH)) each_player(0x0007D597u, 1, sub_0008AC40); else nhl_orig_0007D580(); }
void sub_0007D5B0(void) { if (nhl_ex_on(EX_BENCH)) each_player(0x0007D5D1u, 2, sub_0008ADF0); else nhl_orig_0007D5B0(); }

/* ---- ice spray --------------------------------------------------------------------------------------------- */
/* sub_0008CA70 adds one strip of spray to a ring of 100 (ecx: array, next, first; 0x3C bytes each) with two
 * velocities at +0x24 and +0x30 (x, y, up). */
extern void nhl_orig_0008CA70(void);
void sub_0008CA70(void)
{
    uint32_t ring = g_ecx, strip = G32(ring) + G32(ring + 4) * 0x3Cu;
    int v = nhl_ex_on(EX_SPRAY), i;
    nhl_orig_0008CA70();
    if (v)
        for (i = 0; i < 6; i++)
            GF(strip + 0x24 + 4 * i) *= i % 3 == 2 ? (v == 1 ? 1.6f : 2.2f) : (v == 1 ? 1.3f : 1.7f);
}
