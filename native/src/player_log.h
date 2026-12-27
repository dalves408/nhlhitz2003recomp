/* The released Windows game's log (player_log.c). Debug builds have the xrdbg kit's log instead. */
#ifndef PLAYER_LOG_H
#define PLAYER_LOG_H
/* Send stdout and stderr to <data_dir>\logs\play.log and catch crashes. */
void player_log_start(const char *data_dir);
/* The [CRASH] block's game part: the guest registers and return addresses (main.c). */
void player_crash_context(void);
#endif
