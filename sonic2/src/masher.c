/*
 * masher.c - Sonic 2's object 5C: Masher, Emerald Hill's jumping fish (s2disasm Obj5C; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2D394-2D442).
 */
#include "objops.h"

#define Obj5C_Index             0x02D3A6u
#define Ani_obj5C               0x02D430u
#define Obj5C_MapUnc_2D442      0x02D442u

enum { o_base_y = 0x30 };

static void jump(void)
{
    animate(Ani_obj5C);
    call_routine(S2_ObjectMove);
    uint32_t a0 = A[0];
    add_m16(a0 + o_y_vel, 0x18);
    move_w(D(0), m68k_rd16(a0 + o_base_y));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (f_cs()) {
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
        mv16(a0 + o_y_vel, 0xFB00);
    }
    mv8(a0 + o_anim, 1);
    sub_w(D(0), 0xC0);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (!f_cs()) return;
    mv8(a0 + o_anim, 0);
    tst16(a0 + o_y_vel);
    if (!f_mi()) mv8(a0 + o_anim, 2);
}

void abi_Obj5C(void)
{
    uint32_t t = indexed(Obj5C_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02D3AA:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj5C_MapUnc_2D442);
        mv16(a0 + o_art_tile, 0x0414);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 4);
        mv8(a0 + o_collision_flags, 9);
        mv8(a0 + o_width_pixels, 0x10);
        mv16(a0 + o_y_vel, 0xFC00);
        mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
        jump();
        break;
    case 0x02D3E4: jump(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone);
}
