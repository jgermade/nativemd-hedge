/*
 * crawl.c - Sonic 2's object C8: Crawl, Casino Night's shielded badnik: a roll at its front
 * bounces off (s2disasm ObjC8; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3D23E-3D44A).
 */
#include "objops.h"

#define ObjC8_Index             0x03D24Cu
#define Ani_objC8               0x03D44Au

enum { o_time = 0x2A, o_invincible = 0x2B, o_walk = 0x2C };

/* loc_3D416: with a player near, its shield up */
static void guard(void)
{
    uint32_t a0 = A[0];
    call_routine(Obj_GetOrientationToPlayer);
    add_w(D(2), 0x40);
    cmp_w(M68K.d[2], 0x80);
    if (!f_cs()) return;
    add_w(D(3), 0x40);
    cmp_w(M68K.d[3], 0x80);
    if (!f_cs()) return;
    mv8(a0 + o_walk, m68k_rd8(a0 + o_routine));
    mv8(a0 + o_routine, 6);
    clr8(a0 + o_mapping_frame);
}

/* loc_3D3A4: the player at a1 bounces */
static void bounce(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a0 + o_mapping_frame, 2);
    if (btst(m68k_rd8(a1 + o_status), 1)) mv8(a0 + o_mapping_frame, 3);
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    move_w(D(2), m68k_rd16(a0 + o_y_pos));
    sub_w(D(1), m68k_rd16(a1 + o_x_pos));
    sub_w(D(2), m68k_rd16(a1 + o_y_pos));
    call_routine(S2_CalcAngle);
    move_b(D(1), m68k_rd8(Level_frame_counter));
    and_w(D(1), 3);
    add_w(D(0), M68K.d[1]);
    call_routine(S2_CalcSine);
    muls_w(D(1), -0x700);
    asr_l(D(1), 8);
    mv16(a1 + o_x_vel, lo_w(M68K.d[1]));
    muls_w(D(0), -0x700);
    asr_l(D(0), 8);
    mv16(a1 + o_y_vel, lo_w(M68K.d[0]));
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 4);
    bclr_m8(a1 + o_status, 5);
    clr8(a1 + o_jumping);
    move_w(D(0), 0xB4);
    call_routine(S2_PlaySound);
}

/* The player at a1 touched it: 0 bounced, 1 it hurts, 2 it is hit from behind */
static int touched(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    cmp_m8(a1 + o_anim, 2);
    if (!f_eq()) return 1;
    if (!btst(m68k_rd8(a1 + o_status), 1)) {
        call_routine(Obj_GetOrientationToPlayer);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) sub_w(D(0), 2);
        tst_w(M68K.d[0]);
        if (!f_eq()) return 2;
    }
    bounce();
    return 0;
}

/* The mapping's guard and what a touch does until the player goes */
static void shielded(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_collision_flags, 0xD7);
    call_routine(Obj_GetOrientationToPlayer);
    move_w(D(4), M68K.d[2]);
    add_w(D(2), 0x40);
    cmp_w(M68K.d[2], 0x80);
    bool near = f_cs();
    if (near) {
        add_w(D(3), 0x40);
        cmp_w(M68K.d[3], 0x80);
        near = f_cs();
    }
    if (!near) {
        mv8(a0 + o_routine, m68k_rd8(a0 + o_walk));
        return;
    }
    if (bclr_m8(a0 + o_status, 3)) {
        mv8(a0 + o_mapping_frame, 1);
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_collision_property));
    if (f_eq()) return;
    int r = 0;
    if (bclr_m8(a0 + o_collision_property, 0)) r = touched();
    if (r == 0) {
        A[1] = Sidekick;
        if (bclr_m8(a0 + o_collision_property, 1)) r = touched();
    }
    switch (r) {
    case 0: clr8(a0 + o_collision_property); break;
    case 1:
        mv8(a0 + o_collision_flags, 0x97);
        if (btst(m68k_rd8(A[1] + o_invincible), 1)) mv8(a0 + o_collision_flags, 0x17);
        bset_m8(a0 + o_status, 3);
        mv8(a0 + o_mapping_frame, 1);
        break;
    default: mv8(a0 + o_collision_flags, 0x17); break;
    }
}

void abi_ObjC8(void)
{
    uint32_t t = indexed(ObjC8_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03D254:
        call_routine(LoadSubObject);
        mv16(a0 + o_time, 0x200);
        moveq(D(0), 0x20);
        if (!btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(0));
        mv16(a0 + o_x_vel, lo_w(M68K.d[0]));
        mv8(a0 + o_y_radius, 0x0F);
        mv8(a0 + o_x_radius, 0x10);
        return;
    case 0x03D27C:
        sub_m16(a0 + o_time, 1);
        if (f_eq()) {
            addi_m8(a0 + o_routine, 2);
            mv16(a0 + o_time, 0x3B);
        } else {
            call_routine(S2_ObjectMove);
            guard();
            animate(Ani_objC8);
        }
        break;
    case 0x03D2A6:
        sub_m16(a0 + o_time, 1);
        if (f_mi()) {                               /* turns */
            mv8(a0 + o_routine, 2);
            mv16(a0 + o_time, 0x200);
            neg_m16(a0 + o_x_vel);
            bchg_m8(a0 + o_render_flags, 0);
            bchg_m8(a0 + o_status, 0);
        } else {
            guard();
        }
        break;
    case 0x03D2D4: shielded(); break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}
