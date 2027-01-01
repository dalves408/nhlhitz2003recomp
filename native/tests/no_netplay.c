/* For the test programs that link the runtime without the game: online play and the extras are off. The game has
 * these in src/netplay.c and src/extras.c. */
int netplay_fast(void) { return 0; }
int nhl_usb_neutral_pads;
volatile int nhl_ex[32], nhl_wide_now, nhl_wide_rink;
float nhl_wide_squeeze = 1;
int nhl_wide_warp;
float nhl_wide_k = 1;
float nhl_ice_clear;
int nhl_ex_on(int i) { (void)i; return 0; }
void nhl_wide_frame(void) {}
