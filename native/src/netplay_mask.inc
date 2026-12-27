/* netplay_mask.inc -- guest .data left out of the online sync check (lockstep.c nhl_det_masked_hash):
 * values that differ between two PCs for reasons other than the game. Ranges [start, end) of guest
 * addresses, found by comparing runs. NHL_DET_MASK=<file> (one byte per dword) replaces it for testing. */
static const uint32_t NHL_NETPLAY_MASK[][2] = {
    { 0x4E1350u, 0x4E1354u },   /* USB driver (XPP sub_002B7ED5): interrupts taken, on the host's time */
};
