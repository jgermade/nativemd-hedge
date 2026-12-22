/*
 * bigblock.c - Sonic 2's object D4: Casino Night's big block, moving to and fro or up and down
 * (s2disasm ObjD4; REV01), a spring's motion around its place.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2B8EC-2B9CA).
 */
#include "objops.h"

#define ObjD4_Index             0x02B8FAu
#define ObjD4_Types             0x02B99Eu
#define ObjD4_MapUnc_2B9CA      0x02B9CAu

enum { o_base_x = 0x30, o_base_y = 0x32 };

/* 4 toward its place */
static void pull(uint32_t base, uint32_t pos, uint32_t speed)
{
    moveq(D(1), 4);
    move_w(D(0), m68k_rd16(base));
    cmp_w(M68K.d[0], m68k_rd16(pos));
    if (!f_hi()) neg_w(D(1));
    add_m16(speed, lo_w(M68K.d[1]));
}

static void block(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    uint32_t t = indexed(ObjD4_Types, A[0] + o_subtype);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02B9A2: pull(a0 + o_base_x, a0 + o_x_pos, a0 + o_x_vel); break;
    case 0x02B9B6: pull(a0 + o_base_y, a0 + o_y_pos, a0 + o_y_vel); break;
    default: call_routine(t); break;
    }
    call_routine(S2_ObjectMove);
    move_w(D(1), 0x2B);
    move_w(D(2), 0x20);
    move_w(D(3), 0x21);
    move_w(D(4), x);
    call_routine(S2_SolidObject);
    move_w(D(0), m68k_rd16(A[0] + o_base_x));
    jump_routine(S2_MarkObjGone2);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, ObjD4_MapUnc_2B9CA);
    mv16(a0 + o_art_tile, 0x436C);
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x20);
    mv8(a0 + o_priority, 4);
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    mv16(a0 + o_x_pos + 2, 0x8000);
    mv16(a0 + o_y_pos + 2, 0x8000);
    if (tst8(a0 + o_subtype) == 0) {
        sub_m16(a0 + o_x_pos, 0x60);
        if (btst(m68k_rd8(a0 + o_status), 0)) add_m16(a0 + o_x_pos, 0xC0);
    } else {
        sub_m16(a0 + o_y_pos, 0x60);
        if (btst(m68k_rd8(a0 + o_status), 1)) add_m16(a0 + o_y_pos, 0xC0);
    }
    block();
}

void abi_ObjD4(void)
{
    uint32_t t = indexed(ObjD4_Index, A[0] + o_routine);
    switch (t) {
    case 0x02B8FE: init(); break;
    case 0x02B96E: block(); break;
    default: jump_routine(t); break;
    }
}
