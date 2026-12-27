/* firewall.h -- Windows Firewall and online play (Windows only).
 *
 * Friends (UDP) and the phone chat (TCP, from this network only) reach the game only when Windows Firewall lets them in.
 * Reading the state needs no rights; changing it does, so config.exe is started as administrator ("/firewall-open",
 * "/firewall-close") and does just that for the game beside it, whatever its ports are set to. Used by Setup, by the
 * Settings program and by the F1 menu. */
#ifndef HITZ_FIREWALL_H
#define HITZ_FIREWALL_H

enum { FW_UNKNOWN, FW_OPEN, FW_CLOSED, FW_BLOCKED, FW_OFF };   /* BLOCKED: a rule refuses the game; OFF: no firewall */

int  fw_apply(int open);           /* needs administrator rights; 0 when done, else a Windows error */
int  fw_read(void);                /* the state now; takes a moment, so not from a window's thread */

/* For the menus: the work runs in the background. */
void fw_refresh(void);             /* read the state again */
void fw_request(int open);         /* ask for administrator rights and change it */
int  fw_busy(void);
int  fw_state(void);               /* the last state read */
const char *fw_result(void);       /* what the last fw_request came to, "" before one */
unsigned fw_rev(void);             /* goes up with every change of the above */

#endif
