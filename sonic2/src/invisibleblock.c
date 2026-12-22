/*
 * invisibleblock.c - Sonic 2's object 74: the invisible solid block, its size in its subtype
 * (s2disasm Obj74; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 20EE0-20F66).
 */
#include "objops.h"

#define Obj74_Index             0x020EEEu
#define Obj74_MapUnc_20F66      0x020F66u

static void block(void)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 0x0B);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a0 + o_y_radius));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject_Always);
    if (tst16(Two_player_mode) != 0) return;
    if (out_of_range(A[0] + o_x_pos)) jump_routine(S2_DeleteObject);
}

void abi_Obj74(void)
{
    uint32_t t = indexed(Obj74_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x020EF2:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj74_MapUnc_20F66);
        mv16(a0 + o_art_tile, 0x8680);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        ori_m8(a0 + o_render_flags, 4);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        move_b(D(1), M68K.d[0]);
        and_w(D(0), 0xF0);
        add_w(D(0), 0x10);
        lsr_w(D(0), 1);
        mv8(a0 + o_width_pixels, lo_b(M68K.d[0]));
        and_w(D(1), 0x0F);
        add_w(D(1), 1);
        lsl_w(D(1), 3);
        mv8(a0 + o_y_radius, lo_b(M68K.d[1]));
        block();
        break;
    case 0x020F2E: block(); break;
    default: jump_routine(t); break;
    }
}
