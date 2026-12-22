/*
 * spiker.c - Sonic 2's objects 92 and 93: Spiker, Hill Top's digger, and its drill (s2disasm
 * Obj92 / Obj93; REV01). Spiker goes to and fro, waiting at each end, and when a player is
 * $20 pixels away at most, throws the drill it wears.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 36F0E-37086).
 */
#include "objops.h"

#define Obj92_Index             0x036F1Cu
#define Obj93_Index             0x036FF4u
#define Ani_obj92               0x037086u

enum { o_timer = 0x2A, o_thrown = 0x2B, o_parent = 0x2C, o_wait = 0x2E, o_old_routine = 0x2F };

/* loc_3703E: d0 (and not Z) when it throws */
static bool throwing(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_thrown) == 0 && on_screen(a0)) {
        call_routine(Obj_GetOrientationToPlayer);
        add_w(D(2), 0x20);
        cmp_w(M68K.d[2], 0x40);
        if (f_cs()) {
            add_w(D(3), 0x80);
            cmp_w(M68K.d[3], 0x100);
            if (f_cs()) {
                mv8(a0 + o_old_routine, m68k_rd8(a0 + o_routine));
                mv8(a0 + o_routine, 6);
                mv8(a0 + o_wait, 0x10);
                moveq(D(0), 1);
                return true;
            }
        }
    }
    moveq(D(0), 0);
    return false;
}

static void throw_drill(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_AllocateObjectAfterCurrent);
    if (f_eq()) {
        uint32_t a1 = A[1];
        st8(a0 + o_thrown);
        mv8(a1 + o_id, 0x93);
        mv8(a1 + o_subtype, m68k_rd8(a0 + o_subtype));
        mv16(a1 + o_parent, lo_w(a0));
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv8(a1 + o_mapping_frame, 4);
        mv8(a0 + o_mapping_frame, 2);
        mv8(a0 + o_anim, 1);
    }
    mv8(a0 + o_routine, m68k_rd8(a0 + o_old_routine));
}

void abi_Obj92(void)
{
    uint32_t t = indexed(Obj92_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x036F24:
        call_routine(LoadSubObject);
        mv8(a0 + o_timer, 0x40);
        mv16(a0 + o_x_vel, 0x80);
        bchg_m8(a0 + o_status, 0);
        return;
    case 0x036F3C:
        if (!throwing()) {
            subi_m8(a0 + o_timer, 1);
            if (f_mi()) {
                addi_m8(a0 + o_routine, 2);
                mv8(a0 + o_timer, 0x10);
                break;
            }
        }
        call_routine(S2_ObjectMove);
        animate(Ani_obj92);
        break;
    case 0x036F68:
        if (throwing()) break;
        subi_m8(a0 + o_timer, 1);
        if (!f_mi()) break;
        subi_m8(a0 + o_routine, 2);
        mv8(a0 + o_timer, 0x40);
        neg_m16(a0 + o_x_vel);
        bchg_m8(a0 + o_status, 0);
        break;
    case 0x036F90:
        move_b(D(0), m68k_rd8(a0 + o_wait));
        cmp_b(M68K.d[0], 8);
        if (f_eq()) {
            throw_drill();
        } else {
            sub_b(D(0), 1);
            mv8(a0 + o_wait, lo_b(M68K.d[0]));
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}

void abi_Obj93(void)
{
    uint32_t t = indexed(Obj93_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x036FF8:
        call_routine(LoadSubObject);
        ori_m8(a0 + o_render_flags, 0x80);
        ori_m8(a0 + o_collision_flags, 0x80);
        movea_w(1, m68k_rd16(a0 + o_parent));
        move_b(D(0), m68k_rd8(A[1] + o_render_flags));
        and_b(D(0), 3);
        ori_m8(a0 + o_render_flags, lo_b(M68K.d[0]));
        moveq(D(1), 2);
        if (!btst(M68K.d[0], 1)) neg_w(D(1));
        mv8(a0 + o_y_vel, lo_b(M68K.d[1]));
        break;
    case 0x037028:
        if (!on_screen(a0)) {
            jump_routine(S2_DeleteObject);
            break;
        }
        bchg_m8(a0 + o_render_flags, 0);
        call_routine(S2_ObjectMove);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
