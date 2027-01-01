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
    nhl_wide_on = get("display", "widescreen", 0) != 0;
#ifndef NHL_RELEASE
    if (getenv("NHL_WIDE")) nhl_wide_on = atoi(getenv("NHL_WIDE"));
#endif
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

/* ---- widescreen ---------------------------------------------------------------------------------------- */
/* On the ice: the match object and its arena are there. */
static int rink_scene(void)
{
    return g_xbox_mem_offset && G32(0x441014) && (G32(0x441B24) || G32(0x441B20));
}

void nhl_wide_frame(void)
{
    nhl_wide_now = nhl_wide_on != 0;
    nhl_wide_rink = rink_scene();
}

/* The game leaves out what its camera cannot see. sub_00037210 makes the camera's side planes from the view and
 * projection matrices at 0x359760 and 0x359720; with the projection's x made 3/4 for the call, the sides of the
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
        for (i = 0; i < 2; i++)                    /* the projection: w comes from the depth */
            if (GF(at[i] + 0x3C) == 0.0f && GF(at[i] + 0x2C) != 0.0f) m = at[i];
    if (!m) { nhl_orig_00037210(); return; }
    for (i = 0; i < 4; i++) { keep[i] = GF(m + 16 * i); GF(m + 16 * i) = keep[i] * NHL_WIDE_X; }
    nhl_orig_00037210();
    for (i = 0; i < 4; i++) GF(m + 16 * i) = keep[i];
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
