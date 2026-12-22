/*
 * vineswitch.c - Sonic 2's object 7F: Mystic Cave's vine that is a switch (s2disasm Obj7F;
 * REV01): each player hangs from it, its trigger set, until jumping off.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 297E4-29938).
 */
#include "objops.h"

#define Obj7F_Index             0x0297F2u
#define Obj7F_MapUnc_29938      0x029938u
#define Ctrl_1                  W(0xF604)
#define Ctrl_2                  W(0xF606)
#define ButtonVine_Trigger      W(0xF7E0)

enum { o_hanging = 0x30, o_again = 0x32 };

/* The frame by whether anybody hangs */
static void frame(uint8_t none, uint8_t some)
{
    mv8(A[0] + o_mapping_frame, none);
    if (tst16(A[0] + o_hanging) != 0) mv8(A[0] + o_mapping_frame, some);
}

/* The player at a1, its state at a2, its buttons in d0 */
static void action(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (tst8(A[2]) != 0) {
        and_b(D(0), 0x70);
        if (f_eq()) return;
        clr8(a1 + o_obj_control);
        clr8(A[2]);
        mv8(A[2] + 2, 0x12);
        and_w(D(0), 0x0F00);
        if (!f_eq()) mv8(A[2] + 2, 0x3C);
        mv16(a1 + o_y_vel, 0xFD00);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 0x0F);
        A[3] = ButtonVine_Trigger;
        A[3] += idx(M68K.d[0]);
        bclr_m8(A[3], 0);
        frame(0, 1);
        return;
    }
    if (tst8(A[2] + 2) != 0) {
        subi_m8(A[2] + 2, 1);
        if (!f_eq()) return;
    }
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 0x0C);
    cmp_w(M68K.d[0], 0x18);
    if (!f_cs()) return;
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    sub_w(D(1), 0x28);
    cmp_w(M68K.d[1], 0x10);
    if (!f_cs()) return;
    tst8(a1 + o_obj_control);
    if (f_mi()) return;
    cmp_m8(a1 + o_routine, 4);
    if (!f_cs()) return;
    if (tst16(Debug_placement_mode) != 0) return;
    clr16(a1 + o_x_vel);
    clr16(a1 + o_y_vel);
    clr16(a1 + o_inertia);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    add_m16(a1 + o_y_pos, 0x30);
    mv8(a1 + o_anim, 0x14);
    mv8(a1 + o_obj_control, 1);
    mv8(A[2], 1);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 0x0F);
    A[3] = ButtonVine_Trigger;
    bset_m8(A[3] + idx(M68K.d[0]), 0);
    move_w(D(0), 0xCD);
    call_routine(S2_PlaySound);
    frame(0, 1);
}

static void vine(void)
{
    A[2] = A[0] + o_hanging;
    A[1] = MainCharacter;
    move_w(D(0), m68k_rd16(Ctrl_1));
    action();
    A[1] = Sidekick;
    A[2] += 1;
    move_w(D(0), m68k_rd16(Ctrl_2));
    action();
    jump_routine(S2_MarkObjGone);
}

void abi_Obj7F(void)
{
    uint32_t t = indexed(Obj7F_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0297F6:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj7F_MapUnc_29938);
        mv16(a0 + o_art_tile, 0x640E);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 8);
        mv8(a0 + o_priority, 4);
        vine();
        break;
    case 0x02981E: vine(); break;
    default: jump_routine(t); break;
    }
}
