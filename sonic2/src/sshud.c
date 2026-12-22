/*
 * sshud.c - Sonic 2's object 5E: the special stage's names over the counters (s2disasm Obj5E;
 * REV01), by the players and the region (Miles or Tails); Init once, then only displayed.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 6FC0-7070).
 */
#include "objops.h"

#define SSHUD_Layouts           0x007042u
#define Obj5E_MapUnc_7070       0x007070u
#define SS_2p_Flag              W(0xFE00)
#define Player_mode             W(0xFF70)
#define Graphics_Flags          W(0xFFF8)

enum { m_children = 0x0F, m_sub2 = 0x10 };

void abi_Obj5E(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_routine));
    if (!f_eq()) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    mv32(a0 + o_mappings, Obj5E_MapUnc_7070);
    mv16(a0 + o_art_tile, 0x01FA);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 0);
    mv8(a0 + o_routine, 1);
    bset_m8(a0 + o_render_flags, 6);
    moveq(D(1), 0);
    if (tst8(SS_2p_Flag) != 0) {
        add_w(D(1), 6);
        tst8(Graphics_Flags);
        if (f_mi()) add_w(D(1), 1);
    } else {
        move_w(D(1), m68k_rd16(Player_mode));
        and_w(D(1), 3);
        tst8(Graphics_Flags);
        if (f_mi()) add_w(D(1), 3);
    }
    add_w(D(1), M68K.d[1]);
    moveq(D(2), 0);
    moveq(D(3), 0);
    A[1] = SSHUD_Layouts;
    A[2] = a0 + m_sub2;
    A[1] += sext_w(m68k_rd16(A[1] + idx(M68K.d[1])));
    move_b(D(3), m68k_rd8(A[1]));
    A[1] += 1;
    mv8(a0 + m_children, lo_b(M68K.d[3]));
    sub_w(D(3), 1);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[1]));
    A[1] += 1;
    do {
        mv16(A[2] + idx(M68K.d[2]), lo_w(M68K.d[0]));
        mv8(A[2] + 5 + idx(M68K.d[2]), m68k_rd8(A[1]));
        A[1] += 1;
        add_w(D(2), 6);
    } while (dbra(D(3)));
}
