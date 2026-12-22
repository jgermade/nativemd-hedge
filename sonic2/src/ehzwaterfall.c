/*
 * ehzwaterfall.c - Sonic 2's object 49: Emerald Hill's waterfall, its splash larger while a
 * player is within $40 pixels (s2disasm Obj49; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 20B9E-20C50).
 */
#include "objops.h"

#define Obj49_Index             0x020BACu
#define Obj49_MapUnc_20C50      0x020C50u

enum { o_base_x = 0x30 };

/* d0, the player's x, within d1-d2 */
static bool near_player(uint32_t p)
{
    move_w(D(0), m68k_rd16(p + o_x_pos));
    cmp_w(M68K.d[0], M68K.d[1]);
    if (f_cs()) return false;
    cmp_w(M68K.d[0], M68K.d[2]);
    return f_cs();
}

static void waterfall(void)
{
    uint32_t a0 = A[0];
    if (tst16(Two_player_mode) == 0 && out_of_range(a0 + o_x_pos)) {
        jump_routine(S2_DeleteObject);
        return;
    }
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    move_w(D(2), M68K.d[1]);
    sub_w(D(1), 0x40);
    add_w(D(2), 0x40);
    move_b(D(3), m68k_rd8(a0 + o_subtype));
    mv8(a0 + o_mapping_frame, 0);
    if (near_player(MainCharacter) || near_player(Sidekick)) mv8(a0 + o_mapping_frame, 1);
    addi_m8(a0 + o_mapping_frame, lo_b(M68K.d[3]));
    jump_routine(S2_DisplaySprite);
}

void abi_Obj49(void)
{
    uint32_t t = indexed(Obj49_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x020BB0:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj49_MapUnc_20C50);
        mv16(a0 + o_art_tile, 0x239E);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x20);
        mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
        mv8(a0 + o_priority, 0);
        mv8(a0 + o_y_radius, 0x80);
        bset_m8(a0 + o_render_flags, 4);
        waterfall();
        break;
    case 0x020BEA: waterfall(); break;
    default: jump_routine(t); break;
    }
}
