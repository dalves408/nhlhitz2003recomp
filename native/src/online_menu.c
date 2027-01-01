/* online_menu.c -- the F1 menu's ONLINE tab (see online_menu.h). From NHL Hitz Pro's.
 *
 * Rows:    Play as (Host / Join), Your name, Players on this PC (1-3), Host's address (Join only), Port,
 *          Your address (shown), Status (shown)
 * Buttons: Host: OPEN LOBBY, CLOSE MENU; Join: FIND HOST, JOIN LOBBY, CLOSE MENU;
 *          LEAVE ONLINE while an online game runs without a chat (the developer switches).
 * The lobby (netplay.c netplay_lobby_*): the game keeps running offline while the players meet and chat, up to 4
 * players on up to 4 PCs. Cards P1..P4, the chat, the message box, START GAME (host only), LEAVE LOBBY, CLOSE MENU.
 * START GAME restarts every game into the online game; om_poll (every frame, both backends) does the restart, so a
 * guest goes along even with the menu closed. In the online game the same page is its chat, with LEAVE ONLINE.
 *
 * settings.ini [online]: role = 0 host / 1 join, name = text (empty: the PC's name), players = 1..3, address = text,
 * port = 1..65535.
 *
 * The online game is a restart with the netplay switches (netplay.c) in this process's environment:
 *   host:  NHL_NETPLAY=host:<port>, NHL_NETPLAY_GUESTS=<slot:ports:ip:port of each guest's lobby> (this PC sends
 *          first, so its firewall or router lets the guests' packets back in);
 *   join:  NHL_NETPLAY=join:<host>:<port>, NHL_NETPLAY_SLOT=<1..3>, NHL_NETPLAY_LOCALPORT=<port> when the lobby had it;
 *   both:  NHL_NETPLAY_PORTS=<this PC's game ports, hex>, NHL_NETPLAY_NAMES=<a|b|c|d, one per port>.
 * Leaving clears them, and what main.c / main_linux.c set because of them, and restarts the game offline. */
#include "online_menu.h"
#include "phone_chat.h"
#ifdef _WIN32
#include "firewall.h"
#endif

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

extern int  netplay_on(void);
extern void netplay_status(char *out, size_t n);
extern int  netplay_local_addrs(char *out, size_t n);
extern void netplay_find_start(int port);
extern int  netplay_find_result(char *addr, size_t an, char *msg, size_t mn);
extern int  netplay_lobby_open(int host, const char *addr, int port, const char *name, int players);
extern const char *netplay_lobby_friend(void);
extern void netplay_lobby_close(int tell);
extern int  netplay_lobby_state(void);
extern int  netplay_lobby_host(void);
extern unsigned netplay_lobby_rev(void);
extern int  netplay_lobby_starting(void);
extern void netplay_lobby_status(char *out, size_t n);
extern int  netplay_lobby_line(int back, int *who, char *name, size_t nn, char *text, size_t tn);
extern int  netplay_lobby_say(const char *text);
extern int  netplay_lobby_go(void);
extern void netplay_lobby_plan(char *guests, size_t gn, char *host_ip, size_t hn, int *host_port, unsigned *ports,
                               int *slot, char *names, size_t nn, int *bound_port);
extern int  netplay_lobby_seats(char names[][33], int *players, int *rtt, int *you, int max);
extern int  netplay_chat_on(void);
extern unsigned netplay_chat_heard(char *name, size_t nn, char *text, size_t tn);
enum { LB_OFF, LB_WAITING, LB_TOGETHER, LB_GO, LB_CLOSED };   /* netplay.c NP_LB_* */

/* the settings page */
enum { R_ROLE, R_NAME, R_PLAYERS, R_ADDR, R_PORT, R_MINE, R_STATUS, R_ROWS };
/* the lobby page's one row */
enum { L_MSG, L_ROWS };
/* buttons */
enum { B_NONE, B_FIND, B_ENTER, B_START, B_LEAVE, B_PHONE, B_FIREWALL, B_CLOSE };

/* Not Pro's 47610, so both games can have a lobby open on one PC; and below 32768, where neither Windows, Linux nor WSL
 * (mirrored networking claims a block of 4,096 ports while it runs, 47610 among them) hands out ports by itself. */
#define OM_PORT_DEFAULT 27620
#define OM_ADDR_MAX 63
#define OM_NAME_MAX 16
#define OM_MSG_MAX 60
static const char ADDR_CHARS[] = "0123456789.abcdefghijklmnopqrstuvwxyz-:";
static const char NAME_CHARS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.";
static const char *const QUICK[] = { "Hi!", "Ready when you are", "Start the game!", "One minute", "Good game!", "Rematch?" };
#define NQUICK ((int)(sizeof QUICK / sizeof QUICK[0]))
static const unsigned SEAT_COL[4] = { 0x3F8CFF, 0xFF5A4C, 0x4CC85A, 0xFFB02E };

static int s_role, s_players = 1, s_port = OM_PORT_DEFAULT;
static char s_name[OM_NAME_MAX + 1], s_addr[OM_ADDR_MAX + 1];
static int s_sel, s_searching, s_going, s_quick = -1;
static char s_msg[160], s_mine[160], s_status[160], s_chat[OM_MSG_MAX + 1];
static unsigned s_rev = ~0u;
/* the phone chat (phone_chat.c): the card, its QR code */
static int s_phone, s_qr_n;
#ifdef _WIN32
/* Windows Firewall (firewall.c): OPEN FIREWALL is offered while it keeps others out of the game */
static int s_fw, s_fw_asked;
static unsigned s_fw_rev;
#endif
static unsigned char s_qr[41 * 41];
static char s_qr_for[128], s_phone_note[128];
static unsigned s_phone_sig;
/* the pop-up */
static unsigned s_toast_seen;
static uint32_t s_toast_at;
static char s_toast_text[OM_MSG_MAX + 2], s_toast_name[34];

static int (*s_cfg_path)(char *, size_t);
static void (*s_restart)(void);

/* the chat page: the lobby, or the online game (its chat rides on the game's connection) */
static int lobby(void) { return netplay_on() ? netplay_chat_on() : netplay_lobby_state() != LB_OFF; }
static int rows(void) { return lobby() ? L_ROWS : R_ROWS; }
/* rows the cursor skips: the shown-only ones, and the address when hosting (the friends come to us) */
static int skip_row(int r) { return !lobby() && (r == R_MINE || r == R_STATUS || (r == R_ADDR && !s_role)); }

/* the buttons under the page, left to right */
static int buttons(int *b)
{
    int n = 0;
    if (netplay_on()) b[n++] = B_LEAVE;
    else if (lobby()) { if (netplay_lobby_host()) b[n++] = B_START; b[n++] = B_LEAVE; }
    else {
        if (s_role) b[n++] = B_FIND;
        b[n++] = B_ENTER;
#ifdef _WIN32
        if ((s_fw == FW_CLOSED || s_fw == FW_BLOCKED) && !getenv("RECOMPLAUNCHER"))   /* it allows nothing that wants an administrator */
            b[n++] = B_FIREWALL;
#endif
    }
    if (lobby()) b[n++] = B_PHONE;
    b[n++] = B_CLOSE;
    return n;
}
static int button_at(int sel)
{
    int b[4], n = buttons(b);
    sel -= rows();
    return sel >= 0 && sel < n ? b[sel] : B_NONE;
}
static void sel_button(int kind)
{
    int b[4], n = buttons(b), i;
    for (i = 0; i < n; i++) if (b[i] == kind) s_sel = rows() + i;
}
static void sel_fix(void)
{
    int b[4], last = rows() + buttons(b) - 1;
    if (s_sel > last) s_sel = last;
    if (s_sel >= 0 && s_sel < rows() && skip_row(s_sel)) s_sel = 0;
}

static int _stricmp_om(const char *a, const char *b)
{
    for (; *a && tolower((unsigned char)*a) == tolower((unsigned char)*b); a++, b++) {}
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}
/* ---- settings.ini [online] (text values, so not GetPrivateProfileInt) ----------------------------------- */
static int ini_get(const char *key, char *out, size_t n)
{
    char path[4096], line[512], cur[80] = "";
    FILE *f;
    int found = 0;
    if (!s_cfg_path || !s_cfg_path(path, sizeof path) || !(f = fopen(path, "r"))) return 0;
    while (fgets(line, sizeof line, f)) {
        char *s = line, *eq, *e;
        while (*s == ' ' || *s == '\t') s++;
        if (*s == '[') { e = strchr(++s, ']'); if (e) { *e = 0; snprintf(cur, sizeof cur, "%s", s); } continue; }
        if (_stricmp_om(cur, "online") || !(eq = strchr(s, '='))) continue;
        for (e = eq; e > s && (e[-1] == ' ' || e[-1] == '\t'); e--) {}
        if ((size_t)(e - s) != strlen(key) || strncmp(s, key, strlen(key))) continue;
        for (s = eq + 1; *s == ' ' || *s == '\t'; s++) {}
        for (e = s + strlen(s); e > s && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t'); e--) {}
        snprintf(out, n, "%.*s", (int)(e - s), s);
        found = 1;
    }
    fclose(f);
    return found;
}

static void ini_put(const char *key, const char *val)
{
    char path[4096], tmp[4200], line[512], cur[80] = "";
    FILE *f, *o;
    int done = 0, in = 0;
    if (!s_cfg_path || !s_cfg_path(path, sizeof path)) return;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!(o = fopen(tmp, "w"))) return;
    if ((f = fopen(path, "r"))) {
        while (fgets(line, sizeof line, f)) {
            char *s = line, *eq, *e;
            while (*s == ' ' || *s == '\t') s++;
            if (*s == '[') {
                if (in && !done) { fprintf(o, "%s=%s\n", key, val); done = 1; }
                e = strchr(s + 1, ']');
                snprintf(cur, sizeof cur, "%.*s", e ? (int)(e - s - 1) : 0, s + 1);
                in = !_stricmp_om(cur, "online");
                fputs(line, o);
                continue;
            }
            if (in && !done && (eq = strchr(s, '='))) {
                for (e = eq; e > s && (e[-1] == ' ' || e[-1] == '\t'); e--) {}
                if ((size_t)(e - s) == strlen(key) && !strncmp(s, key, strlen(key))) {
                    fprintf(o, "%s=%s\n", key, val); done = 1; continue;
                }
            }
            fputs(line, o);
        }
        fclose(f);
    }
    if (!done) { if (in) fprintf(o, "%s=%s\n", key, val); else fprintf(o, "\n[online]\n%s=%s\n", key, val); }
    fclose(o);
#ifdef _WIN32
    MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING);
#else
    rename(tmp, path);
#endif
}

static void put_int(const char *key, int v) { char b[16]; snprintf(b, sizeof b, "%d", v); ini_put(key, b); }

static void load(void)
{
    char b[128];
    if (ini_get("role", b, sizeof b)) s_role = atoi(b) == 1;
    if (ini_get("address", b, sizeof b)) snprintf(s_addr, sizeof s_addr, "%s", b);
    if (ini_get("name", b, sizeof b)) snprintf(s_name, sizeof s_name, "%s", b);
    if (ini_get("players", b, sizeof b) && atoi(b) >= 1 && atoi(b) <= 3) s_players = atoi(b);
    if (ini_get("port", b, sizeof b) && atoi(b) > 0 && atoi(b) < 65536) s_port = atoi(b);
}

static void port_set(int p)
{
    if (p < 1) p = 65535; else if (p > 65535) p = 1;
    s_port = p; put_int("port", p);
}

/* ---- the environment netplay reads, and the restart ------------------------------------------------------ */
static void env_set(const char *k, const char *v)
{
#ifdef _WIN32
    _putenv_s(k, v ? v : "");        /* "" removes it */
#else
    if (v && *v) setenv(k, v, 1); else unsetenv(k);
#endif
}

static void env_clear(void)
{
    /* Not the developer switches a test sets once and wants in every game (NHL_NETPLAY_BIND, _SCRIPT, _LOG, _HASHLOG). */
    static const char *const k[] = { "NHL_NETPLAY", "NHL_NETPLAY_PEER", "NHL_NETPLAY_LOCALPORT", "NHL_NETPLAY_DELAY",
        "NHL_NETPLAY_NAME", "NHL_NETPLAY_FRIEND", "NHL_NETPLAY_PORTS", "NHL_NETPLAY_GUESTS", "NHL_NETPLAY_SLOT",
        "NHL_NETPLAY_NAMES", "NHL_PHONE",
        /* set by main.c / main_linux.c because netplay was on */
        "NHL_DET_VTIME", "RECOMP_USB_PADS", "RECOMP_FLIP_PACING" };
    size_t i;
    for (i = 0; i < sizeof k / sizeof k[0]; i++) env_set(k[i], NULL);
}

#ifdef _WIN32
/* The new game's window (backend_d3d11.c's class), once it is on screen. */
struct new_win { DWORD pid; HWND h; };
static BOOL CALLBACK find_new_win(HWND h, LPARAM l)
{
    struct new_win *nw = (struct new_win *)l;
    DWORD pid = 0;
    char cls[32];
    GetWindowThreadProcessId(h, &pid);
    if (pid != nw->pid || !IsWindowVisible(h) || !GetClassNameA(h, cls, sizeof cls) ||
        strcmp(cls, "NhlD3D11Backend") != 0) return TRUE;
    nw->h = h;
    return FALSE;
}

static void restart_win(void)
{
    wchar_t exe[MAX_PATH];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    wchar_t *cmd = _wcsdup(GetCommandLineW());
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!GetModuleFileNameW(NULL, exe, MAX_PATH) || !cmd) { free(cmd); return; }
    /* This game lives on until the new window is up: let go of play.log now, so the new game can rename it and start
     * its own. A developer's build goes on writing where its output was sent. */
    fflush(stdout); fflush(stderr);
#ifdef NHL_RELEASE
    if (!freopen("NUL", "w", stderr) || !freopen("NUL", "w", stdout)) { /* nothing more to write anyway */ }
#else
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE); si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
#endif
    if (!CreateProcessW(exe, cmd, NULL, NULL, si.dwFlags != 0, 0, NULL, NULL, &si, &pi)) {
        snprintf(s_msg, sizeof s_msg, "The game could not restart itself (error %lu).", GetLastError());
        free(cmd);
        return;
    }
    /* Windows gives the keyboard only to a window whose process was allowed: this one, in front, allows the
     * new game and stays on screen until its window is up (at most 15 s), then hands it the front. Ending at
     * once left the new window behind the taskbar until it was clicked. */
    AllowSetForegroundWindow(pi.dwProcessId);
    {
        struct new_win nw = { pi.dwProcessId, NULL };
        DWORD t0 = GetTickCount();
        while (GetTickCount() - t0 < 15000 && WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT) {
            MSG m;
            while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
            EnumWindows(find_new_win, (LPARAM)&nw);
            if (nw.h) { SetForegroundWindow(nw.h); break; }
        }
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    TerminateProcess(GetCurrentProcess(), 0);   /* as the quit menu: the guest threads never end by themselves */
}
#endif

static void do_restart(void)
{
    if (s_restart) s_restart();
#ifdef _WIN32
    else restart_win();
#endif
    s_going = 0;                     /* only reached when the restart failed */
}

static int addr_ok(const char *a)
{
    if (!*a) return 0;
    for (; *a; a++) if (!isalnum((unsigned char)*a) && *a != '.' && *a != '-' && *a != ':') return 0;
    return 1;
}

/* OPEN LOBBY / JOIN LOBBY */
static void enter_lobby(void)
{
    if (s_port <= 0) port_set(OM_PORT_DEFAULT);
    if (s_role && !addr_ok(s_addr)) {
        snprintf(s_msg, sizeof s_msg, "Type the host's address, or use FIND HOST.");
        s_sel = R_ADDR;
        return;
    }
    if (!netplay_lobby_open(!s_role, s_addr, s_port, s_name, s_players)) {
        netplay_lobby_status(s_msg, sizeof s_msg);
        return;
    }
    fprintf(stderr, "[ONLINE] lobby: %s (port %d)\n", s_role ? "joining" : "hosting", s_port);
    s_chat[0] = 0; s_quick = -1; s_rev = ~0u;
    s_sel = L_MSG;
}

/* The host pressed START GAME and every guest said yes: restart into the online game. */
static void go_online(void)
{
    char v[160], ip[64], guests[300], names[4 * 34], friend_name[40];
    int port, bound, slot, host = netplay_lobby_host();
    unsigned ports;
    netplay_lobby_plan(guests, sizeof guests, ip, sizeof ip, &port, &ports, &slot, names, sizeof names, &bound);
    snprintf(friend_name, sizeof friend_name, "%s", netplay_lobby_friend());
    env_clear();
    env_set("NHL_NETPLAY_NAME", s_name);                     /* the chat in the game keeps the lobby's names */
    env_set("NHL_NETPLAY_FRIEND", friend_name);
    env_set("NHL_NETPLAY_NAMES", names);
    snprintf(v, sizeof v, "%x", ports ? ports : 1u); env_set("NHL_NETPLAY_PORTS", v);
    if (host) {
        snprintf(v, sizeof v, "host:%d", s_port); env_set("NHL_NETPLAY", v);
        env_set("NHL_NETPLAY_GUESTS", guests);
    } else {
        snprintf(v, sizeof v, "join:%s:%d", ip, port); env_set("NHL_NETPLAY", v);
        snprintf(v, sizeof v, "%d", slot); env_set("NHL_NETPLAY_SLOT", v);
        if (bound) { snprintf(v, sizeof v, "%d", bound); env_set("NHL_NETPLAY_LOCALPORT", v); }
    }
    if (phone_state() == 2) {                                /* a phone keeps its link through the restart */
        snprintf(v, sizeof v, "%d:%s", phone_port(), phone_key()); env_set("NHL_PHONE", v);
    }
    netplay_lobby_close(0);
    fprintf(stderr, "[ONLINE] lobby: restarting into the online game as %s (ports %x)\n", host ? "host" : "guest", ports);
    fflush(stderr);
    do_restart();
    env_clear();                                             /* still here: this game stays offline */
}

void om_poll(void)
{
    if (!s_going && netplay_lobby_state() == LB_GO) { s_going = 1; go_online(); }
}

static void leave(void)
{
    if (!netplay_on()) {
        netplay_lobby_close(1);
        sel_button(B_ENTER);
        snprintf(s_msg, sizeof s_msg, "You left the lobby.");
        return;
    }
    if (s_going) return;
    s_going = 1;
    {   extern void netplay_shutdown(void);
        netplay_shutdown();                                  /* tells the others */
    }
    env_clear();
    fprintf(stderr, "[ONLINE] leaving: restarting offline\n");
    fflush(stderr);
    do_restart();
}

static void chat_send(void)
{
    if (!s_chat[0]) return;
    if (netplay_lobby_say(s_chat)) { s_chat[0] = 0; s_quick = -1; }
    else if (netplay_on()) snprintf(s_msg, sizeof s_msg, "Not sent: the others are not connected right now.");
    else if (netplay_lobby_state() != LB_TOGETHER) snprintf(s_msg, sizeof s_msg, "Nobody to send it to yet.");
    else snprintf(s_msg, sizeof s_msg, "Wait a moment: messages are still on their way.");
}

void om_leave(void) { leave(); }

/* ---- the page -------------------------------------------------------------------------------------------- */
void om_init(int (*cfg_path)(char *, size_t), void (*restart)(void))
{
    s_cfg_path = cfg_path;
    s_restart = restart;
    load();
    {   /* NHL_PHONE=<port>:<code>: the lobby had the phone chat on, and the online game takes it over */
        const char *v = getenv("NHL_PHONE"), *k = v ? strchr(v, ':') : NULL;
        if (k && atoi(v) > 0 && netplay_on()) phone_start(atoi(v), k + 1, 10000);
    }
}

void om_open(void)
{
    s_sel = 0;
    s_msg[0] = 0;
    s_rev = ~0u;
    if (!netplay_local_addrs(s_mine, sizeof s_mine)) snprintf(s_mine, sizeof s_mine, "None found");
    netplay_status(s_status, sizeof s_status);
#ifdef _WIN32
    fw_refresh();
#endif
}

/* PHONE (the button, or a controller's Y): the first time starts the phone chat */
static void phone_toggle(void)
{
    s_phone ^= 1;
    if (s_phone && phone_state() <= 0) {
        int port = (s_port > 0 ? s_port : OM_PORT_DEFAULT) + 1;
        phone_start(port, NULL, 0);
        fprintf(stderr, "[ONLINE] phone chat: starting on TCP %d\n", port);
    }
}
static unsigned phone_sig(void) { return (unsigned)(phone_state() + 1) * 16u + (unsigned)phone_count() + (unsigned)s_phone * 256u; }
static void phone_fill(OmPage *p)
{
    int st = phone_state(), n = phone_count();
    s_phone_sig = phone_sig();
    p->phone = s_phone;
    if (!s_phone) return;
    p->phone_url = "";
    if (st == 2) {
        const char *u = phone_url();
        if (strcmp(u, s_qr_for)) { snprintf(s_qr_for, sizeof s_qr_for, "%s", u); s_qr_n = phone_qr(u, s_qr, (int)sizeof s_qr); }
        p->qr = s_qr; p->qr_n = s_qr_n; p->phone_url = s_qr_for; p->phone_ok = n > 0;
        if (n) snprintf(s_phone_note, sizeof s_phone_note, "%d phone%s connected", n, n > 1 ? "s" : "");
        else snprintf(s_phone_note, sizeof s_phone_note, "No phone yet");
    } else snprintf(s_phone_note, sizeof s_phone_note, "%s", st == 1 ? "Starting ..." : phone_url());
    p->phone_note = s_phone_note;
}

int om_tick(void)
{
    char now[sizeof s_status];
    int changed = 0;
#ifdef _WIN32
    if (fw_rev() != s_fw_rev) {
        int kind = button_at(s_sel);
        s_fw_rev = fw_rev();
        if (!fw_busy()) {
            s_fw = fw_state();
            if (s_fw_asked) {
                s_fw_asked = 0;
                snprintf(s_msg, sizeof s_msg, "%s", fw_result());
                fprintf(stderr, "[ONLINE] firewall: %s (state %d)\n", s_msg, s_fw);
            }
            if (kind) { sel_button(B_ENTER); sel_button(kind); }   /* the button may have come or gone: keep the cursor's */
        }
        changed = 1;
    }
#endif
    if (s_searching) {
        char a[OM_ADDR_MAX + 1];
        if (netplay_find_result(a, sizeof a, s_msg, sizeof s_msg) != 1) {
            s_searching = 0;
            if (a[0]) { snprintf(s_addr, sizeof s_addr, "%s", a); ini_put("address", s_addr); if (!lobby()) sel_button(B_ENTER); }
            fprintf(stderr, "[ONLINE] search: %s\n", s_msg);
            changed = 1;
        }
    }
    if (lobby()) {
        unsigned rev = netplay_lobby_rev();
        netplay_lobby_status(now, sizeof now);
        if (rev != s_rev) { s_rev = rev; changed = 1; }
        if (phone_sig() != s_phone_sig) changed = 1;
    } else netplay_status(now, sizeof now);
    if (strcmp(now, s_status)) { memcpy(s_status, now, sizeof now); changed = 1; }
    return changed;
}

int om_editing(void) { return lobby() ? s_sel == L_MSG : s_sel == R_NAME || s_sel == R_ADDR || s_sel == R_PORT; }
int om_sel(void) { return s_sel; }
void om_set_sel(int sel) { s_sel = sel < 0 ? -1 : sel; sel_fix(); }

static const char *help(void)
{
    int on = netplay_on();
    if (s_searching) return "Looking for a host on your networks ...";
    if (s_msg[0]) return s_msg;
    if (s_sel < 0) return "Left / Right: Settings or Online.   Down: this page";
    switch (button_at(s_sel)) {
    case B_FIND:  return "Looks on your home network, VPNs, Tailscale and NetBird";
    case B_ENTER: return s_role ? "Meet the host and chat; the host starts the game" : "Wait for your friends and chat; you start the game";
    case B_START: return netplay_lobby_state() == LB_TOGETHER ? "Every player's game restarts into the online game" : "Wait for a friend to join first";
    case B_LEAVE: return on ? "Restarts the game offline" : "Back to the online settings";
    case B_PHONE: return s_phone ? "Back to the messages.   The phone stays connected" : "Read and write the chat on your phone.   Controller: Y";
    case B_FIREWALL: return "Lets friends and your phone reach this PC's game.   Windows asks for approval";
    case B_CLOSE: return on ? "The online game goes on" : lobby() ? "The lobby stays open while you play" : "Saved at once";
    }
    if (lobby()) return "Type and press Enter.   Controller: Left / Right picks a message, A sends it";
    switch (s_sel) {
    case R_ROLE:    return "Host opens a lobby and is P1.   Join plays on the host's saves; yours are not touched";
    case R_NAME:    return "What the others see.   Empty: this PC's name.   Controller: Left / Right, A next letter, X back";
    case R_PLAYERS: return "How many play on this PC, one controller each.   Up to 4 players in all";
    case R_ADDR:    return "Type it or press Ctrl+V, or use FIND HOST below";
    case R_PORT:    return "The same UDP port for every player (27620 unless you change it)";
    }
    return "";
}

void om_fill(OmPage *p)
{
    static char v_name[OM_NAME_MAX + 8], v_addr[OM_ADDR_MAX + 8], v_port[16], v_players[8], v_chat[OM_MSG_MAX + 4];
    static char pc_name[4][33], seat_name[4][40], seat_sub[4][32], l_name[OM_LINES][36], l_text[OM_LINES][OM_MSG_MAX + 40];
    int b[4], i, n, on = netplay_on();
    memset(p, 0, sizeof *p);
    sel_fix();
    n = buttons(b);
    for (i = 0; i < n; i++)
        p->buttons[i] = b[i] == B_FIND ? (s_searching ? "SEARCHING ..." : "FIND HOST")
                      : b[i] == B_ENTER ? (s_role ? "JOIN LOBBY" : "OPEN LOBBY")
                      : b[i] == B_START ? (netplay_lobby_starting() ? "STARTING ..." : "START GAME")
                      : b[i] == B_LEAVE ? (on ? "LEAVE ONLINE" : "LEAVE LOBBY")
                      : b[i] == B_FIREWALL ? "OPEN FIREWALL"
                      : b[i] == B_PHONE ? (s_phone ? "HIDE CODE" : "PHONE CHAT") : "CLOSE MENU";
    p->nbuttons = n;
    p->sel = s_sel;
    p->help = help();
    if (lobby()) {
        int pl[4], rtt[4], you[4], npc, k, j, seat = 0, back, who;
        p->lobby = 1;
        p->nrows = L_ROWS;
        p->status = s_status;
        npc = netplay_lobby_seats(pc_name, pl, rtt, you, 4);
        for (k = 0; k < npc; k++)
            for (j = 0; j < pl[k] && seat < 4; j++, seat++) {
                if (j) snprintf(seat_name[seat], sizeof seat_name[seat], "%.28s %d", pc_name[k], j + 1);
                else snprintf(seat_name[seat], sizeof seat_name[seat], "%s", pc_name[k]);
                if (on) snprintf(seat_sub[seat], sizeof seat_sub[seat], "%s", you[k] ? "This PC" : k == 0 ? "Host" : "Online");
                else if (you[k]) snprintf(seat_sub[seat], sizeof seat_sub[seat], "%s", k == 0 ? "You, the host" : "You");
                else snprintf(seat_sub[seat], sizeof seat_sub[seat], "%sping %d ms", k == 0 ? "Host, " : "", rtt[k]);
                p->seats[seat].name = seat_name[seat]; p->seats[seat].sub = seat_sub[seat]; p->seats[seat].color = SEAT_COL[seat];
            }
        p->nseats = on ? seat : npc ? 4 : 0;                 /* the lobby shows its open places too */
        for (back = OM_LINES - 1; back >= 0; back--) {
            int m = p->nlines;
            if (!netplay_lobby_line(back, &who, l_name[m], sizeof l_name[m], l_text[m], sizeof l_text[m])) continue;
            p->lines[m].name = who == 2 ? NULL : l_name[m];  /* NULL: the lobby's own lines */
            p->lines[m].text = l_text[m];
            for (k = 0, j = 0; k < npc; j += pl[k++])        /* in their card's colour */
                if (who == 1 ? you[k] : !you[k] && !strcmp(pc_name[k], l_name[m])) { p->lines[m].color = SEAT_COL[j & 3]; break; }
            if (!p->lines[m].color) p->lines[m].color = 0xCEDAEC;
            p->nlines++;
        }
        snprintf(v_chat, sizeof v_chat, "%s%s", s_chat, s_sel == L_MSG ? "_" : "");
        p->input = v_chat;
        phone_fill(p);
        if (!s_phone) {   /* the player sees the messages here: no pop-up for them */
            char t[OM_MSG_MAX + 2], w[34];
            s_toast_seen = netplay_chat_heard(w, sizeof w, t, sizeof t);
            s_toast_at = 0;
        }
        return;
    }
    p->nrows = R_ROWS;
    p->rows[R_ROLE].label = "Play as";
    p->rows[R_ROLE].value = s_role ? "Join a friend" : "Host (player 1)";
    p->rows[R_NAME].label = "Your name";
    snprintf(v_name, sizeof v_name, "%s%s", s_name, s_sel == R_NAME ? "_" : "");
    p->rows[R_NAME].value = v_name[0] ? v_name : "This PC's name";
    p->rows[R_PLAYERS].label = "Players on this PC";
    snprintf(v_players, sizeof v_players, "%d", s_players);
    p->rows[R_PLAYERS].value = v_players;
    p->rows[R_ADDR].label = "Host's address";
    snprintf(v_addr, sizeof v_addr, "%s%s", s_addr, s_sel == R_ADDR ? "_" : "");
    p->rows[R_ADDR].value = !s_role ? "Not needed to host" : v_addr[0] ? v_addr : "-";
    p->rows[R_ADDR].disabled = !s_role;
    p->rows[R_PORT].label = "Port";
    if (s_port > 0) snprintf(v_port, sizeof v_port, "%d%s", s_port, s_sel == R_PORT ? "_" : "");
    else snprintf(v_port, sizeof v_port, "%s", s_sel == R_PORT ? "_" : "-");
    p->rows[R_PORT].value = v_port;
    p->rows[R_MINE].label = "Your address";
    p->rows[R_MINE].value = s_mine;
    p->rows[R_MINE].shown_only = 1;
    p->rows[R_STATUS].label = "Status";
    p->rows[R_STATUS].value = s_status;
    p->rows[R_STATUS].shown_only = 1;
}

/* Controller editing: the last character steps through a set. */
static void step_char(char *t, const char *set, int dir, char first)
{
    size_t n = strlen(t);
    const char *c;
    int k = (int)strlen(set);
    if (!n) { t[0] = first; t[1] = 0; return; }
    c = strchr(set, t[n - 1]);
    t[n - 1] = set[((c ? (int)(c - set) : 0) + dir + k) % k];
}
/* Controller editing: one character more (the last one again), or one less. */
static void add_char(char *t, size_t max, char first)
{
    size_t n = strlen(t);
    if (n < max) { t[n] = first; t[n + 1] = 0; }
}

static int press(int kind)
{
    switch (kind) {
    case B_FIND:
        if (s_port <= 0) port_set(OM_PORT_DEFAULT);
        netplay_find_start(s_port);
        s_searching = 1;
        break;
    case B_ENTER: enter_lobby(); break;
    case B_START: if (!netplay_lobby_go() && !netplay_lobby_starting()) snprintf(s_msg, sizeof s_msg, "Nobody is in the lobby yet."); break;
    case B_LEAVE: leave(); break;
    case B_PHONE: phone_toggle(); break;
#ifdef _WIN32
    case B_FIREWALL:
        if (fw_busy()) break;
        fw_request(1);
        s_fw_asked = 1;
        snprintf(s_msg, sizeof s_msg, "Waiting for administrator approval ...");
        break;
#endif
    case B_CLOSE: return OM_CLOSE;
    }
    return OM_STAY;
}

int om_action(int a)
{
    int b[4], nb = buttons(b), nr = rows(), d = a == OM_RIGHT ? 1 : -1;
    s_msg[0] = 0;
    sel_fix();
    switch (a) {
    case OM_PHONE: if (lobby()) phone_toggle(); break;
    case OM_UP:
        if (s_sel >= nr) s_sel = nr;                         /* from the buttons: the last row */
        do s_sel--; while (s_sel >= 0 && skip_row(s_sel));
        if (s_sel < -1) s_sel = -1;
        break;
    case OM_DOWN:
        if (s_sel < nr) do s_sel++; while (s_sel < nr && skip_row(s_sel));
        break;
    case OM_LEFT: case OM_RIGHT:
        if (s_sel < 0) break;
        if (s_sel >= nr) {
            s_sel += d;
            if (s_sel < nr) s_sel = nr;
            if (s_sel >= nr + nb) s_sel = nr + nb - 1;
        } else if (lobby()) {                                /* the ready messages, unless one is being typed */
            if (s_chat[0] && s_quick < 0) break;
            s_quick = s_quick < 0 ? (d > 0 ? 0 : NQUICK - 1) : (s_quick + d + NQUICK) % NQUICK;
            snprintf(s_chat, sizeof s_chat, "%s", QUICK[s_quick]);
        } else if (s_sel == R_ROLE) { s_role ^= 1; put_int("role", s_role); }
        else if (s_sel == R_NAME) { step_char(s_name, NAME_CHARS, d, 'A'); ini_put("name", s_name); }
        else if (s_sel == R_PLAYERS) { s_players = (s_players - 1 + d + 3) % 3 + 1; put_int("players", s_players); }
        else if (s_sel == R_ADDR) { step_char(s_addr, ADDR_CHARS, d, '1'); ini_put("address", s_addr); }
        else if (s_sel == R_PORT) port_set(s_port + d);
        break;
    case OM_ENTER: case OM_PAD_A:
        if (button_at(s_sel)) return press(button_at(s_sel));
        if (s_sel < 0) break;
        if (lobby()) { chat_send(); break; }
        if (s_sel == R_ROLE || s_sel == R_PLAYERS) return om_action(OM_RIGHT);
        if (a == OM_PAD_A && s_sel == R_NAME) { add_char(s_name, OM_NAME_MAX, s_name[0] ? 'a' : 'A'); ini_put("name", s_name); }
        else if (a == OM_PAD_A && s_sel == R_ADDR) { add_char(s_addr, OM_ADDR_MAX, '1'); ini_put("address", s_addr); }
        else return om_action(OM_DOWN);                      /* the keyboard's Enter goes on to the next row */
        break;
    case OM_BACKSPACE: case OM_CLEAR:
        if (lobby()) {
            size_t n = strlen(s_chat);
            if (s_sel != L_MSG) break;
            if (a == OM_CLEAR || s_quick >= 0) s_chat[0] = 0; else if (n) s_chat[n - 1] = 0;
            s_quick = -1;
        } else if (s_sel == R_NAME || s_sel == R_ADDR) {
            char *t = s_sel == R_NAME ? s_name : s_addr;
            size_t n = strlen(t);
            if (a == OM_CLEAR) t[0] = 0; else if (n) t[n - 1] = 0;
            ini_put(s_sel == R_NAME ? "name" : "address", t);
        } else if (s_sel == R_PORT) {
            if (a == OM_CLEAR) port_set(OM_PORT_DEFAULT);
            else { s_port /= 10; if (s_port) put_int("port", s_port); }   /* 0: a new one is being typed */
        }
        break;
    }
    return OM_STAY;
}

void om_char(int ch)
{
    s_msg[0] = 0;
    if (!om_editing()) return;
    if (lobby()) {
        size_t n;
        if (s_quick >= 0) { s_chat[0] = 0; s_quick = -1; }   /* typing replaces a ready message */
        n = strlen(s_chat);
        if (ch >= 32 && ch < 127 && n < OM_MSG_MAX) { s_chat[n] = (char)ch; s_chat[n + 1] = 0; }
    } else if (s_sel == R_NAME) {
        size_t n = strlen(s_name);
        if (n < OM_NAME_MAX && ch >= 32 && ch < 127 && ch != '|' && (n || ch != ' ')) {
            s_name[n] = (char)ch; s_name[n + 1] = 0; ini_put("name", s_name);
        }
    } else if (s_sel == R_ADDR) {
        size_t n = strlen(s_addr);
        if (n < OM_ADDR_MAX && ch < 127 && (isalnum(ch) || ch == '.' || ch == '-' || ch == ':')) {
            s_addr[n] = (char)tolower(ch); s_addr[n + 1] = 0; ini_put("address", s_addr);
        }
    } else if (s_sel == R_PORT && ch >= '0' && ch <= '9') {
        int p = s_port * 10 + (ch - '0');
        s_port = p > 65535 ? ch - '0' : p;
        if (s_port > 0) put_int("port", s_port);
    }
}

void om_paste(const char *s)
{
    if (!s || !om_editing()) return;
    if (!lobby()) {                                          /* a setting is replaced; a message goes on */
        if (s_sel == R_NAME) s_name[0] = 0; else if (s_sel == R_ADDR) s_addr[0] = 0; else s_port = 0;
    }
    for (; *s; s++)
        if (*s != '\r' && *s != '\n' && *s != '\t' && (lobby() || s_sel == R_NAME || *s != ' ')) om_char((unsigned char)*s);
    if (!lobby() && s_sel == R_PORT && !s_port) port_set(OM_PORT_DEFAULT);
}

/* ---- the chat pop-up --------------------------------------------------------------------------------- */
static uint32_t om_ms(void)
{
#ifdef _WIN32
    return (uint32_t)GetTickCount64();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)((uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u);
#endif
}

int om_toast(char *name, size_t nn, char *text, size_t tn)
{
    char t[OM_MSG_MAX + 2], w[34];
    unsigned n = netplay_chat_heard(w, sizeof w, t, sizeof t);
    uint32_t now = om_ms();
    if (n != s_toast_seen) {
        s_toast_seen = n;
        s_toast_at = now ? now : 1;
        memcpy(s_toast_text, t, sizeof t);
        memcpy(s_toast_name, w, sizeof w);
    }
    if (!s_toast_at) return 0;
    if (now - s_toast_at > OM_TOAST_MS) { s_toast_at = 0; return 0; }
    snprintf(name, nn, "%s", s_toast_name[0] ? s_toast_name : "Your friend");
    snprintf(text, tn, "%s", s_toast_text);
    return (int)(s_toast_seen & 0x7FFFFFFF);
}
