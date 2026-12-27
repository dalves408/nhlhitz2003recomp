/* lockstep.c -- NHL Hitz 20-03's frame boundary for online play and its tests.
 *
 * Ported from NHL Hitz Pro (native/src/recomp_manual.c), whose engine this game
 * shares; only the guest addresses differ. Online play is lockstep: every PC runs
 * the whole game and only controller input travels, so every PC must compute the
 * same thing. Nothing here is active unless NHL_DET_LOG or online play asks for it.
 * The virtual clock is in overrides/kernel_hal.c, the vblanks and DPCs in
 * overrides/kernel_bridge.c and the sound in overrides/apu_core.c. */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define HITZ_TLS __declspec(thread)
#else
#define HITZ_TLS __thread
#endif
extern HITZ_TLS uint32_t g_eax, g_esp;
extern ptrdiff_t g_xbox_mem_offset;
typedef void (*recomp_func_t)(void);
#define NHL_G32(a) (*(volatile uint32_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(a)))

/* ── Determinism test (netplay groundwork) ─────────────────────
 *
 * NHL_DET_LOG=<file>: sub_00041600 is the game's pad update (it calls XAPI
 * XInputGetState, sub_002B2631) and is reached only through an indirect call,
 * so wrapping it here counts game input frames. After each call the hash of
 * the game's .data section (globals + bss) is appended to the file as
 * "<frame> <hash>". NHL_DET_DUMP=<frame> also writes .data at that frame to
 * <file>.<frame>.bin, to find which bytes differ between two runs.
 * Lockstep netplay needs two runs given the same inputs to stay identical. */
extern void sub_00041600(void);
extern volatile int32_t nhl_vt_frame;   /* kernel_hal.c */
extern int nhl_vt_enabled(void);
extern void nhl_vt_set_thread(void);
extern int nhl_vt_active(void);
extern void nhl_vt_sync(void);
extern int nhl_apu_lockstep_frame(void);   /* overrides/apu_core.c */
extern int nhl_ls_drain_dpcs(void);         /* overrides/kernel_hal.c */
extern void nhl_ls_frame_start(void);       /* overrides/kernel_hal.c */
extern long nhl_apu_self_grants(void);      /* overrides/apu_core.c */
extern long nhl_vt_reads_this_frame(void);  /* overrides/kernel_hal.c */
extern long nhl_vt_src[4];
extern volatile int32_t nhl_vbl_ev[4];
extern volatile int32_t nhl_apu_ev[4];         /* overrides/apu_core.c */         /* overrides/kernel_bridge.c */
extern int nhl_ls_gpu_settle(void);         /* overrides/xbox_memory_layout.c */                  /* overrides/kernel_hal.c: reads per source */
extern volatile int32_t nhl_timer_fires;       /* overrides/kernel_bridge.c */
#ifdef _WIN32
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
static unsigned long nhl_det_tid(void) { return GetCurrentThreadId(); }
#else
static unsigned long nhl_det_tid(void) { return 0; }
#endif
#define NHL_DATA_START 0x002DE480u
#define NHL_DATA_END   0x004EBA40u
extern int netplay_on(void);                 /* src/netplay.c */
extern void netplay_before_frame(uint32_t f);
extern void netplay_after_frame(uint32_t f, uint64_t hash);
extern int netplay_seed(uint32_t *seed);
extern int netplay_pad(unsigned port, uint8_t *g, uint32_t *packet);
extern unsigned netplay_ports(void);                 /* src/netplay.c: the game ports in use, 0 when not online */
static int nhl_det_state = -1;
static FILE *nhl_det_file;
static const char *nhl_det_path;
static unsigned long nhl_det_frame;
static unsigned long nhl_det_dumps[16];
static int nhl_det_ndumps, nhl_det_seed_set, nhl_det_sync_on;
static unsigned long nhl_det_sync_frame;
static uint32_t nhl_det_seed;
static int nhl_det_dump_wanted(unsigned long f)
{
    int i;
    for (i = 0; i < nhl_det_ndumps; i++) if (nhl_det_dumps[i] == f) return 1;
    return 0;
}

static uint64_t nhl_det_hash(const uint8_t *p, size_t n)
{
    uint64_t h = 0xcbf29ce484222325ull;
    size_t i;
    for (i = 0; i + 8 <= n; i += 8) {
        uint64_t w;
        memcpy(&w, p + i, 8);
        h = (h ^ w) * 0x100000001b3ull;
        h ^= h >> 29;
    }
    for (; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

/* NHL_DET_MASK=<file>: one byte per .data dword, nonzero = leave it out of the
 * fourth log column (values known to differ for reasons other than game logic). */
static uint8_t *nhl_det_mask;
#include "netplay_mask.inc"   /* NHL_NETPLAY_MASK: the default when NHL_DET_MASK is not set */
static uint64_t nhl_det_masked_hash(const uint8_t *p)
{
    uint64_t h = 0xcbf29ce484222325ull;
    size_t i, n = (NHL_DATA_END - NHL_DATA_START) / 4;
    if (!nhl_det_mask) return 0;
    for (i = 0; i < n; i++) {
        uint32_t w;
        if (nhl_det_mask[i]) continue;
        memcpy(&w, p + i * 4, 4);
        h = (h ^ w) * 0x100000001b3ull;
    }
    return h;
}

/* XInputGetState packet numbers: counted per frame and restarted at the sync
 * point, so both runs hand the game the same numbers. */
static uint32_t nhl_det_packet;
/* NHL_DET_WATCH=315C38,*44BED0+18 : guest dwords logged every frame; *A+O reads
 * the pointer at A and adds O. */
static struct { uint32_t addr, off; int deref; } nhl_det_watch[16];
static int nhl_det_nwatch;

/* Where a frame's time goes (the log's "# time" lines, every 300 frames): the game's own work, the frame pacing
 * with its vblank, the sound, and the queued DPCs. */
extern uint64_t xbox_HostNowNs(void);
static uint64_t nhl_t_game, nhl_t_pace, nhl_t_apu, nhl_t_dpc, nhl_t_mark, nhl_t_max;

static void nhl_det_frame_boundary(void)
{
    uint64_t t0 = xbox_HostNowNs(), t1;
    const uint8_t *data;
    long vt_reads, src[4];
    static long src_prev[4];
    /* Lockstep, before frame 1: every fixed pad plugged in and configured first
     * (overrides/ohci.c), then a quarter second for XAPI to take it in. The
     * timer thread still runs USB work until frame 1; after that a pad still
     * arriving would leave the pad update waiting forever (seen on Linux). */
    if (nhl_det_frame == 0 && nhl_vt_enabled()) {
        extern int nhl_usb_pads_settled(void);
        extern void xbox_HostSleepNs(uint64_t ns);
        int i, waited = 0;
        for (i = 0; i < 1500 && !nhl_usb_pads_settled(); i++, waited++) xbox_HostSleepNs(10000000ull);
        if (waited) xbox_HostSleepNs(250000000ull);
        if (nhl_det_file) fprintf(nhl_det_file, "# waited %d ms for USB pads (%s)\n", waited * 10,
                                  nhl_usb_pads_settled() ? "all in" : "TIMED OUT");
    }
    if (nhl_t_mark) { t1 = t0 - nhl_t_mark; nhl_t_game += t1; if (t1 > nhl_t_max) nhl_t_max = t1; }
    netplay_before_frame((uint32_t)nhl_det_frame + 1);   /* netplay.c: waits for this frame's inputs */
    sub_00041600();
    vt_reads = nhl_vt_reads_this_frame();   /* clock reads of the frame just ended, in virtual us */
    { int k; for (k = 0; k < 4; k++) { src[k] = nhl_vt_src[k] - src_prev[k]; src_prev[k] = nhl_vt_src[k]; } }
    data = (const uint8_t *)((uintptr_t)g_xbox_mem_offset + NHL_DATA_START);
    nhl_det_frame++;
    nhl_vt_set_thread();
    /* Sync point (NHL_DET_SYNC=1, needs NHL_DET_SEED): the first frame the game
     * draws from its RNG. Frames and the virtual clock restart there, the way
     * two netplay machines would line up before play. */
    if (nhl_det_sync_on && !nhl_det_sync_frame && nhl_det_frame > 1 &&
        *(const uint32_t *)(data + (0x00315C38u - NHL_DATA_START)) != nhl_det_seed) {
        nhl_det_sync_frame = nhl_det_frame;
        nhl_vt_sync();
        if (nhl_det_file) fprintf(nhl_det_file, "# sync at frame %lu\n", nhl_det_frame);
    }
    nhl_vt_frame = (long)(nhl_det_frame - nhl_det_sync_frame);   /* kernel_hal.c virtual clock */
    nhl_det_packet = (uint32_t)nhl_vt_frame + 1;   /* read by next frame's pad update */
    if (nhl_det_frame == 1 && nhl_det_file) {
        extern volatile int32_t nhl_pre_vblanks, nhl_pre_fallbacks;   /* overrides/kernel_hal.c, kernel_bridge.c */
        fprintf(nhl_det_file, "# first frame on thread %lu, virtual clock %s, vblanks before it %ld (host fallbacks %ld)\n",
                (unsigned long)nhl_det_tid(), !nhl_vt_enabled() ? "off" : nhl_vt_active() ? "on" : "ON ANOTHER THREAD",
                (long)nhl_pre_vblanks, (long)nhl_pre_fallbacks);
    }
    if (nhl_det_file) {
        fprintf(nhl_det_file, "%lu %016llx %08x %016llx\n", nhl_det_frame,
                (unsigned long long)nhl_det_hash(data, NHL_DATA_END - NHL_DATA_START),
                (unsigned)*(const uint32_t *)(data + (0x00315C38u - NHL_DATA_START)),   /* RNG state */
                (unsigned long long)nhl_det_masked_hash(data));
        if (nhl_det_nwatch) {   /* NHL_DET_WATCH values, as extra lines */
            int i;
            fprintf(nhl_det_file, "w %ld %ld/%ld/%ld/%ld v%ld/%ld/%ld/%ld a%ld/%ld/%ld/%ld", vt_reads, src[0], src[1], src[2], src[3], (long)nhl_vbl_ev[0], (long)nhl_vbl_ev[1], (long)nhl_vbl_ev[2], (long)nhl_vbl_ev[3], (long)nhl_apu_ev[0], (long)nhl_apu_ev[1], (long)nhl_apu_ev[2], (long)nhl_apu_ev[3]);
            for (i = 0; i < nhl_det_nwatch; i++) {
                uint32_t a = nhl_det_watch[i].addr;
                if (nhl_det_watch[i].deref) a = NHL_G32(a) + nhl_det_watch[i].off;
                fprintf(nhl_det_file, " %08x", a ? (unsigned)NHL_G32(a) : 0u);
            }
            fprintf(nhl_det_file, "\n");
        }
        if (nhl_det_frame % 60 == 0) fflush(nhl_det_file);
    }
    if (netplay_on())
        netplay_after_frame((uint32_t)nhl_det_frame, nhl_det_masked_hash(data));
    if (nhl_det_frame == 1 && netplay_seed(&nhl_det_seed)) nhl_det_seed_set = 1;
    if (nhl_det_frame == 1 && nhl_det_seed_set)   /* the game's RNG state (srand is sub_001DCA80) */
        *(volatile uint32_t *)((uintptr_t)g_xbox_mem_offset + 0x00315C38u) = nhl_det_seed;
    if (nhl_det_sync_on ? (nhl_det_sync_frame && nhl_det_dump_wanted(nhl_det_frame - nhl_det_sync_frame))
                        : nhl_det_dump_wanted(nhl_det_frame)) {
        char name[1024];
        FILE *f;
        snprintf(name, sizeof name, "%s.%lu.bin", nhl_det_path, nhl_det_frame);
        f = fopen(name, "wb");
        if (f) { fwrite(data, 1, NHL_DATA_END - NHL_DATA_START, f); fclose(f); }
        if (getenv("NHL_DET_DUMP_RAM")) {   /* all 64 MB of guest RAM, for the heap */
            snprintf(name, sizeof name, "%s.%lu.ram", nhl_det_path, nhl_det_frame);
            f = fopen(name, "wb");
            if (f) { fwrite((const void *)(uintptr_t)g_xbox_mem_offset, 1, 64u << 20, f); fclose(f); }
        }
    }
    /* The APU makes this frame's audio frames now, while the game waits
     * (overrides/apu_core.c), so its writes land at the same point each run. */
    {   /* NHL_DET_GPUSYNC=1: the GPU catches up before the boundary (xbox_memory_layout.c) */
        static int gs = -1; static unsigned long gto;
        if (gs < 0) gs = getenv("NHL_DET_GPUSYNC") && atoi(getenv("NHL_DET_GPUSYNC")) > 0;
        if (gs && nhl_vt_enabled() && !nhl_ls_gpu_settle() && nhl_det_file && ++gto <= 20)
            fprintf(nhl_det_file, "# gpu settle timeout at frame %lu\n", nhl_det_frame);
    }
    t0 = xbox_HostNowNs();
    nhl_ls_frame_start();   /* kernel_hal.c: 60 Hz pacing and this frame's vblank */
    t1 = xbox_HostNowNs(); nhl_t_pace += t1 - t0; t0 = t1;
    if (nhl_vt_enabled() && !nhl_apu_lockstep_frame()) {
        static int said;
        if (nhl_det_file && said++ < 20)
            fprintf(nhl_det_file, "# apu lockstep timeout at frame %lu\n", nhl_det_frame);
    }
    t1 = xbox_HostNowNs(); nhl_t_apu += t1 - t0; t0 = t1;
    {   /* kernel_hal.c: what the APU's interrupt queued, now */
        static unsigned long dpcs;
        dpcs += (unsigned long)nhl_ls_drain_dpcs();
        if (nhl_det_file && nhl_det_frame % 300 == 0)
            fprintf(nhl_det_file, "# dpcs run at frame boundaries: %lu, apu self-grants %ld, timer fires %ld\n",
                    dpcs, nhl_apu_self_grants(), (long)nhl_timer_fires);
    }
    nhl_t_mark = xbox_HostNowNs(); nhl_t_dpc += nhl_t_mark - t0;
    if (nhl_det_frame % 300 == 0) {
        extern volatile int32_t nhl_spin_steps, nhl_sound_wait_steps;
        if (nhl_det_file)
            fprintf(nhl_det_file, "# time at frame %lu, ms per frame: game %.2f (longest %.0f), pacing %.2f, sound %.2f, dpcs %.2f; spin steps %ld, sound wait steps %ld\n",
                    nhl_det_frame, nhl_t_game / 3e8, nhl_t_max / 1e6, nhl_t_pace / 3e8, nhl_t_apu / 3e8, nhl_t_dpc / 3e8, (long)nhl_spin_steps, (long)nhl_sound_wait_steps);
        nhl_t_game = nhl_t_pace = nhl_t_apu = nhl_t_dpc = nhl_t_max = 0;
    }
}

/* XAPI XInputGetState(handle, state) -- sub_002B2631, renamed in its generated file
 * by cmake/nhl_hooks.cmake so the game's direct call lands here. The state is a
 * DWORD packet number followed by XINPUT_GAMEPAD. The packet number counts USB
 * reports, which arrive in real time (about four a frame); under the determinism
 * test it counts calls instead, so it no longer depends on the host's timing. */
/* The game timer, sub_001C13A5(uint64_t *out): rdtsc into *out, returns 1.
 * With the virtual clock on, the game thread reads the frame's start time. */
extern void nhl_orig_001C13A5(void);
extern int nhl_vt_active(void);
extern uint64_t nhl_vt_frame_tsc(void);
extern int nhl_vt_enabled(void);
extern void nhl_vt_set_thread(void);
void sub_001C13A5(void)
{
    /* The game timer's first reader is the game's startup code: give that
     * thread the virtual clock from there, not from the first pad update. */
    if (nhl_vt_enabled()) nhl_vt_set_thread();
    if (nhl_vt_active()) {
        uint32_t out = NHL_G32(g_esp + 4);
        uint64_t t = nhl_vt_frame_tsc();
        NHL_G32(out) = (uint32_t)t;
        NHL_G32(out + 4) = (uint32_t)(t >> 32);
        g_eax = 1;
        g_esp += 8;   /* ret 4 */
        return;
    }
    nhl_orig_001C13A5();
}

extern void nhl_xapi_XInputGetState(void);
/* The game port behind an XInputGetState handle. The state address does not say (the game's 60-entry ring takes
 * the reads of all its pads, interleaved), so: the game reads its pads in port order every time it polls, and in
 * an online game every pad is plugged in before the first frame, so the handles first seen 1st, 2nd, ... are the
 * ports in use (netplay_ports()), lowest first. Both PCs open them in the same order and agree. */
static unsigned nhl_pad_port(uint32_t handle)
{
    static uint32_t seen[4];
    static int nseen;
    unsigned used = netplay_ports(), p;
    int i, rank = -1;
    for (i = 0; i < nseen; i++) if (seen[i] == handle) { rank = i; break; }
    if (rank < 0) {
        if (nseen == 4) return 0;
        rank = nseen; seen[nseen++] = handle;
        fprintf(stderr, "[NETPLAY] pad handle %08X is pad %d\n", handle, rank + 1);
    }
    if (!used) used = 0xF;
    for (p = 0; p < 4; p++)
        if ((used >> p) & 1) { if (rank-- == 0) return p; }
    return 0;
}

void sub_002B2631(void)
{
    uint32_t state = NHL_G32(g_esp + 8), handle = NHL_G32(g_esp + 4);
    nhl_xapi_XInputGetState();
    {   /* An online game skips the intro movies (overrides/nhl_skip_intros.h): while one is open every pad read
         * sees Start + A, pressed on every other read of that pad, with a new packet number. In lockstep both PCs
         * open and close the movies on the same frames, so both see the same presses (and the agreed input
         * below is not used for those frames). */
        extern int nhl_intro_playing(void);
        static uint32_t pk[4], logged;
        if (state && nhl_intro_playing()) {
            uint8_t *g = (uint8_t *)((uintptr_t)g_xbox_mem_offset + state + 4);
            unsigned port = nhl_pad_port(handle);
            int down = (++pk[port] & 1) != 0;
            if (logged++ < 4) fprintf(stderr, "  [PAD] intro movie: skip press on pad read at 0x%08X\n", state);
            memset(g, 0, 18);
            if (down) { g[0] = 0x10; g[2] = 0xFF; }   /* wButtons START, analog A */
            NHL_G32(state) = 0x40000000u + pk[port];
            g_eax = 0;
            return;
        }
    }
    /* Netplay: every read gets the agreed input of its handle's port. The pad update is this function's only
     * caller here, once per pad per frame, with the state on its stack. */
    if (state && g_eax == 0) {
        uint8_t g[18];
        uint32_t pk;
        if (netplay_on() && netplay_pad(nhl_pad_port(handle), g, &pk)) {
            NHL_G32(state) = pk;
            memcpy((void *)((uintptr_t)g_xbox_mem_offset + state + 4), g, 18);
            return;
        }
    }
    if (nhl_det_state > 0 && state && g_eax == 0) {
        NHL_G32(state) = nhl_det_packet;
    }
}

static int nhl_det_enabled(void)
{
    if (nhl_det_state < 0) {
        const char *d = getenv("NHL_DET_DUMP");
        nhl_det_path = getenv("NHL_DET_LOG");
        nhl_det_state = nhl_det_path && *nhl_det_path;
        if (nhl_det_state) nhl_det_file = fopen(nhl_det_path, "w");
        if (netplay_on()) nhl_det_state = 1;   /* the frame boundary is netplay's too */
        if (!nhl_det_path) nhl_det_path = "netplay-det";
        while (d && *d && nhl_det_ndumps < 16) {      /* "300,3000,6000" */
            char *end;
            unsigned long v = strtoul(d, &end, 10);
            if (end == d) break;
            nhl_det_dumps[nhl_det_ndumps++] = v;
            d = *end == ',' ? end + 1 : end;
        }
        d = getenv("NHL_DET_SEED");
        if (d && *d) { nhl_det_seed = (uint32_t)strtoul(d, NULL, 16); nhl_det_seed_set = 1; }
        nhl_det_sync_on = nhl_det_seed_set && getenv("NHL_DET_SYNC") != NULL;
        d = getenv("NHL_DET_WATCH");
        while (d && *d && nhl_det_nwatch < 16) {
            char *e;
            int deref = (*d == '*');
            if (deref) d++;
            nhl_det_watch[nhl_det_nwatch].deref = deref;
            nhl_det_watch[nhl_det_nwatch].addr = (uint32_t)strtoul(d, &e, 16);
            nhl_det_watch[nhl_det_nwatch].off = (*e == '+') ? (uint32_t)strtoul(e + 1, &e, 16) : 0;
            nhl_det_nwatch++;
            d = (*e == ',') ? e + 1 : NULL;
        }
        d = getenv("NHL_DET_MASK");
        if (d && *d) {
            FILE *mf = fopen(d, "rb");
            size_t n = (NHL_DATA_END - NHL_DATA_START) / 4;
            nhl_det_mask = (uint8_t *)calloc(n, 1);
            if (mf && nhl_det_mask && fread(nhl_det_mask, 1, n, mf) != n) { free(nhl_det_mask); nhl_det_mask = NULL; }
            if (mf) fclose(mf);
        } else if (netplay_on()) {   /* the built-in mask (netplay_mask.inc), so the sync check means something */
            size_t n = (NHL_DATA_END - NHL_DATA_START) / 4, k;
            nhl_det_mask = (uint8_t *)calloc(n, 1);
            for (k = 0; nhl_det_mask && k < sizeof NHL_NETPLAY_MASK / sizeof NHL_NETPLAY_MASK[0]; k++) {
                uint32_t a;
                for (a = NHL_NETPLAY_MASK[k][0]; a < NHL_NETPLAY_MASK[k][1]; a += 4)
                    if (a >= NHL_DATA_START && a < NHL_DATA_END) nhl_det_mask[(a - NHL_DATA_START) / 4] = 1;
            }
        }
    }
    return nhl_det_state;
}

/* recomp_manual.c: the pad update is reached only through an indirect call. */
recomp_func_t hitz_lockstep_lookup(uint32_t xbox_va)
{
    return xbox_va == 0x00041600u && nhl_det_enabled() ? nhl_det_frame_boundary : (recomp_func_t)0;
}
