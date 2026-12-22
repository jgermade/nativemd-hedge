/*
 * flasher.c - Sonic 2's object A3: Flasher, Mystic Cave's firefly (s2disasm ObjA3; REV01,
 * fixBugs = 0). Init (the sub-object data, a $40-frame wait), flying (a path of eight stretches
 * whose ends turn the acceleration or the y speed around, facing the way it goes, deleted when
 * its count overflows) for $80 frames, then flashing: hurting while it lights up, shines for
 * $80 frames and dims, and flying again.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3873E-388AC).
 */
#include "objops.h"

#define ObjA3_Index                 0x03874Cu
#define word_38810                  0x038810u
#define byte_38820                  0x038820u
#define Ani_objA3_a                 0x0388B6u
#define Ani_objA3_b                 0x0388DAu
#define Ani_objA3_c                 0x0388E6u
#define LoadSubObject               0x0365F4u
#define JmpTo65_DeleteObject        0x03EA48u
#define JmpTo39_MarkObjGone         0x03EA54u
#define JmpTo25_AnimateSprite       0x03EA6Cu
#define JmpTo2_MarkObjGone_P1       0x03EA7Eu
#define JmpTo26_ObjectMove          0x03EAC0u

enum { o_count = 0x2A, o_stretch = 0x2C, o_accel = 0x2E, o_timer = 0x30 };

/* The frame, animation and their timer cleared together */
static void clear_anim(void)
{
    clr32(A[0] + o_mapping_frame);
    clr16(A[0] + o_anim_frame_duration);
}

/* loc_38794 */
static void fly(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (f_mi()) {                                   /* loc_387FC: start flashing */
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_timer, 0x80);
        ori_m8(a0 + o_collision_flags, 0x80);
        jump_routine(JmpTo2_MarkObjGone_P1);
        return;
    }
    move_w(D(0), m68k_rd16(a0 + o_count));
    if (f_mi()) { jump_routine(JmpTo65_DeleteObject); return; }
    bclr_m8(a0 + o_render_flags, 0);
    bclr_m8(a0 + o_status, 0);
    (void)tst16(a0 + o_x_vel);
    if (!f_mi()) {
        bset_m8(a0 + o_render_flags, 0);
        bset_m8(a0 + o_status, 0);
    }
    add_w(D(0), 1);
    mv16(a0 + o_count, lo_w(M68K.d[0]));
    move_w(D(1), m68k_rd16(a0 + o_stretch));
    move_w(D(2), m68k_rd16(word_38810 + idx(M68K.d[1])));
    cmp_w(M68K.d[0], M68K.d[2]);
    if (!f_cs()) {                                  /* the stretch's end */
        add_w(D(1), 2);
        mv16(a0 + o_stretch, lo_w(M68K.d[1]));
        A[1] = byte_38820 + idx(M68K.d[1]);
        if (tst8(A[1]++) != 0) neg_m16(a0 + o_accel);
        if (tst8(A[1]++) != 0) neg_m16(a0 + o_y_vel);
    }
    move_w(D(0), m68k_rd16(a0 + o_accel));
    add_m16(a0 + o_x_vel, lo_w(M68K.d[0]));
    call_routine(JmpTo26_ObjectMove);
    jump_routine(JmpTo2_MarkObjGone_P1);
}

void abi_ObjA3(void)
{
    uint32_t a0 = A[0], t = indexed(ObjA3_Index, a0 + o_routine);
    switch (t) {
    case 0x03875A:                                  /* Init */
        call_routine(LoadSubObject);
        mv16(A[0] + o_count, 0x40);
        return;
    case 0x038766:                                  /* waiting */
        sub_m16(a0 + o_count, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_x_vel, 0xFF00);
        mv16(a0 + o_y_vel, 0x40);
        mv16(a0 + o_accel, 2);
        clr16(a0 + o_count);
        mv16(a0 + o_timer, 0x80);
        break;
    case 0x038794: fly(); return;
    case 0x038832:                                  /* lighting up (the animation ends it) */
        move_b(D(2), m68k_rd8(a0 + o_routine));
        A[1] = Ani_objA3_a;
        call_routine(JmpTo25_AnimateSprite);
        cmp_b(M68K.d[2], m68k_rd8(A[0] + o_routine));
        if (f_eq()) break;
        clear_anim();
        mv8(A[0] + o_mapping_frame, 3);
        jump_routine(JmpTo39_MarkObjGone);
        return;
    case 0x03885C:                                  /* shining */
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            addi_m8(a0 + o_routine, 2);
            clear_anim();
            break;
        }
        A[1] = Ani_objA3_b;
        call_routine(JmpTo25_AnimateSprite);
        break;
    case 0x038880:                                  /* dimming */
        A[1] = Ani_objA3_c;
        call_routine(JmpTo25_AnimateSprite);
        break;
    case 0x03888E:                                  /* flying again */
        mv8(a0 + o_routine, 4);
        mv16(a0 + o_timer, 0x80);
        andi_m8(a0 + o_collision_flags, 0x7F);
        clear_anim();
        break;
    default: jump_routine(t); return;
    }
    jump_routine(JmpTo2_MarkObjGone_P1);
}
