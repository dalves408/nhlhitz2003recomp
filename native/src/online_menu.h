/* online_menu.h -- the F1 menu's ONLINE tab, shared by Windows (backend_d3d11.c) and Linux (gl_overlay.inc).
 *
 * The page's rows, keys and settings ([online] in settings.ini) live in online_menu.c, so both menus behave the same;
 * online_draw.inc lays the page out and each backend draws it. Netplay (netplay.c) needs every game to start from its
 * first frame together, so starting an online game restarts the game into netplay, and leaving restarts it without. */
#ifndef ONLINE_MENU_H
#define ONLINE_MENU_H

#include <stddef.h>

enum { OM_UP, OM_DOWN, OM_LEFT, OM_RIGHT, OM_ENTER, OM_PAD_A, OM_BACKSPACE, OM_CLEAR, OM_PHONE };   /* OM_PHONE: show or hide the phone chat's code */
enum { OM_STAY, OM_CLOSE };

#define OM_LINES 10
typedef struct { const char *label, *value; int shown_only, disabled; } OmRow;
typedef struct { const char *name, *sub; unsigned color; } OmSeat;          /* name NULL: an open place */
typedef struct { const char *name, *text; unsigned color; } OmLine;
typedef struct {
    int lobby;                       /* the lobby or the online game's chat, in place of the settings rows */
    OmRow rows[8];
    int nrows;
    OmSeat seats[4];
    int nseats;
    const char *status;
    OmLine lines[OM_LINES];          /* oldest first */
    int nlines;
    int phone;                       /* the phone chat's card is shown in place of the messages */
    const unsigned char *qr;         /* its code, qr_n x qr_n (1 dark); qr_n 0: none yet */
    int qr_n, phone_ok;              /* phone_ok: a phone is connected */
    const char *phone_url, *phone_note;
    const char *input;               /* the message being typed */
    const char *buttons[4];
    int nbuttons;
    int sel;                         /* -1 the tabs; 0..nrows-1 a row (lobby: 0 the message); then the buttons */
    const char *help;
} OmPage;

/* cfg_path: the full path of settings.ini (0 when there is none). restart: relaunch this program with the current
 * environment and never return (Windows: NULL, online_menu.c has its own). */
void om_init(int (*cfg_path)(char *out, size_t n), void (*restart)(void));
void om_open(void);                  /* the tab is shown: first row, fresh status */
void om_fill(OmPage *p);
int  om_action(int a);               /* an OM_* key; OM_CLOSE: close the menu */
void om_char(int ch);                /* a typed character */
void om_paste(const char *s);
int  om_editing(void);               /* the selected row takes typed characters */
int  om_tick(void);                  /* every frame the page is shown: 1 when it changed */
int  om_sel(void);
void om_set_sel(int sel);            /* -1: the tab row has the cursor */
void om_leave(void);                 /* leave the online game: restarts offline */
void om_poll(void);                  /* every frame, menu shown or not: the lobby's START GAME restarts us */
/* The chat pop-up over the game: 0 none, else the sender and the newest message, for 5 s after it came (not for
 * messages seen on the chat page). The number changes with each new message. */
#define OM_TOAST_MS 5000
int  om_toast(char *name, size_t nn, char *text, size_t tn);

#endif
