/**
 * Xbox Input Compatibility Layer -- Windows, SDL3 only.
 *
 * Used instead of the toolkit's xinput_device.c when the player is built with
 * -DNHL_SDL3=ON. Every controller -- Xbox, PlayStation, Switch and generic
 * pads -- comes from SDL3's gamepad layer (sdl3_pad.inc), exactly as on Linux:
 * one mapping, one rumble path (SDL_RumbleGamepad), hot-plug through SDL. The
 * player does not call XInput at all.
 *
 * Pads take ports 1-4 in the order SDL reports them; a removed pad frees its
 * port. The keyboard (and mouse, when enabled) drive port 1 on top of a pad,
 * or stand in for it when none is connected.
 */

#include "xinput_xbox.h"
#include "keyboard.h"
#include "mkb_input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "sdl3_pad.inc"

static BOOL g_controller_connected[XBOX_MAX_CONTROLLERS];

/* Merge the keyboard on top of a pad on port 0 rather than only standing in
 * for a missing one (see the toolkit's xinput_device.c for the history). */
static void keyboard_merge(XBOX_INPUT_STATE *pState)
{
    XBOX_INPUT_STATE kb;
    int i;

    if (!xbox_InputKeyboardPoll(&kb))
        return;
    pState->Gamepad.wButtons |= kb.Gamepad.wButtons;
    for (i = 0; i < 8; i++)
        if (kb.Gamepad.bAnalogButtons[i] > pState->Gamepad.bAnalogButtons[i])
            pState->Gamepad.bAnalogButtons[i] = kb.Gamepad.bAnalogButtons[i];
    if (kb.Gamepad.sThumbLX) pState->Gamepad.sThumbLX = kb.Gamepad.sThumbLX;
    if (kb.Gamepad.sThumbLY) pState->Gamepad.sThumbLY = kb.Gamepad.sThumbLY;
    if (kb.Gamepad.sThumbRX) pState->Gamepad.sThumbRX = kb.Gamepad.sThumbRX;
    if (kb.Gamepad.sThumbRY) pState->Gamepad.sThumbRY = kb.Gamepad.sThumbRY;
    /* The input layer records edges, so an unchanged packet number is
     * read as the same state and the press never happens. */
    pState->dwPacketNumber = kb.dwPacketNumber;
}

static void set_sdl_hints(void)
{
    /* The game window is not an SDL window, so SDL never sees it focused: keep pad input flowing anyway. */
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
}

/* The Windows player never calls xbox_InputInit, so the first use starts
 * everything. The pad state is read from the game thread and, for the
 * overlays, from the window thread; rumble comes from the USB thread. One
 * lock covers SDL's side of all of it. */
static CRITICAL_SECTION g_lock;

/* Timing of the pad reads (debug builds, or RECOMP_PAD_LOG=1): a stutter that
 * comes from the input layer shows here. One line every 5 s. */
static LARGE_INTEGER g_qpf;
static struct { unsigned long n; double us, max; } g_pf;
static int pad_perf_on(void)
{
    static int v = -1;
    if (v < 0) {
#ifdef XRDBG
        v = 1;
#else
        v = getenv("RECOMP_PAD_LOG") != NULL;
#endif
        QueryPerformanceFrequency(&g_qpf);
    }
    return v;
}
static void pad_perf_report(void)
{
    static ULONGLONG last;
    ULONGLONG now = GetTickCount64();
    if (now - last < 5000) return;
    last = now;
    if (g_pf.n)
        fprintf(stderr, "[PAD-PERF] SDL reads %lu (avg %.0f us, max %.0f us)\n",
                g_pf.n, g_pf.us / g_pf.n, g_pf.max);
    memset(&g_pf, 0, sizeof g_pf);
}
static volatile LONG g_state;       /* 0 = not started, 1 = starting, 2 = ready */

static void ensure_init(void)
{
    if (g_state == 2)
        return;
    if (InterlockedCompareExchange(&g_state, 1, 0) == 0) {
        InitializeCriticalSection(&g_lock);
        set_sdl_hints();
        sdlpad_init();
        if (!sdlpad_any_open())
            fprintf(stderr, "[PAD] SDL started; no gamepad found yet (one plugged in later is picked up)\n");
        InterlockedExchange(&g_state, 2);
        return;
    }
    while (g_state != 2)
        Sleep(1);
}

void xbox_InputInit(void)
{
    ensure_init();
}

/* SDL reads the pads whatever is in front (see set_sdl_hints), so another program in front gets them to itself here. */
static int in_front(void)
{
    DWORD pid = 0;
    HWND w = GetForegroundWindow();
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

/* The SDL pad on `dwPort`. 1 when a pad answered. */
static int pad_read(DWORD dwPort, XBOX_INPUT_STATE *pState)
{
    int ok;
    ensure_init();
    EnterCriticalSection(&g_lock);
    if (pad_perf_on() && sdlpad_slot_used((int)dwPort)) {
        LARGE_INTEGER s0, s1;
        double us;
        QueryPerformanceCounter(&s0);
        ok = sdlpad_get(dwPort, pState);
        QueryPerformanceCounter(&s1);
        us = (double)(s1.QuadPart - s0.QuadPart) * 1e6 / (double)g_qpf.QuadPart;
        g_pf.n++; g_pf.us += us; if (us > g_pf.max) g_pf.max = us;
        pad_perf_report();
    } else {
        ok = sdlpad_get(dwPort, pState);
    }
    LeaveCriticalSection(&g_lock);
    if (ok && !in_front()) {        /* nothing held; another number, so that the input layer sees the release */
        memset(&pState->Gamepad, 0, sizeof pState->Gamepad);
        pState->dwPacketNumber ^= 0x80000000u;
    }
    return ok;
}

DWORD xbox_InputGetState(DWORD dwPort, XBOX_INPUT_STATE *pState)
{
    if (dwPort >= XBOX_MAX_CONTROLLERS || !pState)
        return ERROR_DEVICE_NOT_CONNECTED;

    ensure_init();
    if (dwPort == 0) {
        EnterCriticalSection(&g_lock);
        sdlpad_rescan(0);
        LeaveCriticalSection(&g_lock);
    }

    if (!pad_read(dwPort, pState)) {
        g_controller_connected[dwPort] = FALSE;
        if (dwPort == 0) {
            /* Keyboard and mouse stand in for an absent pad, so the game is
             * playable with no controller plugged in. */
            int kb;
            memset(pState, 0, sizeof *pState);
            kb = xbox_InputKeyboardPoll(pState);
            if (mkb_merge(dwPort, pState))
                g_controller_connected[dwPort] = TRUE;
            if (kb || mkb_enabled())
                return ERROR_SUCCESS;
        }
        return ERROR_DEVICE_NOT_CONNECTED;
    }

    g_controller_connected[dwPort] = TRUE;

    if (dwPort == 0)
        keyboard_merge(pState);

    /* Mouse+keyboard merges on top of a real pad too: the mouse owns the
     * aim stick while it is moving, WASD owns movement while held. */
    if (dwPort == 0)
        mkb_merge(dwPort, pState);

    return ERROR_SUCCESS;
}

/* The pad on `port` in XInput's button layout (the overlays were written for it), with no keyboard or
 * mouse merged in: the settings and quit overlays are driven by pad 1 only. Returns 0 when there is no pad
 * on that port. */
int hitz_PadPeek(DWORD port, WORD *buttons, BYTE *lt, BYTE *rt,
                 SHORT *lx, SHORT *ly, SHORT *rx, SHORT *ry)
{
    XBOX_INPUT_STATE st;
    WORD b;
    if (port >= XBOX_MAX_CONTROLLERS || !pad_read(port, &st))
        return 0;
    b = st.Gamepad.wButtons & 0x00FF;
    if (st.Gamepad.bAnalogButtons[XBOX_BUTTON_A]) b |= 0x1000;
    if (st.Gamepad.bAnalogButtons[XBOX_BUTTON_B]) b |= 0x2000;
    if (st.Gamepad.bAnalogButtons[XBOX_BUTTON_X]) b |= 0x4000;
    if (st.Gamepad.bAnalogButtons[XBOX_BUTTON_Y]) b |= 0x8000;
    if (st.Gamepad.bAnalogButtons[XBOX_BUTTON_BLACK]) b |= 0x0100;
    if (st.Gamepad.bAnalogButtons[XBOX_BUTTON_WHITE]) b |= 0x0200;
    *buttons = b;
    *lt = st.Gamepad.bAnalogButtons[XBOX_BUTTON_LTRIGGER];
    *rt = st.Gamepad.bAnalogButtons[XBOX_BUTTON_RTRIGGER];
    *lx = st.Gamepad.sThumbLX; *ly = st.Gamepad.sThumbLY;
    *rx = st.Gamepad.sThumbRX; *ry = st.Gamepad.sThumbRY;
    return 1;
}

DWORD xbox_InputSetState(DWORD dwPort, const XBOX_VIBRATION *pVibration)
{
    int rc;
    if (dwPort >= XBOX_MAX_CONTROLLERS || !pVibration)
        return ERROR_DEVICE_NOT_CONNECTED;
    ensure_init();
    EnterCriticalSection(&g_lock);
    rc = sdlpad_rumble(dwPort, pVibration);
    LeaveCriticalSection(&g_lock);
    return rc < 0 ? ERROR_DEVICE_NOT_CONNECTED : ERROR_SUCCESS;
}

BOOL xbox_InputIsConnected(DWORD dwPort)
{
    if (dwPort >= XBOX_MAX_CONTROLLERS) return FALSE;
    return g_controller_connected[dwPort] || sdlpad_slot_used((int)dwPort);
}

DWORD xbox_InputGetCapabilities(DWORD dwPort, DWORD dwFlags, XBOX_INPUT_CAPABILITIES *pCaps)
{
    (void)dwFlags;
    if (dwPort >= XBOX_MAX_CONTROLLERS || !pCaps)
        return ERROR_DEVICE_NOT_CONNECTED;
    ensure_init();
    if (!sdlpad_slot_used((int)dwPort))
        return ERROR_DEVICE_NOT_CONNECTED;
    memset(pCaps, 0, sizeof(XBOX_INPUT_CAPABILITIES));
    pCaps->Type = 1;       /* XINPUT_DEVTYPE_GAMEPAD */
    pCaps->SubType = 1;    /* XINPUT_DEVSUBTYPE_GAMEPAD */
    return ERROR_SUCCESS;
}
