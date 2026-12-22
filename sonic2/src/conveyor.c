/*
 * conveyor.c - Sonic 2's object 72: Casino Night's (and Wing Fortress') conveyor belts
 * (s2disasm Obj72; REV01), invisible: the players on the ground over one move with it.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2893C-289CC).
 */
#include "objops.h"

#define Obj72_Index             0x02894Au

enum { o_speed = 0x36, o_width = 0x38, o_height = 0x3C };

static void action(uint32_t p)
{
    A[1] = p;
    uint32_t a0 = A[0], a1 = A[1];
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a0 + o_width));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), M68K.d[3]);
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), M68K.d[2]);
    cmp_w(M68K.d[0], M68K.d[3]);
    if (!f_cs()) return;
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    move_w(D(0), m68k_rd16(a0 + o_height));
    add_w(D(1), M68K.d[0]);
    cmp_w(M68K.d[1], M68K.d[0]);
    if (!f_cs()) return;
    if (btst(m68k_rd8(a1 + o_status), 1)) return;
    move_w(D(0), m68k_rd16(a0 + o_speed));
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
}

void abi_Obj72(void)
{
    uint32_t t = indexed(Obj72_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02894E:
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_height, 0x30);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        if (f_mi()) mv16(a0 + o_height, 0x70);
        and_b(D(0), 0x7F);
        lsl_b(D(0), 4);
        mv8(a0 + o_width, lo_b(M68K.d[0]));
        mv16(a0 + o_speed, 2);
        if (btst(m68k_rd8(a0 + o_status), 0)) neg_m16(a0 + o_speed);
        /* fall through */
    case 0x028980:
        action(MainCharacter);
        action(Sidekick);
        jump_routine(S2_MarkObjGone3);
        break;
    default: jump_routine(t); break;
    }
}
