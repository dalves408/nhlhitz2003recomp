/* borders.h -- the pictures around the game's picture (F1 menu, config.exe), shared by every version.
 * A border is any .png in the "borders" folder; its name in the menu is the file's. borders/README.txt tells players how
 * to make one. settings.ini [display] border=<name>, or Off. */
#ifndef NHL_BORDERS_H
#define NHL_BORDERS_H
#include <stddef.h>
#include <stdint.h>

#define BORDER_MAX 200
/* `dir`: the folder. `more`: a second one that may be missing (NULL: none). `ini`: settings.ini. */
void nhl_border_init(const char *dir, const char *more, const char *ini);
int  nhl_border_count(void);                    /* with "Off", which is 0 */
const char *nhl_border_name(int i);
const char *nhl_border_path(int i);             /* NULL for Off */
extern int nhl_border;                          /* the one in use */
void nhl_border_set(int i);                     /* and saves it */
/* The middle of a bw x bh border, as much of it as has the window's shape: what fills a w x h window. */
void nhl_border_cover(int bw, int bh, int w, int h, float *x0, float *y0, float *x1, float *y1);

/* For a back end that shows one picture the window's size: the border (bw x bh, 0xAARRGGBB) as it fills a w x h window,
 * into out, darker towards the vw x vh picture that goes in the middle. */
void nhl_border_compose(const uint32_t *border, int bw, int bh, int w, int h, int vw, int vh, uint32_t *out);

/* A text value in an .ini; the numbers' own functions are the back ends'. */
int nhl_ini_get(const char *file, const char *sec, const char *key, char *out, size_t n);
int nhl_ini_put(const char *file, const char *sec, const char *key, const char *val);
#endif
