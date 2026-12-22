/*
 * blueballs.c - Sonic 2's object 1D: Chemical Plant's blue balls (s2disasm Obj1D; REV01). Init
 * (one ball for each of the subtype's low nibble, three frames apart, all jumping in an arc
 * or, with a high nibble, straight up and moving over at the top), waiting and jumping.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 22408-22576).
 */
#include "objops.h"

#define Obj1D_Index             0x022416u
#define Obj1D_MapUnc_22576      0x022576u

enum { o_base_y = 0x30, o_wait = 0x32, o_up = 0x34, o_accel = 0x36, o_base_x = 0x38, o_over = 0x3A };

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_y_vel, 0xFB80);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    move_b(D(0), M68K.d[1]);
    and_b(D(1), 0x0F);
    moveq(D(5), 2);
    and_b(D(0), 0xF0);
    if (!f_eq()) moveq(D(5), 6);
    move_b(D(4), m68k_rd8(a0 + o_status));
    moveq(D(2), 0);
    A[1] = a0;
    for (;;) {
        a0 = A[0];
        mv8(A[1] + o_id, m68k_rd8(a0 + o_id));
        mv8(A[1] + o_routine, lo_b(M68K.d[5]));
        mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(A[1] + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv32(A[1] + o_mappings, Obj1D_MapUnc_22576);
        mv16(A[1] + o_art_tile, 0x643C);
        call_routine(Adjust2PArtPointer2);
        uint32_t a1 = A[1];
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 3);
        mv8(a1 + o_collision_flags, 0x8B);
        mv16(a1 + o_base_x, m68k_rd16(a1 + o_x_pos));
        mv16(a1 + o_base_y, m68k_rd16(a1 + o_y_pos));
        mv16(a1 + o_y_vel, m68k_rd16(A[0] + o_y_vel));
        mv16(a1 + o_up, m68k_rd16(a1 + o_y_vel));
        mv8(a1 + o_width_pixels, 8);
        mv16(a1 + o_over, 0x60);
        mv16(a1 + o_accel, 0x0B);
        and_b(D(4), 1);
        if (!f_eq()) {
            neg_m16(a1 + o_accel);
            neg_m16(a1 + o_over);
        }
        mv16(a1 + o_wait, lo_w(M68K.d[2]));
        add_w(D(2), 3);
        if (!dbra(D(1))) return;
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) return;
    }
}

static void sound(void)
{
    move_w(D(0), 0xDA);
    call_routine(S2_PlaySoundLocal);
}

/* Down at its place again: d0 = its y */
static bool landed(void)
{
    move_w(D(0), m68k_rd16(A[0] + o_base_y));
    cmp_w(M68K.d[0], m68k_rd16(A[0] + o_y_pos));
    return !f_hi();
}

void abi_Obj1D(void)
{
    uint32_t t = indexed(Obj1D_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x022428: init(); return;
    case 0x0224D6:
        sub_m16(a0 + o_wait, 1);
        if (f_mi()) {
            addi_m8(a0 + o_routine, 2);
            mv16(a0 + o_wait, 0x3B);
            sound();
        }
        break;
    case 0x0224F4:                                  /* Obj1D_MoveArc */
        call_routine(S2_ObjectMove);
        a0 = A[0];
        move_w(D(0), m68k_rd16(a0 + o_accel));
        add_m16(a0 + o_x_vel, lo_w(M68K.d[0]));
        add_m16(a0 + o_y_vel, 0x18);
        if (f_eq()) neg_m16(a0 + o_accel);
        if (landed()) {
            mv16(a0 + o_y_vel, m68k_rd16(a0 + o_up));
            clr16(a0 + o_x_vel);
            subi_m8(a0 + o_routine, 2);
        }
        break;
    case 0x022528:                                  /* Obj1D_MoveStraight */
        call_routine(S2_ObjectMove);
        a0 = A[0];
        add_m16(a0 + o_y_vel, 0x18);
        if (f_eq()) {
            move_w(D(0), m68k_rd16(a0 + o_over));
            add_w(D(0), m68k_rd16(a0 + o_base_x));
            mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        }
        cmp_m16(a0 + o_y_vel, 0x180);
        if (f_eq()) sound();
        if (landed()) {
            mv16(A[0] + o_y_vel, m68k_rd16(A[0] + o_up));
            mv16(A[0] + o_x_pos, m68k_rd16(A[0] + o_base_x));
            sound();
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}
