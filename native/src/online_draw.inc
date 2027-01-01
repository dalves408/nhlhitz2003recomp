/* online_draw.inc -- the online screens' layout, the same on Windows (backend_d3d11.c) and Linux (gl_overlay.inc).
 *
 * The including file defines, for its own `Od` context, these helpers. Sizes are layout units (the F1 menu is
 * 760 x 600), colours 0xRRGGBB:
 *   od_rect   a filled box              od_edge  a box outline           od_text   one line, "..." when too long
 *   od_option a "<  value  >" row       od_button  od_plate  od_frame  od_brand  od_hints   the menus' own parts */
enum { OD_FINE, OD_BODY, OD_HEAD };
enum { OD_LEFT, OD_CENTER, OD_RIGHT };
#define OD_WHITE  0xF6F8FC
#define OD_TEXT   0xCEDAEC
#define OD_DIM    0x7688A6
#define OD_YELLOW 0xFFD400
#define OD_ORANGE 0xFF7A00
#define OD_CHROME 0xC6CCD6
#define OD_STEEL  0x38609C
#define OD_DARK   0x080A0E
#define OD_SEL    0x102A5C

/* The F1 menu's pages, and their order as tabs. */
enum { PG_SETTINGS, PG_ONLINE, PG_EXTRAS };
static const int OD_ORDER[3] = { PG_SETTINGS, PG_EXTRAS, PG_ONLINE };
static int od_next_page(int page, int dir)
{
    int i;
    for (i = 0; i < 2 && OD_ORDER[i] != page; i++) {}
    return OD_ORDER[(i + (dir < 0 ? 2 : 1)) % 3];
}

/* SETTINGS | EXTRAS | ONLINE beside the brand. focus: the cursor is on them (then the open one is lit like a button). */
static void od_tabs(Od *o, float x, int active, int focus)
{
    static const char *const T[3] = { "SETTINGS", "EXTRAS", "ONLINE" };
    int i;
    for (i = 0; i < 3; i++) if (OD_ORDER[i] == active) { active = i; break; }
    for (i = 0; i < 3; i++) {
        float x0 = x + i * 126, x1 = x0 + 120, y0 = 34, y1 = 74;
        if (i == active && focus) { od_button(o, x0, y0, x1, y1, T[i], 1); continue; }
        od_rect(o, x0, y0, x1, y1, i == active ? OD_SEL : OD_DARK);
        od_edge(o, x0, y0, x1, y1, i == active ? OD_YELLOW : OD_STEEL);
        if (i == active) od_rect(o, x0, y1 - 4, x1, y1, OD_ORANGE);
        od_text(o, OD_HEAD, T[i], x0, y0, x1, y1, OD_CENTER, i == active ? OD_YELLOW : OD_TEXT);
    }
}

/* the EXTRAS page (extras.h). sel: the option with the cursor, -1 the tabs */
static void od_extras(Od *o, int sel)
{
    const float x0 = 30, x1 = 730;
    float y = 98;
    int i;
    for (i = 0; i < EX_COUNT; i++, y += 31) {
        if (i == EX_HEADS) {
            od_text(o, OD_BODY, netplay_on() ? "CHEATS (off in an online game)" : "CHEATS (never used in an online game)", x0 + 4, y, x1, y + 22, OD_LEFT, OD_ORANGE);
            y += 23;
        }
        od_option(o, x0, y, x1, y + 28, nhl_ex_option[i].label,
                  nhl_ex_locked(i) ? "Off online" : nhl_ex_option[i].text[nhl_ex[i]], i == sel, nhl_ex_locked(i));
    }
    od_text(o, OD_BODY, sel >= 0 ? nhl_ex_option[sel].help : "Changes are saved and, except the intro movies, used at once.",
            x0, y + 1, x1, y + 24, OD_CENTER, OD_YELLOW);
    od_hints(o, x0, 554, x1, 578, "CHANGE", "CLOSE", "Arrows or D-pad: choose and change.  Tab, or LB / RB: next page.  F1 or Esc closes.");
}

/* The phone chat's card, 216 high, in place of the messages: the QR code and what to do with it. The code is dark on
 * white with its 4-module margin, as cameras want it. */
static void od_phone(Od *o, const OmPage *p, float x0, float y, float x1)
{
    float tx = x0 + 232;
    int i, j, k;
    if (p->qr_n > 0) {
        const float m = 204.0f / (p->qr_n + 8), qx = x0 + 6 + 4 * m, qy = y + 6 + 4 * m;
        od_rect(o, x0 + 6, y + 6, x0 + 210, y + 210, 0xFFFFFF);
        for (j = 0; j < p->qr_n; j++)
            for (i = 0; i < p->qr_n; i = k + 1) {            /* one box for each run of dark modules */
                for (k = i; k < p->qr_n && p->qr[j * p->qr_n + k]; k++) {}
                if (k > i) od_rect(o, qx + i * m, qy + j * m, qx + k * m, qy + (j + 1) * m, 0x000000);
            }
    }
    od_text(o, OD_HEAD, "CHAT ON YOUR PHONE", tx, y + 12, x1 - 10, y + 40, OD_LEFT, OD_YELLOW);
    od_text(o, OD_BODY, "Point the phone's camera at the code and open the link.", tx, y + 46, x1 - 10, y + 70, OD_LEFT, OD_WHITE);
    od_text(o, OD_BODY, "The phone must be on the same network as this PC.", tx, y + 70, x1 - 10, y + 94, OD_LEFT, OD_WHITE);
#ifdef _WIN32
    od_text(o, OD_BODY, "If Windows asks about its firewall, choose Allow.", tx, y + 94, x1 - 10, y + 118, OD_LEFT, OD_DIM);
#endif
    od_text(o, OD_BODY, p->phone_url, tx, y + 130, x1 - 10, y + 154, OD_LEFT, OD_TEXT);
    od_text(o, OD_BODY, p->phone_note, tx, y + 166, x1 - 10, y + 190, OD_LEFT, p->phone_ok ? 0x4CC85A : OD_ORANGE);
}

/* the ONLINE page, y 100..540 of the F1 menu */
static void od_online(Od *o, const OmPage *p)
{
    const float x0 = 30, x1 = 730;
    float y = 100;
    int i;
    if (!p->lobby) {
        for (i = 0; i < p->nrows; i++, y += 40) {
            const OmRow *r = &p->rows[i];
            if (r->shown_only) {
                od_text(o, OD_BODY, r->label, x0 + 16, y, x0 + 180, y + 34, OD_LEFT, OD_DIM);
                od_text(o, OD_BODY, r->value, x0 + 180, y, x1 - 8, y + 34, OD_RIGHT, OD_TEXT);
            } else
                od_option(o, x0, y, x1, y + 34, r->label, r->value, p->sel == i, r->disabled);
        }
        y += 12;
    } else {
        for (i = 0; i < p->nseats; i++) {                    /* the players */
            const OmSeat *s = &p->seats[i];
            float c0 = x0 + i * 177.0f, c1 = c0 + 169;
            char n[4];
            snprintf(n, sizeof n, "P%d", i + 1);
            od_rect(o, c0, y, c1, y + 52, OD_DARK);
            od_edge(o, c0, y, c1, y + 52, OD_STEEL);
            od_rect(o, c0, y, c0 + 5, y + 52, s->name ? s->color : OD_STEEL);
            od_text(o, OD_HEAD, n, c0 + 11, y, c0 + 40, y + 52, OD_LEFT, s->name ? s->color : OD_DIM);
            od_text(o, OD_BODY, s->name ? s->name : "Open", c0 + 42, y + 5, c1 - 5, y + 28, OD_LEFT, s->name ? OD_WHITE : OD_DIM);
            od_text(o, OD_FINE, s->name ? s->sub : "waiting", c0 + 42, y + 27, c1 - 5, y + 47, OD_LEFT, OD_DIM);
        }
        y += 58;
        od_text(o, OD_BODY, p->status, x0, y, x1, y + 24, OD_CENTER, OD_TEXT);
        y += 28;
        od_rect(o, x0, y, x1, y + 216, OD_DARK);             /* the chat, newest at the bottom */
        od_edge(o, x0, y, x1, y + 216, OD_STEEL);
        if (p->phone) od_phone(o, p, x0, y, x1);
        else if (!p->nlines) od_text(o, OD_BODY, "No messages yet", x0, y, x1, y + 216, OD_CENTER, OD_DIM);
        for (i = 0; i < p->nlines && !p->phone; i++) {
            const OmLine *l = &p->lines[i];
            float ly = y + 3 + (OM_LINES - p->nlines + i) * 21.0f;
            if (!l->name) { od_text(o, OD_FINE, l->text, x0 + 12, ly, x1 - 12, ly + 21, OD_CENTER, OD_DIM); continue; }
            od_text(o, OD_BODY, l->name, x0 + 12, ly, x0 + 156, ly + 21, OD_LEFT, l->color);
            od_text(o, OD_BODY, l->text, x0 + 164, ly, x1 - 12, ly + 21, OD_LEFT, OD_WHITE);
        }
        y += 222;
        od_rect(o, x0, y, x1, y + 32, p->sel == 0 ? OD_SEL : OD_DARK);
        od_edge(o, x0, y, x1, y + 32, p->sel == 0 ? OD_YELLOW : OD_STEEL);
        od_text(o, OD_BODY, "Message", x0 + 12, y, x0 + 100, y + 32, OD_LEFT, p->sel == 0 ? OD_YELLOW : OD_DIM);
        od_text(o, OD_BODY, p->input, x0 + 104, y, x1 - 10, y + 32, OD_LEFT, OD_WHITE);
        y += 40;
    }
    for (i = 0; i < p->nbuttons; i++) {
        float w = (x1 - x0 - 14.0f * (p->nbuttons - 1)) / p->nbuttons, bx = x0 + i * (w + 14);
        od_button(o, bx, y, bx + w, y + 38, p->buttons[i], p->sel == p->nrows + i);
    }
    od_text(o, OD_BODY, p->help, x0, y + 44, x1, y + 68, OD_CENTER, OD_YELLOW);
    od_hints(o, x0, 554, x1, 578, "SELECT", "CLOSE", "Tab, or LB / RB: next page.   F1 or Esc closes.");
}

/* The connection screen, 600 x 330: stage 1 the game waits for the other player, 2 the other player is
 * gone, 3 the games are still loading. */
static void od_netlost(Od *o, int stage, int sel, const char *name, int waited, int left)
{
    char a[120], b[120];
    const char *t = stage == 2 ? "PLAYER LEFT" : stage == 3 ? "GETTING READY" : "WAITING";
    od_frame(o, 600, 330);
    od_plate(o, 150, 34, 450, 78, t);
    if (stage == 2) {
        if (name[0]) snprintf(a, sizeof a, "%.32s is no longer in the game.", name);
        else snprintf(a, sizeof a, "Everyone else has left the game.");
        snprintf(b, sizeof b, "Play on without them, or go back to playing offline.");
    } else if (stage == 3) {
        snprintf(a, sizeof a, "Waiting for every player's game to load.");
        snprintf(b, sizeof b, "The match menu opens by itself. %d seconds so far.", waited);
    } else {
        snprintf(a, sizeof a, "No answer from %.32s for %d seconds.", name[0] ? name : "the other player", waited);
        snprintf(b, sizeof b, "The game goes on as soon as they are back. Waiting %d more seconds.", left);
    }
    od_text(o, OD_BODY, a, 24, 112, 576, 138, OD_CENTER, OD_WHITE);
    od_text(o, OD_BODY, b, 24, 140, 576, 166, OD_CENTER, OD_TEXT);
    od_button(o, 34, 190, 292, 234, stage == 2 ? "PLAY ON ALONE" : "KEEP WAITING", sel == 0);
    od_button(o, 308, 190, 566, 234, stage == 2 ? "LEAVE ONLINE" : stage == 3 ? "LEAVE ONLINE" : "STOP WAITING", sel == 1);
    od_hints(o, 30, 276, 570, 300, "SELECT", NULL, "Left / Right and Enter.");
}

/* The chat pop-up, OD_TOAST_W x OD_TOAST_H */
#define OD_TOAST_W 460
#define OD_TOAST_H 66
static void od_toast(Od *o, const char *name, const char *text)
{
    od_rect(o, 0, 0, OD_TOAST_W, OD_TOAST_H, 0x071024);
    od_edge(o, 0, 0, OD_TOAST_W, OD_TOAST_H, OD_CHROME);
    od_rect(o, 0, 0, 6, OD_TOAST_H, OD_ORANGE);
    od_text(o, OD_HEAD, name, 18, 6, OD_TOAST_W - 10, 30, OD_LEFT, OD_YELLOW);
    od_text(o, OD_BODY, text, 18, 31, OD_TOAST_W - 10, 58, OD_LEFT, OD_WHITE);
}
