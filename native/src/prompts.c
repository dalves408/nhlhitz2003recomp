/* See prompts.h. */
#include "prompts.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define LOCK()   while (InterlockedExchange(&s_busy, 1)) Sleep(0)
#define UNLOCK() InterlockedExchange(&s_busy, 0)
static volatile LONG s_busy;        /* the art: on Windows the overlays are drawn on another thread than the game */
#else
#define LOCK()
#define UNLOCK()
#endif

/* The input side only ever stores whole numbers here, and a picture late does not matter: no lock. */
int nhl_prompts;
static volatile int s_pad[4] = { -1, -1, -1, -1 }, s_last = -1, s_last_port;
static NhlPromptsLoad s_load;
static int s_now = -1, s_port[4] = { -1, -1, -1, -1 };      /* what the pictures in use were made for */

static const char *const NAMES[NPS_COUNT + 1] = { "Auto", "Keyboard", "Xbox (original)", "Xbox 360", "Xbox One / Series",
    "PlayStation 4", "PlayStation 5", "Switch Pro", "Switch Joy-Con" };

int nhl_prompts_count(void) { return NPS_COUNT + 1; }
const char *nhl_prompts_name(int i) { return i >= 0 && i <= NPS_COUNT ? NAMES[i] : NAMES[0]; }
void nhl_prompts_set(int i) { nhl_prompts = i >= 0 && i <= NPS_COUNT ? i : 0; }

void nhl_prompts_pad(int port, int style)
{
    if (port < 0 || port > 3 || s_pad[port] == style)
        return;
    s_pad[port] = style;
    if (style >= 0 && s_last < 0) {           /* the first controller found, before anything is pressed */
        s_last_port = port;
        s_last = style;
    } else if (style < 0 && s_last != NPS_KEYBOARD && s_last_port == port) {
        int other = -1, i;                                  /* the one in use was pulled out */
        for (i = 0; i < 4 && other < 0; i++)
            if (s_pad[i] >= 0) { other = s_pad[i]; s_last_port = i; }
        s_last = other;
    }
}

void nhl_prompts_used(int port, int style)
{
    if (style < 0 || style >= NPS_COUNT)
        return;
    s_last_port = port & 3;
    s_last = style;
}

int nhl_prompts_style(int port)
{
    int s;
    if (nhl_prompts > 0)
        return nhl_prompts - 1;
    s = s_last;
    if (port >= 0 && port < 4 && s_pad[port] >= 0 && !(s == NPS_KEYBOARD && s_last_port == port))
        return s_pad[port];
    if (s >= 0)
        return s;
    {   /* RecompLauncher names the controller plugged in: right from the first picture */
        static int told = -2;
        if (told == -2) {
            const char *v = getenv("RECOMPLAUNCHER_PAD");
            told = !v ? -1 : !strcmp(v, "playstation") ? NPS_PS5 : !strcmp(v, "xbox") ? NPS_XBOXONE : -1;
        }
        if (told >= 0) return told;
    }
#ifdef __ANDROID__
    return NPS_XBOX;                                        /* the buttons on the screen are named like the Xbox's */
#else
    return NPS_KEYBOARD;
#endif
}

/* ---- the player's art ---- */
typedef struct { uint32_t *px; int w, h; } Sheet;
static Sheet s_buttons, s_keys, s_padsheet[2];
static int s_padstyle[2] = { -1, -1 }, s_padturn;

static const Sheet *sheet_get(Sheet *s, const char *name)
{
    if (!s->px && s->w >= 0 && s_load) {
        s->px = s_load(name, &s->w, &s->h);
        if (!s->px) {
            s->w = -1;                                      /* not asked for again */
            fprintf(stderr, "[PROMPTS] %s not found: the game's own icons stay\n", name);
        }
    }
    return s->px ? s : NULL;
}

static const Sheet *pad_sheet(int style)
{
    static const char *const file[NPS_COUNT] = { "pad_keyboard.png", NULL, "pad_xbox360.png", "pad_xboxone.png", "pad_ps4.png",
        "pad_ps5.png", "pad_switchpro.png", "pad_joycon.png" };
    int i;
    if (style < 0 || style >= NPS_COUNT || !file[style])
        return NULL;
    for (i = 0; i < 2; i++)
        if (s_padstyle[i] == style)
            break;
    if (i == 2) {                                           /* two at a time: they are 5 MB each */
        i = s_padturn ^= 1;
        free(s_padsheet[i].px);
        memset(&s_padsheet[i], 0, sizeof s_padsheet[i]);
        s_padstyle[i] = style;
    }
    return sheet_get(&s_padsheet[i], file[style]);
}

void nhl_prompts_init(NhlPromptsLoad load) { s_load = load; }

int nhl_prompts_tick(void)
{
    int now = nhl_prompts_style(-1), ch = now != s_now, i;
    s_now = now;
    for (i = 0; i < 4; i++) {
        int p = nhl_prompts_style(i);
        ch |= p != s_port[i];
        s_port[i] = p;
    }
    if (ch)
        fprintf(stderr, "[PROMPTS] %s%s\n", NAMES[now + 1], nhl_prompts ? "" : " (auto)");
    return ch;
}

/* ---- drawing ---- */
typedef struct { uint32_t *px; int w, h; } Pic;

/* src x0..x1, y0..y1 of a sheet over a part of the picture, blended; bilinear, with more samples when it shrinks. */
static void blit(Pic *d, float dx0, float dy0, float dx1, float dy1, const Sheet *s, int sx, int sy, int sw, int sh)
{
    int x, y, xa = (int)dx0, ya = (int)dy0, xb = (int)(dx1 + .999f), yb = (int)(dy1 + .999f), n;
    float kx = sw / (dx1 - dx0), ky = sh / (dy1 - dy0), k = kx > ky ? kx : ky;
    if (sx < 0 || sy < 0 || sx + sw > s->w || sy + sh > s->h || dx1 <= dx0 || dy1 <= dy0)
        return;
    n = k <= 1 ? 1 : k >= 4 ? 4 : (int)(k + .999f);
    if (xa < 0) xa = 0;
    if (ya < 0) ya = 0;
    if (xb > d->w) xb = d->w;
    if (yb > d->h) yb = d->h;
    for (y = ya; y < yb; y++)
        for (x = xa; x < xb; x++) {
            float a = 0, c[3] = { 0, 0, 0 }, all = 0;
            int i, j, q, ch;
            for (j = 0; j < n; j++)
                for (i = 0; i < n; i++) {
                    float u = (x + (i + .5f) / n - dx0) * kx - .5f, v = (y + (j + .5f) / n - dy0) * ky - .5f;
                    int u0 = (int)(u + 1) - 1, v0 = (int)(v + 1) - 1;
                    all += 1;
                    if (u < -.5f || v < -.5f || u > sw - .5f || v > sh - .5f)
                        continue;
                    for (q = 0; q < 4; q++) {
                        int px = u0 + (q & 1), py = v0 + (q >> 1);
                        float w = ((q & 1) ? u - u0 : 1 - (u - u0)) * ((q >> 1) ? v - v0 : 1 - (v - v0)), sa;
                        uint32_t p;
                        if (px < 0 || py < 0 || px >= sw || py >= sh || w <= 0)
                            continue;
                        p = s->px[(size_t)(sy + py) * s->w + sx + px];
                        sa = w * (p >> 24);
                        a += sa;
                        for (ch = 0; ch < 3; ch++) c[ch] += sa * ((p >> (8 * ch)) & 255);
                    }
                }
            if (a <= 0)
                continue;
            for (ch = 0; ch < 3; ch++) c[ch] /= a;
            a /= all * 255;
            if (a > 1) a = 1;
            {
                uint32_t *o = &d->px[(size_t)y * d->w + x], r = 0;
                float oa = (*o >> 24) / 255.f, na = a + oa * (1 - a);
                for (ch = 0; ch < 3; ch++) {
                    float v = (c[ch] * a + ((*o >> (8 * ch)) & 255) * oa * (1 - a)) / na;
                    r |= (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v + .5f) << (8 * ch);
                }
                *o = r | (uint32_t)(na * 255 + .5f) << 24;
            }
        }
}

/* The row of NHL_KEYMAP (nhl_keymap.h) behind a button; L and R together have none. */
static int key_of(int b)
{
    static const signed char row[NPB_COUNT] = { 8, 9, 10, 11, 12, 13, 14, 15, -1, 4, 5 };
    int vk = b >= 0 && b < NPB_COUNT && row[b] >= 0 ? nhl_keymap_key(row[b]) : 0;
    return vk > 0 && vk < 256 ? vk : 0;
}

static void key_cap(Pic *d, float cx, float cy, float side, int vk)
{
    const Sheet *s = sheet_get(&s_keys, "keys.png");
    if (s && vk)
        blit(d, cx - side / 2, cy - side / 2, cx + side / 2, cy + side / 2, s, vk % 16 * 128, vk / 16 * 128, 128, 128);
}

/* An icon in a box: pads' fill its height, caps its width too; `free_` also beside it. 0: no art. */
static int icon(Pic *d, int b, int style, float x0, float y0, float x1, float y1, int free_)
{
    static const signed char row[NPS_COUNT] = { -1, -1, 0, 1, 2, 3, 4, 4 };
    float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, h = y1 - y0, w = x1 - x0;
    if (style == NPS_KEYBOARD) {
        float side = free_ || w > h ? h : w * 1.06f;
        if (!sheet_get(&s_keys, "keys.png"))
            return 0;
        if (b == NPB_LR) {
            side = w / 2 < h ? w / 2 : h;
            key_cap(d, cx - side / 2, cy, side, key_of(NPB_L));
            key_cap(d, cx + side / 2, cy, side, key_of(NPB_R));
        } else
            key_cap(d, cx, cy, side, key_of(b));
        return 1;
    }
    {
        const Sheet *s = row[style] >= 0 ? sheet_get(&s_buttons, "buttons.png") : NULL;
        float half = b == NPB_LR ? w / 2 : h / 2;
        if (!s)
            return 0;
        blit(d, cx - half, y0, cx + half, y1, s, b * 128, row[style] * 128, 128, 128);
        return 1;
    }
}

int nhl_prompts_icon(int button, int size, uint32_t *out)
{
    Pic d = { out, size, size };
    int style = nhl_prompts_style(-1);
    int ok;
    memset(out, 0, (size_t)size * size * 4);
    LOCK();
    ok = icon(&d, button, style == NPS_XBOX ? NPS_XBOX360 : style, 0, 0, (float)size, (float)size, 1);
    UNLOCK();
    return ok;
}

/* ---- the game's pictures ---- */
enum { K_ICON, K_PORT, K_PAD, K_HELPFONT, K_ITALIC, K_TIP };
static const struct { uint64_t hash; uint16_t size; uint8_t color, kind, what; } ART[] = {
    { 0x1a15872c9a2dfa03ull,  32, 0x0E, K_ICON, NPB_A },     { 0xf3a545454e09699cull,  32, 0x0E, K_ICON, NPB_B },
    { 0x20f361fdc708a27dull,  32, 0x0E, K_ICON, NPB_X },     { 0xb56d5eb55ec3bb72ull,  32, 0x0E, K_ICON, NPB_Y },
    { 0xf835badc9c27b899ull,  32, 0x0E, K_ICON, NPB_WHITE }, { 0xeade0faf3cc95054ull,  32, 0x0E, K_ICON, NPB_BLACK },
    { 0x3ba7e1fbb5aed1d4ull,  32, 0x0E, K_ICON, NPB_L },     { 0x2d42d18defa942edull,  32, 0x0E, K_ICON, NPB_R },
    { 0x7210a84f37b75e27ull,  32, 0x0E, K_ICON, NPB_LR },
    { 0x2158f6dd12926817ull, 128, 0x0E, K_PORT, 0 },         { 0x81d50205ecd9389aull, 128, 0x0E, K_PORT, 1 },
    { 0x90dead29486eb7aeull, 128, 0x0E, K_PORT, 2 },         { 0x76bf86bbb6a996ccull, 128, 0x0E, K_PORT, 3 },
    { 0xffc05ac85f8be5eaull, 256, 0x0E, K_PAD, 0 },
    { 0x6fca7d247e74f323ull, 256, 0x0E, K_HELPFONT, 0 },     { 0x84fa306e33f10e52ull, 256, 0x0E, K_ITALIC, 0 },
    { 0xe59217fe09b36536ull, 512, 0x0C, K_TIP, 0 },
};
#define ART_N (int)(sizeof ART / sizeof ART[0])

int nhl_prompts_match(unsigned w, unsigned h, unsigned color, const void *raw, size_t span)
{
    uint64_t v = 1469598103934665603ull;
    size_t n = (size_t)w * h / (color == 0x0C ? 2 : 1), i;
    int k, near_ = 0;
    if (w != h || !raw || span < n || (color != 0x0E && color != 0x0C))
        return 0;
    for (k = 0; k < ART_N; k++)
        near_ |= ART[k].size == w && ART[k].color == color;
    if (!near_)
        return 0;
    for (i = 0; i + 4 <= n; i += 4) {
        uint32_t x;
        memcpy(&x, (const unsigned char *)raw + i, 4);
        v = (v ^ x) * 1099511628211ull;
    }
    for (k = 0; k < ART_N; k++)
        if (ART[k].size == w && ART[k].color == color && ART[k].hash == v)
            return k + 1;
    return 0;
}

/* The game's own pixels k times larger, the way the graphics chip would show them. */
static void enlarge(Pic *d, const uint32_t *own, int n, int k)
{
    int x, y, ch;
    for (y = 0; y < d->h; y++) {
        float v = (y + .5f) / k - .5f;
        int y0 = v < 0 ? 0 : (int)v, y1 = y0 + 1 < n ? y0 + 1 : y0;
        int fy = (int)((v < 0 ? 0 : v - y0) * 256);
        for (x = 0; x < d->w; x++) {
            float u = (x + .5f) / k - .5f;
            int x0 = u < 0 ? 0 : (int)u, x1 = x0 + 1 < n ? x0 + 1 : x0, fx = (int)((u < 0 ? 0 : u - x0) * 256);
            uint32_t a = own[y0 * n + x0], b = own[y0 * n + x1], c = own[y1 * n + x0], e = own[y1 * n + x1], r = 0;
            for (ch = 0; ch < 32; ch += 8) {
                int t = (int)((a >> ch) & 255) * (256 - fx) + (int)((b >> ch) & 255) * fx;
                int l = (int)((c >> ch) & 255) * (256 - fx) + (int)((e >> ch) & 255) * fx;
                r |= (uint32_t)((t * (256 - fy) + l * fy + 32768) >> 16) << ch;
            }
            d->px[y * d->w + x] = r;
        }
    }
}

typedef struct { uint8_t b; short x0, y0, x1, y1; } Box;

static void font_icons(Pic *d, int k, const Box *box, int n, int style)
{
    int i, x, y;
    for (i = 0; i < n; i++) {
        const Box *b = &box[i];
        for (y = (b->y0 - 1) * k; y < (b->y1 + 1) * k; y++)         /* the old one out */
            for (x = (b->x0 - 1) * k; x < (b->x1 + 1) * k; x++)
                if (x >= 0 && y >= 0 && x < d->w && y < d->h)
                    d->px[y * d->w + x] = 0;
        icon(d, b->b, style, (float)b->x0 * k, (float)b->y0 * k, (float)b->x1 * k, (float)b->y1 * k, 0);
    }
}

/* Where a key is on pad_keyboard.png's keyboard (1000 x 1000, as in make_prompts.py). */
static int key_place(int vk, float *x, float *y)
{
    static const char *const rows[4] = { "\xC0" "1234567890\xBD\xBB\x08", "\x09QWERTYUIOP\xDB\xDD\xDC", "\x14" "ASDFGHJKL\xBA\xDE\x0D",
                                         "\x10ZXCVBNM\xBC\xBE\xBF" };
    static const float off[4] = { 0, .5f, .8f, 1.2f };
    static const struct { uint8_t vk; short x; } low[] = { { 0x11, 80 }, { 0x5B, 174 }, { 0x12, 260 }, { 0x20, 500 }, { 0x25, 740 },
        { 0x28, 826 }, { 0x26, 826 }, { 0x27, 920 } };
    int r, i;
    if (vk == 0xA0 || vk == 0xA1) vk = 0x10;
    if (vk == 0xA2 || vk == 0xA3) vk = 0x11;
    if (vk == 0xA4 || vk == 0xA5) vk = 0x12;
    for (r = 0; r < 4; r++)
        for (i = 0; rows[r][i]; i++)
            if ((uint8_t)rows[r][i] == vk) {
                *x = 36 + (i + off[r]) * 64.5f + 28;
                *y = 305 + r * 66.f;
                return 1;
            }
    for (i = 0; i < 8; i++)
        if (low[i].vk == vk) { *x = low[i].x; *y = 570; return 1; }
    return 0;
}

static const uint32_t *picture(int id, const uint32_t *own, int *w, int *h)
{
    static uint32_t *buf;
    static size_t cap;
    Pic d;
    const Sheet *s;
    int style, size, k = 1;
    if (id < 1 || id > ART_N)
        return NULL;
    style = nhl_prompts_style(ART[id - 1].kind == K_PORT ? ART[id - 1].what : -1);
    if (style == NPS_XBOX)
        return NULL;
    switch (ART[id - 1].kind) {
    case K_ICON: size = 128; k = 4; break;
    case K_PORT: size = 256; break;
    case K_TIP:  size = 1024; k = 2; break;
    case K_PAD:  size = 1024; break;
    default:     size = 1024; k = 4; break;
    }
    if (cap < (size_t)size * size) {
        uint32_t *p = (uint32_t *)realloc(buf, (size_t)size * size * 4);
        if (!p) return NULL;
        buf = p; cap = (size_t)size * size;
    }
    d.px = buf; d.w = d.h = *w = *h = size;
    memset(buf, 0, (size_t)size * size * 4);

    switch (ART[id - 1].kind) {
    case K_ICON: {
        int b = ART[id - 1].what;
        if (!(b == NPB_LR ? icon(&d, b, style, 0, 3 * 4, 128, 29 * 4, 1) : icon(&d, b, style, 4 * 4, 1 * 4, 28 * 4, 31 * 4, 1)))
            return NULL;
        return buf;
    }
    case K_PORT:
    case K_PAD: {
        int port = ART[id - 1].kind == K_PORT, y;
        if (!(s = pad_sheet(style)) || s->w < 1024 || s->h < 1280)
            return NULL;
        for (y = 0; y < size; y++)
            memcpy(buf + (size_t)y * size, s->px + (size_t)(y + (port ? 1024 : 0)) * s->w + (port ? ART[id - 1].what * 256 : 0), (size_t)size * 4);
        if (!port && style == NPS_KEYBOARD) {
            int b;
            for (b = 0; b < NPB_COUNT; b++) {
                float x, y2;
                int vk = key_of(b);
                if (vk && key_place(vk, &x, &y2))
                    key_cap(&d, 22 + (x + 5) * .970f, 281 + (y2 - 237) * .970f, 74, vk);
            }
        }
        return buf;
    }
    case K_HELPFONT: {
        static const Box box[] = { { NPB_A, 6, 2, 29, 32 }, { NPB_B, 6, 37, 29, 66 }, { NPB_Y, 6, 70, 29, 100 }, { NPB_X, 6, 104, 29, 134 },
            { NPB_L, 6, 138, 27, 168 }, { NPB_R, 6, 172, 27, 202 }, { NPB_LR, 1, 208, 33, 234 }, { NPB_BLACK, 39, 2, 63, 32 },
            { NPB_WHITE, 39, 36, 63, 66 }, { NPB_START, 37, 73, 65, 97 } };
        enlarge(&d, own, 256, k);
        if (!sheet_get(style == NPS_KEYBOARD ? &s_keys : &s_buttons, style == NPS_KEYBOARD ? "keys.png" : "buttons.png")) return NULL;
        font_icons(&d, k, box, (int)(sizeof box / sizeof box[0]), style);
        return buf;
    }
    case K_ITALIC: {
        static const Box box[] = { { NPB_B, 138, 2, 158, 26 }, { NPB_A, 136, 191, 156, 215 } };
        enlarge(&d, own, 256, k);
        if (!sheet_get(style == NPS_KEYBOARD ? &s_keys : &s_buttons, style == NPS_KEYBOARD ? "keys.png" : "buttons.png")) return NULL;
        font_icons(&d, k, box, 2, style);
        return buf;
    }
    default: {                                              /* the loading screen's list of controls */
        static const struct { uint8_t b; short y0, y1; } row[6] = { { NPB_A, 99, 127 }, { NPB_X, 134, 162 }, { NPB_Y, 168, 196 },
            { NPB_B, 201, 229 }, { NPB_R, 236, 265 }, { NPB_L, 270, 299 } };
        int i, c, x, y, ch;
        enlarge(&d, own, 512, k);
        if (!sheet_get(style == NPS_KEYBOARD ? &s_keys : &s_buttons, style == NPS_KEYBOARD ? "keys.png" : "buttons.png")) return NULL;
        for (c = 0; c < 2; c++)
            for (i = 0; i < 6; i++) {
                int x0 = c ? 309 : 49, x1 = x0 + 19;
                for (y = row[i].y0 * k; y < row[i].y1 * k; y++)
                    for (x = x0 * k; x < x1 * k; x++)
                        buf[y * size + x] = 0xFF050505u;
                icon(&d, row[i].b, style, (float)(x0 - 1) * k, (float)row[i].y0 * k, (float)(x1 + 1) * k, (float)row[i].y1 * k, 0);
            }
        for (y = 278 * k; y < 310 * k; y++)
            for (x = 217 * k; x < 238 * k; x++)
                buf[y * size + x] = 0xFF000000u;
        icon(&d, NPB_WHITE, style, 216.f * k, 279.f * k, 238.f * k, 308.f * k, 0);
        for (x = 228 * k; x < 336 * k; x++)                 /* "WHITE BUTTON.": out, and the button itself there */
            for (y = 408 * k; y < 425 * k; y++) {
                uint32_t a = buf[(407 * k) * size + x], b = buf[(425 * k) * size + x], r = 0xFF000000u;
                int f = (y - 408 * k) * 256 / (17 * k);
                for (ch = 0; ch < 24; ch += 8)
                    r |= ((((a >> ch) & 255) * (256 - f) + ((b >> ch) & 255) * f) >> 8) << ch;
                buf[y * size + x] = r;
            }
        icon(&d, NPB_WHITE, style, 230.f * k, 406.f * k, 250.f * k, 426.f * k, 1);
        return buf;
    }
    }
}

const uint32_t *nhl_prompts_picture(int id, const uint32_t *own, int *w, int *h)
{
    const uint32_t *p;
    LOCK();
    p = picture(id, own, w, h);
    UNLOCK();
    return p;
}
