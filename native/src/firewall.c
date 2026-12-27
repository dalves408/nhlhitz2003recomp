/* firewall.c -- see firewall.h */
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <netfw.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include "firewall.h"

static const GUID FW_CLSID_POLICY = { 0xE2B3C97F, 0x6AE1, 0x41AC, { 0x81, 0x7A, 0xF6, 0xF9, 0x21, 0x66, 0xD7, 0xDD } };
static const GUID FW_IID_POLICY   = { 0x98325047, 0xC671, 0x4174, { 0x8D, 0x81, 0xDE, 0xFC, 0xD3, 0xF0, 0x31, 0x86 } };
static const GUID FW_CLSID_RULE   = { 0x2C5BC43E, 0x3369, 0x4C33, { 0xAB, 0x0C, 0xBE, 0x94, 0x69, 0x67, 0x7A, 0xF4 } };
static const GUID FW_IID_RULE     = { 0xAF230D27, 0xBABA, 0x4E42, { 0xAC, 0xED, 0xF5, 0x24, 0xF2, 0x2C, 0xFC, 0xE2 } };
static const GUID FW_IID_ENUM     = { 0x00020404, 0x0000, 0x0000, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };

static const wchar_t *const GAMES[] = { L"nhl_hitz_2003.exe", L"nhl_hitz_2003-db.exe" };
static const wchar_t *const RULE_NAME[2] = { L"NHL Hitz 20-03 online play (UDP)", L"NHL Hitz 20-03 phone chat (TCP)" };

/* <this program's folder>\<name> */
static int beside(const wchar_t *name, wchar_t *out)
{
    wchar_t *s;
    DWORD n = GetModuleFileNameW(NULL, out, MAX_PATH);
    if (!n || n >= MAX_PATH || !(s = wcsrchr(out, L'\\')) || (size_t)(s + 1 - out) + wcslen(name) >= MAX_PATH) return 0;
    wcscpy(s + 1, name);
    return 1;
}

typedef struct { INetFwRule *r; long dir, action, proto, profiles; int on; } Rule;

static int rule_is_for(INetFwRule *r, const wchar_t *exe)
{
    BSTR a = NULL;
    wchar_t full[MAX_PATH * 2];
    int yes = 0;
    if (SUCCEEDED(INetFwRule_get_ApplicationName(r, &a)) && a) {
        DWORD n = ExpandEnvironmentStringsW(a, full, MAX_PATH * 2);
        yes = n && n <= MAX_PATH * 2 && !_wcsicmp(full, exe);
        SysFreeString(a);
    }
    return yes;
}

/* The inbound rules for one program; each is released by the caller. */
static HRESULT rules_for(INetFwRules *rules, const wchar_t *exe, Rule *out, int max, int *count)
{
    IUnknown *u = NULL;
    IEnumVARIANT *e = NULL;
    VARIANT v;
    HRESULT hr = INetFwRules_get__NewEnum(rules, &u);
    *count = 0;
    if (FAILED(hr)) return hr;
    hr = IUnknown_QueryInterface(u, &FW_IID_ENUM, (void **)&e);
    IUnknown_Release(u);
    if (FAILED(hr)) return hr;
    VariantInit(&v);
    while (*count < max && IEnumVARIANT_Next(e, 1, &v, NULL) == S_OK) {
        INetFwRule *r = NULL;
        if (v.vt == VT_DISPATCH && v.pdispVal && SUCCEEDED(IDispatch_QueryInterface(v.pdispVal, &FW_IID_RULE, (void **)&r))) {
            Rule *o = &out[*count];
            NET_FW_RULE_DIRECTION d = NET_FW_RULE_DIR_OUT;
            NET_FW_ACTION a = NET_FW_ACTION_BLOCK;
            VARIANT_BOOL en = VARIANT_FALSE;
            if (SUCCEEDED(INetFwRule_get_Direction(r, &d)) && d == NET_FW_RULE_DIR_IN && rule_is_for(r, exe)) {
                memset(o, 0, sizeof *o);
                INetFwRule_get_Action(r, &a);
                INetFwRule_get_Enabled(r, &en);
                INetFwRule_get_Protocol(r, &o->proto);
                INetFwRule_get_Profiles(r, &o->profiles);
                o->r = r; o->action = a; o->on = en != VARIANT_FALSE;
                (*count)++;
            } else INetFwRule_Release(r);
        }
        VariantClear(&v);
    }
    IEnumVARIANT_Release(e);
    return S_OK;
}

static HRESULT set_bstr(HRESULT (STDMETHODCALLTYPE *put)(INetFwRule *, BSTR), INetFwRule *r, const wchar_t *s)
{
    BSTR b = SysAllocString(s);
    HRESULT hr = b ? put(r, b) : E_OUTOFMEMORY;
    SysFreeString(b);
    return hr;
}

static HRESULT add_rule(INetFwRules *rules, const wchar_t *exe, int tcp)
{
    INetFwRule *r = NULL;
    HRESULT hr = CoCreateInstance(&FW_CLSID_RULE, NULL, CLSCTX_INPROC_SERVER, &FW_IID_RULE, (void **)&r);
    if (FAILED(hr)) return hr;
    if (SUCCEEDED(hr)) hr = set_bstr(r->lpVtbl->put_Name, r, RULE_NAME[tcp]);
    if (SUCCEEDED(hr)) hr = set_bstr(r->lpVtbl->put_Description, r, tcp
        ? L"Lets a phone on this network open the online chat. Added by NHL Hitz 20-03."
        : L"Lets friends reach the online game you host. Added by NHL Hitz 20-03.");
    if (SUCCEEDED(hr)) hr = set_bstr(r->lpVtbl->put_ApplicationName, r, exe);
    if (SUCCEEDED(hr)) hr = INetFwRule_put_Protocol(r, tcp ? NET_FW_IP_PROTOCOL_TCP : NET_FW_IP_PROTOCOL_UDP);
    if (SUCCEEDED(hr) && tcp) hr = set_bstr(r->lpVtbl->put_RemoteAddresses, r, L"LocalSubnet");
    if (SUCCEEDED(hr)) hr = INetFwRule_put_Direction(r, NET_FW_RULE_DIR_IN);
    if (SUCCEEDED(hr)) hr = INetFwRule_put_Action(r, NET_FW_ACTION_ALLOW);
    if (SUCCEEDED(hr)) hr = INetFwRule_put_Profiles(r, NET_FW_PROFILE2_ALL);
    if (SUCCEEDED(hr)) hr = INetFwRule_put_Enabled(r, VARIANT_TRUE);
    if (SUCCEEDED(hr)) hr = INetFwRules_Add(rules, r);
    INetFwRule_Release(r);
    return hr;
}

/* Take out one of our own rules. The firewall removes by name, and a second install has rules of the same name: this one
 * gets a name of its own first. */
static HRESULT remove_rule(INetFwRules *rules, INetFwRule *r)
{
    wchar_t name[80];
    LARGE_INTEGER t;
    BSTR b;
    HRESULT hr;
    QueryPerformanceCounter(&t);
    swprintf(name, 80, L"NHL Hitz 20-03 removed %08lx%016llx", GetCurrentProcessId(), t.QuadPart);
    hr = set_bstr(r->lpVtbl->put_Name, r, name);
    if (FAILED(hr)) return hr;
    if (!(b = SysAllocString(name))) return E_OUTOFMEMORY;
    hr = INetFwRules_Remove(rules, b);
    SysFreeString(b);
    return hr;
}

static int is_ours(INetFwRule *r)
{
    BSTR n = NULL;
    int yes = 0;
    if (SUCCEEDED(INetFwRule_get_Name(r, &n)) && n) { yes = !wcscmp(n, RULE_NAME[0]) || !wcscmp(n, RULE_NAME[1]); SysFreeString(n); }
    return yes;
}

/* open: our two rules, fresh, and any rule that refuses the game switched off (Windows adds those when its question is
 * closed without Allow, and they win over every rule that allows). close: our rules out, others that allow switched off. */
static HRESULT apply_to(INetFwRules *rules, const wchar_t *exe, int open)
{
    Rule r[64];
    int n = 0, i;
    HRESULT hr = rules_for(rules, exe, r, 64, &n);
    for (i = 0; i < n; i++) {
        if (SUCCEEDED(hr)) {
            if (is_ours(r[i].r)) hr = remove_rule(rules, r[i].r);
            else if (r[i].on && r[i].action == (open ? NET_FW_ACTION_BLOCK : NET_FW_ACTION_ALLOW))
                hr = INetFwRule_put_Enabled(r[i].r, VARIANT_FALSE);
        }
        INetFwRule_Release(r[i].r);
    }
    if (SUCCEEDED(hr) && open) hr = add_rule(rules, exe, 0);
    if (SUCCEEDED(hr) && open) hr = add_rule(rules, exe, 1);
    return hr;
}

static HRESULT policy_open(INetFwPolicy2 **p, int *co)
{
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    *p = NULL;
    *co = SUCCEEDED(hr);
    return CoCreateInstance(&FW_CLSID_POLICY, NULL, CLSCTX_INPROC_SERVER, &FW_IID_POLICY, (void **)p);
}

int fw_apply(int open)
{
    INetFwPolicy2 *p;
    INetFwRules *rules = NULL;
    wchar_t exe[MAX_PATH];
    int co, i, done = 0;
    HRESULT hr = policy_open(&p, &co);
    if (SUCCEEDED(hr)) hr = INetFwPolicy2_get_Rules(p, &rules);
    for (i = 0; i < 2 && SUCCEEDED(hr); i++)
        if (beside(GAMES[i], exe) && GetFileAttributesW(exe) != INVALID_FILE_ATTRIBUTES) { hr = apply_to(rules, exe, open); done++; }
    if (SUCCEEDED(hr) && !done) hr = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    if (rules) INetFwRules_Release(rules);
    if (p) INetFwPolicy2_Release(p);
    if (co) CoUninitialize();
    return FAILED(hr) ? (int)hr : 0;
}

static int read_for(const wchar_t *exe)
{
    INetFwPolicy2 *p;
    INetFwRules *rules = NULL;
    Rule r[64];
    long active = 0, bit, udp = 0, tcp = 0;
    int co, n = 0, i, st = FW_UNKNOWN, blocked = 0;
    if (SUCCEEDED(policy_open(&p, &co)) && SUCCEEDED(INetFwPolicy2_get_CurrentProfileTypes(p, &active)) &&
        SUCCEEDED(INetFwPolicy2_get_Rules(p, &rules))) {
        for (bit = 1; bit <= 4; bit <<= 1) {                 /* a network whose firewall is off needs no rule */
            VARIANT_BOOL on = VARIANT_TRUE;
            if ((active & bit) && SUCCEEDED(INetFwPolicy2_get_FirewallEnabled(p, (NET_FW_PROFILE_TYPE2)bit, &on)) && !on) active &= ~bit;
        }
        if (!active) st = FW_OFF;
        else if (SUCCEEDED(rules_for(rules, exe, r, 64, &n))) {
            for (i = 0; i < n; i++) {
                if (r[i].on && (r[i].profiles & active)) {
                    int u = r[i].proto == NET_FW_IP_PROTOCOL_UDP || r[i].proto == NET_FW_IP_PROTOCOL_ANY;
                    int t = r[i].proto == NET_FW_IP_PROTOCOL_TCP || r[i].proto == NET_FW_IP_PROTOCOL_ANY;
                    if (r[i].action == NET_FW_ACTION_BLOCK) blocked |= u || t;
                    else { if (u) udp |= r[i].profiles; if (t) tcp |= r[i].profiles; }
                }
                INetFwRule_Release(r[i].r);
            }
            st = blocked ? FW_BLOCKED : (udp & tcp & active) == active ? FW_OPEN : FW_CLOSED;
        }
    }
    if (rules) INetFwRules_Release(rules);
    if (p) INetFwPolicy2_Release(p);
    if (co) CoUninitialize();
    return st;
}

int fw_read(void)
{
    wchar_t exe[MAX_PATH];
    int i, st = FW_UNKNOWN;
    for (i = 0; i < 2; i++)                                  /* the normal game, or a folder with the debug one only */
        if (beside(GAMES[i], exe) && GetFileAttributesW(exe) != INVALID_FILE_ATTRIBUTES) { st = read_for(exe); break; }
    return st;
}

/* ---- in the background ------------------------------------------------------------------------------------ */
static volatile LONG s_busy, s_state, s_rev;
static const char *volatile s_result = "";
enum { JOB_READ, JOB_OPEN, JOB_CLOSE };

static const char *run_elevated(int open)
{
    wchar_t cfg[MAX_PATH];
    SHELLEXECUTEINFOW x;
    DWORD code = 1;
    int co;
    if (!beside(L"config.exe", cfg) || GetFileAttributesW(cfg) == INVALID_FILE_ATTRIBUTES)
        return "config.exe is missing from the game's folder.";
    co = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
    memset(&x, 0, sizeof x);
    x.cbSize = sizeof x;
    x.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    x.hwnd = GetForegroundWindow();
    x.lpVerb = L"runas";
    x.lpFile = cfg;
    x.lpParameters = open ? L"/firewall-open" : L"/firewall-close";
    x.nShow = SW_HIDE;
    if (!ShellExecuteExW(&x)) {
        DWORD e = GetLastError();
        if (co) CoUninitialize();
        return e == ERROR_CANCELLED ? "Nothing was changed: administrator approval was not given."
                                    : "Windows could not start the change as administrator.";
    }
    if (x.hProcess) { WaitForSingleObject(x.hProcess, INFINITE); GetExitCodeProcess(x.hProcess, &code); CloseHandle(x.hProcess); }
    if (co) CoUninitialize();
    return code ? "Windows refused the change to its firewall." : "";
}

static DWORD WINAPI job(LPVOID arg)
{
    int what = (int)(INT_PTR)arg, st;
    const char *msg = what == JOB_READ ? NULL : run_elevated(what == JOB_OPEN);
    st = fw_read();
    if (msg) {
        if (!*msg) msg = what == JOB_CLOSE ? "Closed. Windows Firewall no longer lets others reach the game."
                       : st == FW_OPEN || st == FW_OFF ? "Open. Friends and your phone can reach this PC's game."
                       : "The rules are in, but Windows still blocks the game (a work or school policy?).";
        s_result = msg;
    }
    InterlockedExchange(&s_state, st);
    InterlockedExchange(&s_busy, 0);
    InterlockedIncrement(&s_rev);
    return 0;
}

static void start(int what)
{
    HANDLE t;
    if (InterlockedExchange(&s_busy, 1)) return;
    InterlockedIncrement(&s_rev);
    t = CreateThread(NULL, 0, job, (LPVOID)(INT_PTR)what, 0, NULL);
    if (t) CloseHandle(t); else InterlockedExchange(&s_busy, 0);
}

void fw_refresh(void) { start(JOB_READ); }
void fw_request(int open) { start(open ? JOB_OPEN : JOB_CLOSE); }
int  fw_busy(void) { return s_busy != 0; }
int  fw_state(void) { return (int)s_state; }
const char *fw_result(void) { return s_result; }
unsigned fw_rev(void) { return (unsigned)s_rev; }
#endif
