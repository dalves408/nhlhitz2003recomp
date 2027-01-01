/* What the OpenGL renderer's menu asks of the rest of the game, for gl_backend_test.c: nothing is online, no extra is
 * on, and the menu stays closed. The game has these in src/online_menu.c, src/netplay.c and src/filesystem_linux.c. */
#include "../src/extras.h"
volatile int nhl_wide_on;
void nhl_ex_load(int (*get)(const char *, const char *, int)) { (void)get; }
int nhl_ex_locked(int i) { (void)i; return 0; }
int nhl_ex_step(int i, int dir, void (*put)(const char *, const char *, int)) { (void)i; (void)dir; (void)put; return 0; }
int hitz_fd_inherited(void) { return 0; }
int netplay_conn_choice(void) { return 0; }
int netplay_conn_screen(void) { return 0; }
int netplay_lobby_state(void) { return 0; }
void (*nhl_gpu_idle)(void);
int om_action(void) { return 0; }
int om_char(void) { return 0; }
int om_editing(void) { return 0; }
int om_fill(void) { return 0; }
int om_init(void) { return 0; }
int om_leave(void) { return 0; }
int om_open(void) { return 0; }
int om_paste(void) { return 0; }
int om_poll(void) { return 0; }
int om_sel(void) { return 0; }
int om_set_sel(void) { return 0; }
int om_tick(void) { return 0; }
int om_toast(void) { return 0; }
