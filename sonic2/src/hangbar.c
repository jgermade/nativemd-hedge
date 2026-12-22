/*
 * hangbar.c - Sonic 2's object D9: the invisible bars of Wing Fortress the players hang from
 * (s2disasm ObjD9; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2C92C-2CA0C).
 */
#include "objops.h"

#define ObjD9_Index             0x02C93Au
#define Ctrl_1_Logical          W(0xF604)
#define Ctrl_2                  W(0xF606)

enum { o_held = 0x30 };

/* The player at a1, buttons in d0; the state at a2: held, and at 2 the frames until it can be */
static void check_character(void)
{
    uint32_t a0 = A[0], a1 = A[1], a2 = A[2];
    if (tst8(a2) != 0) {
        and_b(D(0), 0x70);
        if (f_eq()) return;
        clr8(a1 + o_obj_control);                   /* a jump lets go */
        clr8(a2);
        mv8(a2 + 2, 0x12);
        and_w(D(0), 0x0F00);
        if (!f_eq()) mv8(a2 + 2, 0x3C);
        mv16(a1 + o_y_vel, 0xFD00);
        return;
    }
    if (tst8(a2 + 2) != 0) {
        subi_m8(a2 + 2, 1);
        if (!f_eq()) return;
    }
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 0x18);
    cmp_w(M68K.d[0], 0x30);
    if (!f_cs()) return;
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    cmp_w(M68K.d[1], 0x10);
    if (!f_cs()) return;
    tst8(a1 + o_obj_control);
    if (f_mi()) return;
    cmp_m8(a1 + o_routine, 6);
    if (!f_cs()) return;
    if (tst16(Debug_placement_mode) != 0) return;
    clr16(a1 + o_x_vel);
    clr16(a1 + o_y_vel);
    clr16(a1 + o_inertia);
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv8(a1 + o_anim, 0x14);
    mv8(a1 + o_obj_control, 1);
    mv8(a2, 1);
}

void abi_ObjD9(void)
{
    uint32_t t = indexed(ObjD9_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02C93E:
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x18);
        mv8(a0 + o_priority, 4);
        /* fall through */
    case 0x02C954:
        A[2] = a0 + o_held;
        A[1] = MainCharacter;
        move_w(D(0), m68k_rd16(Ctrl_1_Logical));
        check_character();
        A[1] = Sidekick;
        A[2] += 1;
        move_w(D(0), m68k_rd16(Ctrl_2));
        check_character();
        jump_routine(S2_MarkObjGone3);
        break;
    default: jump_routine(t); break;
    }
}
