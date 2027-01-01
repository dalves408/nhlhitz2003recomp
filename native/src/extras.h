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

/* Widescreen: a 16:9 picture that shows more of the rink. The renderers squeeze everything they draw to 3/4 of its
 * width about the middle and show the result 4/3 wider, so shapes stay right and the sides fill with what a 4:3
 * picture cuts off. Flat pictures that make up a background are not squeezed and so reach the edges; two kinds of
 * background art are fitted to the wider picture by the pixel programs (nhl_wide_warp) so logos in them keep their
 * shape: 1 the menus' blue art (true shape at the left, where a logo is; the empty middle takes up the width),
 * 2 the wall of team logos and the loading screen (true shape, the plain edges continue to the sides). */
extern volatile int nhl_wide_on;    /* the setting */
extern volatile int nhl_wide_now;   /* this frame is drawn that way */
extern volatile int nhl_wide_rink;  /* a match is on, not a menu */
extern float nhl_wide_squeeze;      /* set by the executor for the batch being drawn: its width factor */
extern int nhl_wide_warp;
void nhl_wide_frame(void);          /* the executor, after each flip */
#define NHL_WIDE_X 0.75f

extern float nhl_ice_clear;         /* set by the executor too: how much clearer to draw this batch (the ice over its reflections) */
#endif
