/*
 * octus.c - Sonic 2's object 4A: Octus, Oil Ocean's octopus (s2disasm Obj4A; REV01,
 * fixBugs = 0). Init (falling to the floor, then facing the player), waiting for the player
 * within $80 pixels, a $20-frame delay, rising, firing at the top, hovering for 60 frames,
 * falling back; its bullet; and the unused "angry" sub-object, displayed until its timer ends.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2CA14-2CBDC).
 */
#include "objops.h"

#define Obj4A_Index                 0x02CA22u
#define Obj4A_Main_Index            0x02CAD4u
#define Ani_obj4A                   0x02CBDCu
#define Obj4A_MapUnc_2CBFE          0x02CBFEu
#define JmpTo31_DisplaySprite       0x02CCA4u
#define JmpTo47_DeleteObject        0x02CCAAu
#define JmpTo32_MarkObjGone         0x02CCB0u
#define JmpTo13_AnimateSprite       0x02CCB6u
#define JmpTo2_ObjectMoveAndFall    0x02CCBCu
#define JmpTo19_ObjectMove          0x02CCC2u

enum { o_start_y = 0x2A, o_timer = 0x2C };

static void animate_mark(void)
{
    A[1] = Ani_obj4A;
    call_routine(JmpTo13_AnimateSprite);
    jump_routine(JmpTo32_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj4A_MapUnc_2CBFE);
    mv16(a0 + o_art_tile, 0x2538);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_collision_flags, 0x0A);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_y_radius, 0x0B);
    mv8(a0 + o_x_radius, 8);
    call_routine(JmpTo2_ObjectMoveAndFall);
    call_routine(S2_ObjCheckFloorDist);
    a0 = A[0];
    tst_w(M68K.d[1]);
    if (f_mi()) {                                   /* on the floor */
        add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        mv16(a0 + o_y_vel, 0);
        addi_m8(a0 + o_routine, 2);
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        sub_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
        if (f_mi()) bchg_m8(a0 + o_status, 0);
    }
    mv16(a0 + o_start_y, m68k_rd16(a0 + o_y_pos));
}

/* Obj4A_FireBullet */
static void fire(void)
{
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x4A);
    mv8(a1 + o_routine, 6);
    mv32(a1 + o_mappings, Obj4A_MapUnc_2CBFE);
    mv16(a1 + o_art_tile, 0x2538);
    mv8(a1 + o_priority, 4);
    mv8(a1 + o_width_pixels, 0x10);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv16(a1 + o_timer, 0x0F);
    mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    mv8(a1 + o_status, m68k_rd8(a0 + o_status));
    mv8(a1 + o_anim, 2);
    mv8(a1 + o_collision_flags, 0x98);
    mv16(a1 + o_x_vel, 0xFE00);
    if (btst(m68k_rd8(a1 + o_render_flags), 0)) neg_m16(a1 + o_x_vel);
}

static void octopus(void)
{
    uint32_t a0 = A[0], t = indexed(Obj4A_Main_Index, a0 + o_routine_secondary);
    switch (t) {
    case 0x02CADE:                                  /* waiting for the player */
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        sub_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
        cmp_w(M68K.d[0], 0x80);
        if (f_gt()) break;
        cmp_w(M68K.d[0], 0xFF80);
        if (f_lt()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim, 3);
        mv16(a0 + o_timer, 0x20);
        break;
    case 0x02CB04:                                  /* the delay */
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim, 4);
        mv16(a0 + o_y_vel, 0xFE00);
        call_routine(JmpTo19_ObjectMove);
        break;
    case 0x02CB20:                                  /* rising */
        add_m16(a0 + o_y_vel, 0x10);
        if (f_mi()) { call_routine(JmpTo19_ObjectMove); break; }
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 60);
        fire();
        break;
    case 0x02CB3A:                                  /* hovering */
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) addi_m8(a0 + o_routine_secondary, 2);
        break;
    case 0x02CB48:                                  /* falling back */
        add_m16(a0 + o_y_vel, 0x10);
        move_w(D(0), m68k_rd16(a0 + o_y_pos));
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_start_y));
        if (f_cs()) { call_routine(JmpTo19_ObjectMove); break; }
        clr8(a0 + o_routine_secondary);
        clr8(a0 + o_anim);
        clr16(a0 + o_y_vel);
        mv8(a0 + o_mapping_frame, 1);
        break;
    default: call_routine(t); break;
    }
    animate_mark();
}

void abi_Obj4A(void)
{
    uint32_t a0 = A[0], t = indexed(Obj4A_Index, a0 + o_routine);
    switch (t) {
    case 0x02CA52: init(); break;
    case 0x02CAB8: octopus(); break;
    case 0x02CA46:                                  /* angry (unused) */
        sub_m16(a0 + o_timer, 1);
        jump_routine(f_eq() ? JmpTo47_DeleteObject : JmpTo31_DisplaySprite);
        break;
    case 0x02CA2A:                                  /* the bullet */
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        call_routine(JmpTo19_ObjectMove);
        animate_mark();
        break;
    default: jump_routine(t); break;
    }
}
