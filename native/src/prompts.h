/* prompts.h -- the game's button icons and controller pictures follow the device in use, shared by every version.
 * The game's own pictures are recognised by their content as they are loaded, and the player's art (ui/art/prompts, drawn by
 * scripts/make_prompts.py) is put in their place. Nothing of the game's memory changes, so online games stay in step.
 * settings.ini [display] prompts=0 (Auto) or 1 + NPS_... */
#ifndef NHL_PROMPTS_H
#define NHL_PROMPTS_H
#include <stddef.h>
#include <stdint.h>

enum { NPS_KEYBOARD, NPS_XBOX, NPS_XBOX360, NPS_XBOXONE, NPS_PS4, NPS_PS5, NPS_SWITCHPRO, NPS_JOYCON, NPS_COUNT };
enum { NPB_A, NPB_B, NPB_X, NPB_Y, NPB_WHITE, NPB_BLACK, NPB_L, NPB_R, NPB_LR, NPB_START, NPB_BACK, NPB_COUNT };

/* ---- the setting: 0 Auto, else 1 + style ---- */
extern int nhl_prompts;
int  nhl_prompts_count(void);
const char *nhl_prompts_name(int i);
void nhl_prompts_set(int i);

/* ---- from the input side (any thread) ---- */
void nhl_prompts_pad(int port, int style);      /* what is plugged into a port; -1: nothing */
void nhl_prompts_used(int port, int style);     /* a button or key was just pressed on it */
int  nhl_keymap_key(int row);                   /* keyboard.c: the key (Windows virtual-key code) of a row of NHL_KEYMAP */

/* ---- for the back ends (their own thread) ---- */
/* Reads one of the pictures ("buttons.png") as 0xAARRGGBB pixels from malloc; NULL: not there. */
typedef uint32_t *(*NhlPromptsLoad)(const char *name, int *w, int *h);
void nhl_prompts_init(NhlPromptsLoad load);
/* Once a picture: 1 when the icons changed, and textures with a match must be made again. */
int  nhl_prompts_tick(void);
int  nhl_prompts_style(int port);               /* in use for a port (-1: the device last used) */
/* Which of the game's pictures this is (its bytes as they lie in memory): 1.., or 0. */
int  nhl_prompts_match(unsigned w, unsigned h, unsigned color, const void *raw, size_t span);
/* The picture to use in its place, kept until the next call; `own`: the game's own pixels. NULL: the game's own is right. */
const uint32_t *nhl_prompts_picture(int id, const uint32_t *own, int *w, int *h);
/* An icon for the overlays, size x size pixels into out. 0: none (draw the plain one). */
int  nhl_prompts_icon(int button, int size, uint32_t *out);
#endif
