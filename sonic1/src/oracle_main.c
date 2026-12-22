/* s1-oracle: nmd-oracle with Sonic 1's Z80 programs (z80prog.c), so the oracle's full runs
 * play the DAC (drums, the "SEGA" voice) on the original 68000 code's timing. */
#include "oracle/oracle.h"
#include "sonic1.h"
int main(int argc, char **argv) { return nmd_oracle_main(argc, argv, &sonic1_game); }
