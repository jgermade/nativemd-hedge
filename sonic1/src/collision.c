/*
 * collision.c - level collision (s1disasm: _incObj/sub FindNearestTile & FindFloor &
 * FindWall.asm, sub ObjFloorDist.asm; FixBugs = 0).
 *
 * Every register these routines write reaches their callers (Sonic's movement code keeps
 * d4 and a1, objects keep d3...), so each instruction is written with the flags it sets
 * (ops.h), in the order of the listing.
 *
 * FixBugs = 0 behaviour kept:
 * - a blank chunk returns a1 = $FFFFFF00 (v_chunk0collision, always 0 in RAM);
 * - FindFloor2 / FindWall2 overwrite d4, which FindFloor / FindWall return.
 */
#include "sonic1.h"
#include "ops.h"

enum { obRender = 0x01, obX = 0x08, obY = 0x0C, obHeight = 0x16 };
#define SPRITE_LOOPING_BIT 6

#define D(n) (&M68K.d[n])

/* ---- FindNearestTile: a1 = the 16x16 block entry under (d3, d2) ------------------- */

void abi_FindNearestTile(void)
{
    move_w(D(0), lo_w(M68K.d[2]));
    lsr_w(D(0), 1);
    and_w(D(0), 0x380);
    move_w(D(1), lo_w(M68K.d[3]));
    lsr_w(D(1), 8);
    and_w(D(1), 0x7F);
    add_w(D(0), M68K.d[1]);
    moveq(D(1), -1);
    M68K.a[1] = sext_w(S1_v_lvllayout_fg & 0xFFFF);           /* lea (v_lvllayout_fg).w,a1 */
    move_b(D(1), m68k_rd8(M68K.a[1] + sext_w(lo_w(M68K.d[0])))); /* chunk number */
    uint8_t chunk = lo_b(M68K.d[1]);
    if (chunk == 0) {                                          /* .blanktile: a1 = $FFFFFF00 */
        M68K.a[1] = M68K.d[1];
        return;
    }
    if (chunk & 0x80) {                                        /* .specialtile */
        and_w(D(1), 0x7F);
        if (btst(m68k_rd8(M68K.a[0] + obRender), SPRITE_LOOPING_BIT)) {
            add_w(D(1), 1);                                    /* addq.w #1,d1 */
            cmp_w(M68K.d[1], 0x29);
            if (lo_w(M68K.d[1]) == 0x29) move_w(D(1), 0x51);  /* chunk $28 behind the loop */
        }
        sub_b(D(1), 1);
    } else {
        sub_b(D(1), 1);
        ext_w(D(1));
    }
    ror_w(D(1), 7);                                            /* chunk * $200 */
    move_w(D(0), lo_w(M68K.d[2]));
    add_w(D(0), M68K.d[0]);
    and_w(D(0), 0x1E0);                                        /* row of the block */
    add_w(D(1), M68K.d[0]);
    move_w(D(0), lo_w(M68K.d[3]));
    lsr_w(D(0), 3);
    and_w(D(0), 0x1E);                                         /* column of the block */
    add_w(D(1), M68K.d[0]);
    M68K.a[1] = M68K.d[1];                                     /* movea.l d1,a1 */
}

/* ---- ObjFloorDist / ObjFloorDist2: d1 = distance from the object to the floor ----- */

void abi_ObjFloorDist2(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(2), m68k_rd16(a0 + obY));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obHeight));
    ext_w(D(0));
    add_w(D(2), M68K.d[0]);
    M68K.a[4] = sext_w(S1_v_anglebuffer & 0xFFFF);             /* lea (v_anglebuffer).w,a4 */
    m68k_wr8(M68K.a[4], 0);                                    /* move.b #0,(a4) */
    ccr_logic(0, 8);
    M68K.a[3] = 0x10;                                          /* movea.w #$10,a3 */
    move_w(D(6), 0);
    moveq(D(5), 0xD);                                          /* top solid */
    abi_FindFloor();
    move_b(D(3), m68k_rd8(S1_v_anglebuffer));
    if (btst(M68K.d[3], 0)) move_b(D(3), 0);                   /* angle snap: flat floor */
}

void abi_ObjFloorDist(void)
{
    move_w(D(3), m68k_rd16(M68K.a[0] + obX));
    abi_ObjFloorDist2();
}
