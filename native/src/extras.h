/* extras.h -- the EXTRAS page (F1 menu, config.exe) and widescreen, shared by the Windows and Linux players. */
#ifndef NHL_EXTRAS_H
#define NHL_EXTRAS_H
#include <stdint.h>

/* settings.ini [extras]. 0 is always the game as it was. */
enum {
    EX_SKIP_INTROS, EX_REFLECTIONS, EX_SPRAY, EX_BENCH,                          /* picture and start */
    EX_HEADS, EX_TURBO, EX_BULLDOZER, EX_FIGHTS, EX_PUCK_SIZE, EX_PUCK_EFFECT,   /* cheats: never in an online game */
    EX_PUCK_GLOW, EX_PUCK_SHADOW, EX_CROWD, EX_COUNT
};
#define EX_FIRST_CHEAT EX_SPRAY     /* from here on: changes the game itself, so it is off in an online game */

typedef struct { const char *key, *label; int count; const char *text[5], *help; } ExOption;
extern const ExOption nhl_ex_option[EX_COUNT];
extern volatile int nhl_ex[EX_COUNT];
void nhl_ex_load(int (*get)(const char *sec, const char *key, int def));
int  nhl_ex_step(int i, int dir, void (*put)(const char *sec, const char *key, int v));   /* the menu: 0 when it cannot change now */
int  nhl_ex_locked(int i);          /* a cheat, in an online game */
int  nhl_ex_on(int i);              /* the value in use now (0 for a cheat in an online game) */

/* The picture's shape: settings.ini [display] picture=. What the picture leaves free of the window is a border's
 * (borders.h). The numbers are what older settings files hold; the menus go by nhl_pic_order. */
enum { PIC_4_3, PIC_16_9, PIC_STRETCH, PIC_16_10, PIC_21_9, PIC_FILL, PIC_3_2, PIC_COUNT };
extern volatile int nhl_pic;                        /* the setting */
extern const int nhl_pic_order[PIC_COUNT];          /* as the menus list them */
extern const char *const nhl_pic_name[PIC_COUNT];   /* by PIC_ number */
int  nhl_pic_place(int pic);                        /* its place in nhl_pic_order */
void nhl_pic_set(int pic);
void nhl_pic_load(int (*get)(const char *, const char *, int), int def);     /* from settings.ini */
void nhl_pic_screen(int w, int h);                  /* the back end: the window's size, which PIC_FILL follows */
void nhl_pic_shape(int *n, int *d);                 /* the shape of the setting, n wide to d high */
void nhl_pic_fit(int w, int h, int *vw, int *vh);   /* this frame's picture in a w x h window */
int  nhl_pic_free(void);                            /* follows the window instead of giving it a shape */

/* Widescreen: a picture wider than 4:3 that shows more of the rink. The renderers squeeze everything they draw to
 * nhl_wide_k of its width (3/4 for 16:9) about the middle and show the result that much wider, so shapes stay right
 * and the sides fill with what a 4:3 picture cuts off. Flat pictures that make up a background are not squeezed and so reach the edges; two kinds of
 * background art are fitted to the wider picture by the pixel programs (nhl_wide_warp) so logos in them keep their
 * shape: 1 the menus' blue art (true shape at the left, where a logo is; the empty middle takes up the width),
 * 2 the wall of team logos and the loading screen (true shape, the plain edges continue to the sides),
 * 3 a movie (true shape; the sides go on from its edges, soft and darker), 4 one with black bars above and below: as
 * high as the screen. */
extern volatile int nhl_wide_on;    /* the setting is a shape wider than 4:3 */
extern float nhl_wide_k;            /* this frame's factor: 4:3 over the picture's shape */
extern volatile int nhl_wide_now;   /* this frame is drawn that way */
extern volatile int nhl_wide_rink;  /* a match is on, not a menu */
extern float nhl_wide_squeeze;      /* set by the executor for the batch being drawn: its width factor; + 2 or + 4: at the left or right edge */
extern int nhl_wide_warp;
void nhl_wide_frame(void);          /* the executor, after each flip */
#define NHL_WIDE_X nhl_wide_k
#define NHL_WIDE_ONLINE 0.5625f     /* online the same for everybody, whatever their picture: wide enough for 21:9 */
/* for the pixel programs: warp 1 is -k, warp 2 is -1-k, and so on (k is below 1) */
static inline float nhl_wide_warp_value(void) { return 1.0f - (float)nhl_wide_warp - nhl_wide_k; }

extern float nhl_ice_clear;         /* set by the executor too: how much clearer to draw this batch (the ice over its reflections) */
#endif
