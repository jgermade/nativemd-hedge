/*
 * collision.c - Sonic 2's Find_Tile (s2disasm): a1 = the 16x16 block entry under (d3, d2).
 * FindFloor / FindWall and their second probes are shared with Sonic 1 (common/collide.c);
 * this is the routine they call. Every register it writes (d0, d1, d4, a1) and its flags
 * reach those callers, so each instruction is written as in the listing.
 */
#include "sonic2.h"
#include "ops.h"

#define D(n) (&M68K.d[n])
#define LEVEL_LAYOUT 0xFFFF8000u        /* lea (Level_Layout).w,a1 */
#define CHUNK_OFFSETS 0x01E5D0u         /* word_1E5D0: chunk * $80 */

void abi_FindTile(void)
{
    move_w(D(0), lo_w(M68K.d[2]));                             /* y */
    add_w(D(0), M68K.d[0]);
    and_w(D(0), 0xF00);                                        /* layout row */
    move_w(D(1), lo_w(M68K.d[3]));                             /* x */
    lsr_w(D(1), 3);
    move_w(D(4), lo_w(M68K.d[1]));
    lsr_w(D(1), 4);
    and_w(D(1), 0x7F);                                         /* layout column */
    add_w(D(0), M68K.d[1]);
    moveq(D(1), -1);
    move_w(D(1), 0);                                           /* clr.w d1: $FFFF0000 */
    M68K.a[1] = LEVEL_LAYOUT;
    move_b(D(1), m68k_rd8(LEVEL_LAYOUT + sext_w(lo_w(M68K.d[0]))));   /* chunk id */
    add_w(D(1), M68K.d[1]);
    move_w(D(1), m68k_rd16(CHUNK_OFFSETS + sext_w(lo_w(M68K.d[1]))));
    move_w(D(0), lo_w(M68K.d[2]));
    and_w(D(0), 0x70);                                         /* block row */
    add_w(D(1), M68K.d[0]);
    and_w(D(4), 0xE);                                          /* block column */
    add_w(D(1), M68K.d[4]);
    M68K.a[1] = M68K.d[1];                                     /* movea.l d1,a1 */
}
