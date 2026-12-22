/*
 * speedlauncher.c - Sonic 2's object C0: Wing Fortress' catapult (s2disasm ObjC0; REV01): a
 * platform shot along its rail when stood on, throwing the players at its end, then going
 * back.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3BF04-3C08E).
 */
#include "objops.h"

#define ObjC0_Index             0x03BF12u
#define ObjC0_Modes             0x03BF60u

enum { o_accel = 0x30, o_end_x = 0x32, o_base_x = 0x34 };

/* loc_3BFB4: the player at a1 carried */
static void carry(void)
{
    uint32_t a1 = A[1];
    clr16(a1 + o_inertia);
    clr16(a1 + o_x_vel);
    mv16(a1 + o_x_pos, m68k_rd16(A[0] + o_x_pos));
    bclr_m8(a1 + o_status, 0);
    if (!btst(m68k_rd8(A[0] + o_status), 0)) bset_m8(a1 + o_status, 0);
}

/* loc_3C020: thrown */
static void throw(void)
{
    uint32_t a1 = A[1];
    mv16(a1 + o_x_vel, m68k_rd16(A[0] + o_x_vel));
    mv16(a1 + o_y_vel, 0xFC00);
    bset_m8(a1 + o_status, 1);
}

/* f for each player on it, by the status in d0 */
static void riders(void (*f)(void))
{
    move_b(D(1), M68K.d[0]);
    and_b(D(1), 8);
    if (!f_eq()) {
        A[1] = MainCharacter;
        f();
    }
    and_b(D(0), 0x10);
    if (!f_eq()) {
        A[1] = Sidekick;
        f();
    }
}

static void start(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (f_eq()) return;
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_x_vel, 0x0C00);
    mv16(a0 + o_accel, 0x80);
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        neg_m16(a0 + o_x_vel);
        neg_m16(a0 + o_accel);
    }
    call_routine(S2_ObjectMove);
    move_b(D(0), m68k_rd8(a0 + o_status));
    riders(carry);
}

/* loc_3C062: 4 pixels a frame toward its place */
static void back(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    moveq(D(1), 4);
    tst16(a0 + o_accel);
    M68K.d[2] = set_b(M68K.d[2], f_mi() ? 0 : 0xFF);    /* spl */
    if (!f_mi()) neg_w(D(1));
    add_w(D(0), M68K.d[1]);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_base_x));
    if (f_cs()) not_b(D(2));
    move_b(D(2), M68K.d[2]);
    if (f_eq()) {
        clr8(a0 + o_routine_secondary);
        move_w(D(0), m68k_rd16(a0 + o_base_x));
    }
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
}

static void launch(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_accel));
    add_m16(a0 + o_x_vel, lo_w(M68K.d[0]));
    call_routine(S2_ObjectMove);
    move_w(D(0), m68k_rd16(a0 + o_end_x));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
    tst_w(M68K.d[0]);
    if (f_mi()) {
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_b(D(0), 0x18);
        if (!f_eq()) riders(carry);
        return;
    }
    addi_m8(a0 + o_routine_secondary, 2);           /* its end */
    mv16(a0 + o_x_pos, m68k_rd16(a0 + o_end_x));
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (!f_eq()) riders(throw);
    back();
}

static void launcher(void)
{
    uint32_t t = indexed(ObjC0_Modes, A[0] + o_routine_secondary);
    switch (t) {
    case 0x03BF66: start(); break;
    case 0x03BFD8: launch(); break;
    case 0x03C062: back(); break;
    default: call_routine(t); break;
    }
    move_w(D(1), 0x10);
    move_w(D(3), 0x11);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    call_routine(S2_PlatformObject);
    jump_routine(S2_MarkObjGone);
}

void abi_ObjC0(void)
{
    uint32_t t = indexed(ObjC0_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03BF16:
        move_w(D(0), 0x86);
        call_routine(LoadSubObject_Part2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        lsl_w(D(0), 4);
        if (!btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
        move_w(D(1), m68k_rd16(a0 + o_x_pos));
        mv16(a0 + o_base_x, lo_w(M68K.d[1]));
        add_w(D(0), M68K.d[1]);
        mv16(a0 + o_end_x, lo_w(M68K.d[0]));
        launcher();
        break;
    case 0x03BF3E: launcher(); break;
    default: jump_routine(t); break;
    }
}
