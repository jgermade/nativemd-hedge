/*
 * chopchop.c - Sonic 2's object 91: Chop Chop, Aquatic Ruin's piranha (s2disasm Obj91; REV01).
 * Init, swimming to and fro with a bubble every $50 frames until a player is in front of it
 * ($20 to $A0 pixels away, $20 above or below), waiting, and charging.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 36DAC-36EF6).
 */
#include "objops.h"

#define Obj91_Index             0x036DBAu
#define Obj91_HorizontalSpeeds  0x036E62u
#define Obj91_VerticalSpeeds    0x036E64u
#define Ani_obj91               0x036EF0u

enum { o_timer = 0x2A, o_bubble = 0x2C };

static void make_bubble(void)
{
    mv16(A[0] + o_bubble, 0x50);
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x0A);
    mv8(a1 + o_subtype, 6);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    moveq(D(0), 0x14);
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(0));
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    add_m16(a1 + o_y_pos, 6);
}

/* Obj91_TestCharacterPos: d2 (and Z) whether to charge at the player d2, d3 away */
static bool in_front(void)
{
    add_w(D(3), 0x20);
    cmp_w(M68K.d[3], 0x40);
    bool front = f_cs();
    if (front) {
        tst_w(M68K.d[2]);
        if (!f_mi()) {
            tst16(A[0] + o_x_vel);
            front = f_mi();
        } else {
            tst16(A[0] + o_x_vel);
            front = !f_mi();
            if (front) neg_w(D(2));
        }
    }
    if (front) {
        cmp_w(M68K.d[2], 0x20);
        front = !f_cs();
        if (front) {
            cmp_w(M68K.d[2], 0xA0);
            front = f_cs();
        }
    }
    moveq(D(2), front);
    return front;
}

static void swim(void)
{
    subi_m8(A[0] + o_bubble, 1);
    if (f_eq()) make_bubble();
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (f_mi()) {
        mv16(a0 + o_timer, 0x200);
        bchg_m8(a0 + o_status, 0);
        bchg_m8(a0 + o_render_flags, 0);
        neg_m16(a0 + o_x_vel);
    }
    call_routine(S2_ObjectMove);
    call_routine(Obj_GetOrientationToPlayer);
    move_w(D(4), M68K.d[2]);
    move_w(D(5), M68K.d[3]);
    if (in_front()) {
        addi_m8(A[0] + o_routine, 2);
        mv8(A[0] + o_timer, 0x10);
        clr16(A[0] + o_x_vel);
    }
    jump_routine(S2_MarkObjGone);
}

static void show(void)
{
    animate(Ani_obj91);
    jump_routine(S2_MarkObjGone);
}

static void wait(void)
{
    subi_m8(A[0] + o_timer, 1);
    if (f_mi()) {
        addi_m8(A[0] + o_routine, 2);
        call_routine(Obj_GetOrientationToPlayer);
        lsr_w(D(0), 1);
        mv8(A[0] + o_x_vel, m68k_rd8(Obj91_HorizontalSpeeds + idx(M68K.d[0])));
        add_w(D(3), 0x10);
        cmp_w(M68K.d[3], 0x20);
        if (!f_cs()) {
            lsr_w(D(1), 1);
            mv8(A[0] + o_y_vel + 1, m68k_rd8(Obj91_VerticalSpeeds + idx(M68K.d[1])));
        }
    }
    show();
}

void abi_Obj91(void)
{
    uint32_t t = indexed(Obj91_Index, A[0] + o_routine);
    switch (t) {
    case 0x036DC2:
        call_routine(LoadSubObject);
        mv16(A[0] + o_timer, 0x200);
        mv16(A[0] + o_bubble, 0x50);
        moveq(D(0), 0x40);
        if (!btst(m68k_rd8(A[0] + o_status), 0)) neg_w(D(0));
        mv16(A[0] + o_x_vel, lo_w(M68K.d[0]));
        break;
    case 0x036DE4: swim(); break;
    case 0x036E32: wait(); break;
    case 0x036E66:
        call_routine(S2_ObjectMove);
        show();
        break;
    default: jump_routine(t); break;
    }
}
