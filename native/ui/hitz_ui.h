/*
 * hitz_ui.h -- GDI drawing in the look of NHL Hitz 20-03: the game's menus (deep blue with sweeping
 * light arcs, white heavy-italic titles, yellow for what is selected, the coloured A/B/X/Y buttons),
 * the manual (gunmetal header plates with a chrome rim and slanted ends) and the cover (fire orange
 * to red). Shared by config.exe and the game's Esc and F1 overlays, like Halo 2 Recomp's halo_ui.
 */
#ifndef NHL_HITZ_UI_H
#define NHL_HITZ_UI_H

#include <windows.h>
#include <stdint.h>

#define HZ_WHITE   RGB(246, 248, 252)
#define HZ_TEXT    RGB(206, 218, 236)
#define HZ_DIM     RGB(118, 136, 166)
#define HZ_YELLOW  RGB(255, 212, 0)        /* the menus' selected text */
#define HZ_ORANGE  RGB(255, 122, 0)        /* the cover's fire */
#define HZ_RED     RGB(214, 34, 24)
#define HZ_CHROME  RGB(198, 204, 214)
#define HZ_STEEL   RGB(56, 96, 156)        /* panel edges */
#define HZ_PANEL   RGB(7, 16, 36)

typedef struct {
    float s;                               /* scale: 1.0 at the 760x600 settings layout */
    HFONT title, head, body, fine, key;
} HzFonts;

void hz_fonts_make(HzFonts *f, float scale);
void hz_fonts_free(HzFonts *f);
int  hz_px(const HzFonts *f, int v);

void hz_text(HDC dc, HFONT font, COLORREF color, const RECT *r, const char *s, UINT fmt);
int  hz_text_width(HDC dc, HFONT font, const char *s);

/* Pictures built into the program as RCDATA (scripts/make_ui_art.py): the background with the rink and
 * the fire, the HITZ 20-03 wordmark and the puck. A program without them falls back to plain drawing. */
#define HZ_ART_BACK     201
#define HZ_ART_WORDMARK 202
#define HZ_ART_PUCK     203
/* The picture's size, or 0 when the program has none. */
uint32_t *hz_res_pixels(int id, int premultiplied, int *w, int *h);   /* an RCDATA PNG as 0xAARRGGBB from malloc, or NULL */
int  hz_art_size(int id, int *w, int *h);
/* Draw it scaled into dst (keeping its shape: cover crops, otherwise it fits inside), at alpha 0-255. */
void hz_art_draw(HDC dc, int id, const RECT *dst, int cover, int alpha);

/* The background: the art when the program has it, else the menus' blue with its sweeping arcs and a
 * little fire at the bottom. */
void hz_background(HDC dc, const RECT *r);
/* A see-through panel (alpha 0-255) with two cut corners and an edge, over whatever is drawn below. */
void hz_glass(HDC dc, const RECT *r, int cut, COLORREF fill, int alpha, COLORREF edge);
/* A dark panel with two cut corners (top left, bottom right) and a steel edge. */
void hz_panel(HDC dc, const RECT *r, int cut, COLORREF fill, COLORREF edge);
/* The manual's header plate: gunmetal, chrome rim, slanted ends, the title in white heavy italic
 * capitals, a fire line under it. */
void hz_plate(HDC dc, const HzFonts *f, const RECT *r, const char *title);
/* The title plate at the left and the tabs after it; tab_rects gets each tab's rectangle. */
void hz_header(HDC dc, const HzFonts *f, const RECT *band, const char *title,
               const char *const *tabs, int ntabs, int active, RECT *tab_rects);
/* A section name with a rule after it. */
void hz_section(HDC dc, const HzFonts *f, const RECT *row, const char *text);
/* A setting: label, then "<  value  >"; left/right get the arrows' rectangles. */
void hz_option_row(HDC dc, const HzFonts *f, const RECT *row, const char *label, const char *value,
                   int selected, int hover, int disabled, RECT *left, RECT *right);
/* A switch: label and an ON/OFF box. */
void hz_check_row(HDC dc, const HzFonts *f, const RECT *row, const char *label, int on,
                  int selected, int hover, int disabled);
void hz_button(HDC dc, const HzFonts *f, const RECT *r, const char *text, int selected, int hover);
/* A key box on the controls page: the key's name, "-" when none, "Press a key" while it listens. */
void hz_key_slot(HDC dc, const HzFonts *f, const RECT *r, const char *name, int selected, int listening, int hover);
/* An Xbox button (A, B, X, Y, W for White, K for Black) in its colour, and a label after it, as in
 * the menus' help bar. Returns the width drawn. */
int  hz_pad_hint(HDC dc, const HzFonts *f, int x, int y, int h, char button, const char *label);

#endif
