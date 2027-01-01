/* config.exe -- the player's settings program, installed next to the game.
 *
 * Drawn in the look of NHL Hitz 20-03's own menus and manual (ui/hitz_ui.c, shared with the game's
 * Esc and F1 overlays). Five pages:
 * Video: the same options as the game's F1 menu, so they can be set before the game runs. They are
 * saved in <install folder>\data\settings.ini, [display], and read when the game starts.
 * Extras: skipped intros, picture extras and cheats, as on the F1 menu's EXTRAS tab; settings.ini, [extras].
 * Controls: a keyboard remapper. Each Xbox control has a key and an alternate key, saved in
 * <install folder>\data\keymap.ini (see overrides/nhl_keymap.h).
 * Textures: switches for the hi-res texture pack (greyed out when the pack is not installed), saved in
 * settings.ini, [textures]: enabled and one key per kind of texture (rink, logos, jerseys, glow, other).
 * Online: opens (or closes again) Windows Firewall for the game; done at once, not saved (src/firewall.c). That needs
 * administrator rights, so this program starts itself once more with /firewall-open or /firewall-close.
 *
 * Mouse: click a tab, an arrow or a value, a switch, a key box or a button. Keyboard: Ctrl+Tab (or
 * Page Up/Down) changes page, arrows choose and change, Enter changes a key or a switch, Delete clears
 * a key, Ctrl+S saves, Esc closes. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include "../overrides/nhl_data_dir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../overrides/nhl_keymap.h"
#include "../ui/hitz_ui.h"
#include "../src/borders.h"
#include "../src/firewall.h"
#include "../src/extras.h"

/* ---- keyboard actions (shared with the game through nhl_keymap.h) ---------------------------- */
static const char *const IDS[NHL_KEYMAP_COUNT] = {
#define X(id, label, k0, k1) #id,
    NHL_KEYMAP(X)
#undef X
};
static const char *const LABELS[NHL_KEYMAP_COUNT] = {
#define X(id, label, k0, k1) label,
    NHL_KEYMAP(X)
#undef X
};
static const int DEFAULTS[NHL_KEYMAP_COUNT][2] = {
#define X(id, label, k0, k1) { k0, k1 },
    NHL_KEYMAP(X)
#undef X
};

/* ---- video options (the same as the game's F1 menu) ------------------------------------------- */
typedef struct {
    const char *label;       /* the line's name */
    const char *key;         /* settings.ini [display] key */
    int count;               /* number of choices */
    const char *const *text; /* their names */
    const int *value;        /* the number stored for each choice */
    int def;                 /* the choice shown when the key is missing, and by Reset */
} VideoOpt;

static const char *const T_RES[] = { "1x  640x480 (Native)", "2x  1280x960", "3x  1920x1440", "4x  2560x1920", "5x  3200x2400" };
static const int V_RES[] = { 1, 2, 3, 4, 5 };
static const char *const T_OFFON[] = { "Off", "On" };
static const int V_OFFON[] = { 0, 1 };
/* src/extras.c nhl_pic_order, nhl_pic_name; src/prompts.c NAMES */
static const char *const T_PICTURE[] = { "4:3 (original)", "3:2", "16:10", "16:9", "21:9", "Whole screen", "Stretched 4:3" };
static const int V_PICTURE[] = { 0, 6, 3, 1, 4, 5, 2 };
static const char *T_BORDER[BORDER_MAX + 1];            /* the borders folder's pictures: video_borders */
static int V_BORDER[BORDER_MAX + 1];
static const char *const T_PROMPTS[] = { "Auto", "Keyboard", "Xbox (original)", "Xbox 360", "Xbox One / Series",
    "PlayStation 4", "PlayStation 5", "Switch Pro", "Switch Joy-Con" };
static const int V_PROMPTS[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
static const char *const T_SHARP[] = { "Off", "Low", "Medium", "High" };
static const int V_COUNT[] = { 0, 1, 2, 3, 4 };
static const char *const T_FPS[] = { "30", "60 (original)", "120", "144", "240", "Uncapped" };
static const int V_FPS[] = { 30, 60, 120, 144, 240, 0 };
static const char *const T_ANISO[] = { "Off", "2x", "4x", "8x", "16x" };
static const int V_ANISO[] = { 1, 2, 4, 8, 16 };

#define NVIDEO 10
#define V_BORDER_ROW 3
static VideoOpt VIDEO[NVIDEO] = {
    { "Render Scale",       "resolution_scale", 5, T_RES,     V_RES,    0 },
    { "Fullscreen",         "fullscreen",       2, T_OFFON,   V_OFFON,  1 },
    { "Picture",            "picture",          7, T_PICTURE, V_PICTURE, 0 },
    { "Border",             "border",           1, T_BORDER,  V_BORDER, 0 },       /* stored by name */
    { "Button icons",       "prompts",          9, T_PROMPTS, V_PROMPTS, 0 },
    { "VSync",              "vsync",            2, T_OFFON,   V_OFFON,  1 },
    { "Frame Rate",         "frame_rate",       6, T_FPS,     V_FPS,    1 },
    { "SMAA Ultra",         "smaa",             2, T_OFFON,   V_OFFON,  0 },
    { "Sharpening",         "sharpen",          4, T_SHARP,   V_COUNT,  0 },
    { "Anisotropic filter", "anisotropy",       5, T_ANISO,   V_ANISO,  0 },
};

enum { PAGE_VIDEO, PAGE_EXTRAS, PAGE_CONTROLS, PAGE_TEXTURES, PAGE_ONLINE, PAGE_COUNT };
static const char *const TABS[PAGE_COUNT] = { "VIDEO", "EXTRAS", "CONTROLS", "TEXTURES", "ONLINE" };
enum { B_RESET, B_SAVE, B_CLOSE, B_COUNT };
static const char *const B_TXT[B_COUNT] = { "RESET DEFAULTS", "SAVE", "CLOSE" };

/* ---- hi-res texture pack ------------------------------------------------------------------------ */
#define NTEXCAT 5
static const char *const TEX_KEY[NTEXCAT] = { "rink", "logos", "jerseys", "glow", "other" };
static const char *const TEX_LABEL[NTEXCAT] = {
    "Rink: ice, lines, boards, glass and the logo at center ice",
    "Logos: team and league logos and other small art",
    "Jerseys: jerseys, numbers and names",
    "Glow: lights, spotlights and other soft glows",
    "Other: player faces, arena details and the rest" };
static int s_tex_on = 0, s_tex_cat[NTEXCAT] = { 1, 1, 1, 1, 1 };
static int s_tex_installed;

static int s_key[NHL_KEYMAP_COUNT][2];
static int s_vsel[NVIDEO];                    /* chosen index of each video option */
static int s_ex[EX_COUNT];                    /* the EXTRAS page */
static int s_dirty;

static void key_name(int vk, char *out, size_t n)
{
    LONG sc;
    if (!vk) { snprintf(out, n, "-"); return; }
    switch (vk) {
    case VK_SHIFT:   snprintf(out, n, "Shift"); return;
    case VK_CONTROL: snprintf(out, n, "Ctrl"); return;
    case VK_BACK:    snprintf(out, n, "Backspace"); return;
    case VK_RETURN:  snprintf(out, n, "Enter"); return;
    case VK_SPACE:   snprintf(out, n, "Space"); return;
    }
    sc = (LONG)MapVirtualKeyA((UINT)vk, MAPVK_VK_TO_VSC) << 16;
    switch (vk) {                                    /* the extended keys */
    case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_PRIOR: case VK_NEXT:
    case VK_END: case VK_HOME: case VK_INSERT: case VK_DELETE: case VK_DIVIDE: case VK_NUMLOCK:
        sc |= 1L << 24;
    }
    if (!GetKeyNameTextA(sc, out, (int)n) || !out[0])
        snprintf(out, n, "Key %d", vk);
}

/* Is there a picture in this folder or below it (three levels)? */
static int has_pictures(const char *dir, int depth)
{
    WIN32_FIND_DATAA fd;
    char pat[MAX_PATH + 8];
    HANDLE h;
    int found = 0;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        size_t n = strlen(fd.cFileName);
        if (fd.cFileName[0] == '.') continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            char sub[MAX_PATH];
            snprintf(sub, sizeof sub, "%s\\%s", dir, fd.cFileName);
            if (depth < 3 && has_pictures(sub, depth + 1)) found = 1;
        } else if (n > 20 && (!_stricmp(fd.cFileName + n - 4, ".dds") || !_stricmp(fd.cFileName + n - 4, ".png") || !_stricmp(fd.cFileName + n - 4, ".bmp")))
            found = 1;
    } while (!found && FindNextFileA(h, &fd));
    FindClose(h);
    return found;
}

/* The pack the installer put next to this program, or pictures in the player's own folder */
static int pack_installed(void)
{
    char d[MAX_PATH], *sl;
    if (GetModuleFileNameA(NULL, d, sizeof d - 16) && (sl = strrchr(d, '\\'))) {
        strcpy(sl, "\\texture_pack");
        if (has_pictures(d, 0)) return 1;
    }
    if (nhl_data_path(d, sizeof d - 40, "texture_pack")) {
        if (has_pictures(d, 0)) return 1;
    }
    return 0;
}

static void ini_path(const char *name, char *out, size_t n)
{
    if (!nhl_data_path(out, n, name))           /* nhl_data_dir makes the folder */
        snprintf(out, n, "%s", name);
}

/* ---- load and save --------------------------------------------------------------------------- */
static void load_keys(void)
{
    char path[MAX_PATH], key[48];
    int i;
    ini_path("keymap.ini", path, sizeof path);
    for (i = 0; i < NHL_KEYMAP_COUNT; i++) {
        int k0, k1;
        snprintf(key, sizeof key, "%s", IDS[i]);
        k0 = (int)GetPrivateProfileIntA("keys", key, -1, path);
        snprintf(key, sizeof key, "%s_alt", IDS[i]);
        k1 = (int)GetPrivateProfileIntA("keys", key, -1, path);
        s_key[i][0] = (k0 >= 0 && k0 < 256) ? k0 : DEFAULTS[i][0];
        s_key[i][1] = (k1 >= 0 && k1 < 256) ? k1 : DEFAULTS[i][1];
    }
}

static void video_borders(const char *ini)
{
    char dir[MAX_PATH], *sl;
    int i;
    GetModuleFileNameA(NULL, dir, sizeof dir);
    if ((sl = strrchr(dir, '\\')) != NULL) *sl = 0;
    strncat(dir, "\\borders", sizeof dir - strlen(dir) - 1);
    nhl_border_init(dir, NULL, ini);
    VIDEO[V_BORDER_ROW].count = nhl_border_count();
    VIDEO[V_BORDER_ROW].def = nhl_border_count() > 1;
    for (i = 0; i < nhl_border_count(); i++) { T_BORDER[i] = nhl_border_name(i); V_BORDER[i] = i; }
}

static void load_video(void)
{
    char path[MAX_PATH];
    int i, j;
    ini_path("settings.ini", path, sizeof path);
    video_borders(path);
    for (i = 0; i < NVIDEO; i++) {
        int v = (int)GetPrivateProfileIntA("display", VIDEO[i].key, -1000, path);
        int pick = VIDEO[i].def;
        if (i == V_BORDER_ROW) v = nhl_border;
        if (v == -1000 && !strcmp(VIDEO[i].key, "smaa"))   /* an older file with MSAA on: SMAA on */
            v = (int)GetPrivateProfileIntA("display", "msaa", 1, path) > 1;
        if (v == -1000 && !strcmp(VIDEO[i].key, "picture"))   /* an older file: Stretch image */
            v = GetPrivateProfileIntA("display", "stretch", 0, path) ? 2 : 0;
        if (v != -1000) {                              /* the choice with the nearest stored number */
            int best = 1 << 30;
            for (j = 0; j < VIDEO[i].count; j++) {
                int d = abs(VIDEO[i].value[j] - v);
                if (d < best) { best = d; pick = j; }
            }
        }
        s_vsel[i] = pick;
    }
    for (i = 0; i < EX_COUNT; i++) {
        int v = (int)GetPrivateProfileIntA("extras", nhl_ex_option[i].key, 0, path);
        s_ex[i] = v < 0 || v >= nhl_ex_option[i].count ? 0 : v;
    }
}

static void load_textures(void)
{
    char path[MAX_PATH];
    int i;
    ini_path("settings.ini", path, sizeof path);
    s_tex_on = GetPrivateProfileIntA("textures", "enabled", 0, path) != 0;
    for (i = 0; i < NTEXCAT; i++) s_tex_cat[i] = GetPrivateProfileIntA("textures", TEX_KEY[i], 1, path) != 0;
    s_tex_installed = pack_installed();
}

static int save_textures(void)
{
    char path[MAX_PATH];
    int i, ok;
    ini_path("settings.ini", path, sizeof path);
    ok = WritePrivateProfileStringA("textures", "enabled", s_tex_on ? "1" : "0", path);
    for (i = 0; i < NTEXCAT; i++)
        ok &= WritePrivateProfileStringA("textures", TEX_KEY[i], s_tex_cat[i] ? "1" : "0", path);
    return ok;
}

static int save_keys(void)
{
    char path[MAX_PATH], key[48], val[16];
    int i, ok = 1;
    ini_path("keymap.ini", path, sizeof path);
    for (i = 0; i < NHL_KEYMAP_COUNT; i++) {
        snprintf(key, sizeof key, "%s", IDS[i]);
        snprintf(val, sizeof val, "%d", s_key[i][0]);
        ok &= WritePrivateProfileStringA("keys", key, val, path);
        snprintf(key, sizeof key, "%s_alt", IDS[i]);
        snprintf(val, sizeof val, "%d", s_key[i][1]);
        ok &= WritePrivateProfileStringA("keys", key, val, path);
    }
    return ok;
}

static int save_video(void)
{
    char path[MAX_PATH], val[16];
    int i, ok = 1;
    ini_path("settings.ini", path, sizeof path);
    for (i = 0; i < NVIDEO; i++) {
        if (i == V_BORDER_ROW) { ok &= WritePrivateProfileStringA("display", "border", nhl_border_name(s_vsel[i]), path); continue; }
        snprintf(val, sizeof val, "%d", VIDEO[i].value[s_vsel[i]]);
        ok &= WritePrivateProfileStringA("display", VIDEO[i].key, val, path);
    }
    for (i = 0; i < EX_COUNT; i++) {
        snprintf(val, sizeof val, "%d", s_ex[i]);
        ok &= WritePrivateProfileStringA("extras", nhl_ex_option[i].key, val, path);
    }
    return ok;
}

/* ---- state of the window ------------------------------------------------------------------------ */
#define BASE_W 760
#define BASE_H 640
#define KEY_ROWS ((NHL_KEYMAP_COUNT + 1) / 2)       /* two columns on the Controls page */

static HWND s_main;
static HzFonts s_f;
static float s_scale = 1.0f;
static int s_page = PAGE_VIDEO;
static int s_sel = 0, s_col = 0;                    /* the selected row (and key column on Controls) */
static int s_in_buttons, s_btn = B_SAVE;            /* keyboard focus on the button row */
static int s_listen;                                /* the selected key box waits for a key */
static int s_hover_tab = -1, s_hover_btn = -1, s_hover_row = -1, s_hover_col = -1;
static char s_status[320];
static RECT s_tab_r[PAGE_COUNT], s_btn_r[B_COUNT];

/* hit boxes of the page's rows: a row, and for Video its "<" and ">" */
typedef struct { int row, col; RECT r; } Hit;     /* col: -1 "<", -2 ">", 0/1 key box, 2 whole row */
static Hit s_hits[96];
static int s_nhits;

static int px(int v) { return (int)(v * s_scale + 0.5f); }

static int tex_usable(void) { return s_tex_installed && s_vsel[0] != 0; }   /* the 4x pictures need Render Scale 2x+ */

static int page_rows(void)
{
    if (s_page == PAGE_VIDEO) return NVIDEO;
    if (s_page == PAGE_EXTRAS) return EX_COUNT;
    if (s_page == PAGE_CONTROLS) return NHL_KEYMAP_COUNT;
    return s_page == PAGE_ONLINE ? 1 : 1 + NTEXCAT;
}

static int row_disabled(int row)
{
    if (s_page == PAGE_ONLINE) return fw_busy() || fw_state() == FW_OFF;
    if (s_page != PAGE_TEXTURES) return 0;
    if (row == 0) return !tex_usable();
    return !tex_usable() || !s_tex_on;
}

static void set_status(const char *s) { snprintf(s_status, sizeof s_status, "%s", s); }

static void page_status(void)
{
    if (s_page == PAGE_VIDEO)
        set_status("These are also in the game's F1 menu. Changes apply the next time the game starts.");
    else if (s_page == PAGE_EXTRAS)
        set_status("These are also in the game's F1 menu, where they change at once.");
    else if (s_page == PAGE_CONTROLS)
        set_status("Click a key box (or choose it and press Enter), then press the new key. Delete clears it.");
    else if (s_page == PAGE_ONLINE)
        set_status("Needed only to host an online game or to chat from a phone.");
    else
        set_status(s_tex_installed ? "The hi-res pack is installed. Changes apply the next time the game starts."
                                   : "The hi-res texture pack is not installed. Run its Setup, then reopen Settings.");
}

static void changed(void) { s_dirty = 1; set_status("Changed. Click SAVE to keep it."); }

static void show_page(int page)
{
    s_page = (page + PAGE_COUNT) % PAGE_COUNT;
    s_sel = 0; s_col = 0; s_listen = 0; s_in_buttons = 0;
    if (s_page == PAGE_ONLINE) fw_refresh();
    page_status();
}

/* ---- drawing ------------------------------------------------------------------------------------ */
static void add_hit(int row, int col, const RECT *r)
{
    if (s_nhits < (int)(sizeof s_hits / sizeof s_hits[0])) {
        s_hits[s_nhits].row = row; s_hits[s_nhits].col = col; s_hits[s_nhits].r = *r; s_nhits++;
    }
}

static void draw_note(HDC dc, int x0, int y0, int x1, int y1, const char *s, COLORREF c)
{
    RECT r;
    SetRect(&r, x0, y0, x1, y1);
    hz_text(dc, s_f.fine, c, &r, s, DT_LEFT | DT_WORDBREAK);
}

static void draw_extras(HDC dc, const RECT *a)
{
    int i, rh = px(28), y = a->top;
    for (i = 0; i < EX_COUNT; i++) {
        RECT row, l, r;
        if (i == EX_HEADS) { draw_note(dc, a->left + px(8), y + px(3), a->right, y + px(22), "CHEATS: never used in an online game", HZ_YELLOW); y += px(22); }
        SetRect(&row, a->left, y, a->right, y + rh - px(3));
        hz_option_row(dc, &s_f, &row, nhl_ex_option[i].label, nhl_ex_option[i].text[s_ex[i]],
                      !s_in_buttons && s_sel == i, s_hover_row == i, 0, &l, &r);
        add_hit(i, -1, &l); add_hit(i, -2, &r); add_hit(i, 2, &row);
        y += rh;
    }
    draw_note(dc, a->left + px(8), y + px(2), a->right - px(8), a->bottom, nhl_ex_option[s_sel < EX_COUNT ? s_sel : 0].help, HZ_DIM);
}

static void draw_video(HDC dc, const RECT *a)
{
    int i, rh = px(33), y = a->top;
    for (i = 0; i < NVIDEO; i++) {
        RECT row, l, r;
        SetRect(&row, a->left, y, a->right, y + rh - px(4));
        hz_option_row(dc, &s_f, &row, VIDEO[i].label, VIDEO[i].text[s_vsel[i]],
                      !s_in_buttons && s_sel == i, s_hover_row == i, 0, &l, &r);
        add_hit(i, -1, &l); add_hit(i, -2, &r); add_hit(i, 2, &row);
        y += rh;
    }
    draw_note(dc, a->left + px(8), y + px(8), a->right - px(8), a->bottom,
              "Render Scale: 1x is the Xbox's own size. A Picture wider than 4:3 shows more of the rink; a Border fills what it leaves of the screen "
              "(make your own: borders\\README.txt). Button icons: Auto follows the controller or keyboard you use. "
              "A higher Frame Rate keeps the game's speed. SMAA Ultra smooths jagged edges; Sharpening makes the picture crisper.", HZ_DIM);
}

static void draw_controls(HDC dc, const RECT *a)
{
    int col, gap = px(26), cw = (a->right - a->left - gap) / 2, rh = px(31);
    for (col = 0; col < 2; col++) {
        int x0 = a->left + col * (cw + gap), x1 = x0 + cw, i, y = a->top + px(4);
        int labw = cw * 46 / 100, sw = (cw - labw - px(8)) / 2;
        RECT hr;
        SetRect(&hr, x0, y, x1, y + px(22));
        hz_text(dc, s_f.fine, HZ_DIM, &hr, "ACTION", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        hr.left = x0 + labw; hr.right = hr.left + sw;
        hz_text(dc, s_f.fine, HZ_DIM, &hr, "KEY", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        hr.left = hr.right + px(8); hr.right = hr.left + sw;
        hz_text(dc, s_f.fine, HZ_DIM, &hr, "ALTERNATE", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        y += px(26);
        for (i = col * KEY_ROWS; i < NHL_KEYMAP_COUNT && i < (col + 1) * KEY_ROWS; i++) {
            RECT row, lr;
            int s, sel = !s_in_buttons && s_sel == i;
            char name[64];
            SetRect(&row, x0, y, x1, y + rh - px(4));
            if (sel || s_hover_row == i)
                hz_panel(dc, &row, px(5), sel ? RGB(16, 42, 92) : RGB(11, 30, 66), sel ? HZ_STEEL : RGB(11, 30, 66));
            lr = row; lr.left += px(10); lr.right = x0 + labw;
            hz_text(dc, s_f.body, sel ? HZ_YELLOW : HZ_TEXT, &lr, LABELS[i], DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            for (s = 0; s < 2; s++) {
                RECT sr;
                int sx = x0 + labw + s * (sw + px(8));
                SetRect(&sr, sx, row.top + px(2), sx + sw, row.bottom - px(2));
                key_name(s_key[i][s], name, sizeof name);
                hz_key_slot(dc, &s_f, &sr, s_key[i][s] ? name : NULL, sel && s_col == s, sel && s_col == s && s_listen,
                            s_hover_row == i && s_hover_col == s);
                add_hit(i, s, &sr);
            }
            y += rh;
        }
    }
}

static void draw_textures(HDC dc, const RECT *a)
{
    int i, rh = px(40), y = a->top + px(6);
    RECT row;
    draw_note(dc, a->left + px(8), y, a->right - px(8), y + px(36),
              s_tex_installed ? "The hi-res texture pack is installed. Switch it on or off here, and choose which kinds of texture use it."
                              : "The hi-res texture pack is not installed. Run the texture pack Setup (or tick it in the game's Setup), then reopen Settings.",
              HZ_TEXT);
    y += px(42);
    SetRect(&row, a->left, y, a->right, y + rh - px(6));
    hz_check_row(dc, &s_f, &row, "Use the hi-res textures", s_tex_on, !s_in_buttons && s_sel == 0, s_hover_row == 0,
                 row_disabled(0));
    add_hit(0, 2, &row);
    y += rh + px(8);
    for (i = 0; i < NTEXCAT; i++) {
        SetRect(&row, a->left + px(24), y, a->right, y + rh - px(8));
        hz_check_row(dc, &s_f, &row, TEX_LABEL[i], s_tex_cat[i], !s_in_buttons && s_sel == 1 + i, s_hover_row == 1 + i,
                     row_disabled(1 + i));
        add_hit(1 + i, 2, &row);
        y += rh - px(2);
    }
    if (s_tex_installed && s_vsel[0] == 0)
        draw_note(dc, a->left + px(8), y + px(6), a->right - px(8), y + px(40),
                  "Hi-res textures are off while Render Scale is 1x (native). Set Render Scale to 2x or higher on the VIDEO page.",
                  HZ_ORANGE);
    draw_note(dc, a->left + px(8), a->bottom - px(40), a->right - px(8), a->bottom,
              "The game's F1 menu has one switch, Hi-res textures, for the whole pack while you play. The kinds above are "
              "chosen here and apply the next time the game starts.", HZ_DIM);
}

static void draw_online(HDC dc, const RECT *a)
{
    static const char *const T[] = { "Checking ...", "Open: others can reach the game", "Closed: Windows asks when you host",
                                     "Blocked: others cannot reach the game", "Windows Firewall is off: nothing to open" };
    static const COLORREF C[] = { HZ_DIM, RGB(76, 200, 90), HZ_TEXT, HZ_ORANGE, HZ_TEXT };
    int st = fw_state(), y = a->top + px(10);
    char note[320];
    RECT r;
    draw_note(dc, a->left + px(8), y, a->right - px(8), y + px(56),
              "To host an online game, or to chat from your phone, Windows Firewall must let others reach the game. "
              "Joining a friend's game needs nothing here.", HZ_TEXT);
    y += px(62);
    SetRect(&r, a->left + px(8), y, a->left + px(170), y + px(30));
    hz_text(dc, s_f.body, HZ_DIM, &r, "Windows Firewall", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    r.left = r.right; r.right = a->right - px(8);
    hz_text(dc, s_f.body, C[st], &r, fw_busy() && !st ? T[0] : T[st], DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += px(42);
    SetRect(&r, a->left + px(8), y, a->left + px(300), y + px(40));
    hz_button(dc, &s_f, &r, fw_busy() ? "PLEASE WAIT ..." : st == FW_OPEN ? "CLOSE FIREWALL PORTS" : "OPEN FIREWALL PORTS",
              !s_in_buttons && s_sel == 0, s_hover_row == 0);
    add_hit(0, 2, &r);
    y += px(56);
    {
        char path[MAX_PATH];
        int port;
        ini_path("settings.ini", path, sizeof path);
        port = (int)GetPrivateProfileIntA("online", "port", 27620, path);
        if (port < 1 || port > 65534) port = 27620;
        snprintf(note, sizeof note, "Windows asks for administrator approval. The ports are for the online game (UDP %d) and, for phones "
                 "on your own network, the chat (TCP %d). Only this game's program is let in, and changing the port later needs "
                 "nothing more.", port, port + 1);
    }
    draw_note(dc, a->left + px(8), y, a->right - px(8), y + px(64), note, HZ_DIM);
    draw_note(dc, a->left + px(8), y + px(72), a->right - px(8), a->bottom,
              "Friends outside your home also need your router to forward the UDP port to this PC, or a VPN such as Tailscale "
              "that you all use. Another firewall or antivirus program has its own settings. If you move the game's folder, "
              "open the ports again.", HZ_DIM);
}

static int s_fw_asked;                              /* the change's answer goes to the status line */
static void toggle_firewall(void)
{
    if (fw_busy()) return;
    if (fw_state() == FW_OFF) { set_status("Windows Firewall is off, so there is nothing to open."); return; }
    fw_request(fw_state() != FW_OPEN);
    s_fw_asked = 1;
    set_status("Waiting for administrator approval ...");
}

static void draw(HDC dc, int w, int h)
{
    RECT all, band, panel, area, st;
    int i, bw[B_COUNT] = { 190, 120, 120 }, x;
    SetRect(&all, 0, 0, w, h);
    hz_background(dc, &all);
    {   /* the puck and the HITZ 20-03 wordmark, then the page plate and the tabs */
        RECT pk, wm, pl;
        int ww = 0, wh = 1;
        SetRect(&pk, px(14), px(10), px(14 + 86), px(96));
        hz_art_draw(dc, HZ_ART_PUCK, &pk, 0, 255);
        hz_art_size(HZ_ART_WORDMARK, &ww, &wh);
        SetRect(&wm, pk.right - px(4), px(14), pk.right - px(4) + px(86) * ww / (wh ? wh : 1), px(100));
        if (ww) hz_art_draw(dc, HZ_ART_WORDMARK, &wm, 0, 255);
        else { wm.right = pk.right; }
        SetRect(&pl, wm.right + px(24), px(16), w - px(20), px(56));
        SetRect(&band, wm.right + px(26), px(60), w - px(20), px(100));
        {
            RECT title = pl;
            title.right = title.left + hz_text_width(dc, s_f.title, "SETTINGS") + px(70);
            hz_plate(dc, &s_f, &title, "SETTINGS");
        }
        hz_header(dc, &s_f, &band, NULL, TABS, PAGE_COUNT, s_page, s_tab_r);
    }
    for (i = 0; i < PAGE_COUNT; i++)          /* a hovered tab gets a chrome edge */
        if (i == s_hover_tab && i != s_page) {
            HBRUSH b = (HBRUSH)GetStockObject(NULL_BRUSH);
            HPEN p = CreatePen(PS_SOLID, 1, HZ_CHROME);
            HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
            Rectangle(dc, s_tab_r[i].left + px(4), s_tab_r[i].bottom - px(3), s_tab_r[i].right - px(4), s_tab_r[i].bottom - px(1));
            SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(p);
        }
    SetRect(&panel, px(20), px(116), w - px(20), h - px(108));
    hz_glass(dc, &panel, px(18), HZ_PANEL, 214, HZ_STEEL);
    area = panel;
    InflateRect(&area, -px(18), -px(14));
    s_nhits = 0;
    if (s_page == PAGE_VIDEO) draw_video(dc, &area);
    else if (s_page == PAGE_EXTRAS) draw_extras(dc, &area);
    else if (s_page == PAGE_CONTROLS) draw_controls(dc, &area);
    else if (s_page == PAGE_ONLINE) draw_online(dc, &area);
    else draw_textures(dc, &area);

    SetRect(&st, px(20), h - px(102), w - px(20), h - px(72));
    hz_glass(dc, &st, px(8), RGB(2, 6, 16), 170, RGB(2, 6, 16));
    st.left += px(12); st.right -= px(12);
    hz_text(dc, s_f.body, s_dirty ? HZ_YELLOW : HZ_WHITE, &st, s_status, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetRect(&s_btn_r[B_RESET], px(20), h - px(60), px(20 + bw[B_RESET]), h - px(22));
    x = w - px(20);
    for (i = B_CLOSE; i >= B_SAVE; i--) {
        SetRect(&s_btn_r[i], x - px(bw[i]), h - px(60), x, h - px(22));
        x -= px(bw[i]) + px(10);
    }
    for (i = 0; i < B_COUNT; i++)
        hz_button(dc, &s_f, &s_btn_r[i], B_TXT[i], s_in_buttons && s_btn == i, s_hover_btn == i);
}

/* ---- actions ------------------------------------------------------------------------------------ */
static void step_video(int row, int dir)              /* the VIDEO and the EXTRAS page */
{
    const VideoOpt *o = &VIDEO[row];
    if (s_page == PAGE_EXTRAS) {
        int n = nhl_ex_option[row].count;
        s_ex[row] = (s_ex[row] + dir + n) % n;
        changed();
        return;
    }
    s_vsel[row] = (s_vsel[row] + dir + o->count) % o->count;
    changed();
}

static void toggle_tex(int row)
{
    if (row_disabled(row)) {
        set_status(!s_tex_installed ? "Install the hi-res texture pack first." :
                   s_vsel[0] == 0 ? "Set Render Scale to 2x or higher on the VIDEO page first." :
                   "Switch on \"Use the hi-res textures\" first.");
        return;
    }
    if (row == 0) s_tex_on = !s_tex_on;
    else s_tex_cat[row - 1] = !s_tex_cat[row - 1];
    changed();
}

static void assign(int vk)
{
    char m[200], n[64];
    int i, s, moved = 0;
    if (vk == VK_ESCAPE) { s_listen = 0; set_status("Cancelled."); return; }
    if (vk == VK_F11 || vk == VK_F1 || vk == VK_F8 || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN) {
        key_name(vk, n, sizeof n);
        snprintf(m, sizeof m, "%s is used by the game itself (menus, textures, fullscreen, Alt+Enter, Esc) and can't be assigned. Press another key.",
                 vk == VK_F11 ? "F11" : vk == VK_F1 ? "F1" : vk == VK_F8 ? "F8" : n);
        set_status(m);
        return;
    }
    for (i = 0; i < NHL_KEYMAP_COUNT; i++)           /* a key drives one action: take it from the old one */
        for (s = 0; s < 2; s++)
            if (s_key[i][s] == vk && !(i == s_sel && s == s_col)) {
                s_key[i][s] = 0;
                key_name(vk, n, sizeof n);
                snprintf(m, sizeof m, "%s was moved here from \"%s\".", n, LABELS[i]);
                set_status(m);
                moved = 1;
            }
    s_key[s_sel][s_col] = vk;
    if (!moved) {
        key_name(vk, n, sizeof n);
        snprintf(m, sizeof m, "\"%s\" is now %s.", LABELS[s_sel], n);
        set_status(m);
    }
    s_listen = 0;
    s_dirty = 1;
}

static void listen_now(void)
{
    char m[160];
    s_listen = 1;
    snprintf(m, sizeof m, "Press the new %s for \"%s\"  (Esc cancels).", s_col ? "alternate key" : "key", LABELS[s_sel]);
    set_status(m);
}

static void do_reset(void)
{
    int i;
    if (s_page == PAGE_ONLINE) { set_status("Nothing to reset on this page."); return; }
    if (s_page == PAGE_VIDEO) {
        for (i = 0; i < NVIDEO; i++) s_vsel[i] = VIDEO[i].def;
        set_status("Default video settings restored. Click SAVE to keep them.");
    } else if (s_page == PAGE_EXTRAS) {
        memset(s_ex, 0, sizeof s_ex);
        set_status("The game's own way restored. Click SAVE to keep it.");
    } else if (s_page == PAGE_TEXTURES) {
        s_tex_on = 0;
        for (i = 0; i < NTEXCAT; i++) s_tex_cat[i] = 1;
        set_status("Default texture settings restored. Click SAVE to keep them.");
    } else {
        for (i = 0; i < NHL_KEYMAP_COUNT; i++) { s_key[i][0] = DEFAULTS[i][0]; s_key[i][1] = DEFAULTS[i][1]; }
        s_listen = 0;
        set_status("Default keys restored. Click SAVE to keep them.");
    }
    s_dirty = 1;
}

static int do_save(void)
{
    if (!save_video() || !save_keys() || !save_textures()) {
        MessageBoxA(s_main, "The settings could not be saved.", "NHL Hitz 20-03", MB_ICONERROR);
        return 0;
    }
    s_dirty = 0;
    set_status("Saved. The new settings apply the next time the game starts.");
    return 1;
}

static void press_button(int b)
{
    if (b == B_RESET) do_reset();
    else if (b == B_SAVE) do_save();
    else PostMessageA(s_main, WM_CLOSE, 0, 0);
}

/* Enter, Space or a click on the selected row */
static void activate(void)
{
    if (s_page == PAGE_VIDEO || s_page == PAGE_EXTRAS) step_video(s_sel, +1);
    else if (s_page == PAGE_CONTROLS) listen_now();
    else if (s_page == PAGE_ONLINE) toggle_firewall();
    else toggle_tex(s_sel);
}

static void move_sel(int dy, int dx)
{
    int n = page_rows();
    if (s_in_buttons) {
        if (dx) s_btn = (s_btn + dx + B_COUNT) % B_COUNT;
        else if (dy < 0) s_in_buttons = 0;
        return;
    }
    if (dx) {
        if (s_page == PAGE_VIDEO || s_page == PAGE_EXTRAS) { step_video(s_sel, dx); return; }
        if (s_page == PAGE_CONTROLS) {
            int c = s_col + dx;
            if (c < 0) { if (s_sel >= KEY_ROWS) { s_sel -= KEY_ROWS; c = 1; } else c = 0; }
            else if (c > 1) { if (s_sel + KEY_ROWS < n) { s_sel += KEY_ROWS; c = 0; } else c = 1; }
            s_col = c;
            return;
        }
        if (s_page == PAGE_TEXTURES) toggle_tex(s_sel);
        return;
    }
    if (dy > 0 && s_sel == n - 1) { s_in_buttons = 1; return; }
    s_sel = (s_sel + dy + n) % n;
}

static int hit_test(int x, int y, int *row, int *col)
{
    POINT p = { x, y };
    int i;
    for (i = 0; i < s_nhits; i++)
        if (PtInRect(&s_hits[i].r, p)) { *row = s_hits[i].row; *col = s_hits[i].col; return 1; }
    return 0;
}

static void refresh(void) { InvalidateRect(s_main, NULL, FALSE); }

static void apply_dpi(UINT dpi)
{
    s_scale = dpi ? dpi / 96.0f : 1.0f;
    if (s_f.title) hz_fonts_free(&s_f);
    hz_fonts_make(&s_f, s_scale);
}

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_CREATE:
        s_main = h;
        SetTimer(h, 1, 200, NULL);         /* the firewall page's background work */
        page_status();
        return 0;
    case WM_TIMER: {
        static unsigned rev;
        if (fw_rev() != rev) {
            rev = fw_rev();
            if (!fw_busy() && s_fw_asked) { s_fw_asked = 0; set_status(fw_result()); }
            refresh();
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT cr;
        HDC dc = BeginPaint(h, &ps), mdc;
        HBITMAP bm;
        HGDIOBJ ob;
        GetClientRect(h, &cr);
        mdc = CreateCompatibleDC(dc);
        bm = CreateCompatibleBitmap(dc, cr.right, cr.bottom);
        ob = SelectObject(mdc, bm);
        draw(mdc, cr.right, cr.bottom);
        BitBlt(dc, 0, 0, cr.right, cr.bottom, mdc, 0, 0, SRCCOPY);
        SelectObject(mdc, ob);
        DeleteObject(bm); DeleteDC(mdc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        int i, row = -1, col = -1, tab = -1, btn = -1;
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
        TrackMouseEvent(&t);
        for (i = 0; i < PAGE_COUNT; i++) if (PtInRect(&s_tab_r[i], p)) tab = i;
        for (i = 0; i < B_COUNT; i++) if (PtInRect(&s_btn_r[i], p)) btn = i;
        if (!hit_test(p.x, p.y, &row, &col)) row = col = -1;
        if (s_page == PAGE_CONTROLS && col == 2) col = -1;
        if (row != s_hover_row || col != s_hover_col || tab != s_hover_tab || btn != s_hover_btn) {
            s_hover_row = row; s_hover_col = col; s_hover_tab = tab; s_hover_btn = btn;
            refresh();
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        s_hover_row = s_hover_col = s_hover_tab = s_hover_btn = -1;
        refresh();
        return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        int i, row, col;
        SetFocus(h);
        if (s_listen) { s_listen = 0; set_status("Cancelled."); }
        for (i = 0; i < PAGE_COUNT; i++)
            if (PtInRect(&s_tab_r[i], p)) { show_page(i); refresh(); return 0; }
        for (i = 0; i < B_COUNT; i++)
            if (PtInRect(&s_btn_r[i], p)) { s_in_buttons = 1; s_btn = i; refresh(); press_button(i); return 0; }
        if (hit_test(p.x, p.y, &row, &col)) {
            s_in_buttons = 0;
            s_sel = row;
            if (s_page == PAGE_VIDEO || s_page == PAGE_EXTRAS) step_video(row, col == -1 ? -1 : +1);
            else if (s_page == PAGE_CONTROLS) { if (col == 0 || col == 1) { s_col = col; listen_now(); } }
            else if (s_page == PAGE_ONLINE) toggle_firewall();
            else toggle_tex(row);
        }
        refresh();
        return 0;
    }
    case WM_RBUTTONDOWN: {                 /* right click: the previous value, or clears a key */
        int row, col;
        if (!s_listen && hit_test(GET_X_LPARAM(l), GET_Y_LPARAM(l), &row, &col)) {
            s_sel = row; s_in_buttons = 0;
            if (s_page == PAGE_VIDEO || s_page == PAGE_EXTRAS) step_video(row, -1);
            else if (s_page == PAGE_CONTROLS && (col == 0 || col == 1)) {
                s_col = col; s_key[row][col] = 0; s_dirty = 1;
                set_status("Cleared. That action has no key in that box until you assign one.");
            }
            refresh();
        }
        return 0;
    }
    case WM_MOUSEWHEEL:
        if (!s_listen && (s_page == PAGE_VIDEO || s_page == PAGE_EXTRAS) && s_hover_row >= 0) {
            s_sel = s_hover_row; s_in_buttons = 0;
            step_video(s_hover_row, GET_WHEEL_DELTA_WPARAM(w) > 0 ? +1 : -1);
            refresh();
        }
        return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: {
        int ctrl = GetKeyState(VK_CONTROL) < 0;
        if (s_listen) {
            if (!(l & (1L << 30))) assign((int)w);
            refresh();
            return 0;                       /* no beeps, no menu keys, nothing leaks through */
        }
        if (m == WM_SYSKEYDOWN && w != VK_F10) break;
        switch (w) {
        case VK_TAB:   if (ctrl) show_page(s_page + (GetKeyState(VK_SHIFT) < 0 ? -1 : 1));
                       else s_in_buttons = !s_in_buttons;
                       break;
        case VK_PRIOR: show_page(s_page - 1); break;
        case VK_NEXT:  show_page(s_page + 1); break;
        case VK_UP:    move_sel(-1, 0); break;
        case VK_DOWN:  move_sel(+1, 0); break;
        case VK_LEFT:  move_sel(0, -1); break;
        case VK_RIGHT: move_sel(0, +1); break;
        case VK_RETURN: case VK_SPACE:
            if (s_in_buttons) press_button(s_btn); else activate();
            break;
        case VK_DELETE: case VK_BACK:
            if (!s_in_buttons && s_page == PAGE_CONTROLS) {
                s_key[s_sel][s_col] = 0; s_dirty = 1;
                set_status("Cleared. That action has no key in that box until you assign one.");
            }
            break;
        case 'S':      if (ctrl) do_save(); break;
        case VK_ESCAPE: PostMessageA(h, WM_CLOSE, 0, 0); break;
        default: return 0;
        }
        refresh();
        return 0;
    }
    case WM_KEYUP: case WM_SYSKEYUP:
        if (s_listen) return 0;
        break;
    case WM_SYSCHAR:
        if (s_listen) return 0;
        break;
    case WM_DPICHANGED: {
        RECT *r = (RECT *)l;
        apply_dpi(HIWORD(w));
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        refresh();
        return 0;
    }
    case WM_CLOSE:
        if (s_dirty) {
            int r = MessageBoxA(h, "Save your changes before closing?", "NHL Hitz 20-03", MB_YESNOCANCEL | MB_ICONQUESTION);
            if (r == IDCANCEL) return 0;
            if (r == IDYES && !do_save()) return 0;
        }
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

/* Per-monitor DPI awareness where Windows has it (10 1703+), else system awareness. */
static UINT dpi_init(void)
{
    typedef BOOL (WINAPI *SetCtx)(HANDLE);
    HMODULE u = GetModuleHandleA("user32.dll");
    SetCtx set = u ? (SetCtx)(void *)GetProcAddress(u, "SetProcessDpiAwarenessContext") : NULL;
    HDC dc;
    UINT dpi;
    if (!set || !set((HANDLE)(INT_PTR)-4))        /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 */
        SetProcessDPIAware();
    dc = GetDC(NULL);
    dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    return dpi;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    WNDCLASSA wc;
    MSG msg;
    RECT r;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    (void)prev;
    /* started as administrator by Setup, the Settings window or the F1 menu: this one job, no window */
    if (cmd && !strncmp(cmd, "/firewall-open", 14)) return fw_apply(1);
    if (cmd && !strncmp(cmd, "/firewall-close", 15)) return fw_apply(0);
    /* Protect config.exe while an extractor or game update is running. */
    if (!CreateMutexA(NULL, FALSE, "Local\\NHLHitz2003Settings")) return 1;

    apply_dpi(dpi_init());
    load_keys();
    load_video();
    load_textures();
    memset(&wc, 0, sizeof wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));
    wc.lpszClassName = "NhlHitz2003Config";
    RegisterClassA(&wc);
    SetRect(&r, 0, 0, px(BASE_W), px(BASE_H));
    AdjustWindowRect(&r, style, FALSE);
    CreateWindowExA(0, wc.lpszClassName, "NHL Hitz 20-03 - Settings", style | WS_VISIBLE,
                    CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    ShowWindow(s_main, show);
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return (int)msg.wParam;
}
