/*
 * mczpillar.c - Sonic 2's object 2A: Mystic Cave's stomper, a wall of bricks rising slowly and
 * falling at once (s2disasm Obj2A; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 115C4-11666).
 */
#include "objops.h"

#define Obj2A_Index             0x0115D2u
#define Obj2A_MapUnc_11666      0x011666u

enum { o_up = 0x30, o_base_y = 0x32 };

static void stomper(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_routine_secondary) == 0) {
        add_m16(a0 + o_up, 1);
        cmp_m16(a0 + o_up, 0x60);
        if (f_eq()) mv8(a0 + o_routine_secondary, 2);
    } else {
        sub_m16(a0 + o_up, 8);
        if (!f_hi()) {
            mv16(a0 + o_up, 0);
            mv8(a0 + o_routine_secondary, 0);
        }
    }
    move_w(D(0), m68k_rd16(a0 + o_base_y));
    sub_w(D(0), m68k_rd16(a0 + o_up));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 0x0B);
    move_w(D(2), 0x40);
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    jump_routine(S2_MarkObjGone);
}

void abi_Obj2A(void)
{
    uint32_t t = indexed(Obj2A_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0115D6:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj2A_MapUnc_11666);
        mv16(a0 + o_art_tile, 0x4000);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 4);
        mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
        mv8(a0 + o_y_radius, 0x50);
        bset_m8(a0 + o_render_flags, 4);
        stomper();
        break;
    case 0x011610: stomper(); break;
    default: jump_routine(t); break;
    }
}
