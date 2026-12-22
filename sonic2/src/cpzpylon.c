/*
 * cpzpylon.c - Sonic 2's object 7C: the big pylon in Chemical Plant's foreground (s2disasm
 * Obj7C; REV01), passing by faster than the level.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 20FD2-2103C).
 */
#include "objops.h"

#define Obj7C_Index             0x020FE0u
#define Obj7C_MapUnc_2103C      0x02103Cu
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)

enum { o_y_pixel = 0x0A };

void abi_Obj7C(void)
{
    uint32_t t = indexed(Obj7C_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x020FE4:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj7C_MapUnc_2103C);
        mv16(a0 + o_art_tile, 0xC373);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 7);
        /* fall through */
    case 0x021006:
        move_w(D(1), m68k_rd16(Camera_X_pos));
        and_w(D(1), 0x3FF);
        cmp_w(M68K.d[1], 0x2E0);
        if (!f_cs()) return;
        asr_w(D(1), 1);
        move_w(D(0), M68K.d[1]);
        asr_w(D(1), 1);
        add_w(D(0), M68K.d[1]);
        neg_w(D(0));
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        move_w(D(1), m68k_rd16(Camera_Y_pos));
        asr_w(D(1), 1);
        and_w(D(1), 0x3F);
        neg_w(D(1));
        add_w(D(1), 0x100);
        mv16(a0 + o_y_pixel, lo_w(M68K.d[1]));
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
