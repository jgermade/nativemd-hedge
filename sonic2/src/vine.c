/*
 * vine.c - Sonic 2's object 80: Mystic Cave's vines, some a switch for a drawbridge, and Wing
 * Fortress' hooks on chains, which go down or up with a player (s2disasm Obj80; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2997C-29C64).
 */
#include "objops.h"

#define Obj80_Index             0x02998Au
#define Obj80_MapUnc_29C64      0x029C64u
#define Obj80_MapUnc_29DD0      0x029DD0u
#define Ctrl_1_Logical          W(0xF604)
#define Ctrl_2                  W(0xF606)
#define ButtonVine_Trigger      W(0xF7E0)

enum { ZONE_WFZ = 6 };
enum { o_length = 0x2E, o_held = 0x30, o_trigger = 0x34, o_up = 0x36, o_out = 0x38, o_speed = 0x3A,
       o_y_home = 0x3C };

/* a3: the trigger of the subtype */
static void trigger(void)
{
    move_b(D(0), m68k_rd8(A[0] + o_subtype));
    and_w(D(0), 0x0F);
    A[3] = ButtonVine_Trigger;
}

/* The player holds on: a jump lets go, to the side pressed */
static void hanging(void)
{
    uint32_t a0 = A[0], a1 = A[1], a2 = A[2];
    bool falls = !on_screen(a1);
    if (!falls) {
        cmp_m8(a1 + o_routine, 4);
        falls = !f_cs();
    }
    if (falls) {
        clr8(a1 + o_obj_control);
        clr8(a2);
        mv8(a2 + 2, 0x3C);
        return;
    }
    and_b(D(0), 0x70);
    if (f_eq()) {
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        add_m16(a1 + o_y_pos, 0x94);
        return;
    }
    clr8(a1 + o_obj_control);
    clr8(a2);
    mv8(a2 + 2, 0x12);
    and_w(D(0), 0x0F00);
    if (!f_eq()) mv8(a2 + 2, 0x3C);
    if (btst(M68K.d[0], 10)) mv16(a1 + o_x_vel, 0xFE00);
    if (btst(M68K.d[0], 11)) mv16(a1 + o_x_vel, 0x200);
    mv16(a1 + o_y_vel, 0xFC80);
    bset_m8(a1 + o_status, 1);
    if (tst8(a0 + o_trigger) == 0) return;
    trigger();
    A[3] += idx(M68K.d[0]);
    bclr_m8(A[3], 0);
}

/* The player at a1, buttons in d0; the state at a2: held, and at 2 the frames until it can be */
static void action(void)
{
    uint32_t a0 = A[0], a1 = A[1], a2 = A[2];
    if (tst8(a2) != 0) {
        hanging();
        return;
    }
    if (tst8(a2 + 2) != 0) {
        subi_m8(a2 + 2, 1);
        if (!f_eq()) return;
    }
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 0x10);
    cmp_w(M68K.d[0], 0x20);
    if (!f_cs()) return;
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    sub_w(D(1), 0x88);
    cmp_w(M68K.d[1], 0x18);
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
    add_m16(a1 + o_y_pos, 0x94);
    mv8(a1 + o_anim, 0x14);
    mv8(a1 + o_obj_control, 1);
    mv8(a2, 1);
    if (tst8(a0 + o_trigger) == 0) return;
    trigger();
    bset_m8(A[3] + idx(M68K.d[0]), 0);
    move_w(D(0), 0xCD);
    call_routine(S2_PlaySound);
}

/* Out or in while held (the other way round for those which start out); a frame each 1 << shift
 * pixels */
static void hook(unsigned shift)
{
    uint32_t a0 = A[0];
    bool up = tst8(a0 + o_up) != 0;
    bool out = (tst16(a0 + o_held) == 0) == up;
    move_w(D(2), m68k_rd16(a0 + o_out));
    if (out) cmp_w(M68K.d[2], m68k_rd16(a0 + o_length));
    if (!f_eq()) {
        if (out) add_w(D(2), m68k_rd16(a0 + o_speed));
        else sub_w(D(2), m68k_rd16(a0 + o_speed));
        mv16(a0 + o_out, lo_w(M68K.d[2]));
        move_w(D(0), m68k_rd16(a0 + o_y_home));
        add_w(D(0), M68K.d[2]);
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
        move_w(D(0), M68K.d[2]);
        if (!f_eq()) {
            lsr_w(D(0), shift);
            add_w(D(0), 1);
        }
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    }
    A[2] = a0 + o_held;
    A[1] = MainCharacter;
    move_w(D(0), m68k_rd16(Ctrl_1_Logical));
    action();
    A[1] = Sidekick;
    A[2] += 1;
    move_w(D(0), m68k_rd16(Ctrl_2));
    action();
    jump_routine(S2_MarkObjGone);
}

/* Those which start out */
static void starts_out(unsigned shift)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_length));
    mv16(a0 + o_out, lo_w(M68K.d[0]));
    mv8(a0 + o_up, 1);
    add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
    lsr_w(D(0), shift);
    add_w(D(0), 1);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_y_radius, 0x80);
    bset_m8(a0 + o_render_flags, 4);
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    cmp_m8(Current_Zone, ZONE_WFZ);
    if (f_eq()) {
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj80_MapUnc_29DD0);
        mv16(a0 + o_art_tile, 0x23FE);
        call_routine(Adjust2PArtPointer);
        mv16(a0 + o_length, 0xA0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        move_b(D(1), M68K.d[0]);
        and_b(D(0), 0x0F);
        if (!f_eq()) mv16(a0 + o_length, 0x60);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        mv16(a0 + o_speed, 2);
        and_b(D(1), 0x70);
        if (!f_eq()) starts_out(4);
        hook(4);
        return;
    }
    mv32(a0 + o_mappings, Obj80_MapUnc_29C64);
    mv16(a0 + o_art_tile, 0x641E);
    call_routine(Adjust2PArtPointer);
    mv16(a0 + o_length, 0xB0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (f_mi()) mv8(a0 + o_trigger, 1);
    mv16(a0 + o_speed, 2);
    and_b(D(0), 0x70);
    if (!f_eq()) starts_out(5);
    hook(5);
}

void abi_Obj80(void)
{
    uint32_t t = indexed(Obj80_Index, A[0] + o_routine);
    switch (t) {
    case 0x029990: init(); break;
    case 0x029A66: hook(5); break;
    case 0x029BFA: hook(4); break;
    default: jump_routine(t); break;
    }
}
