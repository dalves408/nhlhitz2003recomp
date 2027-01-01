/*
 * hitz_ui.c -- see hitz_ui.h. Plain GDI, so the same code draws config.exe's window and the game's
 * Esc and F1 overlays.
 */
#define COBJMACROS
#include <stdio.h>
#include <string.h>

#include "hitz_ui.h"
#include <wincodec.h>
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

#define C_BG_TOP   RGB(12, 46, 108)        /* the main menu's blue */
#define C_BG_MID   RGB(6, 26, 66)
#define C_BG_BOT   RGB(2, 9, 24)
#define C_ARC      RGB(34, 92, 172)
#define C_ARC_LIT  RGB(92, 168, 236)
#define C_ROW_SEL  RGB(16, 42, 92)
#define C_ROW_HOV  RGB(11, 30, 66)
#define C_PLATE_T  RGB(84, 90, 102)        /* the manual's gunmetal */
#define C_PLATE_B  RGB(22, 25, 31)
#define C_DARK     RGB(8, 10, 14)

int hz_px(const HzFonts *f, int v) { return (int)(v * f->s + 0.5f); }

static int CALLBACK has_face_cb(const LOGFONTA *lf, const TEXTMETRICA *tm, DWORD type, LPARAM l)
{
    (void)lf; (void)tm; (void)type;
    *(int *)l = 1;
    return 0;
}

static const char *face(void)
{
    static const char *pick;
    if (!pick) {
        LOGFONTA lf;
        HDC dc = GetDC(NULL);
        int found = 0;
        memset(&lf, 0, sizeof lf);
        lf.lfCharSet = DEFAULT_CHARSET;
        strcpy(lf.lfFaceName, "Bahnschrift");      /* Windows 10 and later */
        EnumFontFamiliesExA(dc, &lf, has_face_cb, (LPARAM)&found, 0);
        ReleaseDC(NULL, dc);
        pick = found ? "Bahnschrift" : "Segoe UI";
    }
    return pick;
}

static HFONT mkfont(int px, int weight, int italic)
{
    return CreateFontA(-px, 0, 0, 0, weight, (DWORD)italic, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0,
                       CLEARTYPE_QUALITY, 0, face());
}

void hz_fonts_make(HzFonts *f, float scale)
{
    if (scale < 0.5f) scale = 0.5f;
    f->s = scale;
    f->title = mkfont(hz_px(f, 30), FW_BOLD, 1);   /* the menus' heavy italic titles */
    f->head = mkfont(hz_px(f, 17), FW_BOLD, 1);
    f->body = mkfont(hz_px(f, 15), FW_NORMAL, 0);
    f->fine = mkfont(hz_px(f, 12), FW_NORMAL, 0);
    f->key = mkfont(hz_px(f, 13), FW_SEMIBOLD, 0);
}

void hz_fonts_free(HzFonts *f)
{
    DeleteObject(f->title); DeleteObject(f->head); DeleteObject(f->body);
    DeleteObject(f->fine); DeleteObject(f->key);
    memset(f, 0, sizeof *f);
}

void hz_text(HDC dc, HFONT font, COLORREF color, const RECT *r, const char *s, UINT fmt)
{
    RECT t = *r;
    HGDIOBJ o = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextA(dc, s ? s : "", -1, &t, fmt | DT_NOPREFIX);
    SelectObject(dc, o);
}

int hz_text_width(HDC dc, HFONT font, const char *s)
{
    SIZE sz = { 0, 0 };
    HGDIOBJ o = SelectObject(dc, font);
    GetTextExtentPoint32A(dc, s ? s : "", s ? (int)strlen(s) : 0, &sz);
    SelectObject(dc, o);
    return sz.cx;
}

static COLORREF lerp(COLORREF a, COLORREF b, int t, int n)
{
    if (n <= 0) return a;
    return RGB(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t / n,
               GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t / n,
               GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t / n);
}

static void fill(HDC dc, int x0, int y0, int x1, int y1, COLORREF c)
{
    RECT r;
    HBRUSH b = CreateSolidBrush(c);
    SetRect(&r, x0, y0, x1, y1);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

static void line(HDC dc, int x0, int y0, int x1, int y1, COLORREF c, int width)
{
    HPEN pen = CreatePen(PS_SOLID, width, c);
    HGDIOBJ o = SelectObject(dc, pen);
    MoveToEx(dc, x0, y0, NULL);
    LineTo(dc, x1, y1);
    SelectObject(dc, o);
    DeleteObject(pen);
}

static void poly(HDC dc, const POINT *p, int n, COLORREF fillc, COLORREF edge, int width)
{
    HBRUSH br = CreateSolidBrush(fillc);
    HPEN pen = CreatePen(PS_SOLID, width, edge);
    HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pen);
    Polygon(dc, p, n);
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(br); DeleteObject(pen);
}

/* ---- pictures ---------------------------------------------------------------------------------- */
typedef struct { int id, w, h, tried; HBITMAP bm; } Art;
static Art s_art[4] = { { HZ_ART_BACK }, { HZ_ART_WORDMARK }, { HZ_ART_PUCK } };

uint32_t *hz_res_pixels(int id, int premultiplied, int *pw, int *ph)
{
    HRSRC rs = FindResourceA(NULL, MAKEINTRESOURCEA(id), (LPCSTR)RT_RCDATA);
    HGLOBAL rh = rs ? LoadResource(NULL, rs) : NULL;
    const void *data = rh ? LockResource(rh) : NULL;
    DWORD size = rs ? SizeofResource(NULL, rs) : 0;
    IWICImagingFactory *fac = NULL;
    IWICStream *st = NULL;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *fr = NULL;
    IWICFormatConverter *cv = NULL;
    uint32_t *px = NULL;
    if (!data || !size) return NULL;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);     /* fine if already initialised */
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                   &IID_IWICImagingFactory, (void **)&fac))
        && SUCCEEDED(IWICImagingFactory_CreateStream(fac, &st))
        && SUCCEEDED(IWICStream_InitializeFromMemory(st, (BYTE *)data, size))
        && SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(fac, (IStream *)st, NULL,
                                                                WICDecodeMetadataCacheOnDemand, &dec))
        && SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &fr))
        && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(fac, &cv))
        && SUCCEEDED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource *)fr,
                                                    premultiplied ? &GUID_WICPixelFormat32bppPBGRA : &GUID_WICPixelFormat32bppBGRA,
                                                    WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) {
        UINT w = 0, h = 0;
        IWICFormatConverter_GetSize(cv, &w, &h);
        if (w && h && w <= 8192 && h <= 8192) px = (uint32_t *)malloc((size_t)w * h * 4);
        if (px && FAILED(IWICFormatConverter_CopyPixels(cv, NULL, w * 4, w * h * 4, (BYTE *)px))) { free(px); px = NULL; }
        *pw = (int)w; *ph = (int)h;
    }
    if (cv) IWICFormatConverter_Release(cv);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (st) IWICStream_Release(st);
    if (fac) IWICImagingFactory_Release(fac);
    return px;
}

/* A picture as a 32-bit DIB for AlphaBlend. */
static Art *art(int id)
{
    Art *a = NULL;
    int i;
    for (i = 0; i < 3; i++) if (s_art[i].id == id) a = &s_art[i];
    if (!a) return NULL;
    if (!a->tried) {
        int w = 0, h = 0;
        uint32_t *px = hz_res_pixels(id, 1, &w, &h);
        a->tried = 1;
        if (px) {
            BITMAPINFO bi;
            void *bits = NULL;
            memset(&bi, 0, sizeof bi);
            bi.bmiHeader.biSize = sizeof bi.bmiHeader;
            bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
            bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
            a->bm = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
            if (a->bm && bits) { memcpy(bits, px, (size_t)w * h * 4); a->w = w; a->h = h; }
            free(px);
        }
    }
    return a;
}

int hz_art_size(int id, int *w, int *h)
{
    Art *a = art(id);
    if (!a || !a->bm) return 0;
    if (w) *w = a->w;
    if (h) *h = a->h;
    return 1;
}

void hz_art_draw(HDC dc, int id, const RECT *dst, int cover, int alpha)
{
    Art *a = art(id);
    HDC mdc;
    HGDIOBJ o;
    BLENDFUNCTION bf;
    int dw = dst->right - dst->left, dh = dst->bottom - dst->top, sx = 0, sy = 0, sw, sh, x = dst->left, y = dst->top;
    if (!a || !a->bm || dw <= 0 || dh <= 0) return;
    sw = a->w; sh = a->h;
    if (cover) {                                   /* crop the picture to the box's shape */
        if ((long long)a->w * dh > (long long)a->h * dw) { sw = a->h * dw / dh; sx = (a->w - sw) / 2; }
        else { sh = a->w * dh / dw; sy = a->h - sh; }          /* keep the bottom: the fire */
    } else {                                       /* fit inside, centred */
        if ((long long)a->w * dh > (long long)a->h * dw) { int nh = a->h * dw / a->w; y += (dh - nh) / 2; dh = nh; }
        else { int nw = a->w * dh / a->h; x += (dw - nw) / 2; dw = nw; }
    }
    mdc = CreateCompatibleDC(dc);
    o = SelectObject(mdc, a->bm);
    SetStretchBltMode(dc, HALFTONE);
    bf.BlendOp = AC_SRC_OVER; bf.BlendFlags = 0; bf.SourceConstantAlpha = (BYTE)(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha);
    bf.AlphaFormat = AC_SRC_ALPHA;
    AlphaBlend(dc, x, y, dw, dh, mdc, sx, sy, sw, sh, bf);
    SelectObject(mdc, o);
    DeleteDC(mdc);
}

void hz_glass(HDC dc, const RECT *r, int c, COLORREF fillc, int alpha, COLORREF edge)
{
    POINT p[7];
    HRGN rg;
    HDC mdc;
    HBITMAP bm;
    HGDIOBJ o;
    BLENDFUNCTION bf;
    RECT one = { 0, 0, 1, 1 };
    HBRUSH b;
    p[0].x = r->left + c;  p[0].y = r->top;
    p[1].x = r->right - 1; p[1].y = r->top;
    p[2].x = r->right - 1; p[2].y = r->bottom - 1 - c;
    p[3].x = r->right - 1 - c; p[3].y = r->bottom - 1;
    p[4].x = r->left;      p[4].y = r->bottom - 1;
    p[5].x = r->left;      p[5].y = r->top + c;
    p[6] = p[0];
    rg = CreatePolygonRgn(p, 6, WINDING);
    SelectClipRgn(dc, rg);
    mdc = CreateCompatibleDC(dc);                  /* one pixel of the colour, stretched over the panel */
    bm = CreateCompatibleBitmap(dc, 1, 1);
    o = SelectObject(mdc, bm);
    b = CreateSolidBrush(fillc);
    FillRect(mdc, &one, b);
    DeleteObject(b);
    bf.BlendOp = AC_SRC_OVER; bf.BlendFlags = 0; bf.SourceConstantAlpha = (BYTE)alpha; bf.AlphaFormat = 0;
    AlphaBlend(dc, r->left, r->top, r->right - r->left, r->bottom - r->top, mdc, 0, 0, 1, 1, bf);
    SelectObject(mdc, o);
    DeleteObject(bm); DeleteDC(mdc);
    SelectClipRgn(dc, NULL);
    DeleteObject(rg);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, edge);
        HGDIOBJ op = SelectObject(dc, pen);
        Polyline(dc, p, 7);
        SelectObject(dc, op); DeleteObject(pen);
    }
}

void hz_background(HDC dc, const RECT *r)
{
    int h = r->bottom - r->top, w = r->right - r->left, y, mid = h * 2 / 5;
    HPEN pen;
    HGDIOBJ old;
    if (hz_art_size(HZ_ART_BACK, NULL, NULL)) {
        fill(dc, r->left, r->top, r->right, r->bottom, C_BG_BOT);
        hz_art_draw(dc, HZ_ART_BACK, r, 1, 255);
        return;
    }
    for (y = 0; y < h; y += 2)
        fill(dc, r->left, r->top + y, r->right, r->top + y + 2,
             y < mid ? lerp(C_BG_TOP, C_BG_MID, y, mid) : lerp(C_BG_MID, C_BG_BOT, y - mid, h - mid));
    /* the main menu's sweeping arcs: a wide faint one and a thin bright one */
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    pen = CreatePen(PS_SOLID, (w > 900 ? 4 : 3), C_ARC);
    old = SelectObject(dc, pen);
    Arc(dc, r->left - w / 2, r->top + h / 4, r->left + w * 3 / 2, r->top + h * 2,
        r->right, r->top + h / 2, r->left, r->top + h / 2);
    SelectObject(dc, old); DeleteObject(pen);
    pen = CreatePen(PS_SOLID, 1, C_ARC_LIT);
    old = SelectObject(dc, pen);
    Arc(dc, r->left - w / 3, r->top + h * 2 / 5, r->left + w * 5 / 4, r->top + h * 5 / 2,
        r->right, r->top + h * 3 / 5, r->left, r->top + h * 3 / 5);
    SelectObject(dc, old); DeleteObject(pen);
    /* the cover's fire, as a low glow along the bottom edge */
    for (y = 0; y < h / 10; y++)
        fill(dc, r->left, r->bottom - y - 1, r->right, r->bottom - y,
             lerp(RGB(150, 46, 10), C_BG_BOT, y, h / 10));
}

void hz_panel(HDC dc, const RECT *r, int c, COLORREF fillc, COLORREF edge)
{
    POINT p[6];
    p[0].x = r->left + c;  p[0].y = r->top;
    p[1].x = r->right - 1; p[1].y = r->top;
    p[2].x = r->right - 1; p[2].y = r->bottom - 1 - c;
    p[3].x = r->right - 1 - c; p[3].y = r->bottom - 1;
    p[4].x = r->left;      p[4].y = r->bottom - 1;
    p[5].x = r->left;      p[5].y = r->top + c;
    poly(dc, p, 6, fillc, edge, 1);
}

/* gunmetal shading inside a parallelogram with a slant of k at each end */
static void plate_shape(HDC dc, const RECT *r, int k)
{
    int y, h = r->bottom - r->top;
    POINT p[4];
    HRGN rg;
    p[0].x = r->left + k; p[0].y = r->top;
    p[1].x = r->right;    p[1].y = r->top;
    p[2].x = r->right - k; p[2].y = r->bottom;
    p[3].x = r->left;     p[3].y = r->bottom;
    rg = CreatePolygonRgn(p, 4, WINDING);
    SelectClipRgn(dc, rg);
    for (y = 0; y < h; y++)
        fill(dc, r->left, r->top + y, r->right, r->top + y + 1, lerp(C_PLATE_T, C_PLATE_B, y, h));
    SelectClipRgn(dc, NULL);
    DeleteObject(rg);
    {   /* chrome rim: light on the top edge, dark under it */
        POINT q[5];
        HPEN pen = CreatePen(PS_SOLID, 2, HZ_CHROME);
        HGDIOBJ o = SelectObject(dc, pen);
        memcpy(q, p, sizeof p); q[4] = p[0];
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        Polyline(dc, q, 5);
        SelectObject(dc, o); DeleteObject(pen);
    }
}

void hz_plate(HDC dc, const HzFonts *f, const RECT *r, const char *title)
{
    RECT t = *r;
    int k = (r->bottom - r->top) / 2;
    plate_shape(dc, r, k);
    line(dc, r->left + k, r->bottom + hz_px(f, 3), r->right, r->bottom + hz_px(f, 3), HZ_ORANGE, hz_px(f, 2));
    line(dc, r->left + k + hz_px(f, 2), r->bottom + hz_px(f, 6), r->right - hz_px(f, 40), r->bottom + hz_px(f, 6),
         HZ_RED, 1);
    t.left += k; t.right -= k;
    hz_text(dc, f->title, HZ_WHITE, &t, title, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void hz_header(HDC dc, const HzFonts *f, const RECT *band, const char *title,
               const char *const *tabs, int ntabs, int active, RECT *tab_rects)
{
    RECT pr = *band;
    int x = band->left, i, k = (band->bottom - band->top) / 2, pad = hz_px(f, 40), all = 0;
    if (title && title[0]) {
        pr.right = pr.left + hz_text_width(dc, f->title, title) + k * 2 + hz_px(f, 40);
        hz_plate(dc, f, &pr, title);
        x = pr.right + hz_px(f, 14);
    }
    for (i = 0; i < ntabs; i++) all += hz_text_width(dc, f->head, tabs[i]) + hz_px(f, 4);
    if (ntabs && all + pad * ntabs > band->right - x) pad = (band->right - x - all) / ntabs;      /* many tabs: narrower */
    if (pad < hz_px(f, 16)) pad = hz_px(f, 16);
    for (i = 0; i < ntabs; i++) {
        int w = hz_text_width(dc, f->head, tabs[i]) + pad, kk = hz_px(f, 8);
        RECT tr;
        POINT p[4];
        SetRect(&tr, x, band->top + hz_px(f, 8), x + w, band->bottom - hz_px(f, 4));
        p[0].x = tr.left + kk; p[0].y = tr.top; p[1].x = tr.right; p[1].y = tr.top;
        p[2].x = tr.right - kk; p[2].y = tr.bottom; p[3].x = tr.left; p[3].y = tr.bottom;
        if (i == active)
            poly(dc, p, 4, C_ROW_SEL, HZ_YELLOW, 1);
        else
            poly(dc, p, 4, HZ_PANEL, HZ_STEEL, 1);
        hz_text(dc, f->head, i == active ? HZ_YELLOW : HZ_TEXT, &tr, tabs[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (tab_rects) tab_rects[i] = tr;
        x += w + hz_px(f, 4);
    }
}

void hz_section(HDC dc, const HzFonts *f, const RECT *row, const char *text)
{
    RECT r = *row;
    int w;
    r.left += hz_px(f, 4);
    hz_text(dc, f->head, HZ_WHITE, &r, text, DT_LEFT | DT_BOTTOM | DT_SINGLELINE);
    w = hz_text_width(dc, f->head, text);
    line(dc, r.left + w + hz_px(f, 10), r.bottom - hz_px(f, 7), row->right, r.bottom - hz_px(f, 7), HZ_STEEL, 1);
}

static void tri(HDC dc, int cx, int cy, int s, int dir, COLORREF c)
{
    POINT p[3];
    p[0].x = cx + dir * s; p[0].y = cy;
    p[1].x = cx - dir * s; p[1].y = cy - s;
    p[2].x = cx - dir * s; p[2].y = cy + s;
    poly(dc, p, 3, c, c, 1);
}

/* the selected row: a lighter band, the fire bar at its left and yellow brackets at its ends */
static void row_back(HDC dc, const HzFonts *f, const RECT *row, int selected, int hover)
{
    if (!selected && !hover) return;
    hz_panel(dc, row, hz_px(f, 6), selected ? C_ROW_SEL : C_ROW_HOV, selected ? HZ_STEEL : C_ROW_HOV);
    if (selected) {
        int b = hz_px(f, 4);
        fill(dc, row->left + 1, row->top + hz_px(f, 6), row->left + 1 + b, row->bottom - 1, HZ_ORANGE);
    }
}

void hz_option_row(HDC dc, const HzFonts *f, const RECT *row, const char *label, const char *value,
                   int selected, int hover, int disabled, RECT *left, RECT *right)
{
    RECT lr = *row, box, l, rr, v;
    int bw = (row->right - row->left) * 46 / 100, a;
    int lit = (selected || hover) && !disabled;
    row_back(dc, f, row, selected, hover);
    lr.left += hz_px(f, 16);
    lr.right = row->right - bw - hz_px(f, 8);
    hz_text(dc, f->body, disabled ? HZ_DIM : selected ? HZ_YELLOW : HZ_TEXT, &lr, label,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetRect(&box, row->right - bw, row->top + hz_px(f, 3), row->right - hz_px(f, 6), row->bottom - hz_px(f, 3));
    hz_panel(dc, &box, hz_px(f, 5), C_DARK, lit ? HZ_CHROME : HZ_STEEL);
    a = box.bottom - box.top;
    SetRect(&l, box.left, box.top, box.left + a, box.bottom);
    SetRect(&rr, box.right - a, box.top, box.right, box.bottom);
    tri(dc, (l.left + l.right) / 2, (l.top + l.bottom) / 2, hz_px(f, 4), -1, disabled ? HZ_DIM : lit ? HZ_YELLOW : HZ_DIM);
    tri(dc, (rr.left + rr.right) / 2, (rr.top + rr.bottom) / 2, hz_px(f, 4), 1, disabled ? HZ_DIM : lit ? HZ_YELLOW : HZ_DIM);
    SetRect(&v, l.right, box.top, rr.left, box.bottom);
    hz_text(dc, f->key, disabled ? HZ_DIM : HZ_WHITE, &v, value, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (left) *left = l;
    if (right) *right = rr;
}

void hz_check_row(HDC dc, const HzFonts *f, const RECT *row, const char *label, int on,
                  int selected, int hover, int disabled)
{
    RECT lr = *row, box;
    int bw = hz_px(f, 64);
    row_back(dc, f, row, selected, hover);
    lr.left += hz_px(f, 16);
    lr.right = row->right - bw - hz_px(f, 14);
    hz_text(dc, f->body, disabled ? HZ_DIM : selected ? HZ_YELLOW : HZ_TEXT, &lr, label,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetRect(&box, row->right - bw - hz_px(f, 6), row->top + hz_px(f, 3), row->right - hz_px(f, 6), row->bottom - hz_px(f, 3));
    if (on && !disabled) {
        int y, h = box.bottom - box.top;
        for (y = 0; y < h; y++)            /* the fire, top to bottom */
            fill(dc, box.left, box.top + y, box.right, box.top + y + 1, lerp(RGB(255, 168, 30), HZ_RED, y, h));
        hz_text(dc, f->key, HZ_WHITE, &box, "ON", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {                               /* off, or greyed out (then it still shows its setting) */
        hz_panel(dc, &box, hz_px(f, 5), C_DARK, HZ_STEEL);
        hz_text(dc, f->key, HZ_DIM, &box, on ? "ON" : "OFF", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

void hz_button(HDC dc, const HzFonts *f, const RECT *r, const char *text, int selected, int hover)
{
    int k = hz_px(f, 10);
    if (selected || hover) {
        POINT p[4];
        int y, h = r->bottom - r->top;
        HRGN rg;
        p[0].x = r->left + k; p[0].y = r->top; p[1].x = r->right; p[1].y = r->top;
        p[2].x = r->right - k; p[2].y = r->bottom; p[3].x = r->left; p[3].y = r->bottom;
        rg = CreatePolygonRgn(p, 4, WINDING);
        SelectClipRgn(dc, rg);
        for (y = 0; y < h; y++)
            fill(dc, r->left, r->top + y, r->right, r->top + y + 1,
                 selected ? lerp(RGB(255, 160, 24), HZ_RED, y, h) : lerp(RGB(110, 118, 132), C_PLATE_B, y, h));
        SelectClipRgn(dc, NULL);
        DeleteObject(rg);
        {
            POINT q[5];
            HPEN pen = CreatePen(PS_SOLID, 1, selected ? HZ_YELLOW : HZ_CHROME);
            HGDIOBJ o = SelectObject(dc, pen);
            memcpy(q, p, sizeof p); q[4] = p[0];
            Polyline(dc, q, 5);
            SelectObject(dc, o); DeleteObject(pen);
        }
    } else {
        plate_shape(dc, r, k);
    }
    hz_text(dc, f->head, HZ_WHITE, r, text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void hz_key_slot(HDC dc, const HzFonts *f, const RECT *r, const char *name, int selected, int listening, int hover)
{
    COLORREF fillc = listening ? RGB(70, 30, 4) : selected ? C_ROW_SEL : hover ? C_ROW_HOV : C_DARK;
    COLORREF edge = listening ? HZ_ORANGE : selected ? HZ_YELLOW : hover ? HZ_CHROME : HZ_STEEL;
    hz_panel(dc, r, hz_px(f, 5), fillc, edge);
    if (listening) { hz_text(dc, f->fine, HZ_ORANGE, r, "Press a key", DT_CENTER | DT_VCENTER | DT_SINGLELINE); return; }
    if (!name || !name[0]) { hz_text(dc, f->fine, HZ_DIM, r, "-", DT_CENTER | DT_VCENTER | DT_SINGLELINE); return; }
    hz_text(dc, f->key, selected ? HZ_YELLOW : HZ_WHITE, r, name, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

int hz_pad_hint(HDC dc, const HzFonts *f, int x, int y, int h, char button, const char *label)
{
    COLORREF c;
    char t[2] = { button, 0 };
    RECT g, lr;
    HBRUSH br;
    HPEN pen;
    HGDIOBJ ob, op;
    int w;
    switch (button) {
    case 'A': c = RGB(64, 186, 52); break;
    case 'B': c = RGB(222, 38, 34); break;
    case 'X': c = RGB(36, 108, 228); break;
    case 'Y': c = RGB(244, 196, 0); break;
    case 'W': c = RGB(232, 232, 232); t[0] = 'W'; break;
    default:  c = RGB(20, 20, 20); t[0] = 'K'; break;
    }
    SetRect(&g, x, y, x + h, y + h);
    br = CreateSolidBrush(c);
    pen = CreatePen(PS_SOLID, 1, HZ_CHROME);
    ob = SelectObject(dc, br); op = SelectObject(dc, pen);
    Ellipse(dc, g.left, g.top, g.right, g.bottom);
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(br); DeleteObject(pen);
    hz_text(dc, f->key, button == 'Y' || button == 'W' ? RGB(20, 20, 20) : HZ_WHITE, &g, t,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    w = hz_text_width(dc, f->head, label);
    SetRect(&lr, x + h + hz_px(f, 6), y, x + h + hz_px(f, 6) + w + 2, y + h);
    hz_text(dc, f->head, HZ_WHITE, &lr, label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    return h + hz_px(f, 6) + w;
}
