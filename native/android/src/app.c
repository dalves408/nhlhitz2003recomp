/* What the game's start needs on Android: its folders, a log file, and a test run's environment. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <SDL3/SDL.h>
#include <android/log.h>
#include <jni.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>
#include <unwind.h>

static char s_dir[1024];

/* Another app in front: SDL holds the thread that draws; stop the game's clocks and sound with it. Online the others
 * play on, and the connection screen deals with it. */
static bool SDLCALL away(void *u, SDL_Event *e)
{
    extern void xbox_time_pause_begin(void), xbox_time_pause_end(void), xa2_set_muted(int);
    extern int netplay_on(void);
    extern volatile int nhl_input_block;        /* a menu is open: it holds the clocks already */
    static int held;
    (void)u;
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND && !held && !nhl_input_block && !netplay_on()) {
        held = 1; xbox_time_pause_begin(); xa2_set_muted(1); fprintf(stderr, "[APP] in the background\n");
    } else if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND && held) {
        held = 0; xa2_set_muted(0); xbox_time_pause_end(); fprintf(stderr, "[APP] in front again\n");
    }
    return true;
}

/* Chips mix fast and slow cores, and the system moves a thread that sleeps a lot to a slow one. The game's own thread
 * and the one that draws take turns waiting for each other, so both stay on the faster kinds of core. The rest is free. */
static pid_t s_game_tid;
static long core_speed(int c)
{
    static const char *const what[2] = { "cpu_capacity", "cpufreq/cpuinfo_max_freq" };
    for (int i = 0; i < 2; i++) {
        char p[96]; long v = 0; FILE *f;
        snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/%s", c, what[i]);
        if ((f = fopen(p, "r"))) { if (fscanf(f, "%ld", &v) != 1) v = 0; fclose(f); }
        if (v > 0) return v;
    }
    return 0;
}
void hitz_android_place_threads(void)           /* from the drawing thread */
{
    const char *v = getenv("RECOMP_FAST_CORES");
    int n = (int)sysconf(_SC_NPROCESSORS_CONF), fast = 0;
    long speed[64], low = 0;
    cpu_set_t set;
    if (v && !atoi(v)) return;
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) { speed[i] = core_speed(i); if (!speed[i]) return; if (!low || speed[i] < low) low = speed[i]; }
    CPU_ZERO(&set);
    for (int i = 0; i < n; i++) if (speed[i] > low) { CPU_SET(i, &set); fast++; }
    if (fast >= 2) {
        sched_setaffinity(gettid(), sizeof set, &set);
        if (s_game_tid) sched_setaffinity(s_game_tid, sizeof set, &set);
    }
    setpriority(PRIO_PROCESS, (id_t)gettid(), -8);
    if (s_game_tid) setpriority(PRIO_PROCESS, (id_t)s_game_tid, -8);
    fprintf(stderr, "[APP] %d cores, %d fast: game and drawing %s\n", n, fast, fast >= 2 ? "on the fast ones" : "anywhere");
}

int hitz_android_fast_cores(void)
{
    int n = (int)sysconf(_SC_NPROCESSORS_CONF), fast = 0;
    long low = 0;
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) { long v = core_speed(i); if (!v) return 0; if (!low || v < low) low = v; }
    for (int i = 0; i < n; i++) fast += core_speed(i) > low;
    return fast;
}
void hitz_android_place_self(void)              /* one more thread the two wait for: the same cores */
{
    int n = (int)sysconf(_SC_NPROCESSORS_CONF);
    long low = 0;
    cpu_set_t set;
    if (getenv("RECOMP_FAST_CORES") && !atoi(getenv("RECOMP_FAST_CORES"))) return;
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) { long v = core_speed(i); if (!v) return; if (!low || v < low) low = v; }
    CPU_ZERO(&set);
    for (int i = 0; i < n; i++) if (core_speed(i) > low) CPU_SET(i, &set);
    if (CPU_COUNT(&set) >= 2) sched_setaffinity(gettid(), sizeof set, &set);
    setpriority(PRIO_PROCESS, (id_t)gettid(), -8);
}

void hitz_android_slow_cores(pthread_t t)       /* for helpers: the fast cores belong to the two threads above */
{
    int n = (int)sysconf(_SC_NPROCESSORS_CONF), slow = 0;
    long low = 0;
    cpu_set_t set;
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) { long v = core_speed(i); if (!v) return; if (!low || v < low) low = v; }
    CPU_ZERO(&set);
    for (int i = 0; i < n; i++) if (core_speed(i) == low) { CPU_SET(i, &set); slow++; }
    if (slow >= 2 && slow < n) sched_setaffinity(pthread_gettid_np(t), sizeof set, &set);
}

static void env_file(const char *path)
{
    char line[4096];
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *e = strchr(line, '=');
        line[strcspn(line, "\r\n")] = 0;
        if (e) { *e = 0; setenv(line, e + 1, 1); }
    }
    fclose(f);
}

/* <app folder>/files: game_files (the player's copy), data (saves, settings, logs), app (shaders and pictures out of
 * the APK, put there by GameActivity). env.txt there holds NAME=value lines for test runs, debuggable builds only. */
void hitz_android_start(void)
{
    const char *d = SDL_GetAndroidExternalStoragePath();
    s_game_tid = gettid();
    char p[1200];
    int fd;
    if (!d) d = SDL_GetAndroidInternalStoragePath();
    snprintf(s_dir, sizeof s_dir, "%s", d ? d : ".");
    if (SDL_GetAndroidInternalStoragePath()) setenv("HITZ_PRIVATE_DIR", SDL_GetAndroidInternalStoragePath(), 1);
    snprintf(p, sizeof p, "%s/data", s_dir); mkdir(p, 0770); setenv("NHLHITZ2003_DATA", p, 1);
    snprintf(p, sizeof p, "%s/data/logs", s_dir); mkdir(p, 0770);
    snprintf(p, sizeof p, "%s/data/logs/play.log", s_dir);
    { char old[1200]; snprintf(old, sizeof old, "%s/data/logs/play-before.log", s_dir); rename(p, old); }
    if ((fd = open(p, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0660)) >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
    snprintf(p, sizeof p, "%s/game_files", s_dir); setenv("HITZ_GAME_DIR", p, 1);
    snprintf(p, sizeof p, "%s/app/shaders", s_dir); setenv("HITZ_SHADER_DIR", p, 1);
    snprintf(p, sizeof p, "%s/app/art", s_dir); setenv("HITZ_UI_ART", p, 1);
    snprintf(p, sizeof p, "%s/app/borders", s_dir); setenv("HITZ_BORDERS", p, 1);
    snprintf(p, sizeof p, "%s/data/effects.txt", s_dir); setenv("RECOMP_GL_SHADER_PREWARM", p, 1);   /* built at the start, not mid-match */
    snprintf(p, sizeof p, "%s/restart.env", s_dir);     /* left by hitz_android_restart() for this start alone */
    env_file(p);
    unlink(p);
#ifdef HITZ_ANDROID_TEST
    snprintf(p, sizeof p, "%s/env.txt", s_dir);
    env_file(p);
#endif
    setenv("RECOMP_GL_TEXTURE_INDEX", "1", 0);
    setenv("RECOMP_PB_KICK_EARLY", "1", 0);             /* the game goes on while its last commands are drawn */
    setenv("RECOMP_GFX_THREAD", hitz_android_fast_cores() >= 4 ? "1" : "0", 0);   /* src/gl_thread.inc */
    setenv("RECOMP_GL_WORKERS", "3", 0);                /* helpers that compare large textures */
    setenv("RECOMP_GL_VERTEX_INDEXED", "1", 0);         /* points shared by triangles are worked out once */
    setenv("RECOMP_GL_FULLSCREEN", "1", 0);             /* hides the system's bars */
    setenv("RECOMP_GL_VSYNC", "1", 0);                  /* the screen takes no more anyway; without it frames pile up */
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_AddEventWatch(away, NULL);
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    __android_log_print(ANDROID_LOG_INFO, "hitz2003", "folder %s", s_dir);
}

static void (*s_last[16])(void);
static int s_last_n;
int hitz_atexit(void (*f)(void)) { if (s_last_n == 16) return -1; s_last[s_last_n++] = f; return 0; }
void hitz_exit(int code)
{
    while (s_last_n > 0) s_last[--s_last_n]();
    fflush(NULL);
    _exit(code);
}

struct walk { int n; };
static _Unwind_Reason_Code frame(struct _Unwind_Context *c, void *u)
{
    struct walk *w = u;
    void *pc = (void *)_Unwind_GetIP(c);
    Dl_info i;
    if (dladdr(pc, &i) && i.dli_fname)
        dprintf(2, "[FATAL] #%02d %s+0x%lx %s\n", w->n, strrchr(i.dli_fname, '/') ? strrchr(i.dli_fname, '/') + 1 : i.dli_fname,
                (unsigned long)((char *)pc - (char *)i.dli_fbase), i.dli_sname ? i.dli_sname : "");
    return ++w->n < 32 ? _URC_NO_REASON : _URC_END_OF_STACK;
}
void hitz_android_crash(void *ctx)
{
    struct walk w = { 0 };
    (void)ctx;
    _Unwind_Backtrace(frame, &w);
}

/* Calls one of GameActivity's methods without arguments. */
static void tell(const char *method)
{
    JNIEnv *e = SDL_GetAndroidJNIEnv();
    jobject a = SDL_GetAndroidActivity();
    jclass c = (*e)->GetObjectClass(e, a);
    jmethodID m = (*e)->GetMethodID(e, c, method, "()V");
    if (m) (*e)->CallVoidMethod(e, a, m);
    if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionDescribe(e); (*e)->ExceptionClear(e); }
    (*e)->DeleteLocalRef(e, c);
    (*e)->DeleteLocalRef(e, a);
}

/* An online game starts and ends with a fresh game (src/online_menu). The switches set for it go along in a file. */
extern char **environ;
void hitz_android_restart(void)
{
    char p[1200];
    FILE *f;
    snprintf(p, sizeof p, "%s/restart.env", s_dir);
    if ((f = fopen(p, "w"))) {
        for (char **v = environ; *v; v++)
            if ((!strncmp(*v, "NHL_", 4) || !strncmp(*v, "RECOMP_", 7)) && !strchr(*v, '\n')) fprintf(f, "%s\n", *v);
        fclose(f);
    }
    tell("again");
    _exit(0);
}

JNIEXPORT jint JNICALL Java_org_nhlhitz2003_recomp_GameActivity_nativeMatch(JNIEnv *e, jclass c)
{
    extern int nhl_match_state(void);       /* nv2a_pb_exec.c */
    (void)e; (void)c;
    return nhl_match_state();
}

/* The controls on the screen are a controller of their own (GameActivity's TouchPad draws them and reports here). */
static SDL_JoystickID s_touch;
static SDL_Joystick *s_touch_pad;
JNIEXPORT void JNICALL Java_org_nhlhitz2003_recomp_GameActivity_nativeTouch(JNIEnv *e, jclass c, jboolean on, jint buttons,
    jfloat lx, jfloat ly, jfloat lt, jfloat rt)
{
    (void)e; (void)c;
    if (on && !s_touch) {
        SDL_VirtualJoystickDesc d;
        if (!SDL_WasInit(SDL_INIT_GAMEPAD)) return;
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.name = "Touch screen";
        if ((s_touch = SDL_AttachVirtualJoystick(&d))) s_touch_pad = SDL_OpenJoystick(s_touch);
    }
    if (!on && s_touch) {
        SDL_CloseJoystick(s_touch_pad);
        SDL_DetachVirtualJoystick(s_touch);
        s_touch = 0; s_touch_pad = NULL;
    }
    if (!s_touch_pad) return;
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) SDL_SetJoystickVirtualButton(s_touch_pad, i, (buttons >> i & 1) != 0);
    SDL_SetJoystickVirtualAxis(s_touch_pad, SDL_GAMEPAD_AXIS_LEFTX, (Sint16)(lx * 32767));
    SDL_SetJoystickVirtualAxis(s_touch_pad, SDL_GAMEPAD_AXIS_LEFTY, (Sint16)(ly * 32767));
    SDL_SetJoystickVirtualAxis(s_touch_pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, (Sint16)(lt * 65535 - 32768));
    SDL_SetJoystickVirtualAxis(s_touch_pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, (Sint16)(rt * 65535 - 32768));
}
