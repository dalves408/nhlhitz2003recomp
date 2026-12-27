/* The released Windows game's log.
 *
 * <install folder>\data\logs\play.log is the latest launch (the name NHL Hitz Pro uses too). The one before is
 * renamed to play-YYYYMMDD-HHMMSS.log, the time it ended; LOG_KEEP of those are kept.
 * stdout and stderr both go there, unbuffered: the game ends through TerminateProcess (closing the window,
 * Quit in the Esc menu), which drops whatever a buffer still holds.
 *
 * A crash adds a [CRASH] block and a small minidump, crash-YYYYMMDD-HHMMSS.dmp (thread stacks, no game data),
 * then lets Windows handle it as before. Addresses are offsets into the exe; the linker map that names them
 * is written next to it in the build folder (nhl_hitz_2003.map) and kept with the release.
 *
 * The clock thread writes the time once a minute, so a line's age can be told, and stops the log at
 * LOG_MAX_BYTES so that a message repeated every frame cannot fill the drive.
 */
#include <windows.h>
#include <dbghelp.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "player_log.h"

#ifndef HITZ_GAME_VERSION
#define HITZ_GAME_VERSION "?"
#endif
#define LOG_KEEP 9
#define LOG_MAX_BYTES (32 * 1024 * 1024)

static char s_dir[MAX_PATH], s_stamp[32];
static ULONGLONG s_t0;

static int by_name(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

/* Keep the newest LOG_KEEP files that match `pattern` (the names sort by date). */
static void prune(const char *pattern)
{
    static char names[256][64];
    char path[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int n = 0, i;
    snprintf(path, sizeof path, "%s\\%s", s_dir, pattern);
    if ((h = FindFirstFileA(path, &fd)) == INVALID_HANDLE_VALUE) return;
    do {
        if (n < 256 && strlen(fd.cFileName) < sizeof names[0]) strcpy(names[n++], fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(names, n, sizeof names[0], by_name);
    for (i = 0; i < n - LOG_KEEP; i++) {
        snprintf(path, sizeof path, "%s\\%s", s_dir, names[i]);
        DeleteFileA(path);
    }
}

static DWORD WINAPI clock_thread(LPVOID unused)
{
    unsigned s = 0;
    (void)unused;
    for (;;) {
        Sleep(1000);
        if (_filelengthi64(_fileno(stderr)) > LOG_MAX_BYTES) {
            int nul;
            fprintf(stderr, "[LOG] %d MB written; nothing more is logged in this session\n", LOG_MAX_BYTES >> 20);
            if (_sopen_s(&nul, "NUL", _O_WRONLY, _SH_DENYNO, 0) == 0) {
                _dup2(nul, _fileno(stdout));
                _dup2(nul, _fileno(stderr));
                _close(nul);
            }
            return 0;
        }
        if (++s % 60 == 0) {
            SYSTEMTIME st;
            GetLocalTime(&st);
            fprintf(stderr, "[TIME] %02d:%02d:%02d, %llu min since the start\n", st.wHour, st.wMinute, st.wSecond,
                    (unsigned long long)((GetTickCount64() - s_t0) / 60000));
        }
    }
}

/* ---- crashes ---- */
typedef BOOL (WINAPI *DumpFn)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                              PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
static struct { EXCEPTION_POINTERS *ep; DWORD tid; } s_crash;

/* On its own thread: the one that crashed may have no stack left. */
static DWORD WINAPI dump_thread(LPVOID unused)
{
    char path[MAX_PATH];
    HMODULE lib = LoadLibraryExA("dbghelp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    DumpFn write = lib ? (DumpFn)(void *)GetProcAddress(lib, "MiniDumpWriteDump") : NULL;
    MINIDUMP_EXCEPTION_INFORMATION info;
    HANDLE f;
    BOOL ok;
    (void)unused;
    if (!write) return 0;
    snprintf(path, sizeof path, "%s\\crash-%s.dmp", s_dir, s_stamp);
    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    info.ThreadId = s_crash.tid;
    info.ExceptionPointers = s_crash.ep;
    info.ClientPointers = FALSE;
    ok = write(GetCurrentProcess(), GetCurrentProcessId(), f, MiniDumpWithThreadInfo, &info, NULL, NULL);
    CloseHandle(f);
    fprintf(stderr, "[CRASH] minidump %s: %s\n", ok ? "saved" : "FAILED", path);
    return 0;
}

static void print_address(const char *what, DWORD64 pc)
{
    HMODULE mod = NULL;
    char name[MAX_PATH] = "?", *base;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)(uintptr_t)pc, &mod);
    if (mod) GetModuleFileNameA(mod, name, sizeof name);
    base = strrchr(name, '\\');
    fprintf(stderr, "%s %s+0x%llX\n", what, base ? base + 1 : name,
            (unsigned long long)(pc - (DWORD64)(uintptr_t)mod));
}

static void print_stack(const CONTEXT *at)
{
    CONTEXT c = *at;
    int i;
    for (i = 0; i < 32 && c.Rip; i++) {
        DWORD64 base;
        PRUNTIME_FUNCTION fn;
        print_address("[CRASH]  ", c.Rip);
        fn = RtlLookupFunctionEntry(c.Rip, &base, NULL);
        if (fn) {
            void *data;
            DWORD64 frame;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, fn, &c, &data, &frame, NULL);
        } else if (i == 0) {                    /* a call through a bad pointer: the caller is on the stack */
            c.Rip = *(DWORD64 *)(uintptr_t)c.Rsp;
            c.Rsp += 8;
        } else {
            break;
        }
    }
}

static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep)
{
    static volatile LONG once;
    const EXCEPTION_RECORD *r = ep->ExceptionRecord;
    HANDLE t;
    if (InterlockedExchange(&once, 1)) return EXCEPTION_CONTINUE_SEARCH;
    s_crash.ep = ep;
    s_crash.tid = GetCurrentThreadId();
    fprintf(stderr, "[CRASH] exception 0x%08lX, thread %lu, %llu s after the start\n", (unsigned long)r->ExceptionCode,
            (unsigned long)s_crash.tid, (unsigned long long)((GetTickCount64() - s_t0) / 1000));
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)
        fprintf(stderr, "[CRASH] %s of address 0x%llX\n", r->ExceptionInformation[0] == 8 ? "execution" :
                r->ExceptionInformation[0] ? "write" : "read", (unsigned long long)r->ExceptionInformation[1]);
    /* The dump first: it is the one part that does not depend on the crashed thread's memory. */
    t = CreateThread(NULL, 0, dump_thread, NULL, 0, NULL);
    if (t) { WaitForSingleObject(t, 15000); CloseHandle(t); }
    if (r->ExceptionCode != EXCEPTION_STACK_OVERFLOW) {
        __try {
            print_stack(ep->ContextRecord);
            player_crash_context();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fprintf(stderr, "[CRASH] (the rest could not be read)\n");
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void on_abort(int sig)
{
    (void)sig;
    fprintf(stderr, "[EXIT] abort(): the game stopped itself on an error; see the lines above\n");
}

/* ---- start ---- */
/* Rename the last launch's log to its date. 0 when it is in use. */
static int keep_previous(const char *path)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    FILETIME local;
    SYSTEMTIME st;
    char to[MAX_PATH];
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &a)) return 1;
    FileTimeToLocalFileTime(&a.ftLastWriteTime, &local);
    FileTimeToSystemTime(&local, &st);
    snprintf(to, sizeof to, "%s\\play-%04d%02d%02d-%02d%02d%02d.log", s_dir, st.wYear, st.wMonth, st.wDay, st.wHour,
             st.wMinute, st.wSecond);
    return MoveFileExA(path, to, MOVEFILE_REPLACE_EXISTING) != 0;
}

static void print_header(const char *data_dir)
{
    typedef LONG (WINAPI *VersionFn)(OSVERSIONINFOW *);
    VersionFn version = (VersionFn)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion");
    OSVERSIONINFOW os = { sizeof os };
    MEMORYSTATUSEX mem = { sizeof mem };
    char cpu[128] = "?", path[MAX_PATH], line[256];
    DWORD n = sizeof cpu;
    FILE *f;
    if (version) version(&os);
    GlobalMemoryStatusEx(&mem);
    RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString",
                 RRF_RT_REG_SZ, NULL, cpu, &n);
    printf("NHL Hitz 20-03 %s (Windows), started %s\n", HITZ_GAME_VERSION, s_stamp);
    printf("Windows %lu.%lu.%lu, %s, %lu threads, %llu MB RAM\n", os.dwMajorVersion, os.dwMinorVersion,
           os.dwBuildNumber, cpu, GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),
           (unsigned long long)(mem.ullTotalPhys >> 20));
    printf("Data folder: %s\n", data_dir);
    snprintf(path, sizeof path, "%s\\settings.ini", data_dir);
    if ((f = fopen(path, "r")) != NULL) {
        printf("settings.ini:\n");
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            if (line[0]) printf("  %s\n", line);
        }
        fclose(f);
    }
}

void player_log_start(const char *data_dir)
{
    char path[MAX_PATH];
    SYSTEMTIME st;
    HANDLE t;
    int fd;

    s_t0 = GetTickCount64();
    GetLocalTime(&st);
    snprintf(s_stamp, sizeof s_stamp, "%04d%02d%02d-%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour,
             st.wMinute, st.wSecond);
    if (snprintf(s_dir, sizeof s_dir, "%s\\logs", data_dir) >= (int)sizeof s_dir - 40) return;
    CreateDirectoryA(s_dir, NULL);
    snprintf(path, sizeof path, "%s\\play.log", s_dir);
    if (!keep_previous(path))            /* a second copy of the game is still writing it */
        snprintf(path, sizeof path, "%s\\play-%s-second.log", s_dir, s_stamp);
    prune("play-*.log");
    prune("crash-*.dmp");
    if (_sopen_s(&fd, path, _O_WRONLY | _O_CREAT | _O_APPEND | _O_TEXT | _O_NOINHERIT, _SH_DENYNO,
                 _S_IREAD | _S_IWRITE) != 0) return;
    if (_fileno(stdout) < 0 || _fileno(stderr) < 0 ||
        _dup2(fd, _fileno(stdout)) != 0 || _dup2(fd, _fileno(stderr)) != 0) { _close(fd); return; }
    _close(fd);
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    SetUnhandledExceptionFilter(crash_filter);
    signal(SIGABRT, on_abort);
    print_header(data_dir);
    t = CreateThread(NULL, 0, clock_thread, NULL, 0, NULL);
    if (t) CloseHandle(t);
}
