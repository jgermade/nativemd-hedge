/*
 * arrowshooter.c - Sonic 2's object 22: Aquatic Ruin's arrow shooter (s2disasm Obj22; REV01,
 * fixBugs = 0). Init, the shooter: its eyes open while a player is within $40 pixels, and once
 * they go it shoots (the animation moves to the shooting routine), and the arrow: $400 a frame
 * the way the shooter faces, deleted at the first wall.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 25694-257EE).
 */
#include "objops.h"

#define Obj22_Index                 0x0256A2u
#define Ani_obj22                   0x0257EEu
#define Obj22_MapUnc_25804          0x025804u
#define JmpTo27_DeleteObject        0x025868u
#define JmpTo5_AllocateObject       0x02586Eu
#define JmpTo15_MarkObjGone         0x025874u
#define JmpTo5_AnimateSprite        0x02587Au
#define JmpTo24_Adjust2PArtPointer  0x025880u
#define JmpTo11_ObjectMove          0x025886u

/* Obj22_Animate */
static void animate_mark(void)
{
    A[1] = Ani_obj22;
    call_routine(JmpTo5_AnimateSprite);
    jump_routine(JmpTo15_MarkObjGone);
}

/* Obj22_DetectPlayer: d2 = 1 with the player at a1 near */
static void detect(void)
{
    move_w(D(0), m68k_rd16(A[0] + o_x_pos));
    sub_w(D(0), m68k_rd16(A[1] + o_x_pos));
    if (f_cs()) neg_w(D(0));
    cmp_w(M68K.d[0], 0x40);
    if (f_cs()) moveq(D(2), 1);
}

/* Obj22_Main */
static void shooter(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_anim, 2);
    if (!f_eq()) {
        moveq(D(2), 0);
        A[1] = MainCharacter;
        detect();
        A[1] = Sidekick;
        detect();
        ccr_logic(M68K.d[2], 8);
        if (f_eq() && tst8(a0 + o_anim) != 0) moveq(D(2), 2);
        mv8(a0 + o_anim, lo_b(M68K.d[2]));
    }
    animate_mark();
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj22_MapUnc_25804);
    mv16(a0 + o_art_tile, 0x0417);
    call_routine(JmpTo24_Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_mapping_frame, 1);
    andi_m8(a0 + o_subtype, 0x0F);
    shooter();
}

static void shoot(void)
{
    call_routine(JmpTo5_AllocateObject);
    if (f_eq()) {
        uint32_t a0 = A[0], a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        addi_m8(a1 + o_routine, 6);
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        mv8(a1 + o_status, m68k_rd8(a0 + o_status));
        move_w(D(0), 0xDB);
        call_routine(S2_PlaySound);
    }
    subi_m8(A[0] + o_routine, 2);
    animate_mark();
}

static void arrow(void)
{
    call_routine(JmpTo11_ObjectMove);
    if (btst(m68k_rd8(A[0] + o_status), 0)) {
        moveq(D(3), 8);
        call_routine(S2_ObjCheckRightWallDist);
    } else {
        moveq(D(3), -8);
        call_routine(S2_ObjCheckLeftWallDist);
    }
    tst_w(M68K.d[1]);
    jump_routine(f_mi() ? JmpTo27_DeleteObject : JmpTo15_MarkObjGone);
}

static void arrow_init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv8(a0 + o_y_radius, 8);
    mv8(a0 + o_x_radius, 0x10);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_collision_flags, 0x9B);
    mv8(a0 + o_width_pixels, 8);
    mv8(a0 + o_mapping_frame, 0);
    mv16(a0 + o_x_vel, 0x0400);
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_m16(a0 + o_x_vel);
    move_w(D(0), 0xAE);
    call_routine(S2_PlaySound);
    arrow();
}

void abi_Obj22(void)
{
    uint32_t t = indexed(Obj22_Index, A[0] + o_routine);
    switch (t) {
    case 0x0256AC: init(); break;
    case 0x0256E0: shooter(); break;
    case 0x02572A: shoot(); break;
    case 0x02577A: arrow_init(); break;
    case 0x0257BE: arrow(); break;
    default: jump_routine(t); break;
    }
}
