/*
 * shellcracker.c - Sonic 2's object 9F: Shellcracker, Metropolis's crab (s2disasm Obj9F;
 * REV01). Init, walking (until an edge, a wall or its time, or a player in front of it and
 * near in height), waiting, and attacking: a pause, its claw thrown (eight pieces, ObjA0),
 * waiting for the claw to come back, a pause, walking again.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3800C-3815C, 38292-382F0).
 */
#include "objops.h"

#define Obj9F_Index                 0x03801Au
#define Obj9F_Attack                0x03810Eu
#define Ani_obj9F                   0x038304u
#define JmpTo39_MarkObjGone         0x03EA54u
#define JmpTo25_AllocateObjectAfterCurrent 0x03EA66u
#define JmpTo25_AnimateSprite       0x03EA6Cu
#define JmpTo26_ObjectMove          0x03EAC0u

enum { o_timer = 0x2A, o_claw_back = 0x2C, o_parent = 0x2C, o_piece = 0x2E };

/* A player in front of it, $60 pixels or less above or below */
static bool sees(void)
{
    call_routine(Obj_GetOrientationToPlayer);
    tst_w(M68K.d[0]);
    if (!f_eq() && !btst(m68k_rd8(A[0] + o_render_flags), 0)) return false;
    add_w(D(2), 0x60);
    cmp_w(M68K.d[2], 0xC0);
    return f_cs();
}

/* loc_380AE */
static void attack(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_routine, 6);
    mv8(a0 + o_mapping_frame, 0);
    mv16(a0 + o_timer, 8);
    jump_routine(JmpTo39_MarkObjGone);
}

static void walk(void)
{
    if (sees()) { attack(); return; }
    call_routine(JmpTo26_ObjectMove);
    call_routine(S2_ObjCheckFloorDist);
    uint32_t a0 = A[0];
    cmp_w(M68K.d[1], 0xFFF8);
    bool edge = f_lt();
    if (!edge) {
        cmp_w(M68K.d[1], 0x0C);
        edge = !f_lt();
    }
    if (!edge) {
        add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) {
            A[1] = Ani_obj9F;
            call_routine(JmpTo25_AnimateSprite);
            jump_routine(JmpTo39_MarkObjGone);
            return;
        }
    } else {
        neg_m16(a0 + o_x_vel);
    }
    addi_m8(a0 + o_routine, 2);                     /* loc_3809A */
    mv8(a0 + o_mapping_frame, 0);
    mv16(a0 + o_timer, 0x3B);
    jump_routine(JmpTo39_MarkObjGone);
}

static void wait(void)
{
    tst8(A[0] + o_render_flags);
    if (f_mi() && sees()) { attack(); return; }
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (f_mi()) {
        subi_m8(a0 + o_routine, 2);
        mv16(a0 + o_timer, 0x140);
    }
    jump_routine(JmpTo39_MarkObjGone);
}

/* loc_38292: the claw, eight pieces */
static void throw_claw(void)
{
    moveq(D(1), 0);
    moveq(D(6), 7);
    do {
        call_routine(JmpTo25_AllocateObjectAfterCurrent);
        if (!f_eq()) return;
        uint32_t a0 = A[0], a1 = A[1];
        mv8(a1 + o_id, 0xA0);
        mv8(a1 + o_subtype, 0x26);
        mv8(a1 + o_mapping_frame, 5);
        mv8(a1 + o_priority, 4);
        mv16(a1 + o_parent, lo_w(a0));
        mv16(a1 + o_piece, lo_w(M68K.d[1]));
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        move_w(D(2), 0xFFEC);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) {
            neg_w(D(2));
            tst_w(M68K.d[1]);
            if (!f_eq()) sub_w(D(2), 0x0C);
        }
        add_m16(a1 + o_x_pos, lo_w(M68K.d[2]));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        sub_m16(a1 + o_y_pos, 8);
        add_w(D(1), 2);
        M68K.d[6] = set_w(M68K.d[6], M68K.d[6] - 1);
    } while (lo_w(M68K.d[6]) != 0xFFFF);
}

static void attacking(uint32_t t)
{
    uint32_t a0 = A[0];
    switch (t) {
    case 0x038114:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 3);
        throw_claw();
        break;
    case 0x03812A:
        if (tst8(a0 + o_claw_back) == 0) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x20);
        break;
    case 0x03813E:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        clr8(a0 + o_routine_secondary);
        clr8(a0 + o_claw_back);
        mv8(a0 + o_routine, 2);
        mv16(a0 + o_timer, 0x140);
        break;
    default: call_routine(t); break;
    }
}

static void init(void)
{
    call_routine(LoadSubObject);
    uint32_t a0 = A[0];
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) bset_m8(a0 + o_status, 0);
    mv16(a0 + o_x_vel, 0xFFC0);
    mv8(a0 + o_y_radius, 0x0C);
    mv8(a0 + o_x_radius, 0x18);
    mv16(a0 + o_timer, 0x140);
}

void abi_Obj9F(void)
{
    uint32_t t = indexed(Obj9F_Index, A[0] + o_routine);
    switch (t) {
    case 0x038022: init(); break;
    case 0x03804E: walk(); break;
    case 0x0380C4: wait(); break;
    case 0x0380FC:
        attacking(indexed(Obj9F_Attack, A[0] + o_routine_secondary));
        jump_routine(JmpTo39_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
