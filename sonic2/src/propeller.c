/*
 * propeller.c - Sonic 2's objects B4 and B5: Wing Fortress' propellers, the vertical one and
 * the horizontal one, which lifts the players over it (s2disasm ObjB4 / ObjB5; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3B36A-3B3AC, 3B3FA-3B4DE).
 */
#include "objops.h"

#define ObjB4_Index             0x03B378u
#define Ani_objB4               0x03B3B6u
#define ObjB5_Index             0x03B408u
#define ObjB5_States            0x03B442u
#define Ani_objB5               0x03B4E8u
#define Oscillating_Data_14     W(0xFE74)

enum { p_flip_angle = 0x27, p_flips_remaining = 0x2C, p_flip_speed = 0x2D };

void abi_ObjB4(void)
{
    uint32_t t = indexed(ObjB4_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03B37C:
        call_routine(LoadSubObject);
        if (bclr_m8(a0 + o_render_flags, 1)) clr8(a0 + o_collision_flags);
        break;
    case 0x03B38E:
        animate(Ani_objB4);
        move_b(D(0), m68k_rd8(Vint_runcount_low));
        and_b(D(0), 0x1F);
        if (f_eq()) {
            moveq(D(0), -0x22);
            call_routine(S2_PlaySoundLocal);
        }
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}

/* ObjB5_CheckPlayer: the player at p, within $40 pixels and from $60 over it, blown up */
static void blow(uint32_t p)
{
    A[1] = p;
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(p + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 0x40);
    cmp_w(M68K.d[0], 0x80);
    if (!f_cs()) return;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Oscillating_Data_14));
    add_w(D(1), m68k_rd16(p + o_y_pos));
    add_w(D(1), 0x60);
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    if (f_cs()) return;
    cmp_w(M68K.d[1], 0x90);
    if (!f_cs()) return;
    sub_w(D(1), 0x60);
    if (!f_cs()) {
        not_w(D(1));
        add_w(D(1), M68K.d[1]);
    }
    add_w(D(1), 0x60);
    neg_w(D(1));
    asr_w(D(1), 4);
    add_m16(p + o_y_pos, lo_w(M68K.d[1]));
    bset_m8(p + o_status, 1);
    mv16(p + o_y_vel, 0);
    mv16(p + o_inertia, 1);
    if (tst8(p + p_flip_angle) != 0) return;
    mv8(p + p_flip_angle, 1);
    mv8(p + o_anim, 0x0F);
    mv8(p + p_flips_remaining, 0x7F);
    mv8(p + p_flip_speed, 8);
}

void abi_ObjB5(void)
{
    uint32_t t = indexed(ObjB5_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03B40E:
        call_routine(LoadSubObject);
        mv8(a0 + o_anim, 4);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        sub_b(D(0), 0x64);
        mv8(a0 + o_routine, lo_b(M68K.d[0]));
        return;
    case 0x03B426:
        t = indexed(ObjB5_States, a0 + o_routine_secondary);
        if (t == 0x03B444) {                        /* ObjB5_CheckPlayers */
            cmp_m8(a0 + o_anim, 4);
            if (f_eq()) {
                blow(MainCharacter);
                blow(Sidekick);
            }
        } else {
            call_routine(t);
        }
        break;
    case 0x03B448: break;
    default: jump_routine(t); return;
    }
    animate(Ani_objB5);
    jump_routine(S2_MarkObjGone);
}
